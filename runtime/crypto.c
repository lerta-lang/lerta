#include <stdlib.h>

#include <mbedtls/pk.h>
#include <mbedtls/platform_util.h>
#include <psa/crypto.h>

#include "internal.h"

// Hashes of PSA for std:crypto: a hasher takes the data in parts and gives its digest once. Only
// its start names the algorithm.

LERTA_STATIC_STRING(cannot_start, "cannot start the crypto of Mbed TLS");

bool lerta_start_crypto(void) {
  static bool started = false;
  if (!started) started = psa_crypto_init() == PSA_SUCCESS;
  if (!started) lerta_raise(LERTA_IO_ERROR, LERTA_STR(cannot_start));
  return started;
}

static psa_hash_operation_t *operation_of(int64_t pointer) {
  return (psa_hash_operation_t *)(intptr_t)pointer;
}

// PSA fails a hash of an algorithm in the configuration only when out of memory or when the
// operation is misused, which std rules out.
static void check(psa_status_t status) {
  if (status != PSA_SUCCESS) lerta_panic("a hash of PSA failed");
}

static int64_t new_hasher(psa_algorithm_t algorithm) {
  if (!lerta_start_crypto()) return 0;
  psa_hash_operation_t *operation = lerta_checked_malloc(sizeof(psa_hash_operation_t));
  *operation = psa_hash_operation_init();
  check(psa_hash_setup(operation, algorithm));
  return (int64_t)(intptr_t)operation;
}

int64_t lerta_sha1_new(void) { return new_hasher(PSA_ALG_SHA_1); }

int64_t lerta_sha256_new(void) { return new_hasher(PSA_ALG_SHA_256); }

void lerta_digest_update(int64_t pointer, const LertaString *data) {
  check(psa_hash_update(operation_of(pointer), data->bytes, (size_t)data->length));
}

LertaString *lerta_digest_finish(int64_t pointer) {
  uint8_t digest[PSA_HASH_MAX_SIZE];
  size_t length = 0;
  check(psa_hash_finish(operation_of(pointer), digest, sizeof(digest), &length));
  return lerta_string_from_bytes(digest, (int64_t)length);
}

// An operation that is not finished is aborted, which frees what PSA holds for it. None is of a
// hasher whose PSA did not start.
void lerta_digest_free(int64_t pointer) {
  if (pointer == 0) return;
  psa_hash_abort(operation_of(pointer));
  free(operation_of(pointer));
}

// The hashes of std:crypto's HashAlgorithm, by the numbers that it gives them.
static psa_algorithm_t hash_of(int64_t hash) {
  switch (hash) {
  case 0:
    return PSA_ALG_SHA_1;
  case 1:
    return PSA_ALG_SHA_256;
  default:
    lerta_panic("an unknown hash of std:crypto");
  }
}

// HMAC of PSA. PSA imports neither an empty key nor one over PSA_MAX_KEY_BITS, so the key is
// made one that gives the same HMAC, as RFC 2104 does: a key longer than a block is its hash, and
// one shorter is padded with zeros, so that an empty key is a zero byte.
LertaString *lerta_hmac(int64_t hash, const LertaString *key, const LertaString *data) {
  if (!lerta_start_crypto()) return NULL;
  psa_algorithm_t hash_algorithm = hash_of(hash);
  uint8_t hashed[PSA_HASH_MAX_SIZE] = {0};
  const uint8_t *key_bytes = key->bytes;
  size_t key_length = (size_t)key->length;
  if (key_length > PSA_HASH_BLOCK_LENGTH(hash_algorithm)) {
    if (psa_hash_compute(hash_algorithm, key->bytes, key_length, hashed, sizeof(hashed),
                         &key_length) != PSA_SUCCESS)
      lerta_panic("a hash of PSA failed");
    key_bytes = hashed;
  } else if (key_length == 0) {
    key_bytes = hashed;
    key_length = 1;
  }

  psa_algorithm_t algorithm = PSA_ALG_HMAC(hash_algorithm);
  psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
  psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
  psa_set_key_algorithm(&attributes, algorithm);
  psa_key_id_t id = PSA_KEY_ID_NULL;
  if (psa_import_key(&attributes, key_bytes, key_length, &id) != PSA_SUCCESS)
    lerta_panic("an HMAC key of PSA failed");
  // The hash of a key is a secret, as the key is.
  mbedtls_platform_zeroize(hashed, sizeof(hashed));
  uint8_t mac[PSA_HASH_MAX_SIZE];
  size_t length = 0;
  psa_status_t status =
      psa_mac_compute(id, algorithm, data->bytes, (size_t)data->length, mac, sizeof(mac), &length);
  psa_destroy_key(id);
  if (status != PSA_SUCCESS) lerta_panic("HMAC of PSA failed");
  return lerta_string_from_bytes(mac, (int64_t)length);
}

// PBKDF2 of PSA, of iterations and a length that std:crypto has checked; PSA fails then only when
// out of memory.
LertaString *lerta_pbkdf2(int64_t hash, const LertaString *password, const LertaString *salt,
                          int64_t iterations, int64_t length) {
  if (!lerta_start_crypto()) return NULL;
  LertaString *result = lerta_string_new(length);
  psa_key_derivation_operation_t operation = PSA_KEY_DERIVATION_OPERATION_INIT;
  psa_status_t status = psa_key_derivation_setup(&operation, PSA_ALG_PBKDF2_HMAC(hash_of(hash)));
  if (status == PSA_SUCCESS)
    status = psa_key_derivation_input_integer(&operation, PSA_KEY_DERIVATION_INPUT_COST,
                                              (uint64_t)iterations);
  if (status == PSA_SUCCESS)
    status = psa_key_derivation_input_bytes(&operation, PSA_KEY_DERIVATION_INPUT_SALT, salt->bytes,
                                            (size_t)salt->length);
  if (status == PSA_SUCCESS)
    status = psa_key_derivation_input_bytes(&operation, PSA_KEY_DERIVATION_INPUT_PASSWORD,
                                            password->bytes, (size_t)password->length);
  if (status == PSA_SUCCESS)
    status = psa_key_derivation_output_bytes(&operation, (uint8_t *)result->bytes, (size_t)length);
  psa_key_derivation_abort(&operation);
  if (status != PSA_SUCCESS) lerta_panic("PBKDF2 of PSA failed");
  return result;
}

// RSA keys for std:crypto, as Mbed TLS parses them from PEM. A key goes into PSA for each use, as
// PSA fixes the algorithm, and so OAEP's hash, of a key when it takes it.

LERTA_STATIC_STRING(not_public_key, "not an RSA public key in PEM, of whole bytes up to 4096 bits");
LERTA_STATIC_STRING(not_private_key, "not an RSA private key in PEM, of whole bytes up to 4096 bits");
LERTA_STATIC_STRING(too_long, "data too long for RSA-OAEP with the key");
LERTA_STATIC_STRING(cannot_decrypt, "cannot decrypt the data with the key by RSA-OAEP");

void lerta_rsa_free(int64_t pointer);

static mbedtls_pk_context *key_of(int64_t pointer) {
  return (mbedtls_pk_context *)(intptr_t)pointer;
}

static int parse_key(mbedtls_pk_context *key, const LertaString *pem, bool private) {
  // Mbed TLS takes PEM with its NUL, which it counts.
  char *text = lerta_c_string(pem);
  size_t length = (size_t)pem->length + 1;
  int status = private ? mbedtls_pk_parse_key(key, (const uint8_t *)text, length, NULL, 0)
                       : mbedtls_pk_parse_public_key(key, (const uint8_t *)text, length);
  // A private key's PEM is a secret, which Mbed TLS wipes from its own copies too.
  mbedtls_platform_zeroize(text, length);
  free(text);
  return status;
}

int64_t lerta_rsa_parse(const LertaString *pem, bool private) {
  if (!lerta_start_crypto()) return 0;
  mbedtls_pk_context *key = lerta_checked_malloc(sizeof(mbedtls_pk_context));
  mbedtls_pk_init(key);
  psa_key_type_t type = private ? PSA_KEY_TYPE_RSA_KEY_PAIR : PSA_KEY_TYPE_RSA_PUBLIC_KEY;
  if (parse_key(key, pem, private) != 0 || mbedtls_pk_get_key_type(key) != type) {
    lerta_rsa_free((int64_t)(intptr_t)key);
    lerta_raise(LERTA_VALUE_ERROR, private ? LERTA_STR(not_private_key) : LERTA_STR(not_public_key));
    return 0;
  }
  return (int64_t)(intptr_t)key;
}

// Encrypts with a public key, or decrypts with a private one. PSA refuses data too long to encrypt,
// and data that does not decrypt, as invalid; anything else that fails is no fault of the data.
LertaString *lerta_rsa_oaep(int64_t pointer, const LertaString *data, int64_t hash,
                            bool decrypt) {
  mbedtls_pk_context *key = key_of(pointer);
  psa_algorithm_t algorithm = PSA_ALG_RSA_OAEP(hash_of(hash));
  psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
  psa_key_usage_t usage = decrypt ? PSA_KEY_USAGE_DECRYPT : PSA_KEY_USAGE_ENCRYPT;
  psa_key_id_t id = PSA_KEY_ID_NULL;
  if (mbedtls_pk_get_psa_attributes(key, usage, &attributes) != 0) lerta_panic("an RSA key of PSA failed");
  psa_set_key_algorithm(&attributes, algorithm);
  if (mbedtls_pk_import_into_psa(key, &attributes, &id) != 0) lerta_panic("an RSA key of PSA failed");

  size_t capacity = (mbedtls_pk_get_bitlen(key) + 7) / 8;
  uint8_t *output = lerta_checked_malloc(capacity);
  size_t length = 0;
  psa_status_t status =
      decrypt ? psa_asymmetric_decrypt(id, algorithm, data->bytes, (size_t)data->length, NULL, 0,
                                       output, capacity, &length)
              : psa_asymmetric_encrypt(id, algorithm, data->bytes, (size_t)data->length, NULL, 0,
                                       output, capacity, &length);
  psa_destroy_key(id);
  psa_reset_key_attributes(&attributes);
  LertaString *result = NULL;
  if (status == PSA_SUCCESS) {
    result = lerta_string_from_bytes(output, (int64_t)length);
  } else if (status == PSA_ERROR_INVALID_ARGUMENT || status == PSA_ERROR_INVALID_PADDING) {
    lerta_raise(LERTA_VALUE_ERROR, decrypt ? LERTA_STR(cannot_decrypt) : LERTA_STR(too_long));
  } else {
    lerta_panic("RSA-OAEP of PSA failed");
  }
  // A decrypted text is a secret, as the PEM of a private key is.
  mbedtls_platform_zeroize(output, capacity);
  free(output);
  return result;
}

// None is of a key whose PSA did not start.
void lerta_rsa_free(int64_t pointer) {
  if (pointer == 0) return;
  mbedtls_pk_free(key_of(pointer));
  free(key_of(pointer));
}
