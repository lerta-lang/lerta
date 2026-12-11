# Memory management

## Reference counts

- **No threads, so counts are non-atomic.**
- An object whose count reaches zero is dropped and freed at once, unless another one is being dropped: it is then queued, and a loop drops and frees the queued objects after it; dropping one may queue more.
  - Why: this keeps the stack flat when a long chain, such as a linked list, is released.
- Static objects, such as string literals, are immortal: exempt from count operations.

## Object headers

- Every heap object starts with a header: its reference count and its **type** (`LertaType` in `include/lerta.h`). Every object of the type shares the type, which identifies it for type tests, and holds:
  - its drop function, which releases what the object owns before it is freed;
  - its visit function, which gives a visitor each reference the object holds;
  - its name.
- The drop function releases the references through the visit function, with `lerta_release` as the visitor, so that what is released and what is visited are one list. The generated visit function is `alwaysinline`, so that the drop function calls `lerta_release` directly.
- A String or Binary, which holds nothing, has no type.

## nil

- nil is a null pointer for an optional reference, and for an optional value (see [values](representation.md#values)) whose nil_path leads to a reference or an interface value: that null, with the rest of the value zero.
- For an optional `Int`, `Float`, `Byte`, `Bool` or enum value, it is `{ i1, T }` with a false flag. `T` is then unspecified, so it is read only where the flag is set.
- An optional type argument made optional again (see [compiler](compiler.md#generics)) nests these: `{ i1, { i1, T } }` for a value. For a reference, the data of an interface value, or the pointer at a value's nil_path, null is the outer nil, and the immortal objects `@lerta.nil.<n>`, which each module defines alike for the linker to keep one of, are the nils inside, the first for that of the type made optional again, and so on (`nil_objects` in `compiler/codegen/optional.lerta`). So it stays one pointer, retained and released as a reference is.

## Weak references

- A weak field or local holds a weak box of its object instead of the object (`lerta_weak_box` in `runtime/memory.c`), or null for nil. The box is a heap object that points at the object; one box serves every weak field and local of the object. A box released while another object is dropped waits to be dropped in turn; a weak local made meanwhile takes a new box, and the waiting one lets go of the object. An object waiting to be dropped is gone to its box, as one being dropped is: code run meanwhile, such as a deinit, finds it gone rather than taking it back.
- A class's object keeps a pointer to its box after its fields.
- The two pointers are not counted: the object's drop function first clears the box's pointer, and the box's clears the object's. So the object is freed as soon as nothing else holds it, and the box once nothing holds it.
- A function literal that captures a weak local holds the box, and so does a weak function literal for `@`. At each call it takes the object from the box, or returns at once if it is gone, and holds it in its outermost scope.

## Ownership and borrowing

- For now, every expression of a reference type yields an owned (+1) reference, and its consumer releases it.
  - Arguments are borrowed, and released by the caller after the call, except a constructor's, which it takes over (see [objects](representation.md#objects)).
  - A discarded statement value is released at once.
  - An immortal literal is owned for free.
- The exceptions below are borrowed rather than owned: the ownership pass of Core (`compiler/core/ownership.lerta`) marks them, and emit reads them without retaining them and does not release them (`is_borrowed` in `compiler/codegen/emit.lerta`). So a call down a tree that passes its nodes on, or a read of an array's item, retains and releases nothing.

### Where a value is borrowed

A value is borrowed only by these consumers, which read it:

- an argument of a call, the object of a method among them, but that of an `Iter`'s `has_next` and `next`, which take it over (`takes_object`);
- the array or map of an index and the index, also as the target of an assignment, the object of a field as the target of an assignment, and the parts of a slice;
- the length and the value of `Array(n, v)`;
- in place, where the consumer runs no code of the program before it is done with it: the object of a field or a property read (`a.b` of `a.b.c`, but not the String whose `binary` passes it on), and the value of a test against nil or of a type. There, a field is borrowed even where the program assigns it, as nothing can meanwhile; what is read of it is owned or borrowed by its own consumer, so that in `f(a.b.c)`, where `b` is assigned somewhere, `a.b` is borrowed and `a.b.c` owned.

### What is borrowed

- **A variable that keeps its value while the consumer uses it** (`keeps_variable`): a parameter, `@`, a loop variable, a `const` or a top-level `const`, which keeps its value until the program ends, where each value is unset before it is released (see [top-level values](compiler.md#top-level-values)); and a `var` that no closure captures (not `shared`) and that is not top-level, which only its function's own statements assign, unless what its consumer evaluates while it uses it, such as later arguments, assigns that variable, as the block of a `case` may. Not a weak variable, whose object may go meanwhile.
- **A field read** of a class or a struct, from an object that is borrowed (`plain_field`):
  - where the field holds the same value as long as its object lives: a field that is not `var`, or one that no assignment in the program changes (`is_assigned_field`, which the checker records as it checks the assignments, all before codegen);
  - or in place, where nothing can replace the field meanwhile;
  - not a `weak` field, nor one narrowed to a member of a union in a box, nor a field of a union or an anonymous struct.
- **An array's item**, from an array that is borrowed, where no code of the program takes out an item of an array of its type, by `xs[i] = x` or `pop`, which `truncate` calls, called directly or through an interface value that the array converts to (`are_items_taken`, which the checker records as it checks each instance of a generic function). The item then stays in its array as long as the array lives.

- **A `const` initialized by a borrowed value** holds it borrowed for its whole scope (`hold`), which does not release it, where the value is borrowed from no `var`, which any statement of the scope may assign, and the code does not suspend, as what it is borrowed from may change while the code waits. Reading the `const`, as returning or capturing it, retains it as reading any local does.
- **The variable of a `for` over an array** borrows each item, which the loop neither retains nor releases (`borrows_items`), where no code of the program takes out an item of an array of its type and the code does not suspend; the loop holds the array.

### What is moved

- **A block's value that reads a variable that the block declares**, in a `try` or not, and **a `return`'s value that reads a variable that a `let` or `var` of its function declares**, where the `return` is outside every `try`, whose finally block may read the variable after, move the variable's reference out (`move`): the read retains nothing, and the variable is left holding the zero value, whose release at the end of its scope, or on the way out of it, releases nothing. So `Do { result := []; for … push; result }`, which lowering makes of a comprehension, and a function that returns a local retain and release nothing for it.
- **The item of a push that is its block's last statement and reads a variable that the block declares**, once in that statement, moves it into the array (`move_pushed`), as a push takes its item over: an owned one goes into the array as it is, and only a borrowed one is retained (`emit_push`). So each element of a comprehension, which lowering holds in a `let` of the loop's body before the push, goes into the array with no retain or release, and so does an item that a call gives.
- Not a variable that a closure captures as a var, a weak one, a `const` that holds a borrowed value, nor a read narrowed to another type, which takes the value out of the variable's.

Not borrowed: a value converted to another type, which the conversion makes anew, and any operand of a consumer that takes it over, as a constructor, an array literal, a `let` or a `return` do.

## Leak checking

The leak report is described in [the reference](../reference/compiler.md#build).

- **Counting.** A debug runtime counts live objects (allocations minus releases, excluding immortal static objects), the frames of coroutines among them. It keeps the objects in a list, through the prefix before each (`LertaPrefix` in `runtime/internal.h`), in `runtime/leaks.c`, which does the checks below.
- **Trial deletion.** As the program ends, it finds the objects that nothing in use holds, as CPython's cycle collector does:
  - It takes from each object's count the references that the objects hold, which each object's type visits.
  - What is left is held from outside the objects (by a local, a top-level value, a coroutine's frame or the runtime), so those objects, with what they hold in turn, are in use.
  - The rest, held only by objects that nothing in use holds, such as a cycle and what it holds, are reported by their types' names.
  - So no roots are listed, and the check works wherever the program ends, through `exit` too, with whatever is in use, which is not released then.
  - Its counts are spent, so nothing runs after it.
- **What it cannot visit** counts as held from outside: a coroutine's frame, whose layout LLVM makes (see [functions that yield](iteration.md#functions-that-yield)), and so a generator's `Iter`, which holds its coroutine. A cycle through one is not reported as unreachable; at the end of the top-level code it is counted among what is left alive.
- **At the end of the top-level code**, where everything has been released, what is left alive besides is reported by its count.

### Which builds check

- Release builds do not count.
- A build without `-O`, or with `--memory-checks`, uses the debug runtime: the runtime compiled with `LERTA_DEBUG`. With `-O`, it is optimized as the release one is, and its cache is named `release-checked`.
- A leak ends the program with `LERTA_LEAK_EXIT_CODE` (`runtime/internal.h`). So these fail on a leak by the exit status:
  - the run tests, which build so;
  - the compiler's own builds that run with the debug runtime: minilerta, stage1 and the bootstrap's stage2.
- `bin/lerta` is built without the checks, so the compiler's leaks are found by stage2. Since the compiler's source exercises only some of the compiler, the leak checks have stage2 run `verify`, which makes the IR as `dump-llvm` does, and `fmt` on every source of the tests and examples, for the host, and so on every standard module they import.
  - Not checked: the other commands, such as `build`, `fmt --fix` and `lsp`, and the code only for other systems.

## Allocation

- The runtime's own allocator (`lerta_mem_alloc`, `lerta_mem_realloc` and `lerta_mem_free` in `runtime/allocator.c`) allocates objects, the buffers they own (such as an array's items), and the frames of coroutines.
- The runtime's own buffers, which a program does not make often, stay with `malloc`:
  - its queues, such as of what is to be dropped, which grow seldom;
  - what it hands to libuv, such as the output of a program that it runs;
  - what it holds for a system call, such as a path as a C string; some of these the C library gives, as `realpath` and `strdup` do, and must go back to `free`.
- libuv keeps `malloc` too, since its thread pool may allocate, which the allocator, without locks, does not allow.
- **Reallocation.** `lerta_mem_realloc` keeps the place while it holds the new size and is not more than twice as large, and else moves the contents to a new one. So growing an array copies its items at each step beyond its place, as `realloc` does unless it can grow in place.
- A frame's size is rounded up to a multiple of 16, whose places are aligned to 16 bytes, as malloc aligns.

### Regions

- All the allocator hands out lies in a region from the system, aligned to 64 KiB, so that the region of anything allocated is its address with the low 16 bits cleared, and freeing needs no size.
- Regions come from platform functions (see [platforms](platforms.md#platforms)), which a microcontroller would replace with a static heap:
  - on POSIX, `mmap`, which over-allocates and unmaps what lies outside the alignment;
  - on Windows, `VirtualAlloc`, whose allocations are aligned to 64 KiB.
- A region starts with a header that tells what it holds.

### Size classes

- A region of 64 KiB is a **slab** of places of one size class:
  - from 16 up to 256 bytes, in steps of 8, since an object is a header and fields of 8 bytes on a 64-bit system and needs no more alignment, which no object of the runtime may need either;
  - above, each range between two powers of 2 split in 4, so that rounding up wastes at most about a fifth, up to 16 KiB.
- Anything larger takes a region of its own, whose header gives its size.
- A slab keeps its size class in its header, so that freeing does not compute it. The header takes room from the places, which, at 16 KiB, leaves a quarter of the slab unused.

### Allocating and freeing

- **Allocation** takes a place from the free list of the first slab of the size class with room, or else from the part of it never used yet. Each class keeps a list of its slabs with room; a new slab is taken when there is none.
- **Freeing** puts the place back on its slab's free list, or returns a region of its own to the system.
- **Fast path.** `lerta_mem_alloc` itself takes a small place only from a slab that still has room after it, and leaves every other case to a function of its own. So it is small enough for LLVM to inline into the generated code, where the size is a constant and its size class is computed as it is built.

### Empty slabs

- A slab whose last place is freed, unless it is the last of its class with room, is kept for reuse by any class and never unmapped.
  - So a program that drops a structure and makes another as large, as `json` in `bench/` does with what it parses, maps no slab again for it, and none maps more slabs than it used at once.
- A slab that no allocation takes for a round is discarded, with `madvise` on POSIX and `MEM_RESET` on Windows, which lets the system take its pages back while it stays mapped.
  - A round ends after twice as many events as slabs were ever in use at once. An event is a slab taken or kept, or an allocation that leaves `lerta_mem_alloc`'s own part.
  - As many slabs as are in use, or 4, whichever is more, are not discarded.
  - So a program keeps empty for long no more memory than it uses, while one that makes and drops a structure over and over discards nothing for it.
  - The rounds are counted in slabs, not in time, so that the same program discards the same slabs on every run.
- The empty slabs are listed in a region of their own, so that a discarded slab holds nothing that the allocator needs.

### Use-after-drop checking

- The debug runtime keeps a prefix before each object (`LertaPrefix` in `runtime/internal.h`), and sets the object's count to 0 as it frees it.
- The allocator keeps a free place's first 8 bytes at 0, and its free-list link next, and fills the rest with 0xDB bytes (`FREED_BYTE` in `runtime/allocator.c`). So the object's count, which follows the prefix, stays 0 or reads below 0 while the place is free.
- So a retain or release of a dropped object, or of one queued to be dropped, which one release too many in the generated code leads to, finds the count at 0 or below, and the debug runtime stops the program.
- A read of the place without them, as through a borrowed reference, reads 0xDB bytes: a pointer that faults, as 0xDBDB... is no address that a 64-bit program can map, or a number that a test's expected output tells apart.
- **Reuse order.**
  - A release build reuses the place freed last, which is warm in the cache.
  - A debug build hands out the part of a slab never used before any freed place, then the place freed first; it keeps its last 4 empty slabs without reusing them, and unmaps those before. So a place stays free, and a misuse is caught, as long as possible.
- Not caught: a misuse of an object whose place has been reused. A misuse in a region returned to the system, as that of an object larger than 16 KiB is at once, faults, unless the system has mapped the region again.

## Alias analysis

- The generated code tags some loads and stores with the metadata of clang's type-based alias analysis (`compiler/codegen/alias_tags.lerta`), so that LLVM knows that writing one kind of memory leaves another as it was, and keeps reads of it out of a loop.
- Each kind is a type of its own under clang's `omnipotent char`, in the tree of the runtime's C types, which is compiled with them under link-time optimization:
  - the items of arrays and the values of maps: the runtime's C moves them only by `memcpy`, never as a C type, so writing one leaves an array's length and items pointer, which the C reads as an integer and a pointer, as they were;
  - the `Float` and `Float32` fields of classes and structs, a kind for each field's name, so that writing `a.vx` leaves `b.mass` as it was even where `a` and `b` may be the same object;
  - top-level values and the flags that tell that they are set;
  - the read of the pending exception, tagged as the C pointer clang tags it as (`any pointer`).
- Other accesses are untagged, which LLVM takes as touching anything.

## References that are never null

- A reference of a type that is not optional is never null, which the generated code tells LLVM (`is_never_null` in `compiler/codegen/lerta_ir.lerta`), so that it drops the null tests of retains and releases where such a value is held: `nonnull` on the parameters, `@` and results of functions, and `!nonnull` on the reads of fields of classes and structs.
- A field holds zero only while its constructor runs, where an initializer reads only the fields before its own, and `init` runs once all are written; a weak field's read is not tagged.
- A constructor's parameters are not, as one with a default that a call leaves out is passed as zero; nor is what a function returns as it throws, `poison`, which nothing reads.
- A kind stays sound as long as no access to its memory names another kind's tag: only the generated code reaches fields and top-level values, and only through tagged or untagged accesses of their own kind.
- So writing the `Float` fields of `bodies[j]` in `bench/nbody` lets LLVM read the top-level `bodies`, its flag and the pending exception once before the loop.

