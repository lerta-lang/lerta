# Programs

The planned design of packages, FFI, the standard library and tools.

## Packages

More of [packages](../reference/modules.md#packages), which so far name each other by paths.

### Manifest

```lerta
dependencies:
  'router': 'github.com/foo/router@2.1.0'
  'shared': '../shared'
linked_files: ['native/glue.c']
c_flags: ['-DGLUE_THREADS=0']
targets:
  'macos':
    linked_files: ['native/audio.m']
    linker_flags: ['-framework,AVFoundation']
  'linux-amd64':
    dependencies:
      'binary': 'github.com/foo/router-linux-amd64@2.1.0'
```

- **A dependency by its URL and version,** `<URL>@<version>`, beside one by a path, which has no version (see [versions](#versions)).
- **A warning of a dependency that no module of the package imports from,** as of an unused name, once a command checks a whole package: a build sees one program, whose modules need not import what the package's tests do.
- **Not in it:** a name, as the URL tells a package from another, and a version, as the tag is one.
- It is also where the settings of the tools go, as the formatter's (see [open questions](#tools-1)).
- `lsp` finds the modules that import from a package, as it finds those that import a file, and takes a manifest that is open and not saved yet as one, as it takes its text when the file is there.

### Versions

- **A version** is a tag of the package's repository, `v<major>.<minor>.<patch>`.
- **Versions of different majors are different packages,** which a program may hold together, as their types are different: a package is told by its URL and major, and messages name it so, `github.com/foo/router@2`.
  - 0 is a major like any other: 0.3 and 0.4 are versions of one package.
  - Why not as Cargo, where they are two: most packages start there, and two versions held together, where neither author meant to break the other, give two types of one name.
- **Selection** is Go's minimal version selection. The version a manifest writes is the least that its package needs; of each package, the build takes the greatest version that any manifest it reaches asks for, those of the versions not taken included, and those for every target, so that neither the order they are read in nor the target matters.
  - Why: it needs no solver, and its result depends only on the manifests, not on what has been published since, so no file has to lock it. One version of a package and major means its types are never two.
  - A version is so raised only by a manifest. `lerta add <URL>[@<version>]` writes a dependency, of the greatest tag without a version, and `lerta update [<alias>]` raises one to the greatest tag of its major; only they read a repository's tags.

### Fetching

- The `git` command fetches a version's tree into the [cache](../reference/compiler.md#cache), `packages/<URL>@<version>`, which is then only read. A build fetches what it needs and the cache has not; with all there, it uses no network.
- Of a version not taken, only the manifest is fetched.
- A file beside the manifest, to be committed, records a hash of each tree fetched. A tree that differs from it, as of a tag moved since, is an error. The first fetch is trusted.

### C files

- **`linked_files` and `linker_flags`** are what [`build`](../reference/compiler.md#linked-files) takes after the source and by `--linker-flag`, the files' paths from the root. They go to every build of a program that imports from the package, and of one in it.
- **`c_flags`** are flags with which clang compiles the package's own `.c` and `.m` files, as `-D` and `-I` with a path from the root; not those of other packages, whose names they could clash with.
- **`targets`** maps the name of a system, `'linux'`, `'macos'` or `'windows'`, or of a [target](../reference/compiler.md#--target-target), `'linux-amd64'`, to the same fields and `dependencies`, added to the others for it, those of both where both match.
- **The C files of a package that no module imports from** are linked too, if a package that a module imports from depends on it for the target, directly or through others: a package that only carries objects or archives has no `exports`.
- Nothing runs to find a library or to build one: a package carries the C sources it needs, or names a library of the system in a flag.
  - Why: a library of the system needs its headers, as of a `-dev` package, on the machine that builds, and is not there for another target.
  - Prebuilt objects and archives go in a package of their own for each target, which the package depends on under `targets`, so that a build fetches only those of its target, and the package's own tree stays sources that can be read. They suit a library whose sources are not published, or need tools to build.
- **A compiled C file is kept in the [cache](../reference/compiler.md#cache),** by a hash of its contents, of the headers that it includes, as clang's `-MD` lists them, and of its flags, target, `-O`, clang's version and `lerta.h`, so that a build compiles it only the first time, or once it changes. With `-O`, the bitcode of `-flto=thin` is kept, and what inlines from it, as now, in the linker's cache.
  - Why: an amalgamation, as SQLite's, takes seconds to compile, which every build, `run` and `test` would take again.
  - It holds for every `.c`, `.m` and `.ll` file linked with a program, a package's or given to `build`. C files are compiled at once, as modules are.
  - Not when a package is added: the target and `-O` are known only at a build.
- A failure of clang or of the linker with a package's C files names the package, as a missing header or library tells that the machine lacks it.
- `lerta add` and `lerta update` list the packages they bring that link C files, their dependencies' too, as the compiler does not check what those do.
- Two majors of a package that define a C function of the same name fail to link, so a new major renames them.

### Diagnostics

- Warnings are reported, and `--werror` applies, only in the packages that are named by paths, as now, not in fetched ones, which their user cannot change.

### Order

1. Without the network, after the manifest, the module names and the scope of extends, which [the reference](../reference/modules.md#packages) has: the cache of compiled C files, then C files in the manifest.
2. Fetching and selection. Before it, whether an exported function writes its return type is decided (see [open questions](#compiler-and-ffi)), as it is about what packages show each other.
3. `lerta add` and `lerta update`.

Later:

- a dependency on a commit without a tag, which has no order; until then, by a path to a clone;
- a package in a directory of a repository other than its root; until then, such packages name each other by paths;
- dependencies that only tests need, which a package's users need not fetch, decided with fetching;
- finding a library of the system by `pkg-config`;
- a site that lists packages, with their [doc comments](language.md#syntax).

## C ABI / FFI

- **`Int?` across the ABI.** An extern takes and returns no `Int?` now. As a C struct of a `bool` and an `int64_t`, it would be passed by a pointer to a copy on 64-bit Windows, and returned through a pointer to a place that the caller gives on 64-bit Windows and on 32-bit x86, which target-independent IR cannot write. So std has two externs where one would give `Int?`, as for `to_int`.
- **C variables.** An `extern` declaration may also refer to a C variable.
- **Generic externs,** `extern lerta_map_remove: <K, V>(Map<K, V>, K) -> void`, for C functions that take a value of any type as a pointer, as an array, a map or a String is.
  - With them, the method `remove`, built into the compiler now (see [internals](../internals/representation.md#builtins)), moves to `std/builtins/`, and so would the properties `length` and `s.binary` with extern properties (see [open questions](#open-questions)).
  - `push`, `pop` and indexing stay built in, since their code depends on the items' kind.
  - Using them in std needs a seed refresh.
- **Tuple results.** An extern may return a tuple or an anonymous struct, which C writes through the runtime's header. Now `lerta_status_fields` fills an `Int[]` of three, which `stat` reads by place.
- **One address writer.** `runtime/handle.c` and `std/internal/handle.lerta` both write a peer's address, which one place could.
- **C headers** are parsed with **libclang** (no custom parser; the same approach as Zig's `@cImport` and Swift's clang importer).
- **Accessors.** The C side reaches Lerta's objects through the accessors in the runtime header (`lerta_string_bytes(s, &len)` and so on), not their representation, which can then change. Ropes are flattened there.
- **Callbacks:** a trampoline from closure to C function pointer. If called from another thread, the call is forwarded to the event loop.
- Decided points:
  - C++ / Rust go through C wrappers.
  - Ownership boundary: when the C side keeps holding a value, it retains it with an explicit API (as Swift's `Unmanaged.passRetained`).
  - Passing structs by value: at first limited to passing by pointer (ABI classification is postponed).
  - Function-like macros and inline functions cannot be called. A C wrapper function is the escape hatch.

## Standard library

### std:json

- Unions with an array, a map, a tuple or an anonymous struct as a member. An array and a tuple are written as JSON arrays, a map and an anonymous struct as objects, so deserializing tells apart one of each kind, as it does a class from the others.
- Unions of objects told apart by a field, as `kind`, and a dynamic JSON value type, once a program needs them. Meanwhile, a message whose fields depend on another field is decoded twice: first as a type with only that field, then as the type it names.

See [the reference](../reference/std-data.md#stdjson).

### std:io

See [the reference](../reference/std-io.md#stdio).

- Appending: a `Writer` whose writes go after what the file holds, beside `create`'s, which empties it.
- Later: the position of a stream, and a way to read and write at given places, as a database does.
- `make_link` followed on Windows itself. Wine, which the tests run under, makes the links but does not follow them.

### std:process

See [the reference](../reference/std-io.md#stdprocess).

- The `Exit` of a Windows program that an exception or `TerminateProcess` ended, tested.
- **Signals taken by the program.** `signals(names: String...)`, an async iterator of the signals named, as `for await signal in signals('SIGHUP')`; one so taken no longer cancels the top-level code (see [signals](../reference/functions.md#signals)), so that a program may go on after it, as to read its settings again, or tell one signal from another.

### std:async

- `all_settled`, which waits for every promise, rejected ones too (see [the reference](../reference/std.md#stdasync)).

### std:net and std:http

- In [std:net](../reference/std-net.md#stdnet): Unix domain sockets.
  - Each protocol has functions named by it, as TCP's `listen_tcp` and UDP's `bind_udp`.
  - Types are named by the shape of what they carry. A Unix domain socket, a stream, is a `Socket` of `connect_unix(path)` and a `Listener` of `listen_unix(path)`, as TCP's are.
- In [std:http](../reference/std-net.md#stdhttp), later:
  - a cookie jar that a `Client` may be given, which stores the cookies of `Set-Cookie` and sends them with the requests they match;
  - HTTP/2.
- **Not planned:** a server that goes on after an accept fails for want of a socket, as on Windows.
  - There libuv makes the socket of the next connection before it comes, and stops listening for good when it cannot, which listening again does not undo. Only making the listener again could, closing its port meanwhile and losing the queued connections.
  - The failure ends the program instead, which a supervisor can restart. Windows has no small limit of sockets per process, so it comes only when the system runs out.

### std:crypto

- Hashes, SHA-256 first, from the Mbed TLS that the runtime has for TLS: `sha256(data)` of a `Binary` or a `String`, and a hasher that takes the data in parts, as a file read as it comes, for a download checked against its checksum, as the build checks llvm-prebuilt's archive with `sha256sum` now.

### Other

- Formatting dates and times.
- Text helpers:
  - `skip(count)` of a [Scanner](../reference/std.md#stdscanner);
  - `s.index_of(part)`: the byte offset of the first occurrence of `part`, or nil.

## Tools

### Build and run

- `.ll`/bitcode output from `lerta build`.
- With `--source-lines` on Windows, a PDB beside the program (CodeView, which LLVM gives for mingw too and lld writes), so that WinDbg and Visual Studio read the source lines, as gdb and lldb read the DWARF it holds now.

### Playground

A page of the site where code is edited and run in the browser.

1. At first, a server compiles and runs the code and returns its output, as the Go and Rust playgrounds do. It needs no wasm, and every feature works, but the code runs in a sandbox: a container without network, with limits on time and memory.
2. Later, the server compiles to [WebAssembly](runtime.md#platforms) and the browser runs it, so that the server runs no code it is given.

- Not adopted: the compiler in the browser too. It would need LLVM there, tens of megabytes, or a backend of its own that writes wasm.

### LLVM in process

[The compiler's LLVM](../internals/architecture.md#the-compilers-llvm) builds a program for the host on macOS, Linux and Windows without clang, and `make shim` builds it with the LLVM of [llvm-prebuilt](https://github.com/lerta-lang/llvm-prebuilt). What is left, for builds to need no clang:

- **C, Objective-C and LLVM IR files** linked with a program, with which clang still builds the whole program: clang to compile them alone, without `-flto=thin`, even with `-O`, as LLVM cannot read the bitcode of a newer clang, and the compiler's LLVM to link them. A build for another target, and `LERTA_SANITIZE`, stay with clang.
- **macOS** still needs Xcode's Command Line Tools, for the SDK that the link needs, and `dsymutil` and `lipo`.
- **Linux** still needs the C library's files for linking, and GCC's, which clang's driver takes from GCC's installation: `libc6-dev` and `libgcc-<version>-dev` on Debian and Ubuntu. LLVM's compiler-rt in the distribution would take the place of GCC's.

### fmt

- **The rest of the style** in [`lerta fmt`](../reference/compiler.md):
  - reporting what it cannot fix, such as a name in the wrong case;
  - the rules that change the syntax tree, such as implicit return;
  - applied only when the file type-checks, the rules that need types, such as whether a `case` handles every member of its subject.
  - The compiler reports only what concerns correctness, such as unused names.
- The formatter has no options, as it applies the style as written. Settings wait for the [manifest](#manifest) (see [open questions](#tools-1)).

### lsp

The rest of [`lerta lsp`](../reference/compiler.md#lsp):

- In completion:
  - the methods of extends of interfaces (as `map` of `Iterable` for an array);
  - an enum's member written alone where the enum is expected;
  - the code after an error in the same function's body.
- Hover, going to a definition and finding references from a named argument's label.
- Finding references in the folders added to the workspace after the server starts (`workspace/didChangeWorkspaceFolders`).
- A diagnostic's range over the whole token of its position, rather than the position alone.
- Checking a document that is no file yet, which the loader takes a program's modules to be.
- Finding the open documents that import a file by real paths, so that two spellings of one directory through a symbolic link are one.

### Tests of the compiler

- **`lerta verify` without the IR.** Codegen finds the functions to make while it emits them: the derived functions, such as those that compare or serialize values of a type, where its emission first asks for them. Split into finding and lowering the functions, and emitting them, it would let `verify` lower them alone. For the compiler's source, codegen takes about 1.2 of the 1.8 seconds of `verify`, and the Core a fifth of that.
- The command-line checks (`test/cli.lerta`) run on Windows too, through `make test-targets` (the bootstrap runs there already: see [platforms](../internals/platforms.md#platforms)), with those that run a shell made to run without one.

## Open questions

### std

- Whether an error that rejects `all` of [std:async](../reference/std.md#stdasync) cancels the other promises, and is settled once they have ended, as `race` and `timeout` are. Now it leaves them going on.
- The names that `all`, `race` and `timeout` of std:async are defined by, `gathered`, `first_settled` and `settled_within`, which a module that imports it sees on its arrays of promises.
- Whether a cancel of `run` stops the programs that the program started too, through a group of processes (a job object on Windows).
- Whether the runtime checks keep running `script` for a terminal, or `std:process` gives one (a pty).
- Whether `remainder` of [std:math](../reference/std.md#stdmath) is renamed, as it is C's `fmod` rather than its `remainder`.
- Whether `listen_tcp` takes a default host, as the `host` of `serve` of std:http has, `'127.0.0.1'`.
- Whether a handler of std:http that throws prints the error's trace besides answering 500, which it does without a word now.

### Compiler and FFI

- Whether `length` of an array, a map and a `Binary`, `Binary`'s indexing and the checks of an `Iter`'s start and end:
  - are generated by the compiler as loads and comparisons, as an array's indexing is, which removes `runtime/binary.c` and `runtime/iter.c` and a few functions of `runtime/string.c`;
  - or move to std through extern properties (below), which keep them C functions.
  - Either needs a seed refresh.
- Extern properties, `extern lerta_array_length as length: Int` in an extend, which read a property by calling a C function with the receiver. They would move `length` and `s.binary` to std, but they are getters written in C, which [philosophy](../philosophy.md#non-goals) leaves out; allowing them only in `std:` modules, as a builtin special case, keeps that for users.
- How a small string ([strings](strings.md#small-strings)) crosses the FFI boundary: made flat for the call, or passed as the word, which a C function then reads through the runtime.
- What a C function declared to return `Float` does when it returns NaN: throw at the boundary, as an operation does, or leave it to the caller.
- How to keep the repository small as the seed is refreshed (`seed/minilerta.ll`, see [bootstrap](../internals/architecture.md#bootstrap)): refreshing only at milestones, or keeping the seed outside the history, as with Git LFS or as a release asset.
- How to hold type information for separate compilation (interface files).
- Whether an exported function must write its return type, which `fmt --fix` could insert, at least when it returns a `Promise`, an `Iter` or an optional. Why: an `await` or a `yield` in a body changes the function's type, so its signature does not show whether it is async; the style now leaves an inferable type out.

### Tools

- Whether `lerta run` runs the program with LLVM's JIT, and `lerta repl`. The JIT would save each run's link, but each run would load LLVM, which takes a time of its own.
- The formatter's settings in the [manifest](#manifest), such as the line length.
- The name of the file of hashes beside the manifest (see [fetching](#fetching)).
