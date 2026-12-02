# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## TLS on Windows trusts only the roots it has

`lerta_os_root_certificates` of `runtime/platform_windows.c` gives the certificates of the store of trusted roots as they are. Windows keeps few there and fetches the others as a chain is checked through `CertGetCertificateChain`, so a server whose root Windows has not fetched yet, as on a fresh install, fails with `the certificate is not signed by a trusted authority`, where Edge and Go connect. *Unverified.* Fix: on Windows, check a chain that Mbed TLS does not trust through `CertGetCertificateChain`, in a verify callback of Mbed TLS.

## TLS sends an IP address as the server's name

`lerta_tls_session` of `runtime/tls.c` gives Mbed TLS the host as it is, which it sends as SNI even for an IP address, which RFC 6066 forbids; a strict server may refuse it. *Unverified.* Fix: leave SNI out for an IP address, as Go and curl do, which Mbed TLS 4.1 cannot without the host it verifies the certificate against: a change to its `ssl_write_hostname_ext`, or a newer version that leaves it out.


## serve_files of a drive-relative root on Windows

`serve_files('C:')` of `std/internal/http_files.lerta` serves the current directory of the drive at `/`, as `real_path` and `stat` take the root as it is, but `C:\a.txt` at `/a.txt`, as `below` joins the names after a `/`: with `outside_links`, a file from another directory than the root's; without it, 404 for each file. *Unverified.* Fix: resolve the root once as `serve_files` starts, or refuse a drive-relative one.

## add_day and add_month keep the offset across summer time

`add_day` and `add_month` of `DateTime` in `std/time.lerta` keep the offset, so that `DateTime.local()` in July, a day of New York's summer time, moved to January by `add_month(-6)` is written at `-04:00`, a time of day that New York's January does not have; `start_of_day` and `start_of_month` take the date in local time again, but the time of day is lost. Fix: decide whether a `DateTime` of local time keeps that it is local, so that these give the offset of the new date, or add a method that takes its date and time of day in local time again.

## std:args reads no required field of a type that converts itself

`find_defaults` of `std/internal/args_fields.lerta` reads the struct with a stand-in for each required field, an empty `String` for a `DateTime`, which `deserialize` refuses, so that `decode_args<{ at: DateTime }>` throws `std:args: at is required, of a type that converts itself`; an optional one, or one with a default, is read. Fix: let the probe skip a field whose stand-in its type refuses, and find the defaults of the others without it.

## Completion of a struct whose field does not check is an InternalError

`completion_items` of `compiler/lsp/complete.lerta` asks the checker, after the check and outside any `check_part`, for the builtin `equals` and `hash` of the type before the `.`, which read the types of a struct's fields: for a field whose initializer did not check, `field_type` of `compiler/checker/object_types.lerta` aborts the part, and the `CheckAborted` leaves the request as `InternalError`, `the checking of a part of the program ended with an error`. A class gives its items.

```lerta
struct Box
  size := missing

show := (box: Box) ->
  print box.size
```

Completion after `box.` gives the error. Fix: ask for the items in a `check_part`, and leave out the members that abort it.

## fmt writes `==` for a case of an alias of a union on a narrowed subject

`branches_on_types` of `compiler/format/union_cases.lerta` tells patterns of types by the subject's type, which narrowing has made one member of the union, so `condition_of` of `single_arm_cases.lerta` takes the alias for a value and writes `shape == PointOrLabel`: `its rewrites would make the program fail to check, which is a fault of the formatter`. `tests/core/optional.lerta` keeps the form under `# fmt: off`.

```lerta
struct Point
  x: Int

struct Label
  text: String

type PointOrLabel = Point | Label

aliased := (shape: Int | Point | Label) ->
  return 'no point' unless shape is Point
  case shape
    when PointOrLabel then 'point or label'
    else 'other'
```

Fix: tell a pattern of a type by what the checker made of the pattern, not by the subject's type.

## fmt faults on what follows a function literal whose block is one statement

`lerta fmt` gives `its rewrites would not parse: ... expected end of line, found ','` for a function literal with a body of one statement in a block, as an argument on lines that another follows, in parentheses or in a block of arguments, as `tests/call/block_arguments.lerta` without its `# fmt: off`:

```lerta
f := (g: (Int) -> Int, n: Int) -> g(n)
r := f(
  (x) ->
    x * 2
  21
)
```

and `its layout would change the program` where a member line follows the literal, a program that does not check:

```lerta
f := ->
  'ab'
.binary
```

The cause is not found: it seems to put the body on the line of `->` (Function bodies) without what follows the block. Fix: find it there.

## fmt faults on a default separator on a line of its own

Leaving out `''` of `join` (Default separators) where it is on a line of its own gives `its rewrites would not parse: ... expected expression, found end of line`:

```lerta
text := ['a', 'b'].join(
  ''
)
```

The other rewrites that take out an argument, as that of `sorted`, write it right. The cause is not found. Fix: take out the lines of the argument with it.

## fmt faults on a call after `->` whose argument is on lines

Taking the parentheses off a call after `->` (Calls without parentheses) where its argument is on lines and a postfix form or a comprehension's `for` follows gives `its rewrites would not parse: ... expected end of line, found 'if'`, or `found 'for'`:

```lerta
run := (f: () -> void) -> f()
log := [1]
run -> print(
  'four'
) if log.length == 1
printers := [-> print(
  x
) for x in [7, 8]]
```

The cause is not found.

## fmt faults on `is` tests of a union in parentheses on lines

Writing `v is A or v is B` as `v is A | B` (Union is tests) where the parentheses around it are on lines gives `its rewrites would make the program fail to check`; on one line, `(v is A or v is B) or v is C`, it is rewritten.

```lerta
struct A
  a: Int
struct B
  b: Int
struct C
  c: Int
v: A | B | C = A(1)
print (
  v is A or v is B
) or v is C
```

The cause is not found.

## fmt faults on a long two-way value that is an argument on lines

A two-way value of more than six leaves (Branches) that is an argument on a line of its own gives `its rewrites would not parse: ... indentation does not match any outer block`, and two of them `expected end of line, found ','`; on the line of the call, `print(ok then n + n + n + n + 1 else 0)`, it is rewritten.

```lerta
ok := true
n := 2
print(
  ok then n + n + n + n + 1 else 0
)
```

The cause is not found.

## fmt faults on a line too long whose last call has its arguments on lines

A two-way value over 100 columns whose `else` gives a call with its arguments on lines gives `its layout would not parse: ... expected ')', found integer literal`, as if the arguments were joined without their commas:

```lerta
g := (a: Int, b: Int) -> a + b
first_operand_of_them := 1
y := first_operand_of_them > 0 then g(first_operand_of_them * 1000, first_operand_of_them) else g(
  first_operand_of_them
  3
)
```

The cause is not found.

## fmt faults on a literal under its name whose member call has its arguments on lines

A long array literal on the line below its declaration's name, with a member call whose argument is on lines, gives `its rewrites would not parse: ... indentation does not match any outer block`; with `.join(', ')` on one line it is written in a block without brackets (Multi-line literals).

```lerta
text :=
  ['the first item of the literal, long enough', 'the second item', 'and the third one'].join(
    ', '
  )
```

The cause is not found.

## decode_json refuses `-0` for a UInt64

`read_uint64` of `std/internal/json_reader.lerta` reads the digits itself and takes no `-`, so `decode_json<UInt64>('-0')` throws `$: expected a UInt64, found -0`, where an `Int`, a `Byte` and a `UInt32` read 0. Fix: take `-` before zeros alone.

## A sample of count writes an escape in single quotes

[Consuming methods](reference/collections.md#consuming-methods) says `'e\u{301}'.count()` is 2, but `'...'` has no escapes, so it is 8. Fix: write it `"e\u{301}".count()`.
