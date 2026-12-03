// Coroutines that become ready in order, which stand for the generated code's by their numbers, and
// which the loop resumes: in the order they became ready, or in one that LERTA_RESUME_ORDER_SEED
// draws.
#include <stdio.h>

#include "internal.h"

enum { COUNT = 8 };

static void resume(void *coroutine) { printf("%d\n", (int)(intptr_t)coroutine); }

void lerta_main(void) {
  LertaPromise *own = lerta_promise_new(LERTA_PLAIN_ITEMS);
  LertaPromise *promises[COUNT];
  for (int i = 0; i < COUNT; i++) {
    promises[i] = lerta_promise_new(LERTA_PLAIN_ITEMS);
    lerta_promise_wait_in(promises[i], (void *)(intptr_t)(i + 1), own);
  }
  for (int i = 0; i < COUNT; i++) lerta_promise_resolve(promises[i]);
  lerta_loop_run(resume);
  for (int i = 0; i < COUNT; i++) lerta_release(promises[i]);
  lerta_release(own);
}
