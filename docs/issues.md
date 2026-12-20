# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## No test covers a system without trusted certificates

`system_client_config` in `std/internal/tls.lerta` throws an `IOError`, `no trusted certificates on the system`, where none of the files that hold the system's certificates is there, which `connect_tls`, `upgrade_tls` and `https` fetches reach without `trusted`. No test reaches it, as the suite runs on machines that have one of those files. To fix: let a test name the files to look for, as by an environment variable that only tests set, and name one that is not there.

## A generic class's instance breaks the chain of calls that made an instance

An error in an instance of a generic function names the calls that made it (see `made_at` in `compiler/checker/generics.lerta`), but an instance of a generic class or struct records none, as `add_instance` in `compiler/checker/object_types.lerta` is given no position: a function instance that checking a class instance makes, as `Many.deserialize<B>` that checking `Many<B>` makes, ends its chain at its call in the class's source, `(in Many.deserialize<B>, from lib.lerta:8:39)`, naming no call of the program's own source. To fix: give each class or struct instance the call that first made it, and push it as an instance being checked while its initializers and satisfaction are checked.

`check` in `compiler/checker/generics.lerta` reports an error in the body of an instance with the instance alone, `(in Box<String>.n)`, at its place in the generic's source, and an instance that another instance makes, as a class `Box<S>` constructed in a generic method `select<S>` of `Q<T>`, names only the innermost: `Q<Int>().select((i) -> 'a')`, whose `S = String` reaches `field_shapes<S>()` in `Box<S>.n`, is reported as `field_shapes takes a class, a struct or an anonymous struct, not String (in Box<String>.n)`, naming neither `select<String>` nor the call of the program's own source. A direct call, `f<String>()`, names its instance, but not the call either. To fix: record, with each instance, the call or the instance that first made it, and write that chain after the error, down to a call in the program's own module.

## `lerta fmt` breaks a chain that is a whole item in brackets into lines that do not parse

A chain of members that is a whole argument, or a whole item of an array, and too long for a line of its own, is laid out one member a line, with its first member deeper than nothing above it: `print [q.trim().to_upper()...]`, of more than 100 columns, ends `lerta fmt` with `its layout would not parse: ... expected expression, found indentation, which is a fault of the formatter`. So does one that starts with an [implicit parameter](reference/functions.md#implicit-parameter), `xs.map(.name.trim()...)`. One that is an operand, as before `+ 1`, is reported as a line to shorten by hand. To fix: find, in `link` of `compiler/format/walk_expressions.lerta` and the layout of a `ChainShape`, why the lines of such a chain start deeper than its base, and report the line where the chain cannot break.

## `lerta fmt` joins a type that spans lines into a line too long

A field's type in parentheses that its declaration writes over several lines, as `a: (` with a union over 100 columns on the next line and `)? = nil` below it, is laid out on one line, as the field moves into a `private` block, and the line is then reported as one to shorten by hand, which the formatter cannot break; it was not too long as written. To fix: break a type in parentheses after its `(` and before its `)`, as a list, where it does not fit on its line.

## `lerta fmt` keeps two arguments on one line of a call that a comment breaks

A comment after the last argument of a call breaks the call, and the layout then writes the other arguments on one line before it, unreported: `print k(1, a: 2 # c` and `)` on the next line are written as `print`, `  k(`, `    1, a: 2  # c` and `  )`, which breaks [Long lists](reference/style.md#long-lists); a second run reports nothing. To fix: find, in the layout of the arguments of a call in `compiler/format/`, why a trailing comment breaks the call's brackets but not its items, and put each item on a line of its own.
