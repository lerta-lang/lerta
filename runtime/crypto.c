#include <stdlib.h>

#include <psa/crypto.h>

#include "internal.h"

// Hashes of PSA for std:crypto: a hasher takes the data in parts and gives its digest once.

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

// PSA fails a hash of SHA-256, which the configuration has, only without memory or with a
// misused operation, which std rules out.
static void check(psa_status_t status) {
  if (status != PSA_SUCCESS) lerta_panic("a hash of PSA failed");
}

int64_t lerta_sha256_new(void) {
  if (!lerta_start_crypto()) return 0;
  psa_hash_operation_t *operation = lerta_checked_malloc(sizeof(psa_hash_operation_t));
  *operation = psa_hash_operation_init();
  check(psa_hash_setup(operation, PSA_ALG_SHA_256));
  return (int64_t)(intptr_t)operation;
}

void lerta_sha256_update(int64_t pointer, const LertaString *data) {
  check(psa_hash_update(operation_of(pointer), data->bytes, (size_t)data->length));
}

LertaString *lerta_sha256_finish(int64_t pointer) {
  uint8_t digest[PSA_HASH_LENGTH(PSA_ALG_SHA_256)];
  size_t length = 0;
  check(psa_hash_finish(operation_of(pointer), digest, sizeof(digest), &length));
  return lerta_string_from_bytes(digest, (int64_t)length);
}

// An operation that is not finished is aborted, which frees what PSA holds for it. None is of a
// hasher whose PSA did not start.
void lerta_sha256_free(int64_t pointer) {
  if (pointer == 0) return;
  psa_hash_abort(operation_of(pointer));
  free(operation_of(pointer));
}
