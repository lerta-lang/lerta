# Iteration and awaiting

## Iter

- A `for` is desugared into the source iterator and a closure for the body. No coroutines are needed.
- **Layout.** An `Iter` is a heap object: the header, the pointer to its `next` code, which takes the `Iter` itself, a started flag, a held flag with an item, then the state of its kind (`compiler/codegen/iter_protocol.lerta`).
- **One call per item.** `next` returns `{ i1, T }`: whether it gives an item, and the item. Past the end it gives none, again each time. The flag is outside `T`, so an `Iter<T?>` tells a nil item from the end.
  - `for` and the other consumers call `next` alone; a `for` takes the item that it gives through the held item at once (see [loops](#loops)).
  - The methods `has_next` and `next` go through the held item: `has_next` calls `next` unless one is held and holds what it gives, and the method `next` takes the held item, or calls `next` and throws past the end.
  - Why one call rather than `has_next` and `next`: an item takes one indirect call, and a kind that must look ahead to tell whether there is an item, as `filter` and the generator kind do, needs no item of its own held between the two.
- **Kinds.** Each is generated once per type it depends on:
  - the items of an array or a `Binary`;
  - the integers of a range;
  - the entries of a map, which a cursor of the runtime (`LertaMapCursor`) reads by their positions, so that the map does not compact them while it is alive;
  - `map` and `filter`, which own their source `Iter` and closure;
  - an Iter written in Lerta, which holds its value as an interface value (see [Iters written in Lerta](../reference/collections.md#iter));
  - the generator kind: see [functions that yield](#functions-that-yield).
- **Kinds as Core.** The kinds of the items of an array or a `Binary`, of a range, of `map` and `filter`, and of a comprehension that names the index are Core (`compiler/derive/iters.lerta`): the variables of the state, and the body of `next`, whose `return` of a value gives it and `return` alone, or an exception, gives none. Codegen makes their Iters and defines their `next` through the passes, with the state as the Iter's fields (`emit_iter_of`), fixed ones invariant as the others' are.
  - Such a `next` takes the next item of its source as one value, nil at the end (`ITER_NEXT_OR_NIL`), which no field holds on its way, where the item type is not optional; else through the held item.
  - The counting that it knows cannot overflow is integer arithmetic that `checks` nothing, which is generated with `nsw`, so that LLVM, once it inlines the chain, finds the place in range.
- A lazy comprehension is a `map` of its element's closure over its source, through a `filter` of its guard's closure if it has one. One that names the index is an `Iter` of its own kind, which counts the source's items and gives each function the item and its place. The methods `map` and `filter` are such comprehensions (see [builtins](representation.md#builtins)).
- The started flag makes a second traversal throw (see [the reference](../reference/collections.md#iter)).
- **Over a `String`.** A `for` or a comprehension over a `String`, or over its `iter()`, makes no `Iter`: it reads the UTF-8 in the loop, as one over a `Binary` reads its bytes (see [loops](#loops)). An ASCII byte is its `Char`; another lead byte is decoded by std's `char_at`, and the length of its sequence is std's `sequence_length` of it. The place of the next `Char` is worked out before the body runs, so that a `continue` goes on from it. A `for c in s` then takes about 10 instructions for each ASCII character, against 5 for `for b in s.binary`.

### Loops

- Emit generates a `for` as the `while` that `compiler/core/loops.lerta` rewrites it as, of plain nodes, after the passes, which read what a `for` means.
- Each round takes its item, and its index, first. Counting on is the step of the `while`, which runs at its latch, which a `continue` goes through too, so that the loop has one back edge, as LLVM's loop passes expect. The step leaves the loop where the items end.
- **Ranges.** A counted range compares its counter with its end in the condition; an inclusive one leaves at the end before counting on, so that an end of the largest Int is counted to. A range by a step, or reversed, steps by an addition that is nil where it overflows (`llvm.sadd.with.overflow`), which leaves the loop, and from which LLVM works out how many rounds it makes. A reversed range starts from its last item going forward, worked out from the remainders of its bounds by the step, as their difference may not fit in an Int.
- **Arrays and Binaries.** The length is read in the condition of each round, as the body may change it; an item at an index below it is read unchecked (`Item.in_range`).
- **Iters.** The loop calls `next` alone (`ITER_STEP`), which leaves the item held, and takes it as the round starts (`ITER_TAKE`).
- **Indexes checked once.** A counted range whose body calls nothing, so that no array's length changes, and that reads or writes an array, which it does not assign, at the counter, or the counter plus or minus an Int that it does not change, checks those indexes before it runs (`compiler/core/checked_ranges.lerta`).
  - It runs a copy of itself that checks neither them nor the overflow of their sums where each is in range at the first and the last round, and the loop as written otherwise, so that an index out of range throws in the round where it is reached, after those before it. A bound that overflows takes the loop as written too.
  - The copy is the same nodes, generated a second time trusting those items and sums (`Emitter.trusting`), which read the items through `lerta_array_items`, so that LLVM vectorizes a loop such as `sums[i] += weights[row + i]`. Every such loop is generated twice, hot or cold, at the cost of its size.
  - Only such a body qualifies: a call might change an array's length, as `push` does, or a variable that the index reads. A body that reads a property, such as `items.length`, does not qualify yet.

### Devirtualizing the chain

No intermediate data structures are made, but each item goes through calls of code pointers. LLVM turns them into direct calls and inlines them, once the chain is made and consumed in one function:

- **Invariant fields.** What an `Iter` or a closure keeps as it is made is accessed with `!invariant.group` (`fixed` in `HeapField`, which `store_state` refuses to write): its code, the state that its kind never writes again (such as the source and the closure of `map` and `filter`), and a closure's captures (a value or the cell of a var).
- The new object's pointer is laundered (`llvm.launder.invariant.group`), so that LLVM, which cannot otherwise see that the calls in between leave the fields, takes what was written for what is read.
- **Devirtualization rounds.** As each call LLVM inlines makes one more direct, the link of an optimized build lets LLVM optimize a function again up to 8 times where a call becomes direct, rather than 4 (`DEVIRT_ITERATIONS` in `compiler/clang.lerta`), so that a chain of `map` and `filter` over a generator inlines its closures too.
- **One way out.** A comprehension's `Iter` is made before the traversal of its source `Iter` starts, which throws if one has, releasing it then. So a function that gives it, as an Iterable's `map` does, gives what it made on its only way out, which LLVM, once it inlines the function, takes for that very `Iter`.

## Functions that yield

- A function that yields is generated as two functions (`compiler/codegen/yielding.lerta`, with the coroutine's own parts in `compiler/codegen/coroutine.lerta`):
  - the one that calls reach, which makes an `Iter` of the generator kind and calls the other;
  - its body, as an LLVM coroutine (`presplitcoroutine`, switched-resume lowering), which takes the `Iter` before its arguments.
- LLVM's CoroSplit pass, which clang runs at every optimization level, splits the body into the functions that start, resume and destroy it, and moves the values that live across a suspension into its frame.
- The frame is allocated by `lerta_frame_alloc`, which counts it as a live object for the debug runtime's [leak check](memory.md#leak-checking).
- **Arguments** are borrowed for the call only, so the body retains its parameters, `@` and its closure, and holds them in its outermost scope. It then suspends once before its statements, so that the call runs none of them.
- **State.** The `Iter`'s state is the coroutine's handle, a running flag, and the item that `yield` gives.
  - `yield` stores its value, owned, as the item and suspends.
  - `next` resumes the body unless it is at its final suspension (`llvm.coro.done`), and takes the item unless the body has reached that suspension since.
  - Resuming a running coroutine is undefined in LLVM, so `next` throws instead when the running flag is set.
- **Ending.** The end of the body, `return`, and an exception that no `try` in the body takes release its scopes and go to its final suspension.
- **Destroying.** The `Iter`'s drop destroys the coroutine (its handle field is held as `Ownership.COROUTINE`), which takes the destroy branch of the suspension it is at:
  - at a `yield`, it releases the temporaries and scopes held there, as an uncaught exception does, then frees the frame;
  - at the final suspension, it only frees the frame.
  - A `finally` would not run on that way out, which is why `yield` cannot be in a `try` that has one (see [the reference](../reference/functions.md)).
- Why LLVM's coroutines rather than a state machine of the compiler's own: the frame, which values live across a suspension (phis and temporaries included), and the splitting are what CoroSplit does. The compiler says only where the body suspends and what it releases when destroyed, which the code for `return` and for exceptions already generates.

### Generators

A function that yields only at the end of a round of its one loop, with statements before the loop and nothing after it, is a kind of Iter of Core instead (`compiler/core/generators.lerta`), as the kinds of comprehensions are (see [kinds as Core](#iter)), as long as it captures nothing, no closure shares its variables, and it makes no closure on the stack (see [closures](representation.md#closures)), which its state would hold past the next whose frame holds it. So its next is code that LLVM inlines, and an Iter of it that is made and read item by item takes about two thirds of the instructions of a coroutine's.

- **Resuming.** Its next goes on from the start of the loop's next round, the only place to resume from, which needs no frame: the statements before the loop run as the first next starts, and a round that yields gives its item and leaves the loop counting on (a `for`'s step) for the next.
- **State.** `phase` (before the first next, within the loop, after a yield, or done), `running`, the variables of the statements before the loop and of the loop's own, then `@` and the parameters, retained by the call that makes the Iter, as a coroutine's body retains them. A variable that held its value borrowed, as a String loop's bytes, owns it.
- **Ending.** The end of the loop, `return` and an exception end the Iter; one read while its next runs throws, as the generator kind's does.
- std's `take`, `zip` and `String.iter` are such functions, rather than values with `has_next` and `next`, whose calls went through an interface value.

## Fused loops

The inline pass of Core (`compiler/core/inline.lerta`) puts the body of a function that yields in place of a `for` over a call of it, so that no `Iter` or coroutine is made and LLVM sees one loop:

- **When.** A `for` without an index over a call of a top-level function that yields, is not generic and is given every argument (`fusable`), each of whose yields is a statement of its own, in blocks that are statements in turn, so that the code holds no temporaries where it yields (`yields_alone`).
- **Not fused** (gone through as an `Iter`): a function whose body is being put in place already, around the loop, so that a recursive one is put in place once; and one where the loop's body would be run in more than 8 places (`MOST_COPIES`). Each yield runs the body, so a loop with its body in a function put in place, or in the body of a loop that puts one in place, copies it as many times as the yields of both (`yields_in`).
- **The node.** An `Inlined` whose `consumer` is the loop's variable and body: its arguments are evaluated first and held until it ends; its body is the function's, gone through by the pass in turn, which may fuse loops of its own.
- **Yields** (`emit_consumed` in `compiler/codegen/emit_inlined.lerta`). Each binds the loop's variable to its item, owned, and runs the loop's body as the code of the frame around the function's: the function's `try`s are set aside meanwhile, so that its catch does not take an exception of the loop's body; a `break` leaves the function's scopes too and goes to the end of the node (`break_depth` of `Loop`); a `continue` goes on after the yield; and a `return` leaves the function's code as the loop's.
- The function's end and its `return` go to the end of the node, and an exception that no `try` of it takes goes on from the loop, as from the `Iter`'s call there, so that its trace is the same as through the `Iter`.
- **Release order** is innermost first where the loop ends or a jump leaves it: the loop's locals, then the function's, then the arguments. A generator that holds such a loop and is dropped while it waits releases them in an order that the reference leaves open (see [deinit](../reference/objects.md#deinit)).

### Over a lazy comprehension, map and filter

- **When.** A `for` without an index over a lazy comprehension of no index, or over `map` or `filter` of std:builtins over an array, a `Binary` or an `Iter`, given a function literal, which are gone through as the comprehensions that the methods are written as: `xs.map(f)` as one whose element is `f`, `xs.filter(keep)` as one whose guard is `keep` (`comprehension_of`).
- The loop goes through the comprehension's source itself, its item held by a variable that the source cannot name, and for each item puts the guard's body, then the element's, in place with the item, then runs the loop's body with the element (`Inliner.comprehension`). The new loop is gone through in turn, so that a source that is itself such a comprehension, or a call of a function that yields, is taken in place too.
- **Function literals in place** (`literal_in_place`). A literal that is not weak, captures nothing weakly, sees not itself, and neither yields nor awaits, whose parameter is of the item's type, is an `Inlined` frame named as its closure: what it captures, its body reads and assigns as the code around it does (`aliases`), so that it reads a var as it changes, as the closure does through its cell. An exception out of it goes on from the loop, as from the closure's call there, so that the trace has no site of `map`'s or `filter`'s own closure.
- Core goes through an indexed comprehension, and one whose literal cannot be put in place, as through its `Iter`.

### Deferred locals

- A local that is a const, neither weak nor captured, nor one that holds a borrowed value (see [borrowing](memory.md#ownership-and-borrowing)), is not declared, and its value is put where it is read instead, as if written there (`place_lazy_locals`), so that the loop or the method there goes through it in place in turn, where:
  - it is read once, where the code runs once each time its statement does: not in a loop's body, a while's condition or a closure, where the value would be made each time;
  - it is read as what a loop or a comprehension goes through, or as the receiver of a method put in place (`goes_through`), so that the value is held no longer than it was;
  - its value is a source that a loop goes through in place, whose parts that are evaluated before its loop could not change in between (see [inlined methods](#inlined-methods)).

## Inlined methods

The inline pass of Core (`compiler/core/inline.lerta`) puts the body of a method of std:builtins in place of a call of it, as an `Inlined` node, so that no call is made:

- **When.** The method neither yields nor awaits, and its body goes through `@` in one `for` without an index and reads `@` nowhere else, such as `sum`, `fold`, `count`, `any`, `all` and `find` of an Iterable (`inlinable_instance` in `compiler/inlinable.lerta`); its instance's Core makes no closure, whose code would be generated with the facts of the function around it, and gives the call's type as it is.
- **Arguments.** The receiver and the arguments, then the defaults of those left out, which the method's own lowering gives, are declared first, in order, and held until the body ends.
- **Frame.** The body is a frame of its own (`emit_inlined` in `compiler/codegen/emit_inlined.lerta`): its sites are those of the method, named as its calls are, at its module's places; its `return` stores its value and goes to its end; and an exception that no `try` of it takes adds where the call is to the trace and goes on from there, as the call's check would. So a trace is the same as through the call.
- **Function literal arguments** (`call_literals_in_place`). A literal given to a parameter that the body only calls is put in place at each call, as a loop puts a comprehension's literals in place, so that its closure is not made.
- The pass puts no other body in place within a body that it put in place.

- **The receiver in place** (`receiver_in_place`). Where the receiver is a source that a loop goes through in place, a comprehension or a call of a function that yields, the method's loop goes through it rather than `@`, so that no `Iter` is made: it is evaluated where the loop starts, after the method's arguments, rather than before them. So the parts of it that are evaluated before its loop, the arguments of a function that yields, a range's bounds and a comprehension's source, must be values that can neither throw nor change (`is_stable`):
  - literals;
  - variables that are not vars, which the arguments could assign, nor top-level values whose reads check that they are initialized (a const read as its value is none), of types that are not `Iter`s, which the arguments could traverse;
  - fields of fields, and so on, of such values, which are not `Iter`s either, and the `Binary` of one that is a `String`, where the method is given only such values and function literals, which assign none.

## Functions that await

### Generation

- A function that awaits is generated as two functions, as one that yields is (`compiler/codegen/awaiting.lerta`):
  - the one that calls reach, which makes the `Promise` (`LertaPromise`, `runtime/async.c`), whose value is stored in place as an array's item is, and calls the body;
  - the body, a coroutine that holds a reference to the `Promise` and gets it before its arguments. It runs at once, so it does not suspend before its statements.
- **`await`** asks the runtime to add the coroutine's handle to the waiters of the promise, which it does only if the promise is pending; the body then suspends.
  - Settling a promise moves its waiters to the ready queue.
  - Once the body is resumed, or if it did not wait, it reads the promise's value, retained, from its slot, or takes its exception, which it throws.
- **Ending.**
  - The end of the body and `return` store the result in the `Promise`'s slot and resolve it.
  - An exception that no `try` in the body takes rejects it, which moves the pending exception into it.
  - The body then releases what it holds and its `Promise`, and frees its frame without a final suspension, so nothing destroys it: it is only ever resumed. A body that waits for a promise that is never settled stays: a leak that the debug runtime reports.
- **Settling without awaiting.** A function that settles its `Promise` without awaiting (`settling` in the checker's facts) is generated as one that awaits, whose body never suspends.
- A function value converted to one that returns a `Promise` of its result is a closure of its own (`emit_settling_closure`), whose code is such a function: it holds the closure it calls, calls it, and settles its `Promise` with the result, or rejects it with the exception.
- **An unhandled rejection.** A `Promise` released while still rejected, its exception never taken, ends the program with that exception's message (see [functions that await](../reference/functions.md#functions-that-await)), unless a cancel has gone through it (`cancelled`, below) and the exception is a `CancelledError`, which the type in its header tells, as a type test does.

### Top-level code

- A module's top-level code that awaits is generated as a function that awaits, without parameters.
- The program's top-level code, the entry module's after that of the modules it imports, is then one too, which awaits each of theirs that awaits.
- `lerta_main` starts it and:
  1. has the runtime watch it (`lerta_watch_top_level`), which ends the program as soon as it is rejected, as the loop may still wait for work that never ends, such as an accept, and has the signals that ask the program to end cancel it (runtime/signal.c, see [signals](../reference/functions.md#signals)), after which it ends the program by the signal as soon as it is settled, and which, once it is settled otherwise, stop being watched;
  2. runs the loop;
  3. has the runtime check that it is settled (`lerta_finish_top_level`).
- A program whose top-level code awaits nowhere keeps plain functions.

### The event loop

- `lerta_loop_run` runs at the end of the program's top-level code, before the top-level values are released.
  - It resumes the ready coroutines in the order they became ready, then waits once, on libuv, for what settles promises, such as a sleep's timer or a program's end.
  - The debug runtime resumes them in an order drawn from the environment variable `LERTA_RESUME_ORDER_SEED`, a decimal number, instead, if it is set and not empty, the same for the same seed (`next_ready` in `runtime/async.c`), so that a developer can run a program in other orders, which no program may depend on, to find code that does; no check sets it.
  - It stops when no coroutine is ready and libuv has nothing left to wait for.
  - It waits on libuv only once a feature has taken libuv's loop (`lerta_loop`), as the network, a timer or the thread pool does; until then, libuv has nothing to wait for. A program without such a feature does not link libuv's loop, nor what it reaches, as `uv_run` reaches every kind of handle.
- The runtime cannot resume a coroutine itself, as C has no way to call `llvm.coro.resume`, so the generated code passes the loop a function that does.
- **Files.** `runtime/loop.c` holds the loop itself and the thread pool. Each feature that waits uses libuv in its own file, such as `runtime/handle.c` for the network.
  - Why: a backend without libuv replaces the files of the features it has, rather than functions behind a layer of their own that would fit none of them, as on a system without processes or with a network stack of its own.
  - `runtime/output.c` uses libuv's mutex and condition variable too.
- **What waits on the loop:**
  - the sockets of `std:net` (see [network](platforms.md#network));
  - programs that `run` starts (see [processes](platforms.md#processes));
  - work on libuv's thread pool (`lerta_loop_work`): the writes out of stdout and stderr (see [output](platforms.md#output)) and the files (see [files](platforms.md#files)).
  - stdin is read on a thread of its own (see [stdin](platforms.md#stdin)).

### The main run loop

- On macOS, a program that has CoreFoundation loaded, as the frameworks that a linked `.m` file uses load it, waits in the main thread's run loop instead of in libuv, so that what Apple's APIs leave to that run loop runs on the main thread while the program waits: blocks on the main dispatch queue, timers, delegates and notifications.
  - libuv's descriptor, its kqueue, is a source of the run loop, which waits until it is ready or libuv's next timer is due; libuv then runs once without waiting.
  - Why not always: linking CoreFoundation costs each program about as much at its start as the rest of it, so the runtime calls it through `dlsym`, once it finds it loaded.
  - It looks at the first wait, and again at a later one where more libraries are loaded than at the last look, as by `dlopen`, until it finds it: counting them takes a nanosecond, while looking takes tens of microseconds.
- The program still ends when libuv has nothing left to wait for, whatever the run loop has left.

### Cancel

- **Links.** `await` gives the runtime the body's own `Promise` too (`lerta_promise_wait_in`), which records the promise it awaits (`awaiting`).
- `lerta_promise_cancel` goes down those links, marking each promise (`cancelled`), to the deepest body, which it marks to throw (`cancel_requested`), then calls the cancel hook of the promise that body awaits, if there is one.
- **Hooks.** What makes a promise of the loop's work registers the hook (`lerta_promise_on_cancel`). The hook:
  - stops the work, such as a sleep's timer, or leaves it to end with no one to settle, such as a read of a file, a write, which libuv cannot stop once started, or a program that `run` started;
  - then rejects the promise with a `CancelledError` (`lerta_promise_reject_cancelled`).
- A pending promise of `std:async`'s `Deferred` is rejected so.
- **Resuming.** The body, resumed, reads its mark on reading the promise (`lerta_promise_result_in`), so one whose promise was settled before its resume throws too.
  - The cancel discards what it overtakes, the value or the exception, and marks the promise as taken, so that a rejection it overtook does not end the program as an unhandled one does; another await of the promise still takes it.
- A cancelled read of stdin cannot stop the thread that reads it: its chunk is kept for the next read, and the async handle is unreferenced meanwhile, so that it does not keep the program running.

