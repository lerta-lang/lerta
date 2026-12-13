# Objects

The planned design of classes and structs, interfaces, generics and equality.

## Classes and structs

- **Function fields.** A function literal member declared `var`, `var on_hover = -> log 'hover'`, is a function field held per instance, so that it can be replaced (class only). One declared with `:=` stays a method, except in `args`, where it is a function field that a constructor may replace, as a callback. The difference in representation follows from whether reassignment is allowed.
- **Derived fields.** A struct's field whose initializer reads `@`, `area := @r * @r * PI`, is not a constructor argument, and a spread computes it again, as a class's computed field. One that does not read `@`, `step := 1`, stays an argument with a default.
  - Why: now `Circle(r: 2, area: 1)` is allowed, and `Circle(c..., r: 10)` keeps the `area` of `c`, so a field computed from others can disagree with them, and `==` compares that.
  - To settle with it: what `to_literal`, `==` and std:json do with such a field.
- **Constructors as functions.** Constructing a class or struct, `Circle(r: 1)`, is also a call to a constructor that takes an anonymous struct with the type-only fields.
- **Definite assignment.** Definite assignment analysis replaces the rule that an initializer may read only the fields set before it through `@` ([the reference](../reference/objects.md#members)). `@` still cannot leak before all the fields are initialized, but an initializer may use it otherwise, as by calling a method that reads only those fields.
- **Local types.** Classes, structs, enums and type aliases declared inside a function, visible in its scope.
  - Their methods and initializers do not see the function's locals, so that a type does not become a closure.
  - `export`, `import`, `extend` and `extern` stay at the top level, where a module's names and the reach of its extends are decided.
- **Static members in extends,** which an extend has none of now ([static members](../reference/objects.md#static-members)), so that a builtin type has functions that make it, as a class or struct has, as `URL.parse` gives a `URL?`. A value read from a `String` is not one: it is a method of the `String`, as `parse_int` and `parse_hex` are.
  - To settle with it: whether only std's extends of builtin types may declare them, or any extend, which would let a module add functions to another's type, in effect, as an extend's methods are, only where it is imported.
- **Static values.** A static member may hold a value that is no function, `static table := 'teams'`, read as `Team.table`. Now it is a function only ([static members](../reference/objects.md#static-members)).
  - It is a `const`. A [static interface member](../reference/objects.md#static-interface-members) may then be of any type, `static table: String`, which a type parameter that the interface bounds reads as `T.table`.
  - Why: a value that belongs to a type, as the name of the table that a struct's rows are read from, is otherwise a function that gives it, called wherever it is read.
  - To settle with it: when its initializer runs, as a top-level `const`'s where the type is declared or at its first read, and what it may name of the types declared after it; whether one may be `var`.
- **Field references.** `Field<T, V>` is a builtin type of a field of a class or struct `T` whose values are `V`s. It holds the field's `name`, a `String`, and reads the field of an object, `field.get(person)`.
  - Where one is expected, a field named by its type, `Person.age`, is one, as it is a function where a function is expected ([functions as values](../reference/functions.md#functions-as-values)); so is the field's [name alone](language.md#syntax).
  - Only a field that the code may read makes one: not a method, and not a [private](../reference/objects.md#private-members) field outside its module.
  - Why: code that works on a field by its name, as one that builds a query from `where(Person.age, '>=', 18)` or the columns of a table from the fields given, otherwise takes the name as a `String`, which nothing checks against the type, nor its value against the field's type. The name is known where the reference is written, as the names that [`write_field`](../reference/std-data.md#serializer) takes are, so it needs no type information at run time.
  - `Field<T>` is one of a value of any type, which every `Field<T, V>` converts to, for the fields of several types that one list holds, as the columns of an index, `index(team_id, name)`. It holds the `name` alone.
  - To settle with it: a path of fields, `Person.team.name`.
- **`Partial<T>`,** a builtin type of values that hold some of the fields of a struct `T`, each with a value of the field's type.
  - Where one is expected, `{ name: 'ann', team_id: nil }` makes one: each name must be a field of `T`, and each value fit the field's type. A field left out is not one given `nil`.
  - It is [Serializable](../reference/std-data.md#serializable) if `T` is: written as a record of the fields it holds, in the order of `T`'s, and read from a record of any of them.
  - A generic function may take a `Partial<T>` of its type parameter; the names are checked where it is called.
  - Why: the values to change in an object, as the body of an HTTP `PATCH`, the columns of an `UPDATE` or the options that override a default, are otherwise a struct of optional fields written beside `T`, which cannot tell a field left out from one set to `nil`, or a map, whose names and values nothing checks.
  - To settle with it: how one field is read, as an optional result cannot tell a field left out from an optional field that holds `nil`; whether a `T` converts to one that holds every field; a spread of one over a `T`, `{ person..., changes... }`, where now a spread is the only one; whether `T` may be a class.

## Interfaces

What is implemented, interfaces as bounds and as types of values, is in [the reference](../reference/objects.md#interfaces). Planned:

- Values of `Int`, `Float`, `Bool`, `Byte` and enums in interface values, which are not references: the itab then tells whether the data is one.
- **Members that a type may leave out.** `name?: Type` declares a member, static or not, that a type satisfies the interface without. Read through the interface, it is a `Type?`: `nil` of a type without it.
  - A type that has it has it of `Type`, as any member's.
  - Why: what only some of the types declare, as the indexes of a table or a function to call when a value is closed, is otherwise a member that each of the others declares empty.
  - To settle with it: a member whose name is mistyped is one left out, which nothing reports. A warning of a static member that nothing reads, as of an [unused name](../reference/errors.md#unused-names), would.
- **Several bounds** of one type parameter, `<T: Model & Serializable>`: the type argument must satisfy each, and the body reaches the members of all. Members of one name in two of them must be of one type.
  - Why: a function that needs both what a type declares and what the compiler tells of it, as a `static table` and [Serializable](../reference/std-data.md#serializable), which no interface can name together, otherwise takes the first as an argument.

## Equality

- `==` on interface values, and interface values as `Map` keys, by the equality of the values they hold.

## Open questions

- Of generic bodies, checked at definition (see [generic functions](../reference/functions.md#generic-functions)):
  - whether an optional type argument stays allowed, which a type that the body writes may not take, as a `Set<T>`'s key;
  - whether a `Numeric` bound, under which a number literal is a `T`, is worth a new implicit conversion. It would also settle `sum` of [Iterables](../reference/collections.md#iter), whose default `zero` of `0` is an error for a `String[]` now: `sum()` fails to compile where `sum('')` is needed.
- Whether an extend should be in effect beyond the modules that import its module directly.
- Whether a class or struct may name several interfaces it satisfies (`struct S: A, B`), and what it does when two give a field of the same name.
- Whether an interface may declare a writable member (`var count: Int`, satisfied only by a class's `var` field). Its members are read-only for now (see [the reference](../reference/objects.md#interfaces) for why); reconsider if that proves limiting.
- How to convert an interface value to another interface. The concrete type is unknown until run time, so a static itab is not enough: forbid it, or generate one at run time.
