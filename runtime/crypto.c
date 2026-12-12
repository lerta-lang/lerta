#include <stdlib.h>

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
