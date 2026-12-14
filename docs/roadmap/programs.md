# Programs

The planned design of packages, FFI, the standard library and tools.

## Packages

More of [packages](../reference/modules.md#packages), which name each other by paths and by [versions](../reference/modules.md#versions).

### Manifest

- **A warning of a dependency that no module of the package imports from,** as of an unused name, once a command checks a whole package: a build sees one program, whose modules need not import what the package's tests do.
- **Not in it:** a name, as the URL tells a package from another, and a version, as the tag is one.
- It is also where the settings of the tools go, as the formatter's (see [open questions](#tools-1)).

### Versions

- Of a version not taken, only the manifest could be fetched, where the host allows it; a build now fetches the whole tree.

### C files

The [manifest](../reference/modules.md#packages) gives a package's C files and flags, for every target or some.

- Nothing runs to find a library or to build one: a package carries the C sources it needs, or names a library of the system in a flag.
  - Why: a library of the system needs its headers, as of a `-dev` package, on the machine that builds, and is not there for another target.
  - Prebuilt objects and archives go in a package of their own for each target, which the package depends on under `targets`, so that a build fetches only those of its target, and the package's own tree stays sources that can be read. They suit a library whose sources are not published, or need tools to build.
- A package's C files are compiled when a program is built, not when the package is added, as only a build knows the target and `-O`, and kept in the [cache](../reference/compiler.md#cache) as any linked file is.
- Two majors of a package that define a C function of the same name fail to link, so a new major renames them.
- **Only the files of the packages used.** A build links the files of a package that has `exports` only with a program that loads a module of it, not with every program that depends on it ([the manifest](../reference/modules.md#packages)). Those of a package without `exports`, which only carries C files, are linked as now.
  - Why: a package that gives one module for each of several others, as one for each database that it reads, depends on them all, and a program that imports one of its modules links the C files of the others now, as all of SQLite for a program that reads PostgreSQL.

### Diagnostics

- Warnings are reported, and `--werror` applies, only in the packages that are named by paths, as now, not in fetched ones, which their user cannot change.

### Order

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
- **Keys that are no fields refused.** A way to have `decode_json` throw for a key that is no field of the object that it reads, which it skips now ([types](../reference/std-data.md#types)).
  - Why: a [`Partial<T>`](../reference/types.md#partial) read from the body of an HTTP `PATCH` whose key is mistyped, `{"nam": "x"}`, is one of no fields, and nothing reports it, where a `T` read at least misses a key that it needs.
  - To settle with it: its form, as an argument beside `keys`.

See [the reference](../reference/std-data.md#stdjson).

### std:serialize

- **Smaller `Serializer` and `Deserializer`.** A format writes 14 methods of each, which every format has a use for. Now a [`Serializer`](../reference/std-data.md#serializer) has 30 and a [`Deserializer`](../reference/std-data.md#deserializer) 32, a method for each kind of type and each failure, and each format checks what no format decides: an integer's range, a tuple's count, a set's items, a record's fields.
  ```lerta
  interface Serializer
    write_nil: () -> void
    write_bool: (Bool) -> void
    write_int: (Int) -> void
    write_uint64: (UInt64) -> void
    write_float: (Float) -> void
    write_string: (String, ShapeKind) -> void  # STRING, CHAR or MEMBER
    write_binary: (Binary) -> void
    begin_list: (ShapeKind) -> void            # ARRAY, TUPLE, SET or ENTRIES
    next_item: () -> void
    end_list: () -> void
    begin_map: (ShapeKind) -> void             # MAP or RECORD
    write_key: (String) -> void
    end_map: () -> void
    fail: (Failure) -> never

  interface Deserializer
    read_nil: () -> Bool
    read_bool: () -> Bool
    read_int: () -> Int
    read_uint64: () -> UInt64
    read_float: () -> Float
    read_string: (ShapeKind) -> String
    read_binary: () -> Binary
    begin_list: (ShapeKind) -> void
    next_item: () -> Bool
    begin_map: (ShapeKind) -> void
    read_key: () -> String?
    skip_value: () -> void
    peek_kind: () -> Kind
    fail: (Failure) -> never
  ```
  - A method is given the [`ShapeKind`](../reference/std-data.md#fields-and-defaults) of the type that it writes or reads. A format that does not tell the kinds apart leaves it unread, and so writes a tuple and a set as it writes an array; one that does, as llit reads a tuple from a tuple literal, branches on it.
  - What no format decides is done once, by two generic classes of std:serialize between the code that the compiler generates and the format. The generated code calls them as it calls a format now, and they call the format:
    - an integer is checked against its type's range, a `Float32` goes through a `Float` of the same decimal text, and a `Char` through a `String` of it alone;
    - a tuple is a list of its count of items, a set a list of no item twice, and a map of other keys than Strings a list of lists of a key and a value;
    - an enum's member is a `String` that names one, and a record has a key for each field that needs one;
    - a class or struct that holds itself is found by its address, for every format, where now a format finds it or does not;
    - the keys of a record's fields are written and read in camelCase by an argument of `serialize` and `deserialize`, `keys`, as [`JSONKeys`](../reference/std-data.md#jsonkeys) does for std:json, whose own functions stay as they are.
  - A check that fails gives the format's `fail` a `Failure`: its kind, what was expected and found, the field's name, or the error of a type's [own conversion](../reference/std-data.md#a-types-own-conversion). The format words it and says where it is, as std:json by a path, llit by a line and a column, and std:args by an option's name.
  - Why: a format is written for what it writes and reads, and a new one, as that of a database's columns, is a class of methods that all do something. A kind of type added later, as a date, is written as an older one where a format does not tell it apart.
  - Why not default methods in the interfaces: which code runs would depend on whether the type declares a member ([extends of interfaces](../reference/objects.md#extends-of-interfaces)), and a method's name mistyped would be the default, silently.
  - It changes, besides the interfaces: an integer that a format finds is none is expected as `an integer`, not by its type's name; and no format tells a `Float32` from a `Float`.
  - In order, as the compiler's llit is a `Deserializer` that the seed's std:serialize must take too (see [the bootstrap](../internals/architecture.md#bootstrap)):
    1. A generic class as a `Serializer` or a `Deserializer`, which the classes between are. Now the generated code calls its methods without their instances, and the IR does not link.
    2. The classes between and the new interfaces, with std:json, std:args and the tests on them. The `deserialize` of now stays for llit, beside the new one under another name. A new seed.
    3. llit on the new interfaces, and `deserialize` the new one, the other name still beside it. A new seed.
    4. The other name removed.
  - To settle with it: the form of `Failure`; and how llit reads a map of other keys, which is a list of lists there.
  - The items below are written of the interfaces as they are now, and are settled anew with it.
- **`defaults` of a struct that is not Serializable.** `defaults<T>()` asks of `T` only that it is a struct. Now it asks that it is Serializable too ([fields and defaults](../reference/std-data.md#fields-and-defaults)), as `field_shapes<T>()` does, which gives the fields as they are written and read: `Options does not satisfy Serializable: $.on_fail is of type () -> void, which is not data`.
  - Why: a default is no matter of how the type is written, and a struct of options that holds a function, as a callback, has defaults to show as any has.
  - To settle with it: what bounds a type parameter given to it, as `Serializable` does now; and whether it stays in std:serialize.
- **The fields of a `RECORD` Shape.** The [`Shape`](../reference/std-data.md#fields-and-defaults) of a class, a struct or an anonymous struct gives the shapes of its fields too. Now it gives the type's name alone, so that code that holds the FieldShapes of a `Member`, of a `user: User` and a `team: Team`, reaches the fields of neither, unless it writes `field_shapes<User>()` itself, which no anonymous struct has.
  - Why: generic code works on the fields of the fields too, as to list the columns of a join of two tables, or the options of a struct that another holds.
  - To settle with it: where a type that holds itself ends, as at a function that gives them when it is called.
- **Dates and times.** A `LocalDateTime` and a `UTCDateTime` are written by a `Serializer`'s `write_datetime(seconds: Float, offset: Int)`, the time as `time` gives it and the seconds that its calendar is ahead of UTC, 0 for a `UTCDateTime`, and read by a `Deserializer`'s `read_datetime()`, which gives both, as a `Binary` is by methods of its own. Now each converts itself to its text ([a type's own conversion](../reference/std-data.md#a-types-own-conversion)), which a format cannot tell from a `String`.
  - One method serves both, as both are a time that passes, in the calendars of two offsets. A format without calendars leaves the offset out, and gives 0 for it.
  - std:json and std:args write and read the ISO 8601 text, as now. For a union, each is of `Kind.TEXT` still.
  - Why: a format that has dates of its own, as TOML or the column of a database, writes one as such.
  - To settle with it: whether a `LocalDateTime` read keeps the offset given or takes that of local time then, as its `parse` does.

- **The members of an enum** given to a `Deserializer`'s `read_member`, after the enum's name, as their names in the order declared.
  - Why: a format can then say which names it takes, as a usage message of std:args or an error of std:json.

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

- A method of arrays of promises, beside `awaited`, that waits for every promise, rejected ones too (see [the reference](../reference/std.md#stdasync)).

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

### Playground

A page of the site where code is edited and run in the browser.

1. At first, a server compiles and runs the code and returns its output, as the Go and Rust playgrounds do. It needs no wasm, and every feature works, but the code runs in a sandbox: a container without network, with limits on time and memory.
2. Later, the server compiles to [WebAssembly](runtime.md#platforms) and the browser runs it, so that the server runs no code it is given.

- Not adopted: the compiler in the browser too. It would need LLVM there, tens of megabytes, or a backend of its own that writes wasm.

### LLVM in process

[The compiler's LLVM](../internals/architecture.md#the-compilers-llvm) builds a program for the host on macOS, Linux with glibc or musl and Windows without clang, and `make llvm` builds it with the LLVM of [llvm-prebuilt](https://github.com/lerta-lang/llvm-prebuilt). Not adopted:

- A macOS build without Xcode's Command Line Tools. Apple's license does not allow the SDK, which the link needs, to be shipped, and `-framework` needs its frameworks; moving `dsymutil` and `lipo` into the library would not spare the tools, which almost every developer has, as `git` needs them.
- A Linux build with glibc that needs no package. compiler-rt could take the place of GCC's files, but the link would still need glibc's start files and `libc_nonshared.a`, whose copies match only the glibc they came from, as a trial showed; the C library's development files stay needed, as they are for compiling C files.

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

- Whether an error that rejects `awaited` of [std:async](../reference/std.md#stdasync) cancels the other promises, and is settled once they have ended, as `race` and `timeout` are. Now it leaves them going on.
- The name `settled_within`, which `timeout` of std:async is defined by, and which a module that imports it sees on its arrays of promises.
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
- How to hold type information for separate compilation (interface files).

### Tools

- Whether `lerta run` runs the program with LLVM's JIT, and `lerta repl`. The JIT would save each run's link, but each run would load LLVM, which takes a time of its own.
- The formatter's settings in the [manifest](#manifest), such as the line length.
- The name of the file of hashes beside the manifest (see [fetching](#fetching)).
