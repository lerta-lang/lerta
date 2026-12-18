# Standard modules for data

JSON, the serialization that it is built on, and the members of enums. The other standard modules, and what they all share, are in [Standard modules](std.md).

## std:serialize

| Name | |
|---|---|
| `Serializable` | The interface of the types that the compiler writes and reads by their parts (below). |
| `Serializer`, `Deserializer` | The interfaces of what a format writes and reads a value through (below). |
| `serialize<S: Serializer, T: Serializable>(serializer: S, value: T, { keys: Keys = AS_WRITTEN })` | Writes the value through the serializer. |
| `deserialize<T: Serializable, D: Deserializer>(deserializer: D, { keys: Keys = AS_WRITTEN, unknown_keys: UnknownKeys = SKIPPED }): T` | The value of type `T` that the deserializer reads, `T` written, as `deserialize<Config>(reader)`. |
| `Keys` | How the keys of the fields of records are written and read: `AS_WRITTEN`, as the fields' names, or `CAMEL_CASE`, as [below](#keys). |
| `UnknownKeys` | Whether reading a record skips a key that is no field, `SKIPPED`, or refuses it, `REFUSED`, as for the body of a `PATCH` read as a [`Partial<T>`](types.md#partial), which a mistyped key would leave of no fields: `decode_json<Partial<User>>(body, unknown_keys: REFUSED)`. |
| `Kind` | The enum of the kinds of values that a `Deserializer`'s `peek_kind` gives: `BOOL`, `NUMBER`, `TEXT`, `RECORD` and `OTHER` (below). |
| `WriteFailure`, `ReadFailure` | Why a value cannot be written or read, which a format's `fail` is given (below). |
| `field_shapes<T>(): FieldShape[]` | The fields of the class, struct or anonymous struct `T`, in their order, as they are written and read (below). |
| `defaults<T>(): Partial<T>` | The fields of the struct `T` that have a default, each with its default's value (below). |
| `FieldShape`, `Shape`, `ShapeKind` | What `field_shapes` gives (below). |

- A format is a class or struct with the members of `Serializer` or `Deserializer`, as std:json's own `JSONWriter` and `JSONReader`; a union of such types is not one. The code that the compiler generates for each type calls its methods through std:serialize, with no interface value between, which tells them few kinds of types apart and checks what no format decides (below).

### Serializable

- It only bounds type parameters, as `<T: Serializable>` of a function that passes its type on to `serialize` and `deserialize`, or to std:json's `encode_json` and `decode_json`.
  - Why: a type of values would not tell which type to convert by.
- It has no members: the types that satisfy it are those of data, which the compiler tells by their parts, and it generates the code that converts each, so no type declares anything for it. It is the only interface without members, which std:serialize declares `intrinsic interface Serializable`.
- A type with a part that is not data does not satisfy it: a function, a `Promise`, an `Iter`, an interface or a `weak` field.
- Nor does a class or struct with a [private](objects.md#private-members) field, unless it has its [own conversion](#a-types-own-conversion): it is the state of the type's methods, not data, which deserializing would set as it is written. As with an interface, this holds in the type's own module too, since the code that converts it, as std:json's, is in another.
- That is an error at the call, which names the path of the part, as JSONError's messages write it, with `$[]` for an item of an array or a set, `$.*` for a value of a map of `String` keys, and `$[][0]` and `$[][1]` for a key and a value of another map: `Request does not satisfy Serializable: $.handler is of type (Int) -> Int, which is not data`.
- So far, neither does a union that std:json's [unions](#types) leave out.

### A type's own conversion

```lerta
class Celsius
  args
    degrees: Float
  private var reads = 0

  serialize := -> "#{@degrees}C"
  static deserialize := (text: String) ->
    Celsius(text.without_suffix('C')?.parse_float() else throw ValueError("not Celsius: #{text}"))
```

- A class or struct with a method `serialize` and a [static member](objects.md#static-members) `deserialize` is written as the value that `serialize` gives, of a Serializable type `J`, and read as a `J` that `deserialize` takes, wherever it is a part. So std:json writes a `Celsius` as `"21.5C"`.
  - `serialize` takes no arguments, and `deserialize` is of type `(J) -> Self`; neither takes type parameters. One without the other is an error. `deserialize` is a static function: beside `serialize`, a [static value](objects.md#static-values) of the name is an error, `Celsius.deserialize must be a static function, not a static value`, as it has no value before the top-level code reaches it.
  - Then the type is Serializable if `J` is, whatever its fields: they may be private, weak or no data.
  - `J` may not be the type itself, made optional or a member of a union, nor convert back to it so through other types' `serialize`, which would convert itself without end.
  - These are errors at the call that asks Serializable of the type, as the others are.
- As a member of a union, it is of the kind of `J`.
- An error that `deserialize` throws is given to the deserializer's `fail` as a `Refused`: for std:json, a `JSONError` at the path of the value, `$.at: not Celsius: 3F`.
- Every format converts it so, as std:args does: a `URL` is written and read as its text.
- A time is converted to a `LocalSeconds` or a `UTCSeconds` of std:serialize, structs of the `seconds: Float` since the Unix epoch, which a format writes as a time of its own, of local time or of UTC, as `LocalDateTime` and `UTCDateTime` of [std:time](std.md#stdtime) are. As a member of a union, it is of `Kind.TEXT`.

### Serializer

- A scalar is written by the method of its type: `write_nil`, `write_bool`, `write_int` (an integer of another type than `UInt64`, as an `Int`), `write_uint64`, `write_float(value, kind)`, where `kind` is `FLOAT`, or `FLOAT32` for a `Float32` given as the `Float` of exactly its value, which std:json and std:args write as the `Float32`'s own text: `0.1` rather than `0.10000000149011612`, `write_string(text, kind)`, where `kind`, a [ShapeKind](#fields-and-defaults), is `STRING`, `CHAR` for a `Char` of it alone or `MEMBER` for an enum's member's name, `write_binary`, and `write_datetime(seconds, kind)`, a time as the seconds since the Unix epoch, where `kind` is `LOCAL_DATETIME` or `UTC_DATETIME`: std:json and std:args write the text of ISO 8601, as `to_string` of `LocalDateTime` or `UTCDateTime` does, and refuse seconds of no date, as `1e300`: `$.at: 1e+300, which has no date`.
- A list is written by `begin_list(kind)`, `next_item` before each item, the first too, and `end_list`: an `ARRAY`, a `TUPLE`, a `SET`, or the `ENTRIES` of a map of other keys than `String`s, each a `TUPLE` of its key and its value.
- A map is written by `begin_map(kind)`, `write_key(key)` before each value and `end_map`: a `MAP` of `String` keys, or a `RECORD`, a class, a struct or an anonymous struct, of a key for each field, as `keys` writes its name.
- So a format that does not tell the kinds apart leaves them unread, and writes a tuple as it writes an array.
- `fail(failure)` throws for what cannot be written, a `WriteFailure`: a `Cycle`, a class or struct that leads back to itself, whose `depth` is the count of lists and maps around it where it was entered, or `SameKeys`, two fields of a record that camel case writes as one `key`.

### Deserializer

- A scalar is read by the method of its type, which gives nil, and reads nothing, where the value is of another type: `read_bool(): Bool?`, `read_int(): Int?`, `read_uint64(): UInt64?`, `read_float(): Float?`, `read_string(kind): String?`, `read_binary(): Binary?` and `read_datetime(kind): Float?`, of which a time written without an offset from UTC is of local time for `LOCAL_DATETIME` and of UTC for `UTC_DATETIME`. `read_nil(): Bool` reads a nil if there is one.
- A list: `begin_list(kind)`, then `next_item(): Bool` before each item, false at the end.
- A map: `begin_map(kind)`, then `read_key(): String?` before each value, nil at the end. `skip_value` skips the value of a key that is no field.
- `begin_list` and `begin_map` throw where the value is of another kind, as a format words it.
- A union: `peek_kind(): Kind` gives the kind of the value, without reading it: `Kind.BOOL`, `Kind.NUMBER`, `Kind.TEXT` (a `String`, a `Binary`, a `Char`, an enum's member or a time), `Kind.RECORD` (a class or struct) or `Kind.OTHER`, and the member of that kind is read.
- std:serialize checks what is read, and gives the deserializer's `fail` a `ReadFailure` for what does not fit:
  - `Expected(what, found, text)`: a value of another type, out of its type's range, or that names no member of its enum, where `what` is expected, as `an Int8` or `a member of Color`. `found` is the value read, as `300`, and `text` a `String` read, as a `Char` of more than one character, which the format writes as it writes `String`s; where both are nil, the format says what is where it reads, as std:json says `found an array`. For a member not read, of a name that is none or of no name, `names` holds the enum's members' names, in their order, which `described(names)` follows with the names as the format writes them: `a member of Color (RED, GREEN)`.
  - `Miscount(count, more)`: a tuple of `count` items has more, or fewer.
  - `MissingKey(key)`: a record has no key of a field that needs one. After the last key, it is given for each field in turn that has no default, is not optional and was not given, of which the first throws.
  - `UnknownKey(key)`: a record has a key that is no field, where `unknown_keys` is `REFUSED`.
  - `Repeated`: an item of a set, or a key of a map of other keys, that came before.
  - `Refused(error)`: the error that a type's [own conversion](#a-types-own-conversion) threw for the value read.
- For each key of a record, the fields are compared in their order until one has it, all of them for a key that none has; the value of a key read twice is that of the last.

### Keys

- `AS_WRITTEN`: the fields' names.
- `CAMEL_CASE`: each `_` between another character and a lowercase ASCII letter left out, and the letter in uppercase, as `textDocument` for `text_document`, for formats such as the LSP's.
  - A leading `_`, one after another, and one before anything else, stay.
- The `String` keys of maps, which are data, stay as they are; keys of other types are written as any other value.
- Two fields that camel case writes as one key, as `ab_c` and `abC`, which would give a record two values of the key, are a `SameKeys` given to the serializer's `fail`: for std:json, `$.pair: two fields of the key "abC"`. Reading, the key is read into the first of them.

### Fields and defaults

```lerta
struct Options
  jobs: Int8 = 4
  files: String[]

[field.name for field in field_shapes<Options>()]  # ['jobs', 'files']
defaults<Options>()                                      # Partial<Options>(jobs: 4)
```

- `field_shapes<T>()` gives each field of the class, struct or anonymous struct `T`, an anonymous struct's in the order of their names, as the code that the compiler generates writes and reads it, as a `FieldShape`: its `name`, its `shape`, and `required`, whether a record read must give its key, as one without a default or an optional type must. A field computed at construction is written but not read, so it is never required.
- A `Shape` is a type as it is written and read: its `kind`, a member of `ShapeKind`, and its `name`, as `Int8`, `Color` or `Person`. An `INTEGER`, of any integer type but `UInt64`, has its range, `least` and `most`; a `MEMBER` the names of its enum's `members`, in their order; and its `items` are what an `ARRAY`, a `SET` or an `OPTIONAL` holds, the items of a `TUPLE`, the key and the value of a `MAP` (of `String` keys) or of `ENTRIES` (of other keys), and the members of a `UNION`. The others are `BOOL`, `UINT64`, `FLOAT`, `FLOAT32`, `STRING`, `BINARY`, `CHAR`, `LOCAL_DATETIME`, `UTC_DATETIME` and `RECORD`.
  - A type of its [own conversion](#a-types-own-conversion) is the shape of what it converts to.
  - A class, a struct or an anonymous struct is a `RECORD`, whose `fields()` gives its fields as `field_shapes` does, an anonymous struct's in the order of their names, each required unless optional; another kind gives none. They are made when it is called, so that a type that holds itself has them at each depth, and so a `Shape`, which holds that function, is no data to write: a join's row of a `user: User` and a `team: Team` gives the columns of each, `["#{field.name}.#{column.name}" for column in field.shape.fields()]`.
- `defaults<T>()` gives a [Partial](types.md#partial) of the fields of the struct `T` that have a default, each with its default's value, computed at the call; a default that reads another field with `@`, which needs the object, is left out. So `{ options..., defaults<Options>()... }` gives each field with a default its default.
- `T` is a class, a struct or an anonymous struct, or a type parameter that Serializable bounds, of which its type argument is checked: a struct for `defaults`, and neither of its own conversion nor a `LocalSeconds` or a `UTCSeconds`, which are not written by their fields, as `Celsius is written as the value of its serialize, not by its fields` and `UTCSeconds is written as a time, not by its fields`. They take no arguments.
- Why: code that works on a type's fields, as [std:args](std.md#stdargs) does to read the command line into a struct and show its defaults, would otherwise find them through a `Deserializer` of its own, which can only stand in a value for each required field and let the type's code run on it.

## std:enums

| Name | |
|---|---|
| `Enum` | The interface of the [enums](types.md#enums), which only bounds type parameters, as `<E: Enum>`. |
| `parse<E: Enum>(text: String): E?` | The member of `E` whose text is the `String`, or `nil`: `parse<TokenKind>('(')`. |
| `members<E: Enum>(): E[]` | The members of `E`, in the order declared. |

- The type argument is written, as no argument tells it.
- `Enum` is satisfied by the enums only, which the compiler tells, as it does for [Serializable](#serializable). Its members, `to_string: () -> String` and `equals: (Self) -> Bool`, let an `E` give its text and be compared, as an enum is: `a == b`, `members<E>().index_of(e)`.

## std:json

```lerta
import decode_json, encode_json from 'std:json'

text := encode_json([1, 2])  # '[1,2]'
xs := decode_json<Int[]>(text)
```

| Name | |
|---|---|
| `encode_json<T: Serializable>(value: T, { keys: Keys = AS_WRITTEN }): String` | The value as JSON, with no whitespace, a value of any [Serializable](#serializable) type. |
| `decode_json<T: Serializable>(text: String, { keys: Keys = AS_WRITTEN, unknown_keys: UnknownKeys = SKIPPED }): T` | The value of type `T` that the text holds, with whitespace around its parts and nothing but whitespace after it. Throws a `JSONError` for text that is not JSON, does not fit `T` or nests arrays and objects more than 128 deep. |
| `JSONError` | The error of `decode_json`, and of `encode_json` for a value that holds itself or that camel case cannot write (below), a struct of a `message`. |

### Types

| Lerta | JSON |
|---|---|
| `Int` and the other integer types | A number written as an integer, without a fraction or an exponent, in the range of the type: `$.size: expected a Byte, found 256`. |
| `Float`, `Float32` | A number, written as the type's `to_string` writes it. One that is not finite as one of the type, as `1e400`, is none, and an infinity cannot be written: `$.x: inf, which JSON cannot hold`. |
| `Bool` | `true` or `false`. |
| `String` | A string. `encode_json` escapes `"`, `\` and the control characters. `decode_json` reads every escape of JSON, a surrogate pair as one code point, but no lone surrogate. |
| `Binary` | A string of its bytes in base64 (RFC 4648), with its `=` padding. `decode_json` takes only that, with the bits that the padding leaves over zero, so that each `Binary` has one text. |
| `T?` | `null` for nil, otherwise as `T`. |
| `T[]` | An array. |
| tuples | An array of as many items. |
| `Char` | A string of it alone. |
| `Set<T>` | An array of its items, in their order; `decode_json` takes no item twice: `$[2]: the same as one before`. |
| `Map<String, V>` | An object, of the entries in their order. |
| `Map<K, V>` of other keys | An array of the entries in their order, each an array of its key and its value: `[[1,"one"]]`; `decode_json` takes no key twice. |
| classes and structs of their [own conversion](#a-types-own-conversion) | What `serialize` gives. |
| classes, structs, anonymous structs | An object, of a key for each field, as [`Keys`](#keys) writes its name, in the order of the fields (below). |
| enums | The member's text, as `to_string` gives it, as a string. |
| unions | The member, as it is written alone (below). |

- **Objects.** `decode_json` reads the fields that the constructor takes, and constructs the object as a call does, running its `init`.
  - A field with a default, or of an optional type, may be left out, and is then its default, or nil.
  - A key that is no such field, as one of a field given by an initializer alone, is skipped, or refused as [`unknown_keys`](#stdserialize) says.
  - A key may not be given twice.
- **Unions.** `decode_json` takes the member that the kind of the JSON value tells: a number, `true` or `false`, a string or an object.
  - So the members must be of different kinds. A union of two number types, as `Int` and `Float`, of two that are strings, as `String` and `Binary`, a `Char` or an enum, or of two classes or structs, does not satisfy `Serializable`.
  - Nor does a union with an array, a set, a map, a tuple or an anonymous struct as a member, so far.
  - A value of no member's kind is an error: `$.id: expected Int | String, found an array`.

### JSONError

- Its message gives the path to the value it is about: `$` for the whole value, `[i]` for an item of an array and `.name` for the value of a key.
- Then what was expected and found: `$.items[1]: expected an Int, found 2.5`.
- For an object: `$.position: missing the key "line"` and `$.kind: the key "kind" twice`. For an enum: `$.color: expected a member of Color ("RED", "GREEN"), found "BLUE"`.
- What is found is written as one of: a number as it is written, `null`, `true`, `false`, `a string`, `an array`, `an object`, `a number that is not JSON`, a character in quotes, or `the end of the text`.
- A string that does not end, an escape that is not JSON, a lone surrogate and a control character in a string give messages of their own.
- **Cycles.** `encode_json` throws a `JSONError` for a value that holds itself, through any of its parts, naming the path to where it does and the path it comes back to: `$.children[0].parent: a cycle back to $`.
  - An object reached twice otherwise is written twice.
  - Only the classes and structs whose types can hold themselves are looked for.
