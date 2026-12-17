# Architecture

## Overall architecture

- The compiler writes `.ll` text, one file per module (see [per-module output](#per-module-output)), and has `clang` compile it and link it with the runtime, or compiles it itself with [its LLVM](#the-compilers-llvm).
- The event loop is in the C core of the runtime (see [the event loop](iteration.md#the-event-loop)).

### The compiler's LLVM

- `shim/llvm.cpp`, built by `make llvm` (`tools/build/llvm.lerta`), and for the host by `make`, `make bin/lerta` and `make test` too, unless `NO_LLVM` is given, so that the host's builds and tests go through it as a release's do, with the static libraries of LLVM, clang and lld, is a library that the compiler loads with `uv_dlopen` when it builds (`runtime/llvm.c`), so that its other commands start without it. It is looked for in `../lib/lerta` from the executable's directory.
  - Why a library loaded on use: linking LLVM into the compiler slowed the start of every command, by 4 ms on Linux and 64 ms on macOS, as loading LLVM takes; loading the library takes a build 10 to 50 ms.
- The libraries are those of the host's archive of [llvm-prebuilt](https://github.com/lerta-lang/llvm-prebuilt), which `make llvm` downloads into `downloads/`, which `make clean` keeps, and checks against `tools/llvm-prebuilt.sha256`, or those in `LLVM_DIR`. It downloads with `tools/download.lerta`, which the compiler runs, as the build tool is built without Mbed TLS. The archive holds the targets of the hosts alone, X86 and AArch64, and nothing linked from outside; on Linux and Windows, the library links the C++ library statically.
- It compiles each module's `.ll` as `clang -c` does, on as many threads as there are CPUs, each with the 8 MB stack of glibc's threads, which clang's parser needs, as musl gives 128 KB: with `-O`, through ThinLTO's pre-link pipeline into bitcode, and otherwise into an object. It is given the triple, the CPU and its features that the runtime was compiled for.
- It compiles the linked `.c`, `.m` and `.ll` files as clang does, on as many threads as there are CPUs, given clang's arguments for each: clang's driver works out those of clang's compiler, which compiles in the process, with clang's resource directory, whose headers, such as `stddef.h`, the C library leaves to the compiler. `make llvm` copies them into `clang/include` beside the library, but those for architectures other than the host's: other hosts', GPUs' and others that no host has (`copy_resource_headers` in `tools/build/llvm.lerta`). Each file's messages are written once it is compiled, so that those of files compiled at once do not mix.
  - Why not clang: with `-O`, the files are compiled into the bitcode of the library's LLVM, which the link optimizes with the program, as it could not the bitcode of a newer clang; and a build with C files needs no clang.
- It links as clang does: clang's driver works out the linker's arguments from clang's, and lld links in the process, once in a process, as lld may not link again after a failure; the linker flags that a program is built with go to lld rather than to the system's linker, with `-O` optimizing the modules and the runtime with the same LLVM. The build gives the driver, for compiling and for linking, what a clang of the system has by itself (`system_flags` in `compiler/llvm.lerta`): the resource directory beside the library; for macOS, the SDK that `xcrun` names; for Windows, what llvm-mingw has, which `make llvm` copies beside the library: its clang's configuration, its mingw-w64 headers and libraries, as the sysroot, and compiler-rt's builtins, in the resource directory; for Linux with musl, what the archive holds for it, which `make llvm` copies there too: musl's and Linux's headers and musl's libraries, as the sysroot, and compiler-rt's builtins and crtbegin/crtend, in the resource directory (`copy_musl`), with which a program links statically, without PIE, so that it runs on any Linux, or with musl's `libc.so` with [`--dynamic`](../reference/compiler.md#--dynamic), as the compiler is, which loads the library, as a static program there cannot.
- Its functions take and give C strings and integers, so that it needs nothing of the runtime's.
- A release holds it: `make llvm TARGET=<target>` builds it for a target that runs on the host and has it, with the compiler for that target, into `build/llvm/<target>`, laid out as the release. The release for Linux is built and tested in a container of [manylinux_2_28](https://github.com/pypa/manylinux), on glibc 2.28, the oldest it runs on, and that for macOS for macOS 11 (`MACOSX_DEPLOYMENT_TARGET`). The release for `linux-i386` holds none, and builds through clang (`OWN_LLVM_TARGETS` in `tools/build/llvm.lerta`): it is built and tested in the container of x86-64, with glibc's 32-bit files, as manylinux_2_28 has no image for i686. There is no release for `macos-universal`, which would need the library for both architectures, nor for `windows-i386`: Windows of 32 bits is gone, Windows 11 having none and Windows 10's support having ended, and on one of 64 bits the compiler for `windows-amd64` serves.
- It compiles the runtime too, into the [cache](../reference/compiler.md#cache), as clang does for a build without it (`cached_runtime` in `compiler/runtime_cache.lerta`, given the compiler's LLVM as its `Toolchain`): `lerta_llvm_version` gives what `clang --version` of its LLVM would print first, its version and its triple, which name the runtime as clang's do. It compiled the runtime of each kind in under a second, in an empty cache (x86-64 Mac, LLVM 23).
- A build uses it (`uses_own_llvm` in `compiler/llvm.lerta`) for the host, not for `macos-universal`, whose runtimes are for two other targets; without `LERTA_SANITIZE`, nor [`--clang`](../reference/compiler.md#--clang), when the library is there; otherwise clang compiles and links. A library that is there but cannot be loaded is reported.
  - It built the compiler in 2.8 s rather than 6.3 s unoptimized, and in 9.6 s rather than 15.4 s with `-O` (x86-64 Mac, LLVM 23).

### Inlining the runtime

- An optimized build lets LLVM inline the runtime's C functions, such as `lerta_retain`, into the generated code: the runtime takes part in the link-time optimization of the modules.
- LLVM inlines a function only into one with the target features it was compiled for. So every generated function has the target's attributes (the CPU and its features) that clang gives a C function compiled with the same flags. The runtime's cache keeps them (`compiler/runtime_cache.lerta`).
- `lerta_release` keeps the dropping of an object out of line, so that the rest is small enough to inline.
  - Inlining it and `lerta_retain` makes the compiler's front end about a quarter faster, and its optimized build about twice as slow, as LLVM then optimizes much more code.
- `lerta_retain` and `lerta_release` return at once for null, which only a reference with nil is.
- An array's item of a reference type without nil is read with an `llvm.assume` that it is not null (`load_indexed_item` in `compiler/codegen/array.lerta`), so that its inlined retain or release checks nothing. No code writes null into the items below the length.
  - This took 1.15% of the compiler's instructions off, and 0.9% of `bench/nbody`'s. The same for fields took fewer off the compiler, and none off `bench/binary_trees`, which goes through them.

### Per-module output

- The front end checks and generates the whole program at once, but `build` writes one LLVM module per Lerta module (`compiler/codegen/ir_linking.lerta`).
- clang compiles the modules at once, each in a process of its own, and links them. An optimized build optimizes them in parallel with ThinLTO (`-flto=thin`), which imports into each module the functions of the others that it inlines, the runtime's among them.
  - Why: one large module would be optimized on one thread, and would gain little over full LTO.
- A standard module's object is kept in the runtime's directory of the cache, by the hash of its IR, and linked by a later build whose IR of it is the same (`cached_module_object` in `compiler/runtime_cache.lerta`; see [the cache](../reference/compiler.md#cache)). The IR is generated each time, since a standard module's IR can differ from one program to another.
  - Why: compiling the standard modules took most of a small program's build, about 0.4 s of its 0.6 s of CPU time.
- A linked `.c`, `.m` or `.ll` file is compiled alone, at once with the others, and its object kept there too, by its path and the contents of it and of its headers, which clang's `-MMD` lists (`compiler/linked_cache.lerta`), by clang or by [the compiler's LLVM](#the-compilers-llvm).
- `dump-llvm` prints the modules as one, which declares nothing of its own, so that the seed is one `.ll` and `make test-bootstrap` compares one.
  - Of that one module, it keeps only the functions and globals that `@lerta_main` reaches through the names in their text (`keep_reached` in `compiler/codegen/ir_linking.lerta`). A module of `build` keeps all of its own, as others may use them, and its IR so depends on nothing else (see [What a module's IR depends on](#what-a-modules-ir-depends-on)).

#### Stable paths for the cache

Each build's objects must be found again in [the ThinLTO cache](../reference/compiler.md#cache):

- Each module names its `source_filename`; clang would otherwise give it the path of its `.ll`, in the build's temporary directory.
- The link runs in that directory, which `build` gives clang as its working directory, and names the modules' objects relative to it, `module<N>.o`, or `<triple>/module<N>.o` for each of [`macos-universal`](../reference/compiler.md#--target-target)'s triples.
  - Why: LLVM may hold the path of each object, as the linker is given it, in the cache's keys, as clang 15's does. An absolute path under a build's own temporary directory is never found there again.
- Other relative paths given to the link are resolved below the directory the compiler runs in, by `real_path`, so that the system works out each `..` and symbolic link from there, as when clang ran in that directory (see [real_path](../reference/std-io.md#stdio)).
- What the build makes itself (the runtime's objects, the cache and the temporary directory) is resolved itself, as it always exists when the link runs; so it is named the same from any directory.

#### What a module's IR depends on

A module's IR depends only on the module and the declarations it uses:

- Symbols are named after the module's path and the declaration (see [modules](compiler.md#modules)), not numbered across the program, so that adding or removing a module renames nothing in the others.
- What a module makes on demand, such as function literals, constants, itabs and equality functions, is numbered within it, and private. The rest is external.
- A module declares what it uses of the others, and defines the named types of the others that it uses (the layouts of their classes and structs). What it uses is found in its text, by the names after `@` and `%"`, so the code that generates it does not list them.
- Generic instances are emitted by the modules that use them (see [generics](compiler.md#generics)).
- A module's top-level code is a function of its own. `lerta_main`, the entry module's, calls the others' in the order of initialization.

#### Build times

The compiler's optimized build:

| Host | Full LTO, one module | ThinLTO | After a change to one module | Nothing changed | Unoptimized |
|---|---|---|---|---|---|
| x86-64 Mac, clang 21 | 15 s | 2.7 s | 1.9 s | 1.3 s | 1.2 s |
| x86-64 Linux in Docker, clang 19 | 22 s | 2.8 s | — | 1.1 s | — |

Compiling the runtime once takes 3.7 s more on the Mac. The benchmarks run as fast as with full LTO.

### Checker and codegen

- The checker records what each name and member refers to, where it resolves them; lowering makes names and members by them and looks nothing up again.
  - A name's reference (`NodeFacts.references`, kinds in `compiler/checker/references.lerta`): a local of a scope (which lowering finds in its own scopes by the name), a module's top-level value, a function, a C function, a constructor, `Map` or `Set`, or an enum member.
  - A member's target (`NodeFacts.members`, targets in `compiler/checker/member_targets.lerta`): a field or builtin property, a method with its source, a property of an interface value, an enum member, or an enum's `parse`.
  - An itab's entries hold the targets of the type's members alike.
- The checker leaves the syntax tree as written, and records the nodes it makes for lowering in the facts, by the written ones: an operator's method call, say, and the arguments a call passes (`NodeFacts.arguments`), with variadic arguments packed into an array and named arguments gathered into an anonymous struct.
  - Why: the instances of a generic function share their literal, and `lerta fmt` checks a program more than once.
- The representation of the non-reference types (the integer types, `Float`, `Bool` and enums) comes from one row per type (`compiler/codegen/scalar.lerta`): the IR type, the bits and the sign. From these a value becomes a word and back, and is extended as an argument or result of C.
  - The integer types' bits and sign come from `compiler/types.lerta`, which the checker and the checked arithmetic read too.

### Core

- Codegen generates from Core (`compiler/core/core.lerta`), a typed tree of a function between the checker and the IR: lowering (`compiler/lower/`) makes it from the syntax tree and the checker's facts, which it alone reads, and `compiler/codegen/emit*.lerta` emit it node by node.
- A variable is an object that the nodes refer to, rather than a name; a construct whose parts are evaluated in an order of its own is lowered to plain nodes.
- Every function's body, the top-level code, each entry of a function that computes the defaults of the parameters that a call leaves out and calls it, or that bridges between it and its entry for the fields of its last parameter (see [unpacked records](compiler.md#unpacked-records)), and each initial value of a field, as a function of its own that the constructor calls, are lowered to Core, and then go through its passes in order (`passed_block` in `compiler/core/passes.lerta`), which mark the tree or put code in place but leave the order of what it evaluates:
  - **inline** (`compiler/core/inline.lerta`) puts the methods of std:builtins that go through `@` in one loop in place (see [inlined methods](iteration.md#inlined-methods)), and the body of a function that yields in place of a loop over it, and goes through a lazy comprehension, `map` and `filter` in place (see [fused loops](iteration.md#fused-loops));
  - **unpacked calls** (`compiler/core/unpacked.lerta`) has a direct call of a function whose last parameter is an anonymous struct that is no value pass its fields one by one (see [unpacked records](compiler.md#unpacked-records));
  - **fields** (`compiler/core/fields.lerta`) reads each field of `@` that a loop pushes to, and that keeps its value, once at the start of a method, into a const that its reads read: LLVM reads such a field again after each push, which may grow the array through a call that it cannot see into;
  - **observe** (`compiler/core/observe.lerta`) checks for NaN each value that may hold floats that a comparison or a hash by contents takes, before it does, and each float value that leaves the body of a `try`, where it leaves (see [NaN checks](representation.md#nan-checks));
  - **ownership** (`compiler/core/ownership.lerta`) marks the reads that are borrowed, which emit reads as they are held and does not release, and those moved, which take the variable's own reference (see [borrowing](memory.md#ownership-and-borrowing)); emit retains every other read, and releases each operand that a node only reads after the node.
- Emit generates a `for` as the `while` of plain nodes that `compiler/core/loops.lerta` rewrites it as, after the passes (see [loops](iteration.md#loops)).
- A function literal's code is a function of its own, generated apart from the function that makes its closure.
- The functions that write and read the values of a type through std:serialize's Serializer and Deserializer, the to_literal and compare that a type gets by its parts, the readers of an itab (see [interfaces](representation.md#interfaces)), and the `==` and hash of a struct, a tuple, an anonymous struct, an optional type or a union that compares by its contents, are made of the type rather than lowered, as Core (`compiler/derive/`), which goes through the passes as a function does; codegen defines each at its first use (`compiler/codegen/derived.lerta`). So what a method's exception releases is emit's, as in any function.


## Runtime rules

- The core of the runtime (RC, the representation and basic operations of strings, arrays and maps) is **written in C** and shared by all stages.
  - `include/lerta.h` declares what the generated code, std and C files linked with a program use; `runtime/internal.h` what only the runtime's own C code uses.
- Builtins and standard modules are written in Lerta where possible (such as `print`).
  - C is limited to the minimal primitives that Lerta cannot write (writing to an fd, memory allocation and so on).
  - The compiler is limited to the operations that need the representation of the builtin types (see [builtins](representation.md#builtins)).
- Objects, and the buffers they own, come from the runtime's allocator; only the runtime's own buffers come from `malloc` (see [allocation](memory.md#allocation)).
- What differs between systems is in the platform functions alone (see [platforms](platforms.md#platforms)).
  - The rest of the runtime calls no system functions, but libuv's for what waits (see [the event loop](iteration.md#the-event-loop)).
  - Of the C library, it uses only the memory, string, number and sorting functions.
- There are no threads, which [memory management](memory.md) and [exceptions](execution.md#exceptions) rely on.


## Bootstrap

- The compiler was first written in TypeScript (stage0), which built its rewrite in Lerta; it has been built by itself since, and stage0 is gone.
- So building it takes a Lerta compiler: **the seed**, the LLVM IR of `compiler/minilerta.lerta`, the compiler with no more than it needs to bootstrap, as `dump-llvm` prints it.
- The IR names no target (clang is given it), so the one seed builds on every platform.
- The seed is an archive, `minilerta-<sha256>.tar.xz`, of the IR, `minilerta.ll`, with the license notices of what it holds, Lerta's and the Unicode Character Database's, whose tables std embeds, at their paths in the repository. The repository holds only its SHA-256, in `seed.sha256`; the archive is an asset of the release `seeds` of lerta-lang/lerta, which the Makefile downloads with curl, checks and unpacks into `downloads/seed`, once for each seed: `make clean` keeps `downloads/`. `make SEED_ARCHIVE=<path>` takes the archive from a file instead, as without a network.
  - Why an asset: the IR is some 30 MB, which each refresh stored again in the repository's history, where the seeds took most of its size; the archive is under 2 MB.
  - Why not std with it: minilerta reads the working tree's std, which the compiler's source is written against. A seed's std would build the compiler's source against an older std first, so a change to std's API that the compiler's source follows, as a parameter made named, could be written in no way that both take.

### Stages

Given a source, minilerta prints its IR, as `dump-llvm` does. Only make and clang are needed.

- The Makefile builds minilerta from the seed, and with it `tools/build.lerta` into `build/build`, which builds the rest for the goals of `make`, each of which runs it.
- `build/build` makes again, as make does, what is missing or older than what it is made from.

| Step | Built by | With |
|---|---|---|
| `build/minilerta` | clang, from the seed | the debug runtime |
| `build/build` | clang, from minilerta's IR of `tools/build.lerta` | the debug runtime |
| `build/stage1` | clang, from minilerta's IR of `compiler/`, only when there is no `bin/lerta` or it is older than `seed.sha256` | the debug runtime |
| `bin/lerta` | the `bin/lerta` before it, or stage1 when there is none or it is older than `seed.sha256` | optimized, without the memory checks (see [leak checking](memory.md#leak-checking)) |

So `make` after a change to the compiler skips minilerta's long build of `compiler/`. Only a build without a `bin/lerta` newer than `seed.sha256` checks that the seed builds the current source: after `make clean`, in a fresh checkout, or when a pull, a checkout or `make seed` brings a new seed, as a `bin/lerta` from before it may lack the feature that the seed was refreshed for. `make clean` is also the way out when a `bin/lerta` cannot build the source or builds it wrongly, such as a broken one or one from another branch.

### The compiler's files

- The compiler reads, besides a program's files, its own: std's sources and tables, its `.lerta` and `.bin` files at any depth, the runtime's header `include/lerta.h`, in a directory of its own for the C files linked with a program, `runtime/*.c`, `runtime/*.h`, the sources of libuv and Mbed TLS and libuv's descriptions, `third_party/libuv_*.mk`, laid out as in the repository (`compiler/home.lerta`). One list says which (`compiler/home_files.lerta`), from which `make` copies them and a build hashes the runtime's sources, so that the same files name the same runtime in any home.
- They are in `lib/lerta` beside the directory of its executable, its home: a release holds them there, and `make` copies them there from the working tree, each that changed, and removes those of files removed or renamed (`tools/build/home.lerta`). `$LERTA_HOME`, if set and not empty, names another home, a relative one from the current directory, though not another compiler's LLVM, which is beside the executable still: the Makefile sets it to the repository, as minilerta, stage1 and the bootstrap's stages run before `lib/lerta` is made, or away from it, and the tests to `lib/lerta`, for the compilers that they run from elsewhere.
- It reads std's files and libuv's descriptions as it starts, as checking and building read them without awaiting; a home without one of its directories, `std`, `include`, `runtime` or `third_party`, is reported where a command needs it, as `the compiler's files are not in <home>`. `build` compiles the runtime, libuv and Mbed TLS from the home into [the cache](../reference/compiler.md#cache).
- So a change to std or the runtime reaches `bin/lerta` once `make` has copied it.
- The license notices and `VERSION` are not in it: `compiler/license.lerta` and `compiler/version.lerta` embed them, by [the imports that embed files](../reference/modules.md#embedded-files), for [`license`](../reference/compiler.md#license) and [`--version`](../reference/compiler.md#--version).
- `make seed` dumps the seed with `--no-trace`, as the traces would take a tenth of it, and with `--panic-on-assert`, so that a debugger still sees where an assert of minilerta fails. stage1, which minilerta generates, traces as before.

### make test-bootstrap

- `bin/lerta` builds the compiler (stage2), and stage2 builds it again (stage3), both with `--werror`, as `bin/lerta` is built; so the compiler's source has no warnings.
- `bin/lerta` and stage2 must print the same IR for the compiler with `dump-llvm`.
- `bin/lerta` also builds `compiler/minilerta.lerta`, for the host, which nothing else builds until `make seed`; it must print the same IR too.
- Only the IR is compared: the executables differ, since the linker writes a different identifier into each.
- With `TARGET=<target>`, stage2 and stage3 are built for that target, so that stage3's IR comes from the compiler running there (the tests do so for other targets, as [CONTRIBUTING.md](../../CONTRIBUTING.md#testing-other-targets) says).

### Refreshing the seed

- The seed is refreshed only when the compiler's source is about to use a language feature that the seed compiler lacks.
- A change to std or the runtime that the seed compiler can build needs no refresh, a file added, removed or renamed included: minilerta reads std's files in the working tree, and the runtime is linked from it.
- The seed need not write the same IR as `bin/lerta`, only build the source.

The steps for a new feature:

1. Implement the feature in a form that the current seed compiler can build, without using it in `compiler/`.
2. Run `make seed`. It runs `make test-bootstrap` and makes, as the new seed, the archive of the IR that `bin/lerta`, which has the feature, generates for `compiler/minilerta.lerta`, in `build/`; writes its SHA-256 into `seed.sha256`; and unpacks it into `downloads/seed`, so that the build goes on with it. Upload the archive to the release `seeds`, as it prints, `gh release upload seeds build/minilerta-<sha256>.tar.xz`, then commit `seed.sha256`.
3. The compiler's source may then use the feature.

### LLVM versions

- The seed's IR, and so minilerta's, is for LLVM before 23, whose `llvm.coro.end` returns an `i1`, which the IR drops.
  - For a clang whose LLVM declares it `void`, which the Makefile finds by compiling a call of it, the Makefile rewrites the declaration and the calls in that IR before clang builds it (`build/host_llvm.sed`).
- The IR that `dump-llvm` prints, the seed's among it, passes `llvm.coro.end` the `token` that LLVM 16 added. LLVM 15 declares it `(ptr, i1)` and checks the call only in a module with debug information, which the seed's IR has not.
- A build gives `llvm.coro.end` the signature that clang declares it with, which it reads from a call that clang compiles (`coro_end_signature` in `compiler/runtime_cache.lerta`).
- The IR, the seed's and the compiler's own, uses:
  - opaque pointers (`ptr`), which LLVM 15 made its default and LLVM 14 reads only with `-opaque-pointers`;
  - the `presplitcoroutine` attribute, which LLVM 15 took in place of LLVM 14's `"coroutine.presplit"`, and which no flag makes LLVM 14 read.
- So clang 15 is the oldest that builds a Lerta program. LLVM 14's `CoroSplit` pass also fails on an opaque-pointer coroutine.

