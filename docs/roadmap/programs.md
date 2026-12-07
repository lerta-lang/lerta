# Programs

The planned design of packages, FFI, the standard library and tools.

## Packages

A package is a directory of modules with a manifest, which other packages import from under a name of their own for it.

### Manifest

```lerta
dependencies:
  'router': 'github.com/foo/router@2.1.0'
  'shared': '../shared'
linked_files: ['native/glue.c']
targets:
  'macos':
    linked_files: ['native/audio.m']
    linker_flags: ['-framework,AVFoundation']
```

- **`package.llit`,** a text of [llit](../internals/llit.md), read as a type of the compiler's, so that a field it does not know is an error. It is no module.
  - A module's package is that of the nearest directory, from its own up, that holds a manifest: the package's root. `build`, `test` and `lsp` find it so.
  - An empty manifest only marks the root. A dependency whose directory holds none is an error, so that a package is one both where it is written and where it is imported.
  - A program without a manifest builds as now, and cannot import a package.
- **`dependencies`** maps an alias to a package: its URL and version, `<URL>@<version>`, or the path of one on the disk, starting with `./` or `../`, from the root, which has no version.
  - An alias is written as a name is, and is known only in the package whose manifest declares it. A package imports only from the packages that its own manifest names.
  - A dependency that no module of the package imports from is a warning, as an unused name is.
- **Not in it:** a name, as the URL tells a package from another, and a version, as the tag is one (see [versions](#versions)).
- It is also where the settings of the tools go, as the formatter's (see [open questions](#tools-1)).

### Module names

The alias stands for `exports` in the root of its package:

| Name | Module |
|---|---|
| `'router'` | `exports.lerta` |
| `'router/<path>'` | `exports/<path>.lerta` |

- A package may have either, or both. Nothing else of it can be imported from another package.
  - Why: most of a package is not for others, as its tests, its examples and how it is written, so what is for them is marked, rather than the rest.
  - A module there exports what the others declare by [re-exports](../reference/modules.md#re-exports), which give the declarations themselves.
- An [embedded file](../reference/modules.md#embedded-files) of another package is named so too: `import 'router/tables.bin' as TABLES: Binary` embeds `exports/tables.bin`.
- A package's own modules import each other by relative names only, which may not lead out of its root.

### Extends

- In another package, an [extend](../reference/objects.md#extend) is in effect only if it is of a type that its own package declares: a class, a struct, an enum or an interface. Within a package, its scope is as now.
- Why:
  - An extend of a module passes through the modules that export from it, so one written for a package's own use, as of `String`, would be in effect wherever the package is imported.
  - Two packages' extends that give a type the same method are an error where both are imported. A package that added a method to `String` in a new version would so break another package that imports it with a third, which its user cannot change.
  - A method for a type of others is given as a function instead. Extends of them that are marked for export may be allowed later.

### Versions

- **A version** is a tag of the package's repository, `v<major>.<minor>.<patch>`.
- **Versions of different majors are different packages,** which a program may hold together, as their types are different: a package is told by its URL and major, and messages name it so, `github.com/foo/router@2`.
  - 0 is a major like any other: 0.3 and 0.4 are versions of one package.
  - Why not as Cargo, where they are two: most packages start there, and two versions held together, where neither author meant to break the other, give two types of one name.
- **Selection** is Go's minimal version selection. The version a manifest writes is the least that its package needs; of each package, the build takes the greatest version that any manifest it reaches asks for, those of the versions not taken included, so that the order they are read in does not matter.
  - Why: it needs no solver, and its result depends only on the manifests, not on what has been published since, so no file has to lock it. One version of a package and major means its types are never two.
  - A version is so raised only by a manifest. `lerta add <URL>[@<version>]` writes a dependency, of the greatest tag without a version, and `lerta update [<alias>]` raises one to the greatest tag of its major; only they read a repository's tags.

### Fetching

- The `git` command fetches a version's tree into the [cache](../reference/compiler.md#cache), `packages/<URL>@<version>`, which is then only read. A build fetches what it needs and the cache has not; with all there, it uses no network.
- Of a version not taken, only the manifest is fetched.
- A file beside the manifest, to be committed, records a hash of each tree fetched. A tree that differs from it, as of a tag moved since, is an error. The first fetch is trusted.

### C files

- **`linked_files` and `linker_flags`** are what [`build`](../reference/compiler.md#linked-files) takes after the source and by `--linker-flag`, the files' paths from the root. They go to every build of a program that imports from the package, and of one in it.
- **`targets`** maps the name of a system, `'linux'`, `'macos'` or `'windows'`, to the same two fields, added to the others for it.
- Nothing runs to find a library or to build one: a package carries the C sources it needs, or names a library of the system in a flag.
- `lerta add` and `lerta update` list the packages they bring that link C files, their dependencies' too, as the compiler does not check what those do.
- Two majors of a package that define a C function of the same name fail to link, so a new major renames them.

### Diagnostics

- Warnings are reported, and `--werror` applies, only in the root's package and those it names by a path, not in fetched ones, which their user cannot change.

### Order

1. Without the network: the manifest, dependencies by path, module names, the scope of extends, C files, and where warnings are reported.
2. Fetching and selection. Before it, whether an exported function writes its return type is decided (see [open questions](#compiler-and-ffi)), as it is about what packages show each other.
3. `lerta add` and `lerta update`.

Later:

- a dependency on a commit without a tag, which has no order; until then, by a path to a clone;
- a package in a directory of a repository other than its root; until then, such packages name each other by paths;
- dependencies that only tests need, which a package's users need not fetch, decided with fetching;
- flags for compiling the C files, and their objects kept in the cache, as a fetched tree does not change;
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

### Other

- Formatting dates and times.
- Text helpers:
  - `skip(count)` of a [Scanner](../reference/std.md#stdscanner);
  - `s.index_of(part)`: the byte offset of the first occurrence of `part`, or nil.

## Tools

### Build and run

- `.ll`/bitcode output from `lerta build`.
- With `--source-lines` on Windows, a PDB beside the program (CodeView, which LLVM gives for mingw too and lld writes), so that WinDbg and Visual Studio read the source lines, as gdb and lldb read the DWARF it holds now.
- `lerta run` running directly with JIT, and `lerta repl`.

### Playground

A page of the site where code is edited and run in the browser.

1. At first, a server compiles and runs the code and returns its output, as the Go and Rust playgrounds do. It needs no wasm, and every feature works, but the code runs in a sandbox: a container without network, with limits on time and memory.
2. Later, the server compiles to [WebAssembly](runtime.md#platforms) and the browser runs it, so that the server runs no code it is given.

- Not adopted: the compiler in the browser too. It would need LLVM there, tens of megabytes, or a backend of its own that writes wasm.

### LLVM in process

LLVM emits objects, and `lld` links them, on all platforms.

- **A C++ shim.** The compiler (in Lerta) goes as far as producing IR. Beyond that, a C++ shim takes over, exposing a few functions with `extern "C"`.
  - The exposed units are not one-to-one with the LLVM API. They are the operations the compiler needs (output, linking, JIT execution, REPL).
  - The shim receives Lerta objects (`String`, `String[]`) directly. LLVM's C++ API uses `StringRef` (pointer + length), so no conversion to NUL-terminated strings is needed.
  - lld is called as a library (through the shim, since it has no C API).
  - LLVM version differences are confined to the shim. The LLVM major version used is fixed.
- **How IR is passed:**
  1. At first, as `.ll` text (as now). The shim parses it. Easy to debug.
  2. If this is too slow, for example in the REPL, Lerta builds its own IR objects and passes them in one batch, and the shim builds the LLVM IR.
  - Not adopted: a fine-grained builder that calls an extern per instruction (too many externs, and keeping up with versions is heavy).
- The runtime is also linked into the compiler, and during JIT execution its symbols resolve as in-process symbols.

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

- The formatter's settings in the [manifest](#manifest), such as the line length.
- The name of the file of hashes beside the manifest (see [fetching](#fetching)).
