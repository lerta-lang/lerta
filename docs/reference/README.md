# Language reference

This reference documents only implemented behavior. The planned design of what is not implemented yet is in [the roadmap](../roadmap/README.md).

| Page | Topic |
|---|---|
| [Syntax](syntax.md) | Lexical rules, indentation, brackets, declarations, assignment, statements, calls, how types are written, operators and keywords |
| [Types](types.md) | Type names, the builtin types and their operations, optional values, unions, enums, anonymous structs and tuples |
| [Collections](collections.md) | Arrays, maps, sets, `Iter` and `Promise` |
| [Control flow](control-flow.md) | Blocks, `if`, `while`, `then`/`else`, `for`, ranges, comprehensions and `case` |
| [Functions](functions.md) | Functions, their parameters, top-level values, function values and literals, functions that yield or await, cancellation, signals, generic functions and C functions |
| [Objects](objects.md) | Classes and structs (members, construction, mutability, reference counting, equality and operators), `deinit`, `extend` and interfaces |
| [Errors](errors.md) | Exceptions, panics, discarded values, unused names, unreachable code and cycles |
| [Builtins](builtins.md) | Builtin functions, the builtin interfaces, `INT_MIN` and `INT_MAX`, and the methods of the builtin types |
| [Modules](modules.md) | Imports, exports, top-level code and import cycles |
| [Standard modules](std.md) | The `std:` modules, and those of arguments, tasks, HTML, math, random numbers, text scanning and time |
| [Standard modules for data](std-data.md) | JSON, std:serialize and std:enums |
| [Standard modules for input and output](std-io.md) | Files, streams, paths and processes |
| [Standard modules for the network](std-net.md) | TCP, UDP, TLS, HTTP and URLs |
| [Compiler](compiler.md) | `--version`, the commands (`build`, `run`, `fmt`, `lsp` and the dumps), the cache and diagnostics |
| [fmt](fmt.md) | What `lerta fmt` checks and rewrites |
| [Style](style.md) | Coding conventions for Lerta code |
