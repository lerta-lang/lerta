# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## TLS on Windows trusts only the roots it has

`lerta_os_root_certificates` of `runtime/platform_windows.c` gives the certificates of the store of trusted roots as they are. Windows keeps few there and fetches the others as a chain is checked through `CertGetCertificateChain`, so a server whose root Windows has not fetched yet, as on a fresh install, fails with `the certificate is not signed by a trusted authority`, where Edge and Go connect. *Unverified.* Fix: on Windows, check a chain that Mbed TLS does not trust through `CertGetCertificateChain`, in a verify callback of Mbed TLS.

## TLS sends an IP address as the server's name

`lerta_tls_session` of `runtime/tls.c` gives Mbed TLS the host as it is, which it sends as SNI even for an IP address, which RFC 6066 forbids; a strict server may refuse it. *Unverified.* Fix: leave SNI out for an IP address, as Go and curl do, which Mbed TLS 4.1 cannot without the host it verifies the certificate against: a change to its `ssl_write_hostname_ext`, or a newer version that leaves it out.


## serve_files of a drive-relative root on Windows

`serve_files('C:')` of `std/internal/http_files.lerta` serves the current directory of the drive at `/`, as `real_path` and `stat` take the root as it is, but `C:\a.txt` at `/a.txt`, as `below` joins the names after a `/`: with `outside_links`, a file from another directory than the root's; without it, 404 for each file. *Unverified.* Fix: resolve the root once as `serve_files` starts, or refuse a drive-relative one.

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

## fmt faults on a spread on a line of its own after arguments in a block

`lerta fmt` gives `its layout would change the program` for an argument in a block of arguments that has a block of arguments of its own, where its `...` is on a line of its own, as `tests/call/block_arguments.lerta` without its `# fmt: off`:

```lerta
total := (xs: Int...) -> xs.length
pair_of := (a: Int, b: Int) -> [a, b]
spread := total
  pair_of
    3, 4
  ...
```

The cause is not found.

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

## A var stays narrowed while a function that yields assigns it

`check_yield` of `compiler/checker/result.lerta` does not end the narrowing of the `var`s declared outside its function literal, as `type_of_await` does (`forget_outer_var_views`), so the code that declares the `var` assigns it while the literal waits at its `yield`, and the literal reads it as the type it tested: a `Box` as a `String` below, which prints `7` and then memory, and a nil `String?` as a `String`, which is a segmentation fault.

```lerta
class Box
  args
    n: Int

main := ->
  var x: Box | String = "a#{1}"
  gen := ->
    if x is String
      yield 1
      print x.byte_count()
      print x
  it := gen()
  print it.next()
  x = Box(7)
  print it.next()
main()
```

A function literal that neither yields nor awaits reads one so too, where the `var` is of a function that yields, which the literal resumes: that function's own assignment is none of a function literal's (`names_literals_assign`), so the `var` is narrowed there.

```lerta
class Box
  args
    n: Int

main := ->
  var x: Box | String = "a#{1}"
  check := (resume: () -> void) ->
    if x is String
      resume()
      print x.byte_count()
  yield check
  x = Box(7)
  yield check
it := main()
check := it.next()
check(-> it.next())
```

Fix: end the narrowing of the outer `var`s at a `yield`, as at an `await`; and narrow in no function literal a `var` of a function that yields.

## A pop through a union is not recorded as taking an item out

`record_pop` of `compiler/checker/member.lerta` records an array's `pop` only where the method called is the builtin itself, so a `pop` called on a union that holds the array, or through the itab of an interface value that the union converts to (`itab_entry` of `interface_values.lerta`), leaves the array's type among those whose items are never taken out (`are_items_taken`). A loop over such an array, and any other read of its items, then borrows an item that the pop frees: a segmentation fault below.

```lerta
class Item
  args
    name: String

class Stack
  pop := (): Item -> Item('none')

shrink := (u: Item[] | Stack) -> u.pop()

main := ->
  xs := [Item("a#{1}"), Item("b#{2}"), Item("c#{3}")]
  for x in xs
    shrink xs
    shrink xs
    shrink xs
    print x.name
main()
```

Fix: record the pop of each member of the union that is an array, as `common_field_target` of `fields.lerta` records an assigned field of each member.

## A struct literal makes a StandardOutput of any file descriptor

`StandardOutput` of `std/io.lerta` is a struct, whose `fd` a program gives through an anonymous struct literal where the type is expected, though it cannot name the type; `lerta_output_write` of `runtime/output.c` then indexes `failed`, of three items, by it, and the write out stores there: a segmentation fault below, and a read and a write beside the array for a small one. The write itself goes to whatever file the program holds at the descriptor.

```lerta
import stdout from 'std:io'

var out = stdout
out = { fd: 500000000 }
await out.write('x')
```

Fix: make it a class whose `fd` is private, which no literal makes; or have the runtime refuse a descriptor other than stdout's and stderr's.
