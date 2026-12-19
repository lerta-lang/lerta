# Standard modules

- `'std:<name>'` is the Lerta file `std/<name>.lerta` of the repository. The compiler reads it from its files, and a program [imports](modules.md) it as any module.
- The standard modules so far, and `'std:builtins'`, the module of the [builtins](builtins.md):

  | Page | Modules |
  |---|---|
  | This one | [`'std:args'`](#stdargs), [`'std:async'`](#stdasync), [`'std:crypto'`](#stdcrypto), [`'std:formula'`](#stdformula), [`'std:html'`](#stdhtml), [`'std:math'`](#stdmath), [`'std:random'`](#stdrandom), [`'std:scanner'`](#stdscanner), [`'std:test'`](#stdtest), [`'std:time'`](#stdtime) |
  | [Data](std-data.md) | [`'std:serialize'`](std-data.md#stdserialize), [`'std:enums'`](std-data.md#stdenums), [`'std:json'`](std-data.md#stdjson) |
  | [Input and output](std-io.md) | [`'std:io'`](std-io.md#stdio), [`'std:path'`](std-io.md#stdpath), [`'std:process'`](std-io.md#stdprocess), [`'std:shared'`](std-io.md#stdshared) |
  | [The network](std-net.md) | [`'std:http'`](std-net.md#stdhttp), [`'std:net'`](std-net.md#stdnet), [`'std:url'`](std-net.md#stdurl) |

- A standard module may import the files of `std/`'s directories, as `std/internal/`, by relative paths, as a file imports another: `import JSONWriter from './internal/json_writer'`.
  - Those files are not standard modules: a program cannot import them as `std:...`.
  - Their warnings show only when a standard module that imports them is built on its own.

## std:args

```lerta
import argv from 'std:process'
import parse_args from 'std:args'

struct Args
  lines: Bool
  jobs: Int = 4
  files: String[]

SPEC :=
  lines: { short: 'l', help: 'count lines only' }
  jobs: { short: 'j', help: 'run this many at once' }
  files: { positional: true, value: 'file' }

args := parse_args<Args>(argv, SPEC)
```

| Name | |
|---|---|
| `parse_args<T: Serializable, S: Serializable>(args: String[], spec: S, command: String? = nil): T` | The arguments read into a `T`, as the spec says how (below), for the command of the name if given. For `-h` or `--help` where an option may be, not as an option's value nor after `--`, it prints the usage message and exits with 0, though other arguments do not fit; for arguments that do not fit, it prints `<program>: ` and the error to stderr, then the usage message, and exits with 2. |
| `decode_args<T: Serializable, S: Serializable>(args: String[], spec: S, command: String? = nil): T` | As `parse_args`, but throws an `ArgsError` for arguments that do not fit, and takes `-h` and `--help` as any other unknown option. |
| `usage<T: Serializable, S: Serializable>(spec: S, command: String? = nil): String` | The usage message that `parse_args` prints. |
| `wants_help<T: Serializable, S: Serializable>(args: String[], spec: S): Bool` | Whether `parse_args` would print the usage message for the arguments, for a program that prints it itself with `usage`, as one that cleans up before it exits; the command, which names it there, changes nothing here. |
| `parse_command<C: Enum, S: Serializable>(args: String[], spec: S): (C, String[])` | The member of `C` that the first argument names, with `-` for `_`, and the arguments after it, for `parse_args` of that command's struct. Its spec gives the `help` of each member, and `option: true` for one written as an option, `--` before its name, even one of one letter, as `--version`: it is listed with `-h, --help` under `options:`, and some member must be a command. It prints the usage message of the commands and exits as `parse_args` does, for `-h` or `--help` alone, no argument or an unknown command; an argument after `-h` or `--help` is an error. |
| `ArgsError` | An [error](errors.md) whose message tells what does not fit, as `--jobs takes an Int, not 'x'` or `missing <file>`. |

`T` is a struct of a name, which may have no fields, not an anonymous one, whose defaults could not be found (see [`defaults`](std-data.md#fields-and-defaults)). Its fields are the options and the positional arguments:

- A field is an option, `--` and its name with `-` for `_`, or `-x` for a name of one letter.
  - A `Bool` is a switch, true if given and false if not, with no default written. Another field takes a value, the next argument even if it starts with `-`, or what follows `=` after a `--` option: `--jobs 4`, `--jobs=4`. A `String` takes it as it is, a number or a `Char` as its text, in the type's range, and an enum's member as its name with `-` for `_`, as a command, which an error lists for a text that names none: `--color takes a member of Color (red, light-blue), not 'blue'`.
  - A list takes one value each time it is given; another field given twice is an error.
  - A field with a [default](objects.md#members) or of an optional type may be left out; the others are required.
- `--` ends the options: the arguments after it are positional, or go to the field that is `after_dashes`.
- `-` alone is a positional argument; any other argument that starts with `-` is an option, so a positional argument such as `-5` goes after `--`.

The spec is an anonymous struct of a field of `T` each, `{}` if it says nothing, which gives some of these:

| Key | |
|---|---|
| `short: String` | A short option of one character: `short: 'j'` gives `-j`. |
| `help: String` | What the usage message says of it. |
| `value: String` | What the usage message calls its value, or the positional argument. |
| `sample: String` | An example of its value, of a field that takes one, which the usage message shows after its help, as `(e.g. 2026-12-01T10:00:00Z)`, of one value for a list; none for a positional argument. |
| `positional: Bool` | It takes positional arguments, in the order of the fields: one, or the rest for a list. A required one cannot follow one that may be left out, nor anything follow a list. |
| `after_dashes: Bool` | It takes the arguments after `--`, a list, empty without `--`, with no default written. |

The usage message is made of them:

```
usage: wc [options] <file>...

options:
  -l, --lines       count lines only
  -j, --jobs <int>  run this many at once (default: 4)
  -h, --help        show this help
```

- `<program>` is std:process's [`program`](std-io.md#stdprocess), and the command follows it if given.
- A positional argument is shown as `<name>`, with `...` for a list and in brackets if it may be left out; the field that is `after_dashes` as `[-- <name>...]`.
- An option's value is called after its type, as `<int>`, `<text>` or `<datetime>`, unless the spec says otherwise. Its default is the one that `T` gives, as [`defaults`](std-data.md#fields-and-defaults) gives it, so not one that reads another field with `@`, unless it is nil, false, blank or a list of nothing to show. The sample follows the default, as `(default: sync, e.g. retro)`.
- A spec or a `T` that std:args cannot read arguments into throws a `ValueError` whatever the arguments are: a spec of a name or a key that is none, of a value of another type, or of two options of one name, or a field of a type that is no `Bool`, `String`, number, `Char`, enum or time, or an optional or a list of one; an optional `Bool`, a list of optional values, a `Bool` of the default true or a list of them, or a sample of a `Bool`.

## std:async

| Name | |
|---|---|
| `Deferred<T>` | A class of a promise and what settles it, apart (below). |
| `Signal` | A `Deferred` of a promise of no value (below). |
| `spawn<T>(task: Promise<T>)` | Lets the work of a promise go on without awaiting it (below). |
| `timeout<T>(promise: Promise<T>, seconds: Float)` | A promise of the outcome of a promise settled in time (below). |
| `TimeoutError` | The error of `timeout`, a struct of one field, `message`. |

- Its extends give arrays of promises `awaited()`, a promise of the values of all the promises, and `race()`, one of the outcome of the first promise settled (below).

### Deferred

- `promise(): Promise<T>` gives a promise that waits until `resolve(value: T)` or `reject(error: Error)` is called.
- The first of them settles it; later ones change nothing.
- `promise()` gives the same promise each time. It is made when it is first asked for, so a Deferred that is never settled, or whose promise is never asked for, leaves nothing waiting.
- A promise rejected with nothing to await it ends the program, as any promise's does (see [functions that await](functions.md#functions-that-await)).
- One never settled keeps what awaits it waiting, which the debug runtime reports as a leak (see [build](compiler.md#build)).

### Signal

- `promise(): Promise`, `resolve()` and `reject(error: Error)`, as those of `Deferred<T>`.
- For a wait that only tells that something has happened.

### spawn

- `spawn serve(socket)` lets the work go on where a promise must otherwise be awaited (see [errors](errors.md#discarded-values)). It gives nothing.
- The work goes on as any started does, the call that made the promise having run up to its first `await`.
- An error it ends with, which nothing awaits, ends the program, as that of any promise dropped (see [functions that await](functions.md#functions-that-await)).

### awaited, race and timeout

| Call | Of promises with a value, `Promise<T>` | Of promises without one, `Promise` |
|---|---|---|
| `promises.awaited()` | A `Promise<T[]>` of the value of each promise, in their order, once all are resolved. | A `Promise` without a value, resolved once all are. |
| `promises.race()` | A `Promise<T>` of the value or the error of the first promise to be settled. | A `Promise` without a value. |
| `timeout(promise, seconds)` | A `Promise<T>` of its value or its error if it is settled within the seconds. | A `Promise` without a value. |

- **awaited.** The error of the first promise that is rejected rejects it at once. That error leaves the others going on.
- **race.** The others are then cancelled, and it is settled once they have ended. Of no promises, it is never settled.
- **timeout.** If the promise is not settled in time, it is cancelled and, once it has ended, a `TimeoutError` rejects it: `timed out after <seconds> seconds`. For seconds below 0, the error of `sleep` rejects it instead.
- A promise that goes on after `race` or `timeout` cancels it, as a write in progress does, delays them as long.
- They await each of the promises, so that the error of one that is rejected after the outcome is decided ends nothing.
- Cancelled, they cancel the promises they were given (see [cancellation](functions.md#cancellation)).
- Promises with a value and without one are not mixed, as an array holds items of one type.
- `awaited` of promises of a `T?` that no array holds is an error (see [optional values](types.md#optional-values)).
- **Extends.** `awaited` and `race` are methods of an extend of `Promise<T>[]` and one of `Promise[]`, which give each its own result type. `timeout` is a generic function that calls their method `settled_within`.
  - Those extends are in effect where `std:async` is imported (see [objects](objects.md#extend)), so the names `awaited`, `race` and `settled_within` are taken there on arrays of promises.
  - `timeout` passes its promise in an array of one, as a `Promise` cannot be extended. `timeout(promises.awaited(), seconds)` waits for several.

## std:crypto

```lerta
import sha1, sha256, SHA256 from 'std:crypto'

digest := sha256('abc'.binary)
hasher := SHA256()
hasher.update chunk for chunk in [b'ab', b'c']
assert hasher.digest() == digest
assert sha1(b'abc').length == 20
```

- Hashes, HMAC, PBKDF2 and RSA, of the Mbed TLS that the runtime has for TLS. Each function and constructor throws an `IOError`, `cannot start the crypto of Mbed TLS`, if that cannot start.
- A digest is a `Binary`; `digest.to_hex()` writes it in hexadecimal.

| Name | |
|---|---|
| `sha256(data: Binary): Binary` | The SHA-256 of the data, 32 bytes. |
| `SHA256()` | A SHA-256 of data taken in parts, as a file read as it comes. `update(data: Binary)` takes the next part, and `digest(): Binary` gives that of them all, once: each throws a `ValueError` after it. |
| `sha1(data: Binary): Binary`, `SHA1()` | The same of SHA-1, 20 bytes. SHA-1 is broken for signatures: it is for protocols that use it, not for telling data apart from data made to collide. |
| `HashAlgorithm` | An enum of the hashes that HMAC, PBKDF2 and RSA-OAEP use: `SHA1` and `SHA256`. |
| `hmac(hash: HashAlgorithm, key: Binary, data: Binary): Binary` | The HMAC (RFC 2104) of the data with the key, by the hash, as long as its digest. A key may be empty or of any length. |
| `pbkdf2(hash: HashAlgorithm, password: Binary, salt: Binary, { iterations: Int, length: Int }): Binary` | The key of `length` bytes that PBKDF2 (RFC 8018) derives from the password and the salt by HMAC of the hash in `iterations` rounds. A `ValueError` for iterations outside 1 to 4294967295, `PBKDF2 of <n> iterations, outside 1 to 4294967295`, or a length below 1, `PBKDF2 of a length of <n>, below 1`. It derives on the program's thread, holding up the event loop: a few thousand rounds, as SCRAM takes, are a matter of milliseconds. |
| `RSAPublicKey.parse(pem: String): RSAPublicKey` | An RSA public key in PEM, of SubjectPublicKeyInfo (`BEGIN PUBLIC KEY`) or PKCS #1 (`BEGIN RSA PUBLIC KEY`), of whole bytes up to 4096 bits, as Mbed TLS takes them; a `ValueError`, `not an RSA public key in PEM, of whole bytes up to 4096 bits`, for any other text. |
| `key.encrypt_oaep(data: Binary, hash: HashAlgorithm): Binary` | The data encrypted by RSA-OAEP with the hash and an empty label, as long as the key, and different each time. Data longer than the key's length less twice the hash's and 2 throws a `ValueError`, `data too long for RSA-OAEP with the key`. |
| `RSAPrivateKey.parse(pem: String): RSAPrivateKey` | An RSA private key in PEM that is not encrypted, of PKCS #8 (`BEGIN PRIVATE KEY`) or PKCS #1 (`BEGIN RSA PRIVATE KEY`), of whole bytes up to 4096 bits, as Mbed TLS takes them; a `ValueError`, `not an RSA private key in PEM, of whole bytes up to 4096 bits`, for any other text. |
| `key.decrypt_oaep(data: Binary, hash: HashAlgorithm): Binary` | The data decrypted by RSA-OAEP with the hash; a `ValueError`, `cannot decrypt the data with the key by RSA-OAEP`, if it is not data that the key's public key encrypted with that hash. |

## std:formula

- A `Formula<F, V>` is a function literal of the type `F` taken as a tree, not as a function to call: what a library needs to compute it elsewhere, as a query does a condition in SQL.
- Where one is expected, a function literal makes it. The literal is checked as a function of `F`: its parameters take their types from `F`, and its result gives the type arguments that `F` names, as `S` of `select` below.
- `V` is the type of the values outside the formula: an expression of its body that reads none of its parameters is computed where the formula is written, and must be a `V`. A literal is one too, as `18` and `nil`.
  - Each is computed once, in the order written, whether or not the body would compute it: `xs.length > 0 and p.age == xs[0]` reads `xs[0]` of an empty `xs`. What the body tests of a value outside it is tested before the formula instead.
  - It has the type that it has in the function, as `'a'` beside a `Char` is one, and is checked again where the formula is written, without what the body's own tests tell of it.
  - An array that a value is tested `in`, as `ids` of `p.id in ids`, is a list of them instead, a `V[]` of its items, which must be `V`s. The lists are computed after the values. A list outside of another type is an error, `a formula tests a value in a list outside it, an array, not String`: `p.name in 'ann bob'` would find a text, not an item.

```lerta
import BinaryOperation, Formula, Member, Outside, Parameter, Term from 'std:formula'

struct Person
  name: String
  age: Int

show := (term: Term): String ->
  case term
    when Parameter then term.name
    when Member then "#{show(term.object)}.#{term.name}"
    when BinaryOperation then "#{show(term.left)} #{term.operator} #{show(term.right)}"
    when Outside then '?'
    else 'unknown'

where := (condition: Formula<(Person) -> Bool, Int | String>) ->
  "WHERE #{show(condition.body)} #{condition.outside}"

MIN_AGE := 18
print where((p) -> p.age >= MIN_AGE and p.name == 'ann')
```

```output
WHERE p.age >= ? and p.name == ? [18, 'ann']
```

- The body is one expression. What reads a parameter is made of these alone, and anything else is an error, `a formula computes from its parameters by members, methods, operators, `else`, records and tuples alone`:

  | Term | Written |
  |---|---|
  | `Parameter(name)` | A parameter of the formula, or of a `Function` around it. |
  | `Member(object, name, optional)` | `object.name`, and `object?.name` where `optional`. |
  | `Outside(index)` | A value outside the formula: that of the index in `outside`. |
  | `OutsideList(index)` | The right of `x in xs`, a list outside the formula: that of the index in `outside_lists`. |
  | `UnaryOperation(operator, operand)` | `-x`, `not x`. |
  | `BinaryOperation(operator, left, right)` | `a + b`, `a == b`, `a and b`, `x in xs` and the like. |
  | `Within(value, first, last, inclusive)` | `x in a..b`, and `x in a..=b` where `inclusive`; `x not in a..b` is its `not`. |
  | `Otherwise(value, fallback)` | `x else y`. |
  | `MethodCall(object, name, arguments, optional)` | `object.name(a, b)`, without named or type arguments or a spread. |
  | `Function(parameters, body)` | A function literal that is an argument of a method, of one expression too, which reads the parameters around it. |
  | `Record(fields)` | `{ name: value }`, each a `RecordField(name, value)`; no spread. |
  | `Tuple(items)` | `(a, b)`. |

- `Term` is the union of these classes. A `Formula` holds `parameters`, the names of the literal's, `body`, a `Term`, `outside`, a `V[]`, and `outside_lists`, a `V[][]`.
- The tree is as written: what a method or an operator means there, as `== nil`, is for the code that reads it, and a method that it does not know is its error, when it reads the tree.
- The literal is of `F`: one whose own types differ is an error, `expected a function of the type (Person) -> Bool, got () -> Bool`, and so is an `F` that is no function type, `a formula is of a function type, not Int`.
- Its parameters are names: `a parameter of a formula is a name, which its tree reads`. So are those of a `Function`. An [implicit parameter](functions.md#implicit-parameter) is named `it` in the tree: `where(.age >= 18)`. So a function of one cannot be in a function whose parameter is written `it`: `a parameter named 'it' is taken for the implicit parameter of a function in a formula: rename it`. A value outside reads none of them by their names: a function literal in it may name a parameter of its own alike, and a comprehension its item, but any other name that it declares alike is taken for the formula's, an error.
- A method is of what reads a parameter: `ages.contains(p.age)`, of a value outside, is an error, and so is `nick?.contains(p.name)`.
- A formula cannot `await` or `yield`: `a formula is a function of one expression, which cannot wait or yield`; nor be `weak`: `a formula is no weak function, as it is not called`. Nor can a `Function` in it.
- Only a function literal makes one: a function that is a value is an error where one is expected. A `Formula` is a value, which is passed on and kept; at the top level, and as a member of a class or struct, a function literal declares a function, so one is kept there by a function that gives it.
- `V` is known where the formula is written: `the type of the values outside a formula is not known here; write it`.
- Why: a query written as a string, or built of values that stand for columns, is checked late or reads unlike code. A formula is checked as any function of the row's type, with its operators, and its result's type is the query's.

## std:html

```lerta
import escape_html from 'std:html'

print "<a href=\"#{escape_html(url)}\">#{escape_html(title)}</a>"
```

| Name | |
|---|---|
| `escape_html(text: String): String` | The text as HTML writes it, in an element or in the value of an attribute in either quotes: `&`, `<`, `>`, `"` and `'` as `&amp;`, `&lt;`, `&gt;`, `&quot;` and `&#39;`. |

- It keeps the text from being read as markup, not what the markup does with it: a URL of `javascript:` in `href`, and text in `<script>` or `<style>`, whose content is not read for references, are the program's to refuse.

## std:math

- Functions of `Float`s, and constants.
- The functions are libm's, as C functions (see [C functions](functions.md#c-functions)): where one gives NaN, as `sqrt` of a negative number does, `not a number` is thrown where it is observed, as for `Float`'s operators (see [where NaN is checked](types.md#where-nan-is-checked)).
- `min` and `max` are [builtins](builtins.md#functions).

| Name | |
|---|---|
| `INFINITY: Float` | The positive infinity; `-INFINITY` is the negative one. |
| `PI: Float`, `E: Float` | The nearest `Float`s to π and e. |
| `abs(x: Float): Float` | The value without its sign. |
| `floor(x: Float): Float`, `ceil(x: Float): Float` | The greatest integer not above `x`, and the least not below it, as `Float`s. `.to_int()` makes an `Int?` of one, nil beyond an `Int`. |
| `round(x: Float): Float` | The nearest integer, half way between two away from zero: `round(2.5)` is `3.0`, `round(-2.5)` is `-3.0`. |
| `sqrt(x: Float): Float` | The square root. Throws `not a number` for one below 0. |
| `remainder(x: Float, y: Float): Float` | The remainder of `x` divided by `y` (below). |
| `sin(x: Float): Float`, `cos(x: Float): Float`, `tan(x: Float): Float` | Of an angle in radians. Throw `not a number` for an infinite one. |
| `asin(x: Float): Float`, `acos(x: Float): Float` | The angle whose sine or cosine `x` is, in `-PI / 2.0..=PI / 2.0` and `0.0..=PI`. Throw `not a number` for an `x` out of `-1.0..=1.0`. |
| `atan(x: Float): Float` | The angle whose tangent `x` is, in `-PI / 2.0..=PI / 2.0`. |
| `atan2(y: Float, x: Float): Float` | The angle of the point (`x`, `y`), in `-PI..=PI`. Its sign is that of `y`, so a `y` of `-0.0` and a negative `x` give `-PI`. |
| `exp(x: Float): Float` | e to the power `x`: an infinity where the result is too large, 0 where it is too small. |
| `log(x: Float): Float`, `log2(x: Float): Float`, `log10(x: Float): Float` | The logarithm to the base e, 2 or 10; `-INFINITY` for 0. Throw `not a number` for one below 0. |
| `hypot(x: Float, y: Float): Float` | `sqrt(x * x + y * y)`, without overflowing where the result does not. |

`remainder`:

- It is `x - n * y`, for `n` the integer of `x / y` truncated toward zero, as `%` of `Int`s takes it. So it has the sign of `x`: `remainder(-7.5, 2.0)` is `-1.5`.
- It is C's `fmod`, not its `remainder`, which rounds `n` to the nearest.
- Throws `not a number` for a `y` of 0 and for an infinite `x`. An infinite `y` gives `x`.

## std:random

```lerta
import random_int, shuffle, Random from 'std:random'

die := random_int(6) + 1
cards := ['A', 'K', 'Q', 'J']
shuffle cards
dice := Random(seed: 42)
print "#{die} #{cards} #{dice.int(6) + 1}"
```

- A `Random` gives numbers by [xoshiro256**](https://prng.di.unimi.it), from a state that SplitMix64 fills from its seed, so a seed gives the same numbers on every system, as a test or a simulation that is run again needs.
- Its numbers tell those to come, so they are not for secrets, such as keys or tokens, which `secure_random_bytes` gives.
- Each value it gives is as likely as any other.

| Name | |
|---|---|
| `Random(seed: Int = <the system's randomness>)` | A Random from the seed, or from 63 random bits of the system without one. |
| `r.int(below: Int): Int` | An Int from 0 up to, but not including, `below`. Throws a `ValueError`, `no random Int below <below>`, unless `below` is positive. |
| `r.float(): Float` | A Float from 0.0 up to, but not including, 1.0: one of the 2^53 multiples of 2^-53 there. |
| `r.bool(): Bool` | `true` or `false`. |
| `r.item<T>(items: T[]): T?` | An item of the array, or nil if it is empty. |
| `r.shuffle<T>(items: T[])` | Puts the array's items in a random order, in place. |
| `random_int`, `random_float`, `random_bool`, `random_item`, `shuffle` | The methods above of one Random that the program shares, made from the system's randomness at the first call of one of them. |
| `secure_random_bytes(count: Int): Binary` | `count` bytes of the system's randomness, for secrets. Throws a `ValueError`, `no <count> random bytes`, for a negative count, and an `IOError`, `the system gives no random bytes`, if the system gives none. |

## std:scanner

- A `Scanner` reads a `String` by code points, as a lexer does: it looks at the next one before passing over it, and takes the text of what it has passed over.
- It has no byte offsets, which only `Binary` has (see [String](types.md#string)).
- One that `scan` makes only ever stands at the start of a code point, so what it gives is a `String` without a check.
- `Scanner` is an interface to an object that `scan` makes, whose methods alone see and move where it stands. They are called, not taken as values.

```lerta
import scan from 'std:scanner'

scanner := scan('width = 42')
name := scanner.take_while((c) -> c != ' ')
scanner.take ' = '
print "#{name}: #{scanner.rest()}"
```

| Name | |
|---|---|
| `scan(text: String): Scanner` | A Scanner at the start of the text. |
| `s.done(): Bool` | Whether it has passed over the whole text. |
| `s.peek(): Char?` | The next code point, which it stays before, or nil at the end. |
| `s.next(): Char?` | The next code point, which it passes over, or nil at the end. |
| `s.take(prefix: String): Bool` | Whether what follows starts with `prefix`, which it passes over if it does. Every text starts with `''`. |
| `s.skip_while(test: (Char) -> Bool)` | Passes over the code points that `test` holds for, up to the first that it does not, or to the end. |
| `s.take_while(test: (Char) -> Bool): String` | Likewise, and gives what it passed over, `''` if nothing. |
| `s.mark(): () -> String` | A function that gives what it has passed over since the mark, up to where it stands each time the function is called, so after `rest()` up to the end. |
| `s.rest(): String` | What is left, which it passes over, `''` at the end. |

## std:test

- Tests of values: `test` adds a test, and `describe` puts the tests that its body adds in a group. The tests run as the program ends, before the functions of [`at_exit`](std-io.md#at_exit), wherever those are added, in the order they were added, each after the one before has ended.
- A test fails when it throws, as an `assert` that does not hold does. It is reported on stderr, under the names of its groups and its own, in bold red where stderr [is colored](std-io.md#stdout-and-stderr), with the trace of the error; the tests after it still run, and the program then exits with 1.
  - A `CancelledError`, as of Ctrl-C, is no failure of the test: it ends the run (see [try and catch](errors.md#try-and-catch)).
  - Under [`--panic-on-assert`](compiler.md#--panic-on-assert), an `assert` that does not hold panics, which ends the run there.
- [`lerta test`](compiler.md#test) builds and runs the test files, whose names end in `.test.lerta`, and its `-k` runs only the tests whose names hold a text, which it gives in the environment variable `LERTA_TEST_FILTER`, one text a line. Given `LERTA_TEST_EVENTS`, as `lerta test` gives it, std:test tells the start and the end of each test on stdout, for `lerta test` to tell the test that was running when a run ends early. Given `LERTA_TEST_COLOR`, as `lerta test` gives it where its report is colored, it colors the names of the tests that fail as if stderr were colored.
- A program that calls `exit` runs the tests that it has added first, as `exit` runs the functions of `at_exit`, and ends with 1 if one fails.
- A test added as the tests run, which would not run, ends the program with a message and the exit code 1.

```lerta
import assert_throws, describe, test from 'std:test'

describe 'an array', ->
  numbers := -> [1, 2, 3]

  test 'has its length', -> assert numbers().length == 3

  test 'throws for an index out of range', ->
    assert_throws IndexError('index out of range'), -> numbers()[5]
```

| Name | |
|---|---|
| `test(name: String, body: () -> Promise)` | Adds a test, as above. Its body may await. |
| `describe(name: String, body: () -> void)` | Adds the tests that the body adds in a group of that name, which their names start with, as `an array > has its length`. |
| `assert_throws<E: Error, T>(expected: E, body: () -> T)` | Passes if the body throws an error of the type of `expected`, which is to be a type of error rather than `Error`, with its message; fails, after the trace of what was thrown, if it throws another, or none. |
| `assert_rejects<E: Error, T>(expected: E, promise: Promise<T>)` | Likewise, if the promise is rejected so. |

## std:time

| Name | |
|---|---|
| `sleep(seconds: Float): Promise` | A promise that is resolved once at least the seconds have passed, for a [function that awaits](functions.md#functions-that-await) to wait for. A time of zero only lets other work run first. Throws a `ValueError`, `sleep for a negative time`, for a negative time. |
| `time(): Float` | The seconds since the Unix epoch, 1970-01-01T00:00:00Z, with their fraction, as the system's clock tells them. It may go back if the clock is set back. |
| `monotonic(): Float` | The seconds, with their fraction, since a time that is not specified, as a clock that only goes forward tells them, which a setting of the system's clock does not move: what a time that has passed is measured by. |
| `utc_offset(at: Float = time()): Int` | The seconds that local time is ahead of UTC at a time, given as `time` gives it (below). |
| `LocalDateTime`, `UTCDateTime` | A time in the Gregorian calendar of local time, and of UTC (below). |
| `Clock` | A struct of a time of day, which `clock()` gives: `hour`, `minute` and `second`. |
| `MINUTE`, `HOUR` | `60` and `3600`, the seconds of a minute and an hour. A day has no constant, as a local one may have 23 or 25 hours: `add_day` moves by days. |

### utc_offset

- Local time is as the `TZ` environment variable sets it, or else as the system does. It is read at each call.
  - A zone by its offset and the name of its summer time, as `JST-9` or `EST5EDT`, is read on every system. Musl takes summer time without its rule, as `EST5EDT`, all year: it needs the rule, as `EST5EDT,M3.2.0,M11.1.0`, which Windows does not read.
  - A zone by its name, as `America/New_York`, only on POSIX systems; Windows reads only the form above.
- The offset is that of the time: one of summer time where it is in use, as New York's `-14400` in July and `-18000` in January.
- The time is taken to the whole second that holds it, rounded down.
- Throws a `ValueError`, `no UTC offset for the time <at>`, for a time that the system cannot convert: an infinity, or one too far from the epoch. On Windows, that is any time before 1970 or after 3000.

### LocalDateTime and UTCDateTime

```lerta
import UTCDateTime from 'std:time'

meeting := UTCDateTime.parse('2026-12-01T10:00+09:00')!
print meeting
print meeting.add_day(1).start_of_day()
print UTCDateTime.of(2026, 12, 1, hour: 2)! > meeting
```

```output
2026-12-01T01:00:00Z
2026-12-02T00:00:00Z
true
```

Times in the Gregorian calendar of local time and of UTC. Both are structs of the fields `year`, `month`, from 1 for January to 12, `day`, from 1, `hour`, `minute` and `second: Float`, with its fraction; a `LocalDateTime` has `offset` too, the seconds that local time is ahead of UTC then, as `utc_offset` gives them. Unlike Java's `LocalDateTime`, a `LocalDateTime` is a time that has passed or will: one of local time, with its offset.

The static members and methods of each are of its own calendar, written here of `LocalDateTime`:

| Static member | |
|---|---|
| `now(): LocalDateTime` | The time now. |
| `at(seconds: Float): LocalDateTime` | The time of the seconds since the epoch, as `time` gives them. |
| `of(year: Int, month: Int, day: Int, { hour = 0, minute = 0, second = 0.0 }): LocalDateTime?` | The time of a date and a time of day in its calendar, `LocalDateTime.of(2026, 12, 1, hour: 10)` (below). |
| `parse(text: String): LocalDateTime?` | The time that ISO 8601 text tells, in its calendar (below). |

| Method | |
|---|---|
| `weekday(): Int` | The day of the week, from 0 for Sunday to 6 for Saturday. |
| `time(): Float` | The time, as `time` gives it, that the fields tell, with the offset of a `LocalDateTime`. |
| `clock(): Clock` | Its time of day. |
| `add_day(count: Int): LocalDateTime` | The date that many days later, or earlier for a negative count, at the same time of day (below). |
| `add_month(count: Int): LocalDateTime` | The date that many months later, or earlier, likewise: on the last day of the month if it has not the day, as 2026-01-31 one month later is 2026-02-28. |
| `start_of_day(): LocalDateTime` | 00:00 of its date: `LocalDateTime.now().add_day(1).start_of_day()` is the start of tomorrow (below). |
| `start_of_month(): LocalDateTime` | 00:00 of the first day of its month. |
| `days_in_month(): Int` | The days of its month, from 28 to 31. |
| `compare(other: LocalDateTime): Ordering` | Earlier or later as they pass (below). |
| `to_string(): String` | The time as ISO 8601 writes it: `2026-12-01T10:00:00.250+09:00`, or `2026-12-01T01:00:00.250Z` for a `UTCDateTime`. |
| `to_utc(): UTCDateTime` | The time in UTC; a `UTCDateTime` has `to_local(): LocalDateTime` instead. |

- Of a `LocalDateTime`, `add_day` and `add_month` give the time of day of the new date as `of` does, with the offset of that date: New York's 2026-07-15T10:00-04:00 six months later is 2027-01-15T10:00-05:00. So, as `of` does, they give the first of a time that the end of summer time makes twice, even for a count of 0, and the time after the skip of one that its start skips.
- `to_string` writes the milliseconds only if they are not 0. They are cut, but a time less than a microsecond under the next millisecond is written as that one, as a Float's fraction is a little under its decimal one: `UTCDateTime.at(1796119200.123)` is written with `.123`.
- It writes the offset as `Z` if it is 0, and with its seconds only if it has any, as `+00:20:34`.
- It writes a year outside 0 to 9999 in six digits after its sign, as `-000001` and `+010000`, as JavaScript does.
- Each is [converted](std-data.md#a-types-own-conversion) to a time of its calendar, which std:json and std:args write as the text of `to_string`, to the millisecond, and read as `parse` reads it, a `LocalDateTime` in local time whatever offset the text gives: text that they do not take is an error, `$.at: expected a date and time, found "soon"`.
- `at` throws a `ValueError`, `no date for the time <at>`, for a time that has no `Int` of seconds, and `LocalDateTime.at` that of `utc_offset` for one that it cannot convert.

#### of

- It is nil for a date that is none, as 2026-02-29, or a time of day out of range: an hour from 0 to 23, a minute from 0 to 59 and a second from 0 to below 61 are taken. A second of 60, a leap second, is the first of the next minute.
- Of a local time that the end of summer time makes twice, it gives the first: New York's 2026-11-01 01:30 is that of summer time, `-14400`. Of one that the start of summer time skips, it gives the time as much later as is skipped: New York's 2026-03-08 02:30 is 03:30 of summer time. Both are as in JavaScript.
- Of local time, it reads the offsets a day before and after the time, and throws as `utc_offset` does if the system cannot convert one: on Windows, for a time within a day of 1970 or 3000 too.
- A date so far from 1970 that its seconds pass what an `Int` holds, is an [overflow](types.md#int) for it and for `add_day` and `add_month`, as any arithmetic of `Int`s past that is.

#### start_of_day and start_of_month

- They give 00:00 of its date, or of the first day of its month, in its calendar, as `of` does. So a day or a month of local time starts at its own offset, even where summer time starts or ends between it and the time.
- A day where 00:00 is skipped, as summer time starts there at midnight, starts at the time after the skip.
- The end of a day or a month is the start of the next: `now.start_of_month() <= t and t < now.add_month(1).start_of_month()` is whether `t` is in the month of `now`.
- They throw as `of` does for a time that the system cannot convert, and a `ValueError`, `no date: <time>`, for fields of no date, as 2026-02-30.

#### compare

- It orders times as they pass, so that `<`, `sorted`, `min` and `max` order them so.
- So `==`, which `compare` gives, is of one time, which is of equal fields for the times that `at`, `of` and `parse` give, though not for any that the fields make: a second of 60 is equal to the next minute's 0.

#### parse

- It reads a date, `2026-12-01`, or a date and time of day after `T`, `2026-12-01T10:00`, with seconds, `10:00:15`, and with a fraction of them of any digits, `10:00:15.5`, and then an offset, `Z` or `+09:00`, with seconds, `+00:20:34`. The year is of four digits, or of six after its sign, which may be within 0 to 9999 too, as `+002026`, but not `-000000`. It reads what `to_string` writes.
- A second of 60, a leap second, is the first of the next minute, as `of` takes it.
- It is nil for any other text, as `2026-12-01 10:00`, `+0900` or an offset after a date alone, and for a time that `of` gives nil for.
- It gives the time of the text in its calendar: `UTCDateTime.parse('2026-12-01T10:00+09:00')` is 2026-12-01T01:00:00Z. So the offset of the text is not kept, and a `LocalDateTime` written on one system is read on another at the offset of its own local time.
- A time without an offset is of its calendar, as `of` takes it: of local time for `LocalDateTime`, and of UTC for `UTCDateTime`. Unlike JavaScript, a date alone is of local time for `LocalDateTime` too.
