# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## No test covers a system without trusted certificates

`system_client_config` in `std/internal/tls.lerta` throws an `IOError`, `no trusted certificates on the system`, where none of the files that hold the system's certificates is there, which `connect_tls`, `upgrade_tls` and `https` fetches reach without `trusted`. No test reaches it, as the suite runs on machines that have one of those files. To fix: let a test name the files to look for, as by an environment variable that only tests set, and name one that is not there.

## A `deserialize` that is a static value is not taken

A class or struct whose `deserialize` is a [static value](reference/objects.md#static-values) holding a function, `static deserialize := from_text`, rather than a static function, is reported as having none: `Celsius has serialize without a static deserialize`. `own_serialization` in `compiler/checker/serializable.lerta` looks only among the static functions. To fix: take a static value of the function type too, calling it through its value, or say in the message that `deserialize` must be a static function.

## A generic class's instance breaks the chain of calls that made an instance

An error in an instance of a generic function names the calls that made it (see `made_at` in `compiler/checker/generics.lerta`), but an instance of a generic class or struct records none, as `add_instance` in `compiler/checker/object_types.lerta` is given no position: a function instance that checking a class instance makes, as `Many.deserialize<B>` that checking `Many<B>` makes, ends its chain at its call in the class's source, `(in Many.deserialize<B>, from lib.lerta:8:39)`, naming no call of the program's own source. To fix: give each class or struct instance the call that first made it, and push it as an instance being checked while its initializers and satisfaction are checked.

`check` in `compiler/checker/generics.lerta` reports an error in the body of an instance with the instance alone, `(in Box<String>.n)`, at its place in the generic's source, and an instance that another instance makes, as a class `Box<S>` constructed in a generic method `select<S>` of `Q<T>`, names only the innermost: `Q<Int>().select((i) -> 'a')`, whose `S = String` reaches `field_shapes<S>()` in `Box<S>.n`, is reported as `field_shapes takes a class, a struct or an anonymous struct, not String (in Box<String>.n)`, naming neither `select<String>` nor the call of the program's own source. A direct call, `f<String>()`, names its instance, but not the call either. To fix: record, with each instance, the call or the instance that first made it, and write that chain after the error, down to a call in the program's own module.

