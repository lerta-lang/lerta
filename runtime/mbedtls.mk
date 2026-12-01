# How every system builds Mbed TLS (third_party/mbedtls, v4.1.2), which the runtime's TLS is built
# on, which make includes and compiler/platform_description.lerta reads: its source files and the
# directories of its headers, relative to its root, a word on each line. The runtime's own files
# include its public headers alone. Its configuration is its include/mbedtls/mbedtls_config.h and
# tf-psa-crypto/include/psa/crypto_config.h, which are Lerta's own.

MBEDTLS_SOURCES := \
  library/error.c \
  library/mps_reader.c \
  library/ssl_ciphersuites.c \
  library/ssl_client.c \
  library/ssl_msg.c \
  library/ssl_tls.c \
  library/ssl_tls12_client.c \
  library/ssl_tls12_server.c \
  library/ssl_tls13_client.c \
  library/ssl_tls13_generic.c \
  library/ssl_tls13_keys.c \
  library/ssl_tls13_server.c \
  library/x509.c \
  library/x509_crt.c \
  library/x509_oid.c \
  tf-psa-crypto/core/psa_crypto.c \
  tf-psa-crypto/core/psa_crypto_client.c \
  tf-psa-crypto/core/psa_crypto_driver_wrappers_no_static.c \
  tf-psa-crypto/core/psa_crypto_random.c \
  tf-psa-crypto/core/psa_crypto_slot_management.c \
  tf-psa-crypto/core/psa_util.c \
  tf-psa-crypto/drivers/builtin/src/aes.c \
  tf-psa-crypto/drivers/builtin/src/aesce.c \
  tf-psa-crypto/drivers/builtin/src/aesni.c \
  tf-psa-crypto/drivers/builtin/src/bignum.c \
  tf-psa-crypto/drivers/builtin/src/bignum_core.c \
  tf-psa-crypto/drivers/builtin/src/block_cipher.c \
  tf-psa-crypto/drivers/builtin/src/chacha20.c \
  tf-psa-crypto/drivers/builtin/src/chacha20_neon.c \
  tf-psa-crypto/drivers/builtin/src/chachapoly.c \
  tf-psa-crypto/drivers/builtin/src/ctr_drbg.c \
  tf-psa-crypto/drivers/builtin/src/ecdsa.c \
  tf-psa-crypto/drivers/builtin/src/ecp.c \
  tf-psa-crypto/drivers/builtin/src/ecp_curves.c \
  tf-psa-crypto/drivers/builtin/src/entropy.c \
  tf-psa-crypto/drivers/builtin/src/entropy_poll.c \
  tf-psa-crypto/drivers/builtin/src/gcm.c \
  tf-psa-crypto/drivers/builtin/src/hmac_drbg.c \
  tf-psa-crypto/drivers/builtin/src/poly1305.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_aead.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_cipher.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_ecp.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_hash.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_mac.c \
  tf-psa-crypto/drivers/builtin/src/psa_crypto_rsa.c \
  tf-psa-crypto/drivers/builtin/src/psa_util_internal.c \
  tf-psa-crypto/drivers/builtin/src/rsa.c \
  tf-psa-crypto/drivers/builtin/src/rsa_alt_helpers.c \
  tf-psa-crypto/drivers/builtin/src/sha1.c \
  tf-psa-crypto/drivers/builtin/src/sha256.c \
  tf-psa-crypto/drivers/builtin/src/sha512.c \
  tf-psa-crypto/extras/md.c \
  tf-psa-crypto/extras/pk.c \
  tf-psa-crypto/extras/pk_ecc.c \
  tf-psa-crypto/extras/pk_rsa.c \
  tf-psa-crypto/extras/pk_wrap.c \
  tf-psa-crypto/extras/pkparse.c \
  tf-psa-crypto/platform/platform.c \
  tf-psa-crypto/platform/platform_util.c \
  tf-psa-crypto/utilities/asn1parse.c \
  tf-psa-crypto/utilities/asn1write.c \
  tf-psa-crypto/utilities/base64.c \
  tf-psa-crypto/utilities/constant_time.c \
  tf-psa-crypto/utilities/oid.c \
  tf-psa-crypto/utilities/pem.c

MBEDTLS_PUBLIC_INCLUDES := \
  include \
  tf-psa-crypto/include \
  tf-psa-crypto/drivers/builtin/include

MBEDTLS_PRIVATE_INCLUDES := \
  library \
  tf-psa-crypto/core \
  tf-psa-crypto/dispatch \
  tf-psa-crypto/drivers/builtin/src \
  tf-psa-crypto/extras \
  tf-psa-crypto/platform \
  tf-psa-crypto/utilities
