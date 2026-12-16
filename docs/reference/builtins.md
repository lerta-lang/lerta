# Builtins

- Builtins need no import. They are what the module `'std:builtins'` exports.
- Most are written in Lerta, in the files of `std/builtins/`, by topic, which `std/builtins.lerta` exports from (see [exports](modules.md#exports)).
- Every other module imports it as `import 'std:builtins'` (see [modules](modules.md)).
- A module's own names shadow the builtins, as a module's own `Stringable` shadows the interface.

## Functions

| Function | |
|---|---|
| `assert condition` | Throws an `AssertionError` unless the condition holds (see [assert](errors.md#assert)). |
| `unreachable(): never` | Throws an `AssertionError`, for where the program never gets (see [unreachable](errors.md#unreachable)). |
| `dbg(x)` | Writes `x` to stderr, where the call is and its code, and gives `x` (below). |
| `print<T: Stringable>(x: T)` | Writes `x.to_string()` and a newline to stdout. |
| `print_error<T: Stringable>(x: T)` | Likewise, to stderr. |
| `print_trace(error: Error)` | Writes the message of a caught exception, and its trace, to stderr (below). |
| `type_name<T>(): String` | The text of the type `T`: `type_name<Int[]>()` is `'Int[]'` (below). |
| `min<T: Comparable>(a: T, b: T): T` | The lesser argument by [compare](#equatable-comparable-and-hashable), the first of equal ones: `min(3, 1)` is `1`. |
| `max<T: Comparable>(a: T, b: T): T` | The greater argument, likewise. |

`Error`, the interface of what `throw` takes, and the runtime's error types are builtins too (see [exceptions](errors.md#exceptions)).

### print and print_error

- Each writes at once, unbuffered, so that what it prints is out even if a long computation follows.
- It writes after what the buffer of `stdout` and `stderr` of [std:io](std-io.md#stdio) holds, once a write out of it in flight is done, so that the output keeps its order.
- A failed write to stdout is reported by the exit code, as [std:io](std-io.md#stdio) states.

### print_trace

```lerta
try
  run_job()
catch error
  print_trace error
```

- It writes the message of `error`, a value that satisfies `Error`, and its trace, as an uncaught exception does (see [exceptions](errors.md#exceptions)), to stderr in order with the buffered output, as `print_error` does.
- The runtime keeps the trace of only the exception thrown last, while its object lives. So the message is written alone once another exception has been thrown since, as in a `try` inside the `catch`, for an error that was never thrown, and in a program built with `--no-trace` (see [the compiler](compiler.md#--no-trace)).
- It can only be called, not used as a value.

### dbg

```lerta
n := dbg(xs.length) + 1
```

- It writes a line to stderr, `scores.lerta:4:6: dbg(xs.length) = 3`: where the call is, its code as written, through its `)`, and the [literal](#literal) of `x`, as [`assert`](errors.md#assert) gives an operand's; `<T>` for a value of a type `T` that has no `to_literal`, as `<Counter[]>` for an array of objects of a class, or a map or set of them, or `<Int[] | String>` for a union with an array, a map or a set among its members, or a value that holds one; `nil` or the literal of what it holds for an optional value.
- It gives `x`, which it evaluates once, typed as it is where the call's value is expected: `small: Int8 = dbg(3)`. A value of type `nil`, `void` or `never` is an error.
- It writes as `print_error` does, which a name of the program's own does not hide.
- It can only be called, not used as a value.

### type_name

```lerta
need := <T>(found: T?): T -> found else throw ValueError("no #{type_name<T>()}")
```

- It gives the text of the type argument, as `dbg` writes a type: `Box<Int>`, `String?`, `{ a: Int }`. A type is named by its name alone, without its module, and an alias by the type it names: `Int` of `type Id = Int`.
- In a generic function, class or struct, a type parameter gives the type argument of each instance, which holds its own text, so the program holds the texts of only the types that its calls give.
- It takes one type argument and no arguments, and can only be called, not used as a value.

### min and max

- `T` is that of the arguments, which [infer it](functions.md#generic-functions) as for any generic function: `min(1.0, 2)` compares `Float`s, while `min(n, 2.5)` with an `Int` `n` is an error.
- More values are compared by an Iterable's `min` and `max` (see [Iterable](#iterable)): `[a, b, c].min()`.
  - Why two parameters rather than a variadic one: two values alone take no array, which a variadic parameter would make at each call.

## INT_MIN and INT_MAX

The least and the greatest [Int](types.md#int): `-9223372036854775808` and `9223372036854775807`.

## NormalForm

The normal forms of Unicode, an enum that [`s.normalize(form)`](types.md#string) takes: `NFC`, `NFD`, `NFKC` and `NFKD`.

## Regex and Match

The classes of regular expressions and their matches (see [Regex](types.md#regex)).

## Stringable

- An [interface](objects.md#interfaces) with one member, `to_string: () -> String`. [String interpolation](syntax.md) goes through it.
- `String`, `Int`, the sized integers, `Float`, `Float32`, `Byte`, `Char`, `Bool` and enums satisfy it.
- So does any type that declares `to_string`, as a method or a field that holds a function, or gets it from an extend in effect. A `to_string` with parameters or another result does not.
- A `Bool` gives `true` or `false`, and a `Byte` a number.
- An array, a map, a set, a tuple, an anonymous struct or a struct of [Literal](#literal) parts satisfies it too, giving its literal: `[1, 2]`, `{ 'a': Point(x: 1) }`.
- An optional value does not, so that a `nil` never reaches a text unseen: `print x` and `"#{x}"` of an `Int?` are errors, which suggest `x else default` or [`dbg(x)`](#dbg).
- Nor does a class without a `to_string`: its objects are no values that a literal writes.

### Collections

- The `to_string` and `to_literal` of an array, a map and a set come from extends of std, which no other extend can declare again. A type whose collections should read otherwise gives its items a `to_literal` of their own, as a class must for its objects to be written in them.

## Literal

- An interface with one member, `to_literal: () -> String`: the text of the literal that gives the value, as the text of an array writes its items.
- Any type that declares `to_literal` satisfies it, as for `Stringable`, with a text that writes its value as the program would.
- An optional, a struct, a tuple and an anonymous struct satisfy it by their parts, when all of them are `Literal`, unless the type declares a `to_literal` of its own, or gets one from an extend. A struct, a tuple or an anonymous struct that gets it so gets a `to_string` too, giving the same text, unless it has its own; an optional does not (see [Stringable](#stringable)), and its `to_literal` is called only through a bound or an interface value, as `x.to_literal()` of an optional `x` reads as a call on what it holds.

| Value | Literal |
|---|---|
| `String` | In single quotes if it has no `'` and no control character (U+0000 to U+001F, U+007F to U+009F). Otherwise in double quotes, with `\\`, `\"`, `\#`, `\n`, `\t`, `\r` and `\0` escaped and the other control characters as `\u{7F}` or `\u{80}`. |
| `Char` | That of the `String` of it. |
| enum value | Its member as declared: its name, or the literal of its text. |
| numbers, `Bool` | Their `to_string()`, but an infinity (below). |
| infinity | `INFINITY` or `-INFINITY`; `INFINITY.to_float32()` for a `Float32`. It names std:math's `INFINITY`, so that a program reads it back where it imports it. |
| array | `[1, 2]`. |
| map | `{ 'a': 1, 'b': 2 }`, in the order of its entries; `{}` when empty, which a program reads as an empty map only where a map is expected, and elsewhere as an empty anonymous struct. |
| set | `Set([1, 2])`, in the order of its items; `Set()` when empty. |
| optional value | `nil`, or the literal of what it holds. |
| tuple | `(1, 'a')`. |
| anonymous struct | `{ name: 'b', x: 1 }`, its fields in the order of their names, which its type has; `{}` when it has none. |
| struct | `Point(x: 1, y: 2)`: its name, without type arguments, and every field in order, computed ones too, so that a program does not read it back where it has one. |

## Iterable

- `Iterable<T>` is an [interface](objects.md#interfaces) with one member, `iter: () -> Iter<T>`. `for` and comprehensions go through it (see [control flow](control-flow.md#for-and-ranges)).
- Arrays, `String`s, `Binary` values, sets and `Iter`s satisfy it; an `Iter`'s `iter()` gives itself. So does any type that has such an `iter`.
- Extends of it give every Iterable the methods below, which work as those of [Iter](collections.md#iter) do.
- So a type that satisfies it cannot have a member of one of these names, nor an extend give it one, as `count` (see [extend](objects.md#extend)).

| Method | For |
|---|---|
| `map<U>(f: (T) -> U): Iter<U>` | any `T` |
| `filter(keep: (T) -> Bool): Iter<T>` | |
| `take(n: Int): Iter<T>` | |
| `take_while(keep: (T) -> Bool): Iter<T>` | |
| `zip<U>(other: Iterable<U>): Iter<(T, U)>` | |
| `any(test: (T) -> Bool): Bool` | |
| `all(test: (T) -> Bool): Bool` | |
| `find(test: (T) -> Bool): T?` | |
| `find_index(test: (T) -> Bool): Int?` | |
| `find_map<U>(f: (T) -> U?): U?` | |
| `fold<A>(initial: A, combine: (A, T) -> A): A` | |
| `count(): Int` | |
| `min_by<K: Comparable>(key: (T) -> K): T?` | |
| `max_by<K: Comparable>(key: (T) -> K): T?` | |
| `to_array(): T[]` | |
| `min(): T?`, `max(): T?` | `T` [Comparable](#equatable-comparable-and-hashable) |
| `sum(zero: T = 0): T` | `T` [Add<T, T>](#operators) |

## Contains

- `Contains<T>` is an [interface](objects.md#interfaces) with one member, `contains: (T) -> Bool`, which `x in xs` calls (see [operators](syntax.md#in)).
- Arrays satisfy it by their items, sets by theirs, maps by their keys and `String`s by their parts.
- So does any type that has such a `contains`, a method or a field that holds a function.
- A `String`'s `contains`, and so `in`, also takes a `Char`, as the `String` of it, though a `String` satisfies `Contains<String>` alone.

## Equatable, Comparable and Hashable

[Interfaces](objects.md#interfaces) for bounds such as `<T: Comparable>`:

| Interface | Members |
|---|---|
| `Equatable` | `equals: (Self) -> Bool` |
| `Comparable` | `compare: (Self) -> Ordering` |
| `Hashable` | `equals: (Self) -> Bool`, `hash: () -> Int` |

- The enum `Ordering`, a builtin too, has the members `LESS`, `EQUAL` and `GREATER`.
- Every type that `==` compares has `equals`, which compares as `==` does. So it satisfies `Equatable`.
- Every type that can be a [map key](collections.md#map) has `hash`, which equal values share. So it satisfies `Hashable`.
- These are builtin, unless a class or struct declares [its own](objects.md#equality-and-order). One that declares `compare` has a builtin `equals` by it.
- The builtin `hash` of a `String` or a `Binary`, or of a value that holds one, or of a tuple, a struct or an array that holds anything, differs from one run of the program to the next.
- The numbers, `Char`, `String` and enums, by the order of their members, have a `compare`, and so satisfy `Comparable`, as does a class or struct that declares its own, and a tuple whose items all satisfy it, by its first items that differ. `<` and the like order by it.

## Operators

[Interfaces](objects.md#interfaces) for bounds such as `<T: Add<T, T>>`, of the methods that the arithmetic and bitwise operators call (see [operators](objects.md#operators)):

| Interface | Member | Operator |
|---|---|---|
| `Add<Rhs, Out>` | `add: (Rhs) -> Out` | `+` |
| `Sub<Rhs, Out>` | `sub: (Rhs) -> Out` | `-` |
| `Mul<Rhs, Out>` | `mul: (Rhs) -> Out` | `*` |
| `Div<Rhs, Out>` | `div: (Rhs) -> Out` | `/` |
| `Rem<Rhs, Out>` | `rem: (Rhs) -> Out` | `%` |
| `BitAnd<Rhs, Out>` | `bit_and: (Rhs) -> Out` | `&` |
| `BitOr<Rhs, Out>` | `bit_or: (Rhs) -> Out` | `\|` |
| `BitXor<Rhs, Out>` | `bit_xor: (Rhs) -> Out` | `^` |
| `Shl<Rhs, Out>` | `shl: (Rhs) -> Out` | `<<` |
| `Shr<Rhs, Out>` | `shr: (Rhs) -> Out` | `>>` |
| `Pow<Rhs, Out>` | `pow: (Rhs) -> Out` | `**` |
| `Neg<Out>` | `neg: () -> Out` | prefix `-` |
| `BitNot<Out>` | `bit_not: () -> Out` | prefix `~` |

- The numbers have the methods of the operators that apply to them. They apply the operators, throwing as they do: `3.add(4)` is 7.
- `Int` and `Float` have `pow`, which `**` always calls, as no type applies it otherwise.
- `String`, `Binary` and arrays have `add`. So `<T: Add<T, T>>` takes an `Int`, a `String` or an array as well as a type that declares `add`.

## Methods of the builtin types

The signatures of the methods of the builtin types, by type. What each does is in the type's section of [types](types.md) or [collections](collections.md); how each is written is in [internals](../internals/representation.md#builtins).

- Every type here that `==` compares has `equals(other: Self): Bool`, and every one that can be a map key `hash(): Int` (see [Equatable and Hashable](#equatable-comparable-and-hashable)); the lists leave them out.
- Any [Iterable](#iterable) also has the methods that Iterable gives.

### Integers

[Int](types.md#int), [Byte](types.md#byte) and the [sized integers](types.md#sized-integers). `N` is the receiver's type.

- `compare(other: N): Ordering`
- `add`, `sub`, `mul`, `div`, `rem`, `bit_and`, `bit_or`, `bit_xor`, `shl`, `shr`: `(other: N): N`; `neg(): N` of the signed ones; `bit_not(): N`
- `wrapping_add(other: N): N`, `wrapping_sub(other: N): N`, `wrapping_mul(other: N): N`
- `wrapping_shl(amount: N): N`, `wrapping_shr(amount: N): N`
- `count_ones(): Int`, `leading_zeros(): Int`, `trailing_zeros(): Int`
- `to_string(): String`, `to_literal(): String`
- `to_float(): Float`
- `to_int()`, `to_byte()`, `to_int8()`, `to_int16()`, `to_int32()`, `to_uint16()`, `to_uint32()`, `to_uint64()`: of that type, optional unless every value fits
- `to_char(): Char?`; `Char` for a `Byte`
- `Int`, `UInt64` and `Byte`: `to_hex(width: Int = 0): String`
- `Int` only: `to_bits(): UInt64`, `abs(): Int`, which throws for `INT_MIN`, whose magnitude no `Int` holds, `pow(n: Int): Int`, which `**` calls
- `Byte` only: `is_digit(): Bool`, `is_letter(): Bool`, `is_alphanumeric(): Bool`, `is_space(): Bool`, `is_lower(): Bool`, `is_upper(): Bool`, `is_utf8_continuation(): Bool`, `hex_value(): Int?`

### Char

[Char](types.md#char).

- `compare(other: Char): Ordering`
- `add(count: Int): Char`, `sub(count: Int): Char`
- `to_string(): String`, `to_literal(): String`
- `to_int(): Int`
- `is_digit(): Bool`, `is_letter(): Bool`, `is_numeric(): Bool`, `is_alphanumeric(): Bool`, `is_space(): Bool`, `is_lower(): Bool`, `is_upper(): Bool`, `is_ascii(): Bool`, `category(): String`
- `to_upper(): Char`, `to_lower(): Char`, `hex_value(): Int?`

### Float and Float32

[Float](types.md#float) and [Float32](types.md#float32). `F` is the receiver's type.

- `compare(other: F): Ordering`
- `add`, `sub`, `mul`, `div`: `(other: F): F`; `neg(): F`
- `to_string(): String`, `to_literal(): String`
- `to_fixed(digits: Int): String`, which throws a `ValueError` for `digits` outside 0 to 18 or an infinity
- `Float` only: `to_int(): Int?`, `to_float32(): Float32`, `pow(exponent: Float): Float`, which `**` calls
- `Float32` only: `to_float(): Float`

### Bool

[Bool](types.md#bool).

- `to_string(): String`, `to_literal(): String`

### String

[String](types.md#string). `s.binary: Binary` is a property.

- `compare(other: String): Ordering`
- `add(other: String): String`
- `to_string(): String`, `to_literal(): String`
- `iter(): Iter<Char>`
- `is_empty(): Bool`
- `contains(part: String): Bool`, which takes a `Char` too
- `starts_with(prefix: String): Bool`, `ends_with(suffix: String): Bool`
- `without_prefix(prefix: String): String?`, `without_suffix(suffix: String): String?`
- `before(part: String): String?`, `after(part: String): String?`
- `skip(n: Int): String`, `skip_while(skipped: (Char) -> Bool): String`
- `byte_count(): Int`
- `is_digits(): Bool`, `is_ascii(): Bool`
- `parse_int(): Int?`, `parse_float(): Float?`
- `parse_hex(): Binary?`, `parse_base64(): Binary?`, `parse_base64url(): Binary?`
- `split(separator: String | Regex): String[]`, `split_once(separator: String): (String, String)?`, `split_whitespace(): String[]`, `lines(): String[]`
- `replace(part: String | Regex, by: String | ((Match) -> String)): String`
- `trim(): String`, `trim_start(): String`, `trim_end(): String`
- `repeat(count: Int): String`
- `pad_start(width: Int, fill = ' '): String`, `pad_end(width: Int, fill = ' '): String`
- `to_upper(): String`, `to_lower(): String`, `normalize(form: NormalForm): String`
- `reversed(): String`, by code points, so a combining mark moves away from its base

### Binary

[Binary](types.md#binary). `b.length: Int` is a property.

- `add(other: Binary): Binary`
- `is_empty(): Bool`
- `get(index: Int): Byte?`, `first(): Byte?`, `last(): Byte?`
- `starts_with(prefix: Binary): Bool`, `ends_with(suffix: Binary): Bool`
- `occurs_at(index: Int, part: Binary): Bool`
- `index_of(part: Binary | Byte, from: Int = 0): Int?`
- `iter(): Iter<Byte>`
- `to_hex(): String`, `to_base64(): String`, `to_base64url(): String`
- `text(start = 0, end: Int = length): String?`
- `uint32_at(index: Int): UInt32`

### Arrays

[Array](collections.md#array). `xs.length: Int` is a property.

- `push(item: T)`, `pop(): T`
- `iter(): Iter<T>`
- `is_empty(): Bool`
- `first(): T?`, `last(): T?`, `get(index: Int): T?`
- `sorted(compare: (T, T) -> Ordering = (a, b) -> a.compare(b)): T[]`
- `sorted_by<K: Comparable>(key: (T) -> K): T[]`
- `sort(compare: (T, T) -> Ordering = (a, b) -> a.compare(b))`
- `sort_by<K: Comparable>(key: (T) -> K)`
- `append(items: T[])`, `add(other: T[]): T[]`
- `reversed(): T[]`, and `reverse()`, in place
- `insert(at: Int, item: T)`, at a place in `0..=length`, moving the items from there on one place later
- `remove_at(at: Int): T`, the item there, moving the items after it one place earlier
- `truncate(length: Int)`, `split_off(at: Int): T[]`, `clear()`
- `insert` and `remove_at` throw an `IndexError` for a place out of range, and take as long as the items they move.
- `all_but_last(): T[]`
- Of [Equatable](#equatable-comparable-and-hashable) items: `contains(item: T): Bool`, `index_of(item: T): Int?`, `remove(item: T): Bool`
- Of [Literal](#literal) items: `to_string(): String`, `to_literal(): String` (see [Stringable](#stringable))
- Of a `String[]` or a `Char[]`: `join(separator = ''): String`, the parts one after another, with the separator between each two
- Of a `Binary[]`: `join(separator: Binary = b''): Binary`
- Of a `Byte[]`: `to_binary(): Binary`
- `freeze(): Frozen<T[]>`, a frozen copy of the items

### Frozen arrays

[Frozen arrays](collections.md#frozen-arrays). `fs.length: Int` is a property. The methods of an array that read it; those that give a new array give a frozen one:

- `iter(): Iter<T>`
- `is_empty(): Bool`
- `first(): T?`, `last(): T?`, `get(index: Int): T?`
- `sorted(compare: (T, T) -> Ordering = (a, b) -> a.compare(b)): Frozen<T[]>`
- `sorted_by<K: Comparable>(key: (T) -> K): Frozen<T[]>`
- `add(other: Frozen<T[]>): Frozen<T[]>`, `reversed(): Frozen<T[]>`, `all_but_last(): Frozen<T[]>`
- Of [Equatable](#equatable-comparable-and-hashable) items: `contains(item: T): Bool`, `index_of(item: T): Int?`
- Of [Literal](#literal) items: `to_string(): String`, `to_literal(): String`
- Of a `Frozen<String[]>` or a `Frozen<Char[]>`: `join(separator = ''): String`; of a `Frozen<Binary[]>`: `join(separator: Binary = b''): Binary`; of a `Frozen<Byte[]>`: `to_binary(): Binary`

### Map

[Map](collections.md#map). `m.length: Int` is a property.

- `is_empty(): Bool`
- `contains(key: K): Bool`
- `remove(key: K): Bool`
- `keys(): Iter<K>`, `values(): Iter<V>`
- `iter(): Iter<(K, V)>`, its entries, so that a map is an [Iterable](#iterable)
- `get_or_add(key: K, make: () -> V): V`: the value of the key, or else what `make` makes, which the map then holds under it
- Of [Literal](#literal) keys and values: `to_string(): String`, `to_literal(): String` (see [Stringable](#stringable))

### Set

[Set](collections.md#set). `s.length: Int` is a property.

- `is_empty(): Bool`
- `contains(item: T): Bool`, `add(item: T): Bool`, `remove(item: T): Bool`
- `iter(): Iter<T>`
- `bit_or`, `bit_and`, `sub`, `bit_xor`: `(other: Set<T>): Set<T>`
- `is_subset(other: Set<T>): Bool`
- Of [Literal](#literal) items: `to_string(): String`, `to_literal(): String` (see [Stringable](#stringable))

### Iter

[Iter](collections.md#iter).

- `has_next(): Bool`, `next(): T`
- `iter(): Iter<T>`
- `skip(n: Int): Iter<T>`, `skip_while(skipped: (T) -> Bool): Iter<T>`: the items after those that `take(n)` and `take_while` give, read but not given. An array is cut by a [slice](collections.md#slices) instead, and a `String` by its own (see [String](types.md#string)).
- Of an `Iter<String>` or an `Iter<Char>`: `join(separator = ''): String`, as an array's
  - Why of arrays and `Iter`s rather than of an Iterable: an extend of `Iterable<String>` and one of `Iterable<Char>` would clash, as a type may satisfy both, and one of an interface takes its object as an interface value, which an array's loop would then go through an item at a time. Another Iterable joins by its `iter()`: `names.iter().join(', ')` of a set.

### Promise

[Promise](collections.md#promise) and [functions that await](functions.md#functions-that-await).

- `is_settled(): Bool`
- `cancel()`

### Enums

[Enums](types.md#enums).

- `to_string(): String`, `to_literal(): String`
- `compare(other): Ordering`, by the order of the members
- The member of a text, and the members in order: `parse` and `members` of [std:enums](std-data.md#stdenums).
