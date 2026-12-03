#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

// The coroutines to resume.
static LertaQueue ready;

static void push_ready(void *coroutine) {
  *(void **)lerta_queue_push(&ready, sizeof(void *)) = coroutine;
}

enum { PENDING, RESOLVED, REJECTED };

struct LertaPromise {
  int64_t ref_count;
  const LertaType *type;
  int32_t state;
  // Whether its result has been taken.
  bool observed;
  // Whether a cancel has gone through it: a CancelledError that rejects it, dropped, ends nothing,
  // as nothing need take that of work that was given up, while any other error does.
  bool cancelled;
  LertaItemKind kind;
  LertaException exception;
  // The exception's trace, while it is rejected.
  LertaTrace *trace;
  // The coroutines that await it, which become ready when it is settled.
  void **waiters;
  int64_t waiter_count;
  int64_t waiter_capacity;
  // For the promise of a function that awaits: the promise that its body waits for, which
  // cancel follows, and whether the body is to throw a CancelledError as it resumes.
  LertaPromise *awaiting;
  bool cancel_requested;
  // For a promise that the runtime settles: what stops the work that settles it, if anything can.
  LertaCancel cancel;
  void *cancel_context;
  _Alignas(8) uint8_t value[16];
};

LERTA_STATIC_STRING(cancelled, "cancelled");

// The type of CancelledError, as the generated code's type tests tell it (see emit_type_test); the
// first cancel gives it.
static const LertaType *cancelled_error_type = NULL;

static void raise_cancelled(void) {
  lerta_raise(LERTA_CANCELLED_ERROR, LERTA_STR(cancelled));
  cancelled_error_type = ((LertaHeader *)lerta_exception.data)->type;
}

static bool is_given_up(const LertaPromise *promise) {
  if (!promise->cancelled || cancelled_error_type == NULL) return false;
  return ((LertaHeader *)promise->exception.data)->type == cancelled_error_type;
}

// Its waiters are coroutines, which hold it rather than it them.
static inline void visit_promise(void *object, LertaVisitor visitor) {
  LertaPromise *promise = object;
  if (promise->state == RESOLVED) lerta_visit_item(promise->kind, promise->value, visitor);
  if (promise->state == REJECTED) visitor(promise->exception.data);
}

// The exception of a rejected promise ends the program, as an uncaught one does.
static void exit_with_rejection(LertaPromise *promise) {
  lerta_exception = promise->exception;
  lerta_trace_load(promise->trace);
  lerta_exit_with_exception();
}

static void drop_promise(void *object) {
  LertaPromise *promise = object;
  lerta_mem_free(promise->waiters);
  if (promise->state == REJECTED) {
    // An exception that nothing awaited would be lost: it ends the program, as an uncaught one
    // does.
    if (!promise->observed && !is_given_up(promise)) exit_with_rejection(promise);
    lerta_trace_free(promise->trace);
  }
  visit_promise(object, lerta_release);
}

LERTA_STATIC_STRING(promise_name, "Promise");
static const LertaType promise_type = {
    drop_promise, visit_promise, LERTA_STR(promise_name)};

LertaPromise *lerta_promise_new(LertaItemKind kind) {
  LertaPromise *promise = lerta_new(sizeof(LertaPromise), &promise_type);
  promise->state = PENDING;
  promise->observed = false;
  promise->kind = kind;
  promise->exception = (LertaException){NULL, NULL};
  promise->trace = NULL;
  promise->waiters = NULL;
  promise->waiter_count = 0;
  promise->waiter_capacity = 0;
  promise->awaiting = NULL;
  promise->cancel_requested = false;
  promise->cancelled = false;
  promise->cancel = NULL;
  promise->cancel_context = NULL;
  return promise;
}

bool lerta_promise_wait_in(LertaPromise *promise, void *coroutine, LertaPromise *own) {
  if (promise->state != PENDING) return false;
  if (promise->waiter_count == promise->waiter_capacity) {
    promise->waiter_capacity = promise->waiter_capacity == 0 ? 1 : promise->waiter_capacity * 2;
    size_t size = (size_t)promise->waiter_capacity * sizeof(void *);
    promise->waiters = lerta_mem_realloc(promise->waiters, (int64_t)size);
  }
  promise->waiters[promise->waiter_count++] = coroutine;
  own->awaiting = promise;
  return true;
}

// The program's top-level code, once it awaits (see lerta_watch_top_level), then the run of the
// functions of at_exit, which signals cancel as they do it (see fire_program_end).
static LertaPromise *top_level = NULL;

// What fires once the top-level code has ended without an error, and the run that awaits it.
static LertaPromise *program_end = NULL;
static LertaPromise *exit_run = NULL;

// Once a signal has cancelled the top-level code, the program ends by the signal as soon as the code
// is settled, without waiting for the loop, unless an error other than the cancel rejects it.
// Otherwise a signal from then on takes its default action, as no code is left to cancel.
static void end_if_interrupted(LertaPromise *promise) {
  if (promise != top_level) return;
  if (lerta_signal_received() == 0) {
    // The run of the functions of at_exit takes the signals over, still watched (see
    // fire_program_end).
    if (promise->state != RESOLVED || program_end == NULL) lerta_signals_unwatch();
    return;
  }
  if (promise->state == REJECTED && !is_given_up(promise)) return;
  lerta_end_by_signal();
}

static void settle(LertaPromise *promise, int state) {
  promise->state = state;
  end_if_interrupted(promise);
  promise->cancel = NULL;
  for (int64_t i = 0; i < promise->waiter_count; i++) push_ready(promise->waiters[i]);
  lerta_mem_free(promise->waiters);
  promise->waiters = NULL;
  promise->waiter_count = 0;
  promise->waiter_capacity = 0;
}

void *lerta_promise_slot(LertaPromise *promise) {
  return promise->value;
}

void lerta_promise_resolve(LertaPromise *promise) {
  settle(promise, RESOLVED);
}

void lerta_promise_resolve_with(LertaPromise *promise, const void *value, size_t size) {
  if (size > sizeof promise->value) lerta_panic("a promise's value larger than an item");
  memcpy(promise->value, value, size);
  settle(promise, RESOLVED);
}

void lerta_promise_reject(LertaPromise *promise) {
  promise->exception = lerta_exception;
  promise->trace = lerta_trace_save();
  lerta_exception = (LertaException){NULL, NULL};
  settle(promise, REJECTED);
  if (promise == top_level) exit_with_rejection(promise);
}

void *lerta_promise_result(LertaPromise *promise) {
  promise->observed = true;
  if (promise->state == REJECTED) {
    lerta_retain(promise->exception.data);
    lerta_exception = promise->exception;
    lerta_trace_load(promise->trace);
  }
  return promise->value;
}

static void reject_pending(void *promise) {
  lerta_promise_reject_cancelled(promise);
}

// A Promise without a value that the program resolves, which std:async's Deferred awaits.
LertaPromise *lerta_promise_pending(void) {
  LertaPromise *promise = lerta_promise_new(LERTA_PLAIN_ITEMS);
  lerta_promise_on_cancel(promise, reject_pending, promise);
  return promise;
}

// Resolves the promise, unless it is settled already.
void lerta_promise_fire(LertaPromise *promise) {
  if (promise->state == PENDING) lerta_promise_resolve(promise);
}

void *lerta_promise_result_in(LertaPromise *promise, LertaPromise *own) {
  own->awaiting = NULL;
  if (!own->cancel_requested) return lerta_promise_result(promise);
  own->cancel_requested = false;
  // The cancel takes the place of what the promise holds, which is given up: a rejection that
  // nothing takes would otherwise end the program once the promise is dropped. Another await may
  // still take it.
  promise->observed = true;
  raise_cancelled();
  return promise->value;
}

void lerta_promise_on_cancel(LertaPromise *promise, LertaCancel cancel, void *context) {
  promise->cancel = cancel;
  promise->cancel_context = context;
}

void lerta_promise_reject_cancelled(LertaPromise *promise) {
  raise_cancelled();
  lerta_promise_reject(promise);
}

void lerta_promise_reject_io(LertaPromise *promise, const LertaString *prefix,
                             const LertaString *detail) {
  lerta_raise_with(LERTA_IO_ERROR, prefix, detail);
  lerta_promise_reject(promise);
}

bool lerta_promise_is_settled(const LertaPromise *promise) { return promise->state != PENDING; }

// The body that waits deepest, through the promises that the bodies wait for, throws a
// CancelledError as it resumes; the work at the end, if it can be stopped, is, which rejects its
// promise, so that the body resumes at once. Work that cannot be stopped ends first.
void lerta_promise_cancel(LertaPromise *promise) {
  if (promise->state != PENDING) return;
  LertaPromise *deepest_body = NULL;
  LertaPromise *end = promise;
  end->cancelled = true;
  while (end->awaiting != NULL) {
    deepest_body = end;
    end = end->awaiting;
    end->cancelled = true;
  }
  if (deepest_body != NULL) deepest_body->cancel_requested = true;
  LertaCancel cancel = end->cancel;
  if (end->state != PENDING || cancel == NULL) return;
  end->cancel = NULL;
  cancel(end->cancel_context);
}

#ifdef LERTA_DEBUG
// The debug runtime resumes the ready coroutines in an order drawn from LERTA_RESUME_ORDER_SEED, a
// decimal number, if it is set and not empty, rather than in the order they became ready, which
// nothing promises a program, so that a developer can run a program in other orders to find code
// that depends on that order; the same seed draws the same order. It is read when the loop first
// looks for a ready coroutine.
static bool order_seed_read = false;
static bool draws_order = false;
static uint64_t order_seed;

static void read_order_seed(void) {
  order_seed_read = true;
  char *text = lerta_os_env("LERTA_RESUME_ORDER_SEED");
  if (text == NULL) return;
  // An empty value turns the drawing off without unsetting the variable.
  if (*text == '\0') {
    free(text);
    return;
  }
  // strtoull also takes spaces and a sign first, which no decimal number has.
  char *end = text;
  errno = 0;
  if (*text >= '0' && *text <= '9') order_seed = strtoull(text, &end, 10);
  bool is_number = end != text && *end == '\0' && errno == 0;
  free(text);
  if (!is_number) lerta_panic("LERTA_RESUME_ORDER_SEED is not a decimal number");
  draws_order = true;
}

// The first ready coroutine, or a ready one drawn from the seed, put first; NULL if none is ready.
static void **next_ready(void) {
  if (!order_seed_read) read_order_seed();
  int64_t count = ready.end - ready.start;
  if (draws_order && count > 1) {
    void **items = (void **)ready.items + ready.start;
    int64_t drawn = (int64_t)(lerta_next_random(&order_seed) % (uint64_t)count);
    void *front = items[0];
    items[0] = items[drawn];
    items[drawn] = front;
  }
  return lerta_queue_front(&ready, sizeof(void *));
}
#else
static void **next_ready(void) { return lerta_queue_front(&ready, sizeof(void *)); }
#endif

static void (*resume_coroutine)(void *coroutine) = NULL;

void lerta_register_resume(void (*resume)(void *coroutine)) {
  resume_coroutine = resume;
}

static void resume_ready(void) {
  void **next;
  while ((next = next_ready()) != NULL) {
    void *coroutine = *next;
    lerta_queue_shift(&ready);
    resume_coroutine(coroutine);
  }
}

// Whether the loop is to wait on, for work of its own or for sleeps that it ends.
static bool waits(void) {
  return lerta_loop_wait() || lerta_end_unheld_sleeps();
}

// Fires program_end once the top-level code has ended without an error: at once if it did not
// await, as the loop starts after it then. The run then stands for the top-level code: a signal
// cancels it, and its error ends the program at once.
static void fire_program_end(void) {
  if (program_end == NULL) return;
  if (top_level != NULL && top_level->state != RESOLVED) return;
  LertaPromise *fired = program_end;
  program_end = NULL;
  lerta_promise_fire(fired);
  lerta_release(fired);
  lerta_watch_top_level(exit_run);
}

// Reached only through lerta_on_program_end, so that a program without functions of at_exit links
// nothing of the signals, which use libuv's loop.
static void (*check_program_end)(void) = NULL;
static void (*watch_run)(LertaPromise *run) = NULL;

void lerta_on_program_end(LertaPromise *ended, LertaPromise *run) {
  lerta_retain(ended);
  lerta_retain(run);
  program_end = ended;
  exit_run = run;
  check_program_end = fire_program_end;
  watch_run = lerta_watch_top_level;
}

LERTA_STATIC_STRING(exit_never_settled, "a function of at_exit awaits a promise that is never settled");

// The run, which the top-level code's end leaves for the loop to finish, is released after it; one
// that still waits then is reported, as by lerta_run_until.
static void release_exit_run(void) {
  if (exit_run == NULL) return;
  if (program_end == NULL && exit_run->state == PENDING) {
    lerta_exit_with_error(LERTA_STR(exit_never_settled));
  }
  if (top_level == exit_run) top_level = NULL;
  lerta_release(exit_run);
  exit_run = NULL;
}

// `resume` is the one registered: it is taken here too for the programs that the seed's compiler
// builds, which register none, until a refresh of the seed lets it go.
void lerta_loop_run(void (*resume)(void *coroutine)) {
  resume_coroutine = resume;
  for (;;) {
    if (check_program_end != NULL) check_program_end();
    resume_ready();
    if (check_program_end != NULL) check_program_end();
    if (lerta_queue_front(&ready, sizeof(void *)) == NULL && !waits()) break;
  }
  release_exit_run();
}

// The run stands for the top-level code, as one from the top-level code's end does, so that a signal
// cancels it rather than the code that called exit, which no longer runs.
void lerta_run_until(LertaPromise *promise) {
  if (watch_run != NULL) watch_run(promise);
  for (;;) {
    resume_ready();
    if (promise->state != PENDING) break;
    if (!waits()) lerta_exit_with_error(LERTA_STR(exit_never_settled));
  }
  if (promise->state == REJECTED) exit_with_rejection(promise);
}

// The program's top-level code that throws ends the program at once, though the loop would still
// wait for work, as an accept, that never ends.
void lerta_watch_top_level(LertaPromise *promise) {
  if (promise->state == REJECTED) exit_with_rejection(promise);
  top_level = promise;
  if (promise->state == PENDING) lerta_signals_watch(promise);
}

LERTA_STATIC_STRING(never_settled, "the top-level code awaits a promise that is never settled");

// Its exception has ended the program already, if it threw (see lerta_watch_top_level).
void lerta_finish_top_level(LertaPromise *promise) {
  if (promise->state == PENDING) lerta_exit_with_error(LERTA_STR(never_settled));
  // The promise is released next, and another may take its place.
  top_level = NULL;
}
