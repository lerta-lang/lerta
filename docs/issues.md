# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## The formatter asks for a shorthand after a named argument, which the compiler refuses

`lerta fmt` reports `P(x: 1, y: y)` as `write the name alone (Shorthand)`, but `P(x: 1, y)` is an error, `a positional argument cannot follow a named one`, as the shorthand counts as positional there. Written first, `P(y, x: 1)`, it is taken. To fix: take a shorthand after a named argument as named, or have the rule ask for it only where it is taken.

## A time of no date escapes std:json's and std:args' errors

`datetime_text` in `std/internal/datetimes.lerta` writes a `LocalSeconds` or a `UTCSeconds` through `LocalDateTime.at` or `UTCDateTime.at`, which throw a bare `ValueError` for seconds that have no date. So `encode_json<{ at: UTCSeconds }>({ at: { seconds: 1e300 } })` throws `no date for the time 1e+300`, not a `JSONError` at `$.at`, as a Float that is not finite does. Only a `LocalSeconds` or a `UTCSeconds` built so meets it: `LocalDateTime` and `UTCDateTime` give seconds of a date. To fix: a `WriteFailure` for a value that the format cannot write, which `write_datetime` gives for such seconds.

## A build may remove a linked object that another build is about to link

*Unverified.* `remove_other_objects` in `compiler/linked_cache.lerta` removes a linked file's objects of other contents once it keeps its own. A build that ran at the same time and found one of those in the cache, but has not linked it yet, fails to link: two builds of one C file, one started before and one after a header of it changed. To fix: remove only objects older than some age, or keep the one that a build found by linking a copy of it.

## Fetched packages whose URLs differ only in the case of their paths share a tree

`fetched_root` in `compiler/package.lerta` names a version's directory in the cache by its URL as written, whose host is in lower case but whose path is not. On a file system that ignores case, as macOS's and Windows's by default, `example.com/Lib@1.0.0` then finds the tree that `example.com/lib@1.0.0` fetched, and records its hash under its own name, though a host that tells paths by case may serve another repository there. To fix: record the URL in `<URL>@<version>.tree` and fetch again where it differs, or name the directory by a hash of the URL.

## A local file named as a file of a fetched package is taken for it

`fetched_files` in `compiler/source.lerta`, which the loader fills, maps how diagnostics name a file of a fetched package, `<URL>@<version>/<path>`, to the file, for the whole process. A file of the program reached by a relative path whose path from the entry module's directory is that same name, `example.com/x@1.0.0/m.lerta` beside a fetched `example.com/x@1.0.0`, is then named without that directory, and the language server, which keeps the map across programs, publishes its diagnostics on the fetched file. To fix: keep where a module's diagnostics point on the module, set by the loader, rather than in a map of the process.

## No test covers a system without trusted certificates

`system_client_config` in `std/internal/tls.lerta` throws an `IOError`, `no trusted certificates on the system`, where none of the files that hold the system's certificates is there, which `connect_tls`, `upgrade_tls` and `https` fetches reach without `trusted`. No test reaches it, as the suite runs on machines that have one of those files. To fix: let a test name the files to look for, as by an environment variable that only tests set, and name one that is not there.

## The formatter fails on a declaration whose value is a call of one literal over several lines

`lerta fmt` reports `its rewrites would not parse: <file>:<line>:4: expected expression, found end of line, which is a fault of the formatter`, and `--fix` leaves the file, for a constant whose value is a call whose only argument is a map or struct literal that does not fit on one line and is written with a field on each line:

```lerta
n := total({
  a_long_key_number_one: 1
  a_long_key_number_two: 2
  a_long_key_number_three: 3
  a_long_key_number_four: 4
})
```

The same call as a statement's argument, `print total({ ... })`, is reported by Long lists and Layout instead, and rewritten. The cause is not traced: the rewrites of Long lists (`compiler/format/walk_lists.lerta`) for the declaration leave a text that does not parse. To fix: find which rewrite of the rule the declaration takes and make it write what the statement's does; until then, naming the literal first, `sizes: Sizes = { ... }`, avoids it.

## A `deserialize` that is a static value is not taken

A class or struct whose `deserialize` is a [static value](reference/objects.md#static-values) holding a function, `static deserialize := from_text`, rather than a static function, is reported as having none: `Celsius has serialize without a static deserialize`. `own_serialization` in `compiler/checker/serializable.lerta` looks only among the static functions. To fix: take a static value of the function type too, calling it through its value, or say in the message that `deserialize` must be a static function.

## An error in an instance of a generic class names no call that made it

`check` in `compiler/checker/generics.lerta` reports an error in the body of an instance with the instance alone, `(in Box<String>.n)`, at its place in the generic's source, and an instance that another instance makes, as a class `Box<S>` constructed in a generic method `select<S>` of `Q<T>`, names only the innermost: `Q<Int>().select((i) -> 'a')`, whose `S = String` reaches `field_shapes<S>()` in `Box<S>.n`, is reported as `field_shapes takes a class, a struct or an anonymous struct, not String (in Box<String>.n)`, naming neither `select<String>` nor the call of the program's own source. A direct call, `f<String>()`, names its instance, but not the call either. To fix: record, with each instance, the call or the instance that first made it, and write that chain after the error, down to a call in the program's own module.

## A signal ends a server without its handlers' finally blocks

`serve` of `std/http.lerta` serves each connection in a function that it spawns, which no code awaits, so the cancel of SIGINT, SIGTERM or SIGHUP (see [cancellation](reference/functions.md#cancellation)) does not reach it: the program ends by the signal once its top-level code is settled, while a handler still awaits, without its `finally` blocks nor those of `serve_connection`, and the client gets no response. To fix: have the server take the signal, by an option of `serve` or a function that awaits it, and either close, letting the requests being served end, or cancel the handlers so that their `finally` blocks run, in which case `respond` no longer writes a `CancelledError` of that cancel to stderr.

## A generic type alias is read as a call of `type`

`at_type_alias` in `compiler/parser/declaration.lerta` takes `type` as the start of an alias only before a name and `=`, so `type Handler<C> = (C) -> Int`, which declares type parameters that an alias cannot have, is read as an expression, a call of a function `type` without parentheses, and reported as `comparisons, is tests, in tests and casts cannot be chained`; `type Pair<A, B> = (A, B)` as `expected expression, found '='`. To fix: take `type`, a name and `<` whose matching `>` comes before `=` as an alias too, and report `a type alias takes no type parameters so far`; no such text is a call that compiles.

## A method value that does not fit names a parameter's type, not the function's

A method of an object passed where a function type is expected, `take(router.handle)` with `take := (next: (Int, Session) -> String) -> ...` and `handle := (n: Int, s: Signed): String -> ...`, is reported as `expected Signed, got Session`, at the method, while a function or a function literal of that type is reported as `expected (Int, Session) -> String, got (Int, Signed) -> String`. `type_of_bound_method` in `compiler/checker/function_references.lerta` checks the method as a literal that calls it with the expected parameters, so the call reports the first argument that does not fit, which reads backwards, as the method takes a `Signed` and is given a `Session`. To fix: compare the method's type with the expected one first, and report the two function types as for a function.

## An empty `Map()` in the construction of a generic type whose type arguments are inferred

`Routed(params: Map(), context: 1)` of `struct Routed<C>` with `params: Map<String, String>` is reported as `the type of an empty map must be written`, as is `{ params: Map(), context: 1 }` where a `Routed<Int>` is expected, though the field's type holds no type parameter, while `Routed<Int>(params: Map(), context: 1)`, of written type arguments, and a generic function's call of the same parameters take it. `constructed_instance` in `compiler/checker/object.lerta` types the arguments that are no literals without an expected type, to infer the type arguments from them. To fix: give an argument whose field's type holds no type parameter, or none left unbound, that type as expected, as the call of a generic function gives it.

## A named parameter of an optional type cannot default to a value other than nil

A named parameter left out is given nil, and one with a default takes it where it is nil (see [named parameters](reference/functions.md#named-parameters)), so a call cannot tell a nil given from one left out: `{ frame_options: String? = 'DENY' }` is an error, `a named parameter of an optional type defaults to nil`. An option that is on by default and turned off by nil cannot be written; webapp's `security_headers` takes `''` to leave a field out instead. To fix: carry, for such a parameter, whether it was given, apart from its value, through calls of function values and interfaces too, and decide whether the type of the function shows it, as now two functions whose defaults differ are of one type.

## A second `_` in a scope is taken for a definition of a name already defined

`_ := f()` twice in one scope, or once in a loop whose variable is `_`, is an error, `'_' is already defined in this scope`, though [the style](reference/style.md) names an unused variable `_`. To fix: define no name for `_`, so that each `_` is a value left unused.
