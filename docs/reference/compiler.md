# Compiler

- `lerta` is `bin/lerta`, which `make` builds (see [Getting started](../../README.md#getting-started)).
- It carries its [version](#--version) in it, and reads the standard modules and the runtime's sources from `lib/lerta` beside the directory of its executable, where a release holds them and `make` copies them (see [the compiler's files](../internals/architecture.md#the-compilers-files)).
- It is built with `-O`, without the [memory checks](#memory-checks).

## Tools

The releases run on Linux with glibc 2.28 or newer (RHEL 8, Debian 10 and Ubuntu 20.04 have it), on Linux with musl 1.2.6 or newer (Alpine 3.25 has it), on macOS 11 or newer, and on Windows 10 or newer.

`build` and `run` compile and link with the compiler's own LLVM, which the releases hold in `lib/lerta` beside `bin/lerta`, but that for `linux-i386`, and need on the host:

| Host | Needs |
|---|---|
| Linux | The C library's development files, and GCC's library: `libc6-dev` and `libgcc-<version>-dev` on Debian and Ubuntu |
| Linux with musl | Nothing more: `lib/lerta` holds musl's headers and libraries, which a program links with statically, without PIE, so that it runs on any Linux (but see [`--dynamic`](#--dynamic)) |
| macOS | Xcode's Command Line Tools (`xcode-select --install`) or Xcode, which have the SDK |
| Windows | Nothing more: the release holds mingw-w64's libraries too |

Otherwise, they have `clang` on the `PATH` compile and link: with [`--clang`](#--clang); without the compiler's LLVM, as with the release for `linux-i386`; for another target; or with `LERTA_SANITIZE` (see [CONTRIBUTING.md](../../CONTRIBUTING.md#sanitizers-and-fuzzing)). They then need what clang needs on the host:

| Host | Needs |
|---|---|
| Linux | `clang` (LLVM 15 or newer); GNU ld, with LLVM's plugin for `-O`; and the C library's development files, glibc's or musl's |
| macOS | Xcode's Command Line Tools or Xcode, which have `clang`, the linker and the SDK |
| Windows | A clang for Windows, mingw-w64 and lld, which [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) has all of |

A build for another target needs more (see [`--target`](#--target-target)).

## Arguments

- They are read by [std:args](std.md#stdargs): `lerta -h` lists the commands and `--version`, and `lerta <command> -h` prints the usage of the command, with what each option does.
- Arguments that do not fit a command's usage print `lerta: ` and what does not fit, then the usage, to stderr, and exit with code 2.
- An argument that starts with `-` is taken as an option, but for `-` alone, a source, and the value of an option that takes one, as `-o`, `--target` and `--linker-flag`, which is the next argument whatever it starts with, or what follows `=` after a long option, as `--target=linux-amd64`. An option given twice is an error, but for `--linker-flag` and `-k`.
- A path that starts with `-` is written as `./-name.lerta`.
- A `<source>`, in every command that takes one, is a file, or a standard module as `std:<name>`, such as `std:io`, read from the compiler's files.
  - An unknown one prints `unknown standard module 'std:<name>'` and exits with code 1.
  - A source that is not a file prints `'<source>' is not a file` and exits with code 1.
  - A file of `std/` given by its path is an ordinary module, which imports the carried `std:builtins` as any other does.
  - `std/process.lerta` builds, while `std/builtins.lerta` fails, as the extends of the files it exports from repeat those of the carried `std:builtins`.
- A `<source>` may also be `-`, standard input, which is read to its end first.
  - Diagnostics name it `<stdin>`, and a trace names it so too.
  - Its imports of files are relative to the current directory.
  - Not valid UTF-8, it prints `<stdin> is not valid UTF-8` and exits with code 1.
  - What `run` runs reads its standard input after it.

## `--version`

```
lerta --version
```

- Prints `lerta <version>`, the version being the one line of the repository's `VERSION` when the compiler was built: three numbers, and perhaps a suffix after `-`, as `lerta 0.0.0` or `lerta 0.2.0-dev`.
- It is written where a command is, and takes no argument, as a command that takes none.

## Commands

| Command | Does |
|---|---|
| [`build`](#build) | Builds an executable. |
| [`run`](#run) | Builds and runs a program. |
| [`test`](#test) | Builds and runs the test files. |
| [`fmt`](#fmt) | Checks or fixes the [style](style.md). |
| [`lsp`](#lsp) | Runs a language server. |
| [`cflags`](#cflags) | Prints the flag that finds the runtime's header. |
| [`clean`](#clean) | Empties the [cache](#cache). |
| [`add`](#add) | Adds a package to the manifest. |
| [`update`](#update) | Raises the versions of the packages within their majors. |
| [`license`](#license) | Prints the license notices that go with an executable. |
| [`dump-tokens`, `dump-ast`, `dump-checked`, `dump-core`, `dump-llvm`](#dumps) | Print what the compiler makes of a source. |
| [`verify`](#verify) | Check the Core of each function of a source against the facts that the compiler relies on. |

### build

```
lerta build <source> [<file>...] [-o <output>] [-O] [--memory-checks] [--werror] [--no-trace]
            [--source-lines] [--eager-nan-checks] [--panic-on-assert] [--target <target>]
            [--linker-flag <flag>...] [--clang] [--dynamic]
```

Builds an executable.

Usage errors:

- an unknown or repeated option, or an option without its value;
- a missing source;
- a file after the source of another kind than [below](#linked-files);
- without `-o`, a source whose name does not end with `.lerta`, as `std:<name>` and `-` do not.

| Option | Effect |
|---|---|
| [`-o <output>`](#-o-output), `--output` | Names the executable. |
| [`-O`](#-o), `--optimize` | Optimizes, with ThinLTO. |
| [`--memory-checks`](#--memory-checks) | Keeps the memory checks with `-O`. |
| [`--werror`](#--werror) | Makes a warning stop the build. |
| [`--no-trace`](#--no-trace) | Leaves out the trace of an uncaught exception. |
| [`--source-lines`](#--source-lines) | Adds debug information of source positions. |
| [`--eager-nan-checks`](#--eager-nan-checks) | Checks each float operation for NaN. |
| [`--panic-on-assert`](#--panic-on-assert) | Panics where an assert fails or `unreachable()` is called, rather than throw. |
| [`--target <target>`](#--target-target) | Builds for another target. |
| [`--linker-flag <flag>`](#--linker-flag-flag) | Passes a flag to the linker. |
| [`--clang`](#--clang) | Compiles and links with clang, not the compiler's LLVM. |
| [`--dynamic`](#--dynamic) | Links with the C library's shared library on Linux with musl. |

#### Linked files

- The `<file>`s after the source are files that clang, or [the compiler's LLVM](../internals/architecture.md#the-compilers-llvm) with lld, compiles as clang does and links with the program as it is given them, such as those that define the C functions of the program's own [externs](functions.md#c-functions):

| Kind | Extensions |
|---|---|
| C | `.c` |
| Objective-C, for macOS | `.m` |
| LLVM IR | `.ll` |
| Objects | `.o`, `.obj` |
| Archives | `.a`, `.lib` |

- The compiler's LLVM reads surely only the IR of its own LLVM, and Xcode's clang writes attributes of Apple's own: a `.ll` file that clang writes, or an object of bitcode that `clang -flto` writes, links with [`--clang`](#--clang). Where the compiler's LLVM stops on one, as on arm64 Macs, the build fails with a message that tells of `--clang`.
- With `-O`, `.c`, `.m` and `.ll` files are compiled with `-O2 -flto=thin` as the program is. Objects and archives built without it link too.
- `.c` and `.m` files are compiled with the flag that [`cflags`](#cflags) prints, so that they may include `lerta.h`.
- The [manifest of a package](modules.md#packages) adds the files and flags of its package to every build of a program that it reaches.
- Each `.c`, `.m` and `.ll` file is compiled into an object kept in the [cache](#cache), which a later build links instead while neither the file nor a header that it includes has changed.
- `.m` files are compiled without ARC, as with clang given no `-fobjc-arc`. The frameworks they use are linked with [`--linker-flag`](#--linker-flag-flag), as `--linker-flag -framework,AVFoundation`.
- While a program that links Apple's frameworks, which load CoreFoundation, or loads one later, waits, as in a `sleep`, the main thread's run loop runs, so that blocks on the main dispatch queue, timers, delegates and notifications reach it, on the main thread. The program still ends when its own work does, whatever the run loop has left.
- A `.m` file for a target other than macOS is not compiled: the build prints `'<file>' is Objective-C, which links only for macOS` and exits with code 1.

#### `-o <output>`

- Names the executable.
- Without it, the executable is the source's name without `.lerta`, in the current directory, as `go build` names it: `lerta build examples/hello.lerta` writes `hello`, or `hello.exe` for a Windows target.
- An output that is a module of the program or one of the linked files, by whatever path, is not written: the build prints `the output '<output>' is an input of the build` and exits with code 1.

#### `-O`

- Optimizes, including across the modules and the runtime (link-time optimization, ThinLTO), each module on a thread of its own.
- The linker keeps what it has optimized in [the cache](#cache), so that a build optimizes again only the modules that have changed, and those that inline from them.
- A `.c`, `.m` or `.ll` file linked with the program is optimized as a module is, from its object in the cache (see [linked files](#linked-files)).
- The link drops the code and the data that nothing reaches (`-dead_strip` on macOS, `--gc-sections` elsewhere).

#### Memory checks

Without `-O`, or with `--memory-checks`, the program checks its memory.

- **Use after drop.** The use of an object after it is dropped stops the program.
- **Unreachable objects.** When the program ends, the objects that nothing in use holds, as those of a cycle and what they hold, are reported to stderr:

  ```
  leak: <n> unreachable object(s): <type> (<count>), ...
  ```

  They are counted by type, in the order the first of each was made:

  | Type | Objects |
  |---|---|
  | `<name>` | a class's or a struct's |
  | `box of <type>` | a value held as a union's |
  | `var` | a captured `var` |
  | `<function>.<anonymous>` | a function literal's closure |
  | `Array`, `Map`, `Map cursor`, `Promise`, `Iter`, `String or Binary`, `weak box` | the builtin ones |

- **Objects left alive.** When the program ends by finishing its top-level code, what else is left alive, as a function that awaits a promise that is never settled, is reported after them as `leak: <n> object(s)`.
- Through `exit`, what is in use is not released, so only the objects that nothing in use holds are reported.
- An exit through an uncaught throw is not checked, since it ends the program in the middle of its work.
- A program that reports a leak ends with exit code 23, in place of its own, so that a leak fails it as any error does. One built with `-O` alone, which does not check, keeps its own.

#### `--memory-checks`

- Keeps the [memory checks](#memory-checks) of a build without `-O` in a build with it.
- Without `-O`, it changes nothing.

#### `--werror`

- Makes a warning stop the build, as an error does: the warnings are printed, and the exit code is 1.
- The bootstrap builds the compiler so (see [internals](../internals/architecture.md#bootstrap)).

#### `--no-trace`

- Leaves out the trace that an uncaught exception prints (see [errors](errors.md#exceptions)), and with it the names of the functions and the files and the positions that the trace tells, which the program would otherwise hold.
- The symbols of the executable still name the functions.

#### `--source-lines`

- Gives the program debug information of where its code comes from in the source: the file, the line and the column of each statement and expression.
  - It is for a debugger and for the backtrace of a panic or a crash, as `f at main.lerta:3:3`.
  - It holds no names of locals nor their values.
- A file is named by its absolute path, which a debugger may show as a directory and a name, and a standard module `std:<name>` as `<name>` in the directory `std:`, which a debugger may show as `<name>` or `std:/<name>`.

| System | Where the information goes |
|---|---|
| macOS | `<output>.dSYM` beside the program, which `dsymutil` makes, as the objects that the program would read it from are removed. |
| Linux | The program itself. |
| Windows | The program itself, for gdb or lldb to read. WinDbg and Visual Studio read a PDB instead, which is not made. |

- It is off by default, and changes nothing else of the program.

#### `--eager-nan-checks`

- Has each operation of `Float`s and `Float32`s check its result for NaN where it is, so that `not a number` is thrown by the operation that makes the NaN, before anything else runs, rather than where the NaN is observed (see [where NaN is checked](types.md#where-nan-is-checked)). A NaN that is never observed throws too.
- The program is slower, as it checks more.
- It is there for finding where a NaN comes from. Without it, a `not a number` that a check throws and nothing catches ends the program with a hint at it after its trace.

#### `--panic-on-assert`

- Has a failed [`assert`](errors.md#assert), and a call of [`unreachable()`](errors.md#unreachable), panic with its message where it is, rather than throw an `AssertionError`, even where a `catch` would take it (see [panics](errors.md#panics)).
- It is there for a debugger or a core dump. Why: an exception leaves each frame as it goes, so neither sees the frames where it was thrown; and a breakpoint on the throw stops at the exceptions that are caught too.

#### `--target <target>`

- Has clang build the executable for that target. Without it, the executable is for the host. The host's own triple, as `clang -print-target-triple` prints it, counts as no target, so that the build shares the runtime of a build without one; a short name never does, since its triple may differ from the host's, as in the minimum macOS version or the C library.
- The target is a short name, `<system>-<architecture>`, or else a triple, such as `i686-linux-gnu`, which clang takes as it is:

| Short name | Triple |
|---|---|
| `linux-i386` | `i686-linux-gnu` |
| `linux-amd64` | `x86_64-linux-gnu` |
| `linux-arm64` | `aarch64-linux-gnu` |
| `linux-musl-amd64` | `x86_64-linux-musl` |
| `linux-musl-arm64` | `aarch64-linux-musl` |
| `linux-armhf` | `arm-linux-gnueabihf`: ARMv6 with VFP, which runs on ARMv7 too |
| `macos-amd64` | `x86_64-apple-macos` |
| `macos-arm64` | `arm64-apple-macos` |
| `windows-i386` | `i686-w64-mingw32` |
| `windows-amd64` | `x86_64-w64-mingw32` |
| `windows-arm64` | `aarch64-w64-mingw32` |

- `macos-universal`, a short name with no triple of its own, builds the executable for both `macos-arm64` and `macos-amd64`, and has `lipo`, which Apple's tools have, join them into one. With `--source-lines`, its dSYM bundle holds both too.
- A Windows target (`*-w64-mingw32`, or `*-w64-windows-gnu` as llvm-mingw names it) needs mingw-w64, and lld, which links it.
- The runtime is built for these targets:

| System | Triples |
|---|---|
| Linux, with glibc or musl | `*-linux`, `*-linux-gnu*`, `*-linux-musl*` |
| macOS | `*-darwin*`, `*-macos*` |
| Windows | `*-w64-mingw32`, `*-w64-windows-gnu` |

- Another, such as `x86_64-unknown-freebsd` or `aarch64-linux-android`, is reported as `not a target that the runtime is built for: <triple>`, and the build exits with code 1.
- This tells only the system; what else a target lacks, such as its C library's headers, clang reports.

#### `--linker-flag <flag>`

- Passes the flag to the linker, as clang's `-Wl,<flag>` does, so that a comma splits it into arguments: `--linker-flag -framework,AVFoundation` passes `-framework` and `AVFoundation`.
- It may be given more than once; the flags go to the linker in the order given, after the program, the runtime and the [linked files](#linked-files), before the libraries.
- What a flag means is the linker's own (see [ThinLTO](#thinlto)).

#### `--clang`

- Has `clang` on the `PATH` compile and link, rather than [the compiler's LLVM](../internals/architecture.md#the-compilers-llvm); the build then needs what clang needs on the host (see [Tools](#tools)).
- So a `.ll` file that this clang writes links (see [linked files](#linked-files)).

#### `--dynamic`

- Has the compiler's LLVM link the program with musl's `libc.so`, rather than statically, on Linux with musl, where the program then needs musl to run. Elsewhere, and through clang, a program links with the C library's shared library anyway, and the option changes nothing.
- Why: a static program there cannot load a library, as the compiler loads its LLVM, which is built with it.

#### Temporary files

- The build leaves no other file but [the cache](#cache).
- It writes the LLVM IR of each module to a temporary directory, which clang compiles, all modules at once, and links.
- It removes the directory after clang has built the executable, or failed to.
- An error while the directory is there removes it too: a file that cannot be written, or a program that cannot be started, clang or the one that `run` runs.

### run

```
lerta run <source> [<file>...] [-O] [--memory-checks] [--werror] [--no-trace] [--source-lines]
          [--eager-nan-checks] [--panic-on-assert] [--linker-flag <flag>...] [--clang] [-- <arg>...]
```

- It is provisional, until it runs the program directly with JIT (see [the roadmap](../roadmap/programs.md#tools)).
- It builds the program as [`build`](#build) does, from the same source, files and options, in the temporary directory, for the host, into an executable named after the source's file name without `.lerta`, or `program` for `-`, which [`program`](std-io.md#stdprocess) gives.
- It runs it in the current directory, with the arguments after `--`, which go to the program as they are, even those that look like options. The program shares the standard streams.
- It then removes the directory, as `build` does.
- It exits with the program's exit code, or, if a signal ended it, 128 plus the signal number (see `run` in [std:process](std-io.md#stdprocess)). An exit code outside 0 to 255, as the NTSTATUS of a Windows program that crashes, becomes 255.
- Usage errors: those of `build`, and `-o` and `--target`, which it does not take.
- A compile error or a failure of clang is reported as by `build`, and nothing runs.

### test

```
lerta test [<path>...] [--optimize off|on|both] [-O] [-j <jobs>] [--retry <count>] [-k <text>...]
           [--timeout <seconds>]
           [--memory-checks] [--werror] [--no-trace] [--source-lines] [--eager-nan-checks]
           [--panic-on-assert] [--linker-flag <flag>...] [--clang]
```

- It runs the test files, programs of [std:test](std.md#stdtest): those of the paths, a directory giving the files under it whose names end in `.test.lerta`, at any depth but in the directories whose names start with `.`, as `.git`, and a file itself, which fails as one that does not build if it names none. Without a path, the current directory is taken. A file found twice runs once.
- It builds each file as [`build`](#build) does, for the host, with the options of `build` that it takes, and runs it in an empty temporary directory of its own, which it then removes, with an empty standard input. A file passes if it builds and its run exits with 0, as one that adds no test does, which may test by other means.
  - `--optimize` builds without optimization (`off`, the default), with it (`on`, which `-O` stands for), or both ways (`both`), each file then running twice.
  - The first file of each way runs alone, so that the others find its runtime in the [cache](#cache); the others then run as many at once as `-j` says, by default the number of CPUs that [`cpu_count`](std-io.md#stdprocess) gives.
- It writes a line for each file as it ends, `ok` or `FAIL` and the time it took, followed by what its build and its run wrote, indented, such as warnings and what a test that failed reported; ` (-O)` follows the path of a file built optimized. Where stdout [is colored](std-io.md#stdout-and-stderr), `ok` is bold green, `FAIL` bold red, `flaky` bold yellow and the time gray, and the builds are given `FORCE_COLOR`, and the runs `LERTA_TEST_COLOR` (see [std:test](std.md#stdtest)), so that what they report is colored too. A run that writes what is not valid UTF-8 fails.
- std:test tells it the start and the end of each test, as the environment variable `LERTA_TEST_EVENTS` asks, on lines of the test file's output, after the byte 0x1E and `lerta-test `, that it does not show. std:test removes it, and `LERTA_TEST_FILTER`, from its environment, so that a program that a test runs, of std:test too, runs as if alone.
- `--timeout` fails a file whose run takes longer than the seconds, by default 60, cancelling it, and tells the test that was running; `0` sets no limit. A run that ends within a test, as by `exit 0`, which leaves its end untold and the tests after it not run, fails, its output followed by `ended in` and the name of that test. Cancelled itself, as by Ctrl-C, it writes the tests that std:test had told the start of and not the end, with the seconds each has run.
- A file that fails runs again alone after the others, up to `--retry` times, by default once. Each run is written again, as `FAIL`, or as `flaky` once it passes, which counts as passed.
- `-k` runs only the tests whose names, with their groups', hold the text, or one of the texts if it is given more than once. It goes to std:test as the environment variable `LERTA_TEST_FILTER`, a text a line, so that a text that holds a line end is taken as two. Without `-k`, the test files are not given that variable, even where `lerta test` is. `-O` given as the value of an option, as `-k -O`, is that value.
- It ends with the numbers of the files passed, failed and flaky, and the time, and exits with 1 if any failed, or else with 0.

#### Test setup

A file `test.llit`, of [llit](../internals/llit.md), names programs to run before and after the test files under its directory, those whose nearest `test.llit`, from their directory up to the root of the file system, it is. It is apart from [packages](modules.md#packages): it changes no module's package.

```
setup: 'setup.lerta'
teardown: 'teardown.lerta'
```

- `setup` and `teardown`, each optional, are the paths of programs from its directory, which `lerta test` builds and runs there, the setup before any test file runs, and the teardown after all have ended, whether they passed or not, as when cancelled. Each `test.llit` is set up once, however many of its files run.
- A setup that fails, or a `test.llit` that cannot be read, is reported, as `FAIL` and what it wrote, and no test file runs, nor is the summary written; the teardowns of those set up still run, that of the setup that failed included, as it may have left what its teardown removes. A teardown that fails is reported too, and fails the run. What a program that passes wrote is not shown.
- An empty directory is made for each `test.llit` that names a program, and removed after its teardown. The programs and its test files are given its path as `LERTA_TEST_SETUP_DIR`, and the test files run with its `bin` first on `PATH`, so that a setup that builds commands there has them found by name. The programs are also given this compiler's path as `LERTA_COMPILER`, to build such commands with.

### fmt

```
lerta fmt [--fix] <path>...
```

Checks that each file is in the [style](style.md). What of the style it does not apply yet, and its known faults, are in [the roadmap](../roadmap/programs.md#tools).

What it checks and rewrites is in [fmt](fmt.md).

### lsp

```
lerta lsp
```

A language server, of the [Language Server Protocol](https://microsoft.github.io/language-server-protocol/), over stdin and stdout, for an editor to start. It takes no arguments.

| Method | Answer |
|---|---|
| `textDocument/didOpen`, `didChange`, `didClose` | [Diagnostics](#diagnostics-of-documents) |
| `textDocument/formatting` | [Formatting](#formatting) |
| `textDocument/hover` | [Hover](#hover-and-definition) |
| `textDocument/definition` | [Definition](#hover-and-definition) |
| `textDocument/references` | [References](#references) |
| `textDocument/completion` | [Completion](#completion) |

#### Documents

- It takes a document's whole text on each change (`TextDocumentSyncKind.Full`).
- It reads the open documents' texts in place of their files, for each program that holds them.
- A document of a URI that is not `file:` is left alone.
- A package's [manifest](modules.md#packages), `package.llit`, is read as its text too, but is checked as no program: when it is opened, changed or closed, every open document is checked again, as it may change their packages.
- One that is no file yet is formatted, but not checked.

#### Positions

- In UTF-32 units, code points, as diagnostics count columns, if the client says it takes them (`general.positionEncodings`).
- In UTF-16 units otherwise.

#### Diagnostics of documents

- When a document is opened or changed, it checks the program whose entry module is that document, as `lerta build` does but without generating code.
- It publishes the errors and warnings of each file of the program, the standard modules left out, as `lerta build` gives them, warnings once there are no errors.
- A diagnostic's range is the one position of its message.
- Each module is checked with its statements that parse, in blocks too, so that a program is checked while it is being written. A file whose statements do not all parse has only its parse errors.
- It checks again the open documents whose programs hold the document. It does so too when a document is closed, then from its file.
- A file's diagnostics are those of all the open documents' programs that hold it. One that none finds any in is published empty.

#### Formatting

- `textDocument/formatting` gives the document as `lerta fmt --fix` would write it, as one edit of the whole text.
- None if it is in the style already, and `null` if it does not parse.

#### Hover and definition

- `textDocument/hover` gives the types of the name at the position, as `name: Type` in a block of Lerta, one line for each type it has: in a generic function or class, the one at its definition, in which a type parameter stands for itself, then those in its instances.
  - A union is written by the name of an alias of it that the module declares or imports, also within a type, as `Shape?[]`: its own before an imported one, and the first declared or imported among each. The name of an alias itself is given what it names, as `Shape: A | B`.
  - Below them, the [doc comments](syntax.md#doc-comments) of the name's declaration, in a standard module too.
  - A name of an import has no type, and so only its doc comments.
- `textDocument/definition` gives where it is declared:
  - a local, a parameter, a top-level value, a function, an import;
  - a class, struct or enum member, a field or a method, own or of an extend;
  - the class, struct, interface, enum or alias that a type name names, as in an annotation or the enum of `Color.RED`.
- On a declaration's own name, it gives that name, if a name of its module leads to it or other modules may name it (see [References](#references)), so that a client such as VS Code shows its references instead.
- They answer from the last check of the document's program, or of an open document's program that holds it, as far as it was checked.
- They give nothing for a name that the checker gave no type, as a builtin type's name or a type parameter, but hover gives the doc comments of an import's name. Definition gives nothing for a declaration in a standard module.

#### References

- `textDocument/references` gives the names that lead to the declaration that the name at the position leads to, as `textDocument/definition` finds it, or is, and the declaration too if `context.includeDeclaration` is true.
- It looks in the programs of the open documents, and, for a declaration that other modules may name, a top-level name that its module exports or a member of a class, struct, interface, enum or extend, in the files of the workspace: those under the folders that the client gives to `initialize` (`workspaceFolders`, or else `rootUri`), but in directories whose names start with `.`. Of those, it checks the programs that hold the files that import the declaration's file, directly or not, by a path or from its package, and write its name, from the texts of the open documents and from the other files.
- A name that leads to the declaration under another name, as one that a module exports under an alias, is found only in a file that writes the declaration's name too.
- It gives nothing for a declaration in a standard module, or one that no name leads to.
- It stops checking programs once it has found 1000 names, and gives the first 1000 by file, line and column.

#### Completion

`textDocument/completion` gives what may be written where a name is being written, the name under the cursor replaced.

| Where | Items |
|---|---|
| After `.` or `@` | The members of the value's type, without nil after `?.`: its fields, its methods and those of the extends in effect there, and the builtin methods and properties of its kind. |
| | The exports of a module imported as a name. |
| | The members of an enum and its `parse`. |
| Elsewhere | The locals that the code there sees, the innermost of a name; the module's names and those it imports, as declared; std:builtins' exports; the keywords. Top-level code sees only the top-level values it has declared. |

- Each item has its kind and, where it is known, its type.
- It checks the program with the cursor's name replaced by one of its own, and takes what the checker found where it met that name.
- So it gives nothing where the checker does not meet it: in a comment, a string or a type, and after an error earlier in the same function's body.
- In a generic body, which is checked at its definition first, a type parameter's members are those that its bound gives.
- Not offered yet: the methods of extends of interfaces, and an enum's member written alone where the enum is expected.

#### Other messages

| Message | Answer |
|---|---|
| A request of another method | The error `MethodNotFound` |
| A request whose params are not of the method's shape | `InvalidParams`, with what `decode_json` found |
| A message that is not JSON | A parse error |
| A bug of the server | `InternalError`, its message on stderr |
| Another notification | Ignored |
| A header without a length | Ends the server with status 1, as the next message cannot be found |
| `exit` | Ends the server with 0 after `shutdown`, and with 1 otherwise |

### cflags

```
lerta cflags
```

- Prints `-I<dir>`, the flag that has clang find `lerta.h`, the runtime's header, which declares what C files linked with a program may use, as `LertaString`: `clang -c $(lerta cflags) file.c`.
- `<dir>` is an absolute path, which is split by the shell where it holds a space.
- `<dir>` is `include` in the compiler's files, `lib/lerta` beside the directory of its executable or `$LERTA_HOME`, which holds the header alone (see [the compiler's files](../internals/architecture.md#the-compilers-files)): the header of the compiler installed there, which another version replaces in place.
- A home whose `include` lacks the header is reported as by a build.
- It takes no arguments.
- A failure to find the directory, as without `HOME`, is reported as by a build.

### clean

```
lerta clean
```

- Removes what builds keep in the [cache](#cache), in the directory that a build would take, of this compiler or an earlier one:
  - each entry whose name starts with `runtime-`: the compiled runtimes and their staging directories;
  - each entry whose name starts with `include-`: the runtime's headers that earlier compilers kept;
  - `thinlto`, and each entry whose name starts with `thinlto-devirt-`: the linker's ThinLTO caches.
- It leaves `packages/`, whose trees are fetched again only through the network.
- It prints `removed <path>` for each, in the order of their names, but for one that a build renames or removes meanwhile, as it does with its staging directory.
- It leaves anything else that the directory holds, as one that `$LERTA_CACHE_DIR` names may hold more.
- Without the directory, it removes nothing and makes none.
- The next build compiles the runtime again. A build that runs meanwhile may fail, as what it links goes.
- It takes no arguments.
- A failure to find the directory, as without `HOME`, is reported as by a build.

### add

```
lerta add <URL>[@<version>] [<alias>]
```

- Adds a dependency on the package of the URL to the [manifest](modules.md#packages) of the package of the current directory, by the alias, or by the last part of the URL in lower case, with `_` for `-` and `.`, and fetches it as a build does, writing [`package.lock`](modules.md#versions).
- The URL may be given with `https://`, as a browser shows it, which it writes without.
- Without a version, it writes the newest tag of the repository; of a package that the program takes already, through another, the newest of the greatest major that it takes, so that the program holds one major of it, with a note of a newer major.
- It writes the dependency as the last line of the manifest's `dependencies:`, or in a new block of it at the end, and leaves the rest as written. A block written in brackets is refused, as no line can be added to it.
- It prints the versions that change, as `github.com/foo/router 2.1.0 -> 2.3.0`, those added, `github.com/foo/router 2.1.0`, and those no longer taken, `github.com/foo/router 2.1.0 removed`, and a note that names the packages reached that link C files or flags, which the compiler does not check.

| Error | Cause |
|---|---|
| `no package.llit here or above` | The current directory is in no package. |
| `'<text>' is not <URL>[@<version>]` | The argument. |
| `github.com/foo/router has no tag v9.0.0` | The version given has no tag. |
| `package.llit names 'router' already` | The alias is taken. |
| `package.llit names github.com/foo/router already: raise it by lerta update router` | The manifest names the package already, without a version given, or of the major given. |
| `github.com/foo/router has no tag v<major>.<minor>.<patch>` | The repository has no tag of a version, or none of the major taken. |
| `'Bad-Name' is not a name` | The alias given. |
| `'http.server' is not a name: give the alias, as lerta add <URL> <alias>` | The URL's last part makes no alias. |

### update

```
lerta update [<alias or URL>...]
```

- Raises each dependency by version of the manifest of the package of the current directory, and each package that it [requires](modules.md#packages), or those named, by their aliases or, of those required, their URLs, to the newest tag of its major, and selects and fetches as a build does. The packages that they depend on are left at the versions that their manifests ask for: one is raised by requiring it.
- A URL may be given with `https://`, as with `add`.
- It prints what changes as `add` does, or `nothing to update`.
- `package.llit names no package by version as '<name>'` is an error, and so is `package.llit writes '<name>' otherwise: update it by hand` for an entry not written as below.
- An entry is found as `'<alias>': '<URL>@<version>'`, and an item of `requires` as `'<URL>@<version>'`, in single or double quotes; one written otherwise is refused, to be raised by hand.
- What `add` and `update` wrote is put back where the selection then fails, as for a tree that is no package.

### license

```
lerta license
```

- Prints the license notices that the compiler carries, which go with an executable given to others (see [Cache](#cache)): `LICENSE-MIT`, `LICENSE-APACHE`, `third_party/libuv/LICENSE`, `third_party/libuv/LICENSE-extra`, `third_party/mbedtls/LICENSE` and `third_party/ucd/LICENSE`, in that order, each under a line `== <path> ==`.
- It takes no arguments.

### Dumps

- These commands print what the lexer, the parser, the checker, the lowering to Core and codegen make of the source.
- They are there for debugging the compiler.
- Each takes one argument, the source: more, or an option other than those of `dump-llvm`, is a usage error.

| Command | Prints | Reads imports |
|---|---|---|
| `lerta dump-tokens <source>` | The tokens of one file | No |
| `lerta dump-ast <source>` | The syntax tree of one file | No |
| `lerta dump-checked <source>` | The checked syntax trees of the program | Yes |
| `lerta dump-core <source>` | The Core of the entry module's functions | Yes |
| `lerta dump-llvm <source> [--no-trace] [--panic-on-assert] [--all]` | The LLVM IR of the program | Yes |

#### dump-tokens

- One token per line: `<line>:<column> <spaced|joined> <kind> "<text>"`, where `spaced` means that whitespace or the start of the line precedes it.
- An interpolated string is followed by its parts, indented: `text "<text>"` and `code <column> "<source>"`.
- In the quoted texts, the characters below U+0020, U+007F, `\` and `"` are written as `\xHH`.
- A lexical error is reported as a compile error.

#### dump-ast

- A node is a line `<kind> <line>:<column>`, followed by its other fields, one per line and in the order of their names, indented under it:
  - `<name>: <value>` for a value, written as in `dump-tokens` for a string and `-` for none;
  - `<name>:` followed by the contents on the next lines, indented further, for a node, a group of fields without a kind, or a list.
- The items of a list each follow a `-` line, or are `- <value>` for a value. An empty list is `[]`.
- A group of fields without a kind that has a position writes it as its fields `line` and `column`, before the others.
- A syntax error is reported as a compile error.

#### dump-checked

- Loads and checks the program as `build` does, without generating code.
- For each module that is not a standard module, in the order they are loaded, it prints:
  - a line `module <path>`, with the path as given for the entry module and as diagnostics write it for the others;
  - the module's syntax tree as `dump-ast` prints it, as loaded, with the implicit import of `std:builtins`.
- The header line of each node that the checker gave a type is followed by ` : <type>`, and by ` => <type>` if the node is converted where it is used, such as an `Int` passed as an `Int?`. Types are written as in messages.
- The bodies of generic functions, which are checked only for each use, have no types.
- Not printed: the rest of what the checker works out: the captures of closures, the shared variables, the instances of generic functions and their checked bodies, the exports, the extends and the objects.
- Warnings and errors are reported as by `build`.

#### dump-core

- Loads and checks the program as `build` does, and prints the Core of the entry module's functions that are not generic, and of the methods of its classes, structs and extends, which codegen emits LLVM IR from. A function literal's function is printed under its closure; a closure of the literal within that function, which inlining can make, is printed as the line `function <anonymous>, printed above`.
- Each function is a line `function <name>: <type>`, followed by ` settles` where its body settles the Promise that it returns, or ` yields` where it returns an Iter of what its body yields, then its parameters, if any, `params <name>: <type>, ...`, `@` first for a method, a function literal's `captures <name>: <type>, ...`, a shared var's as `shared <name>: <type>` and a weak one's as `weak <name>: <type>` (`shared weak` for both), `itself <name>: <type>`, the closure of a local function whose return type is written, which sees itself by its name, then its body. A weak literal's body starts by reading the `@` it captures weakly into `(weak @)`, returning if that is nil, and holding the object as `@` for the call.
- A node is a line, followed by its parts, indented under it: an expression is `<kind> <detail>: <type>`, and a block is its statements and then its value, if any. A read of a variable, a field or an item that its consumer borrows rather than owns ends its detail with ` borrowed`, a read that takes over its variable's reference with ` moved`, and a const that holds its value borrowed, or a loop's variable that borrows its items, is `borrowed <name>: <type>`. A block that is one of several parts of a node is under a line that names it, such as `then` or `body`; a function's body is right under the function's lines.
- A statement is a line, followed by its parts: `let <name>: <type>` or `var <name>: <type>` and the value, a var that function literals capture being `var shared <name>: <type>`, and a weak one's name following `weak`; `assign <operator>`, the target and the value; `discard` and the value, which is evaluated for its effects; `while`, the condition and `body`; `for <variable>: <type>`, with `, <index>: <type>` where it names one, what it goes through and `body`. What a `for` goes through is `range ..` or `range ..=`, with `reversed` where it goes backward, and its `start` and `end` lines, and a `step` line where it has one; `sequence`, an array or a Binary; `chars`, a String; or `iter`. An `if` that gives no value has the type `void`, and its `else` line has nothing under it where nothing runs there, of an `if` written in the source or made by the lowering.
- `holds <type>` tests the value's type, of which, with `if`, a cast is made, `fail cast`, of type `never`, throws the CastError of a cast that fails, `unwrap` takes nil out of the value, `await` waits for its Promise, `yield` gives its value as the next item, and `do` is a block as an expression, of the type of its value, or `void`. `throw again` throws a caught exception as it is, with its trace, and `throw assertion` an AssertionError of its String; `intrinsic <name>` is a value that the build decides, such as `optimized`; `inlined <name>` is the body of a method put in place of a call, under its `arguments`, the declarations of `@` and its parameters, and its `body`, or of a function that yields put in place of a loop, whose body each yield runs, under `each <variable>: <type>, <n> times`, or of a function literal, whose `alias <captured> as <variable>` lines tell what of the code around its captures are; and `regex /<pattern>/<flags>` a regex literal. A name in parentheses, such as `(subject)`, is a variable that the lowering makes, and one such as `?3:5` the parser's for `x?.y`; the source names neither.
- `concat` joins the texts of its parts; `array` and `map` make literals of their items and of their `entry` lines; `values` makes an anonymous struct or a tuple of its `value <name>` lines, a tuple's named by their places; `field <place>` reads a tuple's item, `item` an array's, a Binary's or a map's, with its `default`, and `slice ..` or `slice ..=` a range of them, from `start` and up to `end`.
- `lazy` makes an Iter comprehension, `lazy indexed` one that names its index: what it goes through, as a `for`'s, then its `guard`, if any, and its `element`, each a closure. `closure` makes the closure of a function literal, `closure on stack` one that never outlives the call that makes it: its parts are what it captures where it is made, a line `capture <name>: <type>` for a value, of the type read there, `capture cell <name>: <type>` for a shared var's cell, or `capture weak <name>: <type>` for a weak capture, which holds a weak box, and then the literal's function, `function <anonymous>`. `function value <name>` is a function written at the top level, as a value.
- A construction's arguments are each under a line `argument <name>`, in the order they are written. A call says what it calls: `call <name>` of a function, `call instance <name><<types>>` of a generic function's instance, `call method <name>` of a method (or `call method <name><<types>>` of a generic one's instance), `call builtin <name>` of a builtin method, `call extern <symbol>` of a C function, `call serialize <type>`, `call deserialize <type>` and `call parse <type>` of the code made for a type (see std:serialize and std:enums; serialize and deserialize are called only in std's generic functions, whose instances are not printed), and `call value` of a function value; a method's object and a function value are its first part. A field that is narrowed where it is read is `field <name> (<declared type>)`, with the type read after the colon; a builtin property is `property <name>`, and a member of an interface value `interface member <place>`.
- Warnings and errors are reported as by `build`.

#### dump-llvm

- Prints the LLVM IR that `build` has clang compile, before optimization, with the modules as one rather than one each, and of only what the program reaches from its top-level code: a function that nothing calls, and a constant that only such functions use, are left out.
- `--all` keeps them.
- [`--no-trace`](#--no-trace) and [`--panic-on-assert`](#--panic-on-assert) change the IR as they change a build's.
- It names no target, so it is the same for every one. `build` also gives every function the attributes of the target, from [the cached runtime](#cache).
- Warnings and errors are reported as by `build`.

### verify

```
lerta verify <source>
```

- Loads and checks the program as `build` does, makes the Core of each function that `dump-llvm` makes code of, and checks it, once its passes have run, against the facts of the whole program that the compiler relies on (see [internals](../internals/compiler.md#core-verification)).
- It prints nothing where every fact holds. A broken fact, a fault of the compiler, stops it with a panic that names the function and the fact.
- It is there for testing the compiler: `make test` runs it on every source of the tests.
- Warnings and errors are reported as by `build`.

## Cache

- The runtime, with [libuv](../internals/platforms.md#libuv) and [Mbed TLS](../internals/platforms.md#mbed-tls), whose sources are among the compiler's files, is compiled once for each kind of build and kept in a cache. A build only links it, with the system's libraries that they need.
- An executable holds Lerta's runtime and standard modules, libuv, Mbed TLS, and tables made from the Unicode Character Database: given to others, it goes with the notice of whichever of Lerta's licenses its distributor follows, `LICENSE-MIT` or `LICENSE-APACHE`, libuv's, `third_party/libuv/LICENSE` and `third_party/libuv/LICENSE-extra`, Mbed TLS's, `third_party/mbedtls/LICENSE`, and Unicode's, `third_party/ucd/LICENSE`, which [`license`](#license) prints.
- The runtime's directory keeps the object of each standard module that a build compiles too, which a later build of the same module's code links instead of compiling it again (see [Names](#names)). A program's own modules are compiled each time, so that the cache does not grow with each change of them.
- It keeps the object of each `.c`, `.m` and `.ll` file that a build links, too, by the file's path, and that of its contents and of the headers that it includes, but those of the system, which are not counted for the runtime either. A build of other contents replaces it, so that the cache does not grow with each change; a build links copies of its own, which no other build removes.
- An optimized build keeps what ThinLTO optimizes there too.
- It keeps the trees of the [packages fetched](modules.md#versions) in `packages/`, each `<URL>@<version>` beside `<URL>@<version>.tree`, the tree's hash, with each capital letter of the URL written `!` and its small one, as `example.com/!lib@1.0.0` of `example.com/Lib`, so that URLs that differ only in case name trees of their own where the file system ignores case. A tree is fetched beside its place, as `<URL>@<version>.fetching-<process ID>`, and renamed into it whole, so that a fetch cut short leaves no tree, though a fetch killed may leave that directory, which no build removes.

### Where

| System | Directory |
|---|---|
| Any | `$LERTA_CACHE_DIR`, if set |
| Linux, macOS | `$XDG_CACHE_HOME/lerta`, or else `~/.cache/lerta` |
| Windows | `%LOCALAPPDATA%\lerta` |

- An empty variable counts as unset.
- These errors exit with code 1:

| Error | Cause |
|---|---|
| `no cache directory: set HOME or LERTA_CACHE_DIR` | On Linux and macOS, none of the variables is set. |
| `no cache directory: set LOCALAPPDATA or LERTA_CACHE_DIR` | On Windows, neither variable is set. |
| `cannot make the cache directory: <path>` | The directory cannot be made. |

- Other failures of the file system, such as a cache directory that cannot be written, are reported as [std:io](std-io.md#stdio) reports them, as an uncaught error.

### Names

- Each compiled runtime is a directory of its object files, `function_attributes.txt`, `coro_end_signature.txt` and `triple.txt`, and of the objects of standard modules, `module-<hash>.o`, the hash being of the module's LLVM IR, in 16 hex digits as the runtime's.
- It is named so that a person can tell them apart, such as `runtime-debug-arm64-apple-darwin25.6.0-clang17-3F9A2C1D8E4B7065`:
  - the kind: `debug`, or `release` with `-O`, or `release-checked` with `-O --memory-checks`;
  - the target, or without one the host's, as `clang --version` gives it;
  - clang's major version;
  - a hash of 64 bits, in 16 hex digits, of the runtime's sources, libuv's and Mbed TLS's, of clang's flags and Mbed TLS's include directories, of the names of the files it holds and of what `clang --version` prints, since `-flto` objects depend on clang's version.
- The object of a linked file is `c-<slot>-<hash>.o` there, the slot being a hash of the file's real path and of clang's flags, and the hash one of the contents of the file and of its headers, which `c-<slot>.deps` lists, one path a line, the file first. A header that would now be found first by another directory of `-I`, without a listed file changing, is not seen until `lerta clean` removes the object.
- A build by [the compiler's LLVM](../internals/architecture.md#the-compilers-llvm) compiles the runtime with it, which names it as clang of its version, with its own triple, and what that clang's `--version` would print first in the hash.
- A target that holds `/` or `\` would name a path: the build prints `not a target: <target>` and exits with code 1.

### Builds at once

- A build compiles the runtime into a directory beside its place, named after it with `.staging-<process ID>-<name>` added, the name being that of the build's temporary directory.
- It renames that into place, so builds that run at once never see a part of one.
- If clang fails, nothing is left.
- A build killed meanwhile leaves its staging directory. The next build that compiles the same runtime removes it, as it does that of any process that is no longer running.
  - Since it judges that by process IDs, which are those of its own system, a cache must not be shared with builds on another system or in another container, whose staging directories it would take as left.
- If the rename fails other than because another build has put the same runtime there, the build prints `cannot move the compiled runtime into the cache: <path>` and exits with code 1.
- A standard module's object, and a linked file's with its list of headers, is written beside its place, named after it with `.staging-<process ID>-<name>` added, as a runtime's staging directory is, and renamed into place. A build killed meanwhile leaves that file, which only takes space.
- A compiled runtime that has lost some of its files is not compiled again, since a build may be linking with the others: the build prints `the cached runtime <path> is incomplete: remove it` and exits with code 1.

### ThinLTO

- An optimized build has the linker keep what ThinLTO optimizes in `thinlto-devirt-8` in the cache directory, for every target.
- The linker is the one that clang uses by default: ld64 for macOS, lld for Windows, and GNU ld with LLVM's plugin for Linux. A clang that links with lld for Linux fails an optimized build.
- A build by [the compiler's LLVM](../internals/architecture.md#the-compilers-llvm) links with its own lld instead, ld64.lld for macOS and ld.lld for Linux, in the same cache.
- The name carries an option of LLVM's that the build gives the linker, which the linker leaves out of the keys of its entries, so that builds with another value of it share none.

### Removal

- No build removes old runtimes, nor staging directories other than those above, such as one whose process ID another process now has.
- The linker prunes `thinlto-devirt-8` by its own policy only.
- [`lerta clean`](#clean) removes them all, a ThinLTO cache of another name, as `thinlto` of earlier compilers, too.

## Diagnostics

Diagnostics are printed to stderr, one per line:

```
<path>:<line>:<column>: error: <message>
<path>:<line>:<column>: warning: <message>
```

- Lines and columns start at 1, and columns count code points.
- Where stderr [is colored](std-io.md#stdout-and-stderr), the place is in bold, `error:` in bold red and `warning:` in bold yellow.
- If clang fails, its messages are printed as they are, and the exit code is 1.

### Errors

- A compile error stops the build, and the exit code is 1.
- The compiler goes on past an error to find the others, and reports them together, module by module in the order the modules are read, and in source order in each.
- **Syntax errors.** A syntax error ends its top-level statement alone. Parsing goes on from the next top-level line, but for `else`, `catch` and `finally`, which continue the statement. The syntax errors of a module are reported without checking the program.
- **Type errors.** A type error ends the checking of the part of the program it is found in:
  - a top-level statement;
  - a function's or a method's body, a generic one's at its definition;
  - an instance of a generic function;
  - the field initializers of a class or struct.
- What needs a part with an error, such as a call of a function whose return type the body with the error would tell, or a top-level value whose declaration has the error, is not checked, and reports no error of its own.
- An error in what the modules declare, such as their imports, ends the checking.

### Warnings

- A warning does not stop the build, unless [`--werror`](#--werror) is given.
- The warnings are printed before the errors.
- The names never used of the top-level code and the imports are not reported with errors, since the part with an error may use them.
- Those of the standard modules are not reported, since the program cannot act on them. Each standard module builds on its own without warnings.
