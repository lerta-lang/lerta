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
- **Static members in extends,** which an extend has none of now ([static members](../reference/objects.md#static-members)), so that a builtin type has functions that make it, as a class or struct has: `Binary.from_hex(text)`, `Binary.from_base64(text)` and `Binary.from_base64url(text)`, giving `Binary?`, the inverses of `to_hex`, `to_base64` and `to_base64url`, as `URL.parse` gives a `URL?`.
  - Wanted once something decodes hex or base64 outside std:json, whose decoder is internal.
  - To settle with it: whether only std's extends of builtin types may declare them, or any extend, which would let a module add functions to another's type, in effect, as an extend's methods are, only where it is imported.

## Interfaces

What is implemented, interfaces as bounds and as types of values, is in [the reference](../reference/objects.md#interfaces). Planned:

- Values of `Int`, `Float`, `Bool`, `Byte` and enums in interface values, which are not references: the itab then tells whether the data is one.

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
