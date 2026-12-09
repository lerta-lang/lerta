// For the timeout of the fetches that building a chain makes on Windows (see system_trusts_chain).
#define CERT_CHAIN_PARA_HAS_EXTRA_FIELDS

#include <stdlib.h>
#include <string.h>

#include <mbedtls/error.h>
#include <mbedtls/pk.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include "internal.h"

#ifdef _WIN32
#include <windows.h>
#include <wincrypt.h>
#endif

// TLS sessions of Mbed TLS for std:net, which reads and writes the connection itself: a session
// takes what comes from its peer, and gives what is to go to it, as bytes in memory, so that it
// neither waits nor knows the event loop. A configuration holds what its sessions share, the
// trusted certificates of a client or the certificate and key of a server, and outlives them, as
// std holds it while they live.

// The PEM text of the certificates that the system trusts, which the caller frees, and its length
// in `length`, where the system keeps them out of files, as Windows does; NULL where they are in
// files, as on POSIX systems, which std reads.
static uint8_t *system_root_certificates(int64_t *length);

// Whether the system trusts the chain of certificates that a TLS server presents, its own first,
// each in DER, for a client that trusts the system's certificates: on Windows, whose store holds
// only the roots that it has fetched, and which fetches the others as it checks a chain; false on
// POSIX systems, whose files hold all of theirs.
static bool system_trusts_chain(const uint8_t *const *certificates, const size_t *lengths,
                                size_t count);

#ifdef _WIN32

// The certificates of the store of trusted roots, each written as PEM, one after another.
static uint8_t *system_root_certificates(int64_t *length) {
  HCERTSTORE store = CertOpenSystemStoreW(0, L"ROOT");
  if (store == NULL) return lerta_checked_calloc(1, 1);
  uint8_t *pem = NULL;
  DWORD used = 0;
  const CERT_CONTEXT *certificate = NULL;
  while ((certificate = CertEnumCertificatesInStore(store, certificate)) != NULL) {
    DWORD flags = CRYPT_STRING_BASE64HEADER;
    DWORD size = 0;
    if (!CryptBinaryToStringA(certificate->pbCertEncoded, certificate->cbCertEncoded, flags, NULL,
                              &size)) {
      continue;
    }
    pem = lerta_checked_realloc(pem, used + size);
    if (CryptBinaryToStringA(certificate->pbCertEncoded, certificate->cbCertEncoded, flags,
                             (char *)pem + used, &size)) {
      used += size;
    }
  }
  CertCloseStore(store, 0);
  *length = used;
  return pem != NULL ? pem : lerta_checked_calloc(1, 1);
}

// The chain is built from the server's certificate through those it presented, as for a server's
// authentication, and checked by the policy of TLS without a name, which Mbed TLS checks. Building
// it may fetch a root or a certificate of the chain over the network, which the program waits for,
// as the handshake runs on the event loop: each fetch for at most CHAIN_FETCH_MILLISECONDS.
enum { CHAIN_FETCH_MILLISECONDS = 5000 };

static bool system_trusts_chain(const uint8_t *const *certificates, const size_t *lengths,
                                size_t count) {
  HCERTSTORE presented = CertOpenStore(CERT_STORE_PROV_MEMORY, 0, 0, 0, NULL);
  if (presented == NULL) return false;
  const CERT_CONTEXT *server = NULL;
  for (size_t i = 0; i < count; i++) {
    CertAddEncodedCertificateToStore(presented, X509_ASN_ENCODING, certificates[i],
                                     (DWORD)lengths[i], CERT_STORE_ADD_ALWAYS,
                                     i == 0 ? &server : NULL);
  }
  bool trusted = false;
  if (server != NULL) {
    LPSTR usages[] = { szOID_PKIX_KP_SERVER_AUTH };
    CERT_CHAIN_PARA para = { .cbSize = sizeof(para) };
    para.RequestedUsage.dwType = USAGE_MATCH_TYPE_AND;
    para.RequestedUsage.Usage.cUsageIdentifier = 1;
    para.RequestedUsage.Usage.rgpszUsageIdentifier = usages;
    para.dwUrlRetrievalTimeout = CHAIN_FETCH_MILLISECONDS;
    const CERT_CHAIN_CONTEXT *chain = NULL;
    if (CertGetCertificateChain(NULL, server, NULL, presented, &para, 0, NULL, &chain)) {
      SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl = { .cbSize = sizeof(ssl), .dwAuthType = AUTHTYPE_SERVER };
      CERT_CHAIN_POLICY_PARA policy = { .cbSize = sizeof(policy), .pvExtraPolicyPara = &ssl };
      CERT_CHAIN_POLICY_STATUS status = { .cbSize = sizeof(status) };
      trusted = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &policy, &status) &&
                status.dwError == 0;
      CertFreeCertificateChain(chain);
    }
    CertFreeCertificateContext(server);
  }
  CertCloseStore(presented, 0);
  return trusted;
}

#else

static uint8_t *system_root_certificates(int64_t *length) {
  (void)length;
  return NULL;
}

static bool system_trusts_chain(const uint8_t *const *certificates, const size_t *lengths,
                                size_t count) {
  (void)certificates;
  (void)lengths;
  (void)count;
  return false;
}

#endif

LERTA_STATIC_STRING(cannot_start, "cannot start TLS");
LERTA_STATIC_STRING(no_certificates, "no certificate in the trusted certificates");
LERTA_STATIC_STRING(bad_certificate, "not a certificate chain in PEM");
LERTA_STATIC_STRING(bad_key, "not a private key in PEM, or not one of the certificate");
LERTA_STATIC_STRING(expired, "the certificate has expired");
LERTA_STATIC_STRING(future, "the certificate is not valid yet");
LERTA_STATIC_STRING(other_host, "the certificate is not of the host");
LERTA_STATIC_STRING(not_trusted, "the certificate is not signed by a trusted authority");
LERTA_STATIC_STRING(invalid, "the certificate is not valid");

typedef struct {
  mbedtls_ssl_config ssl;
  // A client's trusted certificates, or a server's own chain.
  mbedtls_x509_crt certificates;
  // A server's key.
  mbedtls_pk_context key;
  // Whether a client's certificates are the system's (see verify_peer).
  bool system;
} Config;

// Bytes in a buffer of malloc's, read from `start`.
typedef struct {
  uint8_t *bytes;
  size_t length;
  size_t start;
  size_t capacity;
} Bytes;

typedef struct {
  mbedtls_ssl_context ssl;
  // What has come from the peer and the session has not read yet, and what is to go to it.
  Bytes incoming;
  Bytes outgoing;
  // The config's, which the session's callback takes.
  bool system;
  // The address of a client's host, 4 or 16 bytes, or no bytes for the name of one, which Mbed TLS
  // checks the server's certificate for itself (see verify_peer).
  uint8_t address[16];
  size_t address_length;
  // What Mbed TLS found of the certificates of the chain above the server's (see verify_peer).
  uint32_t chain_flags;
} Session;

static Config *config_of(int64_t pointer) {
  return (Config *)(intptr_t)pointer;
}

static Session *session_of(int64_t pointer) {
  return (Session *)(intptr_t)pointer;
}

// A buffer's bytes are NULL until it first takes some, and memcpy and pointer arithmetic must not be
// given NULL, so an empty append does nothing.
static void append(Bytes *buffer, const uint8_t *bytes, size_t length) {
  if (length == 0) return;
  if (buffer->start == buffer->length) buffer->start = buffer->length = 0;
  if (buffer->length + length > buffer->capacity) {
    size_t capacity = buffer->capacity * 2 > buffer->length + length ? buffer->capacity * 2
                                                                    : buffer->length + length;
    buffer->bytes = lerta_checked_realloc(buffer->bytes, capacity);
    buffer->capacity = capacity;
  }
  memcpy(buffer->bytes + buffer->length, bytes, length);
  buffer->length += length;
}

// Raises an IOError of what the status of Mbed TLS says, as `SSL - The connection indicated an EOF`,
// with the module's name left out and the first letter in lower case, as Lerta's messages are.
static void raise_status(int status) {
  char text[200];
  mbedtls_strerror(status, text, sizeof(text));
  const char *separator = strstr(text, " - ");
  char *description = separator != NULL ? (char *)separator + 3 : text;
  if (description[0] >= 'A' && description[0] <= 'Z') description[0] += 'a' - 'A';
  LertaString *message = lerta_string_from_c(description);
  lerta_raise(LERTA_IO_ERROR, message);
  lerta_release(message);
}

// PSA, which Mbed TLS takes its random numbers from, is set up once, at the first configuration.
static bool start_crypto(void) {
  static bool started = false;
  if (!started) started = psa_crypto_init() == PSA_SUCCESS;
  if (!started) lerta_raise(LERTA_IO_ERROR, LERTA_STR(cannot_start));
  return started;
}

// Its certificates and its key, which hold nothing yet, may be freed.
static Config *new_config(int endpoint) {
  Config *config = lerta_checked_malloc(sizeof(Config));
  mbedtls_ssl_config_init(&config->ssl);
  mbedtls_x509_crt_init(&config->certificates);
  mbedtls_pk_init(&config->key);
  config->system = false;
  int status = mbedtls_ssl_config_defaults(&config->ssl, endpoint, MBEDTLS_SSL_TRANSPORT_STREAM,
                                           MBEDTLS_SSL_PRESET_DEFAULT);
  if (status != 0) lerta_panic("cannot configure TLS");
  return config;
}

void lerta_tls_config_free(int64_t pointer) {
  Config *config = config_of(pointer);
  mbedtls_ssl_config_free(&config->ssl);
  mbedtls_x509_crt_free(&config->certificates);
  mbedtls_pk_free(&config->key);
  free(config);
}

// Mbed TLS parses PEM up to a NUL byte, which it must end with.
static int parse_certificates(mbedtls_x509_crt *chain, const LertaString *pem) {
  char *text = lerta_c_string(pem);
  int status = mbedtls_x509_crt_parse(chain, (const uint8_t *)text, (size_t)pem->length + 1);
  free(text);
  return status;
}

int64_t lerta_tls_client_config(const LertaString *trusted) {
  if (!start_crypto()) return 0;
  Config *config = new_config(MBEDTLS_SSL_IS_CLIENT);
  // A positive status counts the certificates that it could not parse, which it skips, as a
  // system's store may hold some of kinds that Mbed TLS does not know.
  if (parse_certificates(&config->certificates, trusted) < 0 ||
      config->certificates.raw.len == 0) {
    lerta_tls_config_free((int64_t)(intptr_t)config);
    lerta_raise(LERTA_VALUE_ERROR, LERTA_STR(no_certificates));
    return 0;
  }
  mbedtls_ssl_conf_ca_chain(&config->ssl, &config->certificates, NULL);
  mbedtls_ssl_conf_authmode(&config->ssl, MBEDTLS_SSL_VERIFY_REQUIRED);
  return (int64_t)(intptr_t)config;
}

void lerta_tls_trust_system(int64_t config_pointer) {
  config_of(config_pointer)->system = true;
}

int64_t lerta_tls_server_config(const LertaString *certificates, const LertaString *key) {
  if (!start_crypto()) return 0;
  Config *config = new_config(MBEDTLS_SSL_IS_SERVER);
  const LertaString *failure = NULL;
  if (parse_certificates(&config->certificates, certificates) != 0) {
    failure = LERTA_STR(bad_certificate);
  } else {
    char *text = lerta_c_string(key);
    int status = mbedtls_pk_parse_key(&config->key, (const uint8_t *)text, (size_t)key->length + 1,
                                      NULL, 0);
    free(text);
    if (status != 0 || mbedtls_pk_check_pair(&config->certificates.pk, &config->key) != 0 ||
        mbedtls_ssl_conf_own_cert(&config->ssl, &config->certificates, &config->key) != 0) {
      failure = LERTA_STR(bad_key);
    }
  }
  if (failure != NULL) {
    lerta_tls_config_free((int64_t)(intptr_t)config);
    lerta_raise(LERTA_VALUE_ERROR, failure);
    return 0;
  }
  return (int64_t)(intptr_t)config;
}

static int send_bytes(void *context, const unsigned char *bytes, size_t length) {
  append(&((Session *)context)->outgoing, bytes, length);
  return (int)length;
}

static int receive_bytes(void *context, unsigned char *bytes, size_t length) {
  Bytes *incoming = &((Session *)context)->incoming;
  size_t left = incoming->length - incoming->start;
  if (left == 0) return MBEDTLS_ERR_SSL_WANT_READ;
  size_t count = length < left ? length : left;
  memcpy(bytes, incoming->bytes + incoming->start, count);
  incoming->start += count;
  return (int)count;
}

// Whether the system trusts the chain that starts at the server's certificate.
static bool system_trusts(const mbedtls_x509_crt *server) {
  size_t count = 0;
  for (const mbedtls_x509_crt *certificate = server; certificate != NULL;
       certificate = certificate->next) {
    count++;
  }
  const uint8_t **certificates = lerta_checked_malloc(count * sizeof(uint8_t *));
  size_t *lengths = lerta_checked_malloc(count * sizeof(size_t));
  size_t i = 0;
  for (const mbedtls_x509_crt *certificate = server; certificate != NULL;
       certificate = certificate->next) {
    certificates[i] = certificate->raw.p;
    lengths[i] = certificate->raw.len;
    i++;
  }
  bool trusted = system_trusts_chain(certificates, lengths, count);
  free(certificates);
  free(lengths);
  return trusted;
}

// Whether the certificate names the session's address among its subject alternative names, as
// RFC 9525 has an address checked, never against the common name, which Mbed TLS checks a name
// against where there are none.
static bool names_address(const mbedtls_x509_crt *certificate, const Session *session) {
  for (const mbedtls_x509_sequence *name = &certificate->subject_alt_names; name != NULL;
       name = name->next) {
    bool is_address =
        (name->buf.tag & MBEDTLS_ASN1_TAG_VALUE_MASK) == MBEDTLS_X509_SAN_IP_ADDRESS;
    if (is_address && name->buf.len == session->address_length &&
        memcmp(name->buf.p, session->address, session->address_length) == 0) {
      return true;
    }
  }
  return false;
}

// Mbed TLS calls this for each certificate of the chain that it built, from its top down to the
// server's own, at depth 0, which the presented chain follows; what it found above the server's
// certificate waits until then. There the server's certificate is checked for the address of the
// host, which Mbed TLS is not given (see lerta_tls_session). And a chain that the system's
// certificates do not root is asked of the system, as Windows keeps only the roots that it has
// fetched (see system_trusts_chain): where no trusted root was found and the system trusts a
// chain of its own, as through a root that it fetches, what Mbed TLS found of its chain goes, and
// what it found of the server's certificate alone stays, as that it has expired.
static int verify_peer(void *context, mbedtls_x509_crt *certificate, int depth, uint32_t *flags) {
  Session *session = context;
  if (depth > 0) {
    session->chain_flags |= *flags;
    *flags = 0;
    return 0;
  }
  if (session->address_length > 0 && !names_address(certificate, session)) {
    *flags |= MBEDTLS_X509_BADCERT_CN_MISMATCH;
  }
  uint32_t found = *flags | session->chain_flags;
  session->chain_flags = 0;
  // Asked only where nothing else fails the server's certificate, as only then can the system's
  // answer change what the handshake does.
  bool only_untrusted = (*flags & ~(uint32_t)MBEDTLS_X509_BADCERT_NOT_TRUSTED) == 0;
  if (session->system && (found & MBEDTLS_X509_BADCERT_NOT_TRUSTED) && only_untrusted &&
      system_trusts(certificate)) {
    found = *flags & ~(uint32_t)MBEDTLS_X509_BADCERT_NOT_TRUSTED;
  }
  *flags = found;
  return 0;
}

// A client's session checks that the server's certificate names the host, which it also sends,
// as servers that serve several names need, but not an address, which RFC 6066 forbids there: Mbed
// TLS, given no host, then checks no name, which verify_peer checks instead. A server's session
// takes an empty host.
int64_t lerta_tls_session(int64_t config_pointer, const LertaString *host) {
  Session *session = lerta_checked_calloc(1, sizeof(Session));
  mbedtls_ssl_init(&session->ssl);
  if (mbedtls_ssl_setup(&session->ssl, &config_of(config_pointer)->ssl) != 0) {
    lerta_panic("cannot set up a TLS session");
  }
  if (host->length > 0) {
    char *name = lerta_c_string(host);
    // Without the zone of an IPv6 address, as in `fe80::1%en0`, which no certificate names.
    size_t zone = strcspn(name, "%");
    char at_zone = name[zone];
    name[zone] = '\0';
    session->address_length = mbedtls_x509_crt_parse_cn_inet_pton(name, session->address);
    name[zone] = at_zone;
    bool is_address = session->address_length > 0;
    int status = mbedtls_ssl_set_hostname(&session->ssl, is_address ? NULL : name);
    free(name);
    if (status != 0) lerta_panic("cannot set the host of a TLS session");
  }
  session->system = config_of(config_pointer)->system;
  if (session->system || session->address_length > 0) {
    mbedtls_ssl_set_verify(&session->ssl, verify_peer, session);
  }
  mbedtls_ssl_set_bio(&session->ssl, session, send_bytes, receive_bytes, NULL);
  return (int64_t)(intptr_t)session;
}

void lerta_tls_session_free(int64_t pointer) {
  Session *session = session_of(pointer);
  mbedtls_ssl_free(&session->ssl);
  free(session->incoming.bytes);
  free(session->outgoing.bytes);
  free(session);
}

void lerta_tls_take(int64_t pointer, const LertaString *bytes) {
  append(&session_of(pointer)->incoming, bytes->bytes, (size_t)bytes->length);
}

LertaString *lerta_tls_give(int64_t pointer) {
  Bytes *outgoing = &session_of(pointer)->outgoing;
  if (outgoing->start == outgoing->length) return lerta_string_new(0);
  LertaString *bytes = lerta_string_from_bytes(outgoing->bytes + outgoing->start,
                                               (int64_t)(outgoing->length - outgoing->start));
  outgoing->start = outgoing->length = 0;
  return bytes;
}

// What the verification of the peer's certificate found, the first of these that it did.
static const LertaString *verification_failure(uint32_t flags) {
  if (flags & MBEDTLS_X509_BADCERT_EXPIRED) return LERTA_STR(expired);
  if (flags & MBEDTLS_X509_BADCERT_FUTURE) return LERTA_STR(future);
  if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return LERTA_STR(other_host);
  if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) return LERTA_STR(not_trusted);
  return LERTA_STR(invalid);
}

bool lerta_tls_handshake(int64_t pointer) {
  Session *session = session_of(pointer);
  int status = mbedtls_ssl_handshake(&session->ssl);
  if (status == 0) return true;
  if (status == MBEDTLS_ERR_SSL_WANT_READ) return false;
  if (status == MBEDTLS_ERR_X509_CERT_VERIFY_FAILED) {
    lerta_raise(LERTA_IO_ERROR, verification_failure(mbedtls_ssl_get_verify_result(&session->ssl)));
  } else {
    raise_status(status);
  }
  return false;
}

LertaString *lerta_tls_read(int64_t pointer) {
  Session *session = session_of(pointer);
  uint8_t buffer[MBEDTLS_SSL_IN_CONTENT_LEN];
  // A record that holds no data, as an empty one, which the peer may send, or a warning alert, gives
  // 0 or WANT_READ while records may follow in what has come; each turn reads one at least.
  for (;;) {
    int count = mbedtls_ssl_read(&session->ssl, buffer, sizeof(buffer));
    if (count > 0) return lerta_string_from_bytes(buffer, count);
    if (count == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return NULL;
    if (count != 0 && count != MBEDTLS_ERR_SSL_WANT_READ) {
      raise_status(count);
      return NULL;
    }
    bool unread = session->incoming.start < session->incoming.length ||
                  mbedtls_ssl_check_pending(&session->ssl);
    if (!unread) return lerta_string_new(0);
  }
}

void lerta_tls_write(int64_t pointer, const LertaString *bytes) {
  Session *session = session_of(pointer);
  int64_t written = 0;
  while (written < bytes->length) {
    int count = mbedtls_ssl_write(&session->ssl, bytes->bytes + written,
                                  (size_t)(bytes->length - written));
    if (count < 0) {
      raise_status(count);
      return;
    }
    written += count;
  }
}

void lerta_tls_close_notify(int64_t pointer) {
  mbedtls_ssl_close_notify(&session_of(pointer)->ssl);
}

LertaString *lerta_tls_system_roots(void) {
  int64_t length = 0;
  uint8_t *pem = system_root_certificates(&length);
  if (pem == NULL) return NULL;
  LertaString *roots = lerta_string_from_bytes(pem, length);
  free(pem);
  return roots;
}
