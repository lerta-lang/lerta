# fmt

What `lerta fmt` (see [the compiler](compiler.md#fmt)) checks, and what `--fix` rewrites.

## Paths

- The paths are files, and directories, whose `.lerta` files it takes, in the order of their names and through the directories inside them, but for those whose names start with `.`.
- No path is a usage error.

## Reports

- It reports each place where the file is not in the style, as a diagnostic is:

  ```
  <path>:<line>:<column>: <message> (<rule>)
  ```

  - each gap between its tokens and comments that the style decides otherwise: the spaces, the line start and its indentation, the blank lines;
  - each [rewrite](#rewrites) of its tokens that the style asks for.

  The rule is named by its heading in the style: the one that decides the gap, or that asks for the rewrite; [Exported return types](#exported-return-types), which the style does not ask for, by its heading here.
- What a rewrite changes in the layout of the statement that holds it is reported once the rewrite is made.
- A comment that it cannot place where it is, as one after a `(` that opens an operand, is reported under [Comments](style.md#comments) with a message saying to move it, and its statement keeps its gaps as written.
- A line over 100 columns that it keeps or writes, such as one of a comment, a string, an operation that stays on one line (see [Long operations](style.md#long-operations)) or a condition (see [Long lists](style.md#long-lists)), which it cannot break, is reported under [Line length](style.md#line-length) with a message saying to shorten it by hand: one that it keeps at its 101st column, but one [kept as written](#code-kept-as-written).

## `--fix`

- Writes the files that differ instead of reporting them: rewritten, and laid out, in rounds, as a rewrite may enable others, until nothing changes, for at most 32 rounds.
- Reports what remains: the lines over 100 columns, and the rewrites that are only reported, which are left to be made by hand:
  - those of the [rewrites](#rewrites) below that say so;
  - a `not` of an `and` or an `or` (see [Negated conditions](style.md#negated-conditions));
  - a postfix form that goes in a block but whose head takes several lines (see [Postfix forms](style.md#postfix-forms));
  - the parentheses that clarify a value whose end it cannot find, as one that ends with `is T` (see [Parentheses](style.md#parentheses));
  - a two-way value written `c then a else b` where it fits neither on its line nor on the next, which an `if` then writes (see [Branches](style.md#branches)); one written as an `if` that fits on a line so it rewrites, with the parentheses that a part needs there, where it is the value of a declaration, an assignment or a `return`, or, giving a value other than `void`, the end of a function;
  - a long two-way value or a chain of them where no block can take it, as in an operand, or that takes several lines (see [Branches](style.md#branches));
  - a comprehension on one line with a long part where it cannot write it with its `for` first, as in an argument, or with more `for`s (see [Comprehensions](style.md#comprehensions));
  - a spread comprehension (see [Spreads](style.md#spreads));
  - a body inside brackets whose multi-line literal more items follow (see [Function bodies](style.md#function-bodies));
  - a change of the layout that a rewrite of tokens would make, as the commas between items or the brackets of a literal, where it would take out a comment;
  - a comment that it cannot place;
  - a declared name in another case than its kind's (see [Naming](style.md#naming)).

## What it keeps

- The comments, and the blank lines, at most one in a row, adding one before a comment that starts a paragraph (see [Blank lines](style.md#blank-lines)).
- The spelling of literals, such as `0xFF` and the escapes of a string, but `'...'` for a string that can be written so.
- The names of a destructuring.

## Exit code

- 1 if:
  - a file differs (without `--fix`);
  - a file holds what remains after `--fix` (with `--fix`);
  - a path names nothing (`'<path>' is not a file or a directory`);
  - a file is not valid UTF-8 or does not parse (its compile error is reported);
  - the [self-check](#self-check) finds a fault of the formatter.
- 0 otherwise.
- The other files are still taken.

## Self-check

- Before it reports or writes, it parses the text that it writes, after each round.
- If that does not parse, or is another program than the rewrites make, which would be a fault of the formatter, it reports `<path>: its rewrites would not parse: <error>, which is a fault of the formatter`, or `... would change the program ...`, or `... would make the program fail to check ...` where the program checked, `its layout ...` for the layout, and leaves the file.

## Programs checked

The rewrites below depend on the checking of a program that holds the file.

- It reads the modules that the program imports.
- A file given that no other file given imports is the entry module of a program, checked once for all the files given that it holds. The other files given are checked as their own.
- If the program does not check, the types of its entry module are kept and its errors are not reported. The other files it holds are checked as the entry modules of their own programs.
- A file of a module of std, in a directory `std/` that holds `builtins.lerta`, as the repository's, is checked as that module, `std:<name>`, which may declare what only std may, with the modules of std that are not given as the compiler's files hold them.

## Rewrites

| Rewrite | Style rule |
|---|---|
| [Type annotations left out](#type-annotations-left-out) | [Type annotations](style.md#type-annotations) |
| [Enum members written alone](#enum-members-written-alone) | [Expected types](style.md#expected-types) |
| [Structs constructed with `{}`](#structs-constructed-with-) | [Expected types](style.md#expected-types) |
| [Types written once](#types-written-once) | [Expected types](style.md#expected-types) |
| [Exported return types](#exported-return-types) | [Type annotations](style.md#type-annotations) |
| [Named arguments written in records](#named-arguments-written-in-records) | [Shorthand](style.md#shorthand) |
| [Records of named arguments left out](#records-of-named-arguments-left-out) | [Shorthand](style.md#shorthand) |
| [Values written alone](#values-written-alone) | [Values alone](style.md#values-alone) |
| [Default comparisons left out](#default-comparisons-left-out) | [Default comparisons](style.md#default-comparisons) |
| [Sort keys written with `sorted_by`](#sort-keys-written-with-sorted_by) | [Sort keys](style.md#sort-keys) |
| [Default separators left out](#default-separators-left-out) | [Default separators](style.md#default-separators) |
| [Last items written with `last`](#last-items-written-with-last) | [Last items](style.md#last-items) |
| [Pushes of each item written with `append`](#pushes-of-each-item-written-with-append) | [Appends](style.md#appends) |
| [Constants of joined lines written as literals](#constants-of-joined-lines-written-as-literals) | [Joined lines](style.md#joined-lines) |
| [Bytes compared as literals](#bytes-compared-as-literals) | [Binary literals](style.md#binary-literals) |
| [Arrays of Iterables left out](#arrays-of-iterables-left-out) | [Iterable arguments](style.md#iterable-arguments) |
| [Chars added themselves](#chars-added-themselves) | [Char concatenations](style.md#char-concatenations) |
| [Found tests written with `any`](#found-tests-written-with-any) | [Found tests](style.md#found-tests) |
| [Membership tests written with `in`](#membership-tests-written-with-in) | [Membership tests](style.md#membership-tests), [Negated in tests](style.md#negated-in-tests) |
| [Membership lists written with `in`](#membership-lists-written-with-in) | [Membership lists](style.md#membership-lists) |
| [Range tests written with `in`](#range-tests-written-with-in) | [Range tests](style.md#range-tests) |
| [Ranges written with fewer parts](#ranges-written-with-fewer-parts) | [Ranges](style.md#ranges) |
| [Emptiness tests written with `is_empty`](#emptiness-tests-written-with-is_empty) | [Emptiness tests](style.md#emptiness-tests) |
| [Arms of one body](#arms-of-one-body) | [Shared arm bodies](style.md#shared-arm-bodies) |
| [Cases of types written with `is`](#cases-of-types-written-with-is) | [Union cases](style.md#union-cases) |
| [Cases of one arm written with `if`](#cases-of-one-arm-written-with-if) | [Branches](style.md#branches) |
| [Copies written as spreads](#copies-written-as-spreads) | [Spreads](style.md#spreads) |
| [Casts left out](#casts-left-out) | [Redundant casts](style.md#redundant-casts) |
| [Returns alone left out](#returns-alone-left-out) | [Implicit return](style.md#implicit-return) |
| [Unused names left out](#unused-names-left-out) | [Unused names](style.md#unused-names) |

- None is made in the body of a generic function, whose instances may give its values other types.
- Those that say they are only reported are left to be made by hand: `--fix` does not make them.

## Type annotations left out

It leaves out the types written in the file that its checking shows the checker can infer, of those that the style leaves out:

- a parameter's type that the function type expected, or a literal default, gives it;
- a variable's or a field's type that its value has of its own, not from where it is:
  - of an array, a map or a tuple, the type that its parts have so;
  - of a conditional, a `case`, an `if` or a `try`, the type that its branches give together;
- a return type that the results give in this way, together (`T` and `nil` give `T?`), in a `Promise` for a function that awaits, or `void` for a function that gives no value; but not that of a function that uses itself, directly or through other functions, nor of one that its package exports (see [Exported return types](#exported-return-types)).

Not where the type comes from where it is:

- an empty array or map;
- a number that the type makes a `Byte` or a `Float`, a `Binary` literal of one byte that it makes a `Byte`;
- a member of an enum, a function literal;
- a call of a generic function or a construction of a generic type.

Besides:

- It does not leave out the other types that the checker could infer, such as those of functions that call each other.
- It keeps a type that names an import, which leaving it out could leave unused.
- It is checked: once the rounds end, the types of the declarations and the functions of the program rewritten, checked again, must be those of the file; where they are not, or the program does not check, it keeps every type of the file.

## Enum members written alone

- It writes a member of an enum written with its enum, `E.MEMBER`, alone where `E` is expected and nothing takes the name.
- Not where the expected type comes from the member only as it is written:
  - the left operand of `==`;
  - the first item of an array;
  - an argument of a call of a generic function for a parameter whose type names a type parameter.

## Structs constructed with `{}`

- It writes a construction of a struct, `S(x: 1)`, as `{ x: 1 }` where `S` is expected.
- Not where the expected type comes only from the other items of an array or a map, nor as the left operand of `==`.
- A construction without parentheses is written so too, its arguments running to the end of its line or of the block below it: `{` for the name, and `}` after the arguments, on a line of its own where they take lines.
- A construction of type arguments is only reported.

## Types written once

- It writes the type of a variable or a field without one, from the values that give it: the items of an array literal, or else the value itself, or the values of its branches, of `then`/`else`, a `case`, an `if` or a `try`, and of those inside them.
- It writes the return type of a function without one that is the value of such a variable or field, from its results: the values that it returns and its last value, and the values of their branches likewise. Not of a function that awaits or yields, nor of a generic one or one in generic code.
- Where two or more of those values, of the type or of the type that it makes optional, are members of the enum written with it, `E.A`, whose names nothing takes, or constructions of the struct, not generic, that give an argument but a value alone: or one or more, for the items of an array of a struct.
- The type is written as the first of them names it, `[]` after it for an array, and `?` for an optional; in the same edit, each of them is written alone or as a record, as without them the type would be left out again (see [Type annotations left out](#type-annotations-left-out)): `xs := [E.A, E.B]` as `xs: E[] = [A, B]`, `f := (n: Int) -> n == 0 then S(x: 0) else S(x: n)` as `f := (n: Int): S -> n == 0 then { x: 0 } else { x: n }`.

## Exported return types

- It writes the return type of a function or a method that its package exports without one (see [packages](modules.md#packages)), as the checker infers it: `export area := (side: Float) -> side * side` as `export area := (side: Float): Float -> side * side`.
- It only reports one that is generic, or whose type names what the module does not name as it is.
- One whose declaration writes its type, `export area: (Float) -> Float = (side) -> side * side`, needs none, and the types of its literal are left out as those of any literal where a function type is expected (see [Type annotations left out](#type-annotations-left-out)).

## Named arguments written in records

- It writes the named arguments of a construction of a class or a struct, or of a call of named parameters, one of which is a variable of its name, `Point(y: 2, x: x)`, in a record, where each such is the name alone, `Point({ y: 2, x })`.
- Not those of a construction of its one argument by its name, `Box(value: value)`, which it writes as the value alone, `Box(value)` (see [Values written alone](#values-written-alone)); nor of one with a spread, nor of one that it writes as a record itself (see [Structs constructed with `{}`](#structs-constructed-with-)).
- Around the arguments on the line of the parentheses, or on lines of their own between them, `Point({` and `})`; of a call without parentheses, those on the line of its callee, or in a block below it, `Point({` and `})` then. It only reports the others.

## Records of named arguments left out

- It writes a record that gives the named arguments of a call or of a construction, `fetch(url, { method: 'POST' })`, `Point({ x: 1, y: 2 })`, without braces, `fetch(url, method: 'POST')`, `Point(x: 1, y: 2)`, where none of its fields is a variable of its name (see [Named arguments written in records](#named-arguments-written-in-records)).
- Not an empty record, nor one that starts its line or takes lines of a call without parentheses, where named arguments would not parse.

## Values written alone

- It writes a construction of a class or a struct that gives by its name only the one argument that must be given, `ValueError(message: 'bad')`, as its value alone, `ValueError('bad')`.
- Not where the value is a name of another argument of the type, which alone would give that argument instead, nor the same field of another value, which is a spread (see [Copies written as spreads](#copies-written-as-spreads)), nor a record, `{ message: 'bad' }`, nor where the value is a record, which alone would give its fields as the arguments.

## Default comparisons left out

- It writes `xs.sorted((a, b) -> a.compare(b))` of an array, whose comparison is that which `sorted` takes by default, as `xs.sorted()`, and so for `sort`, with or without parentheses.

## Sort keys written with `sorted_by`

- It writes `xs.sorted((a, b) -> a.k.compare(b.k))` of an array, where `k` is the same path of fields of both items, as `xs.sorted_by((a) -> a.k)`, and so for `sort`, as `sort_by`.
- Not of a call without parentheses.

## Default separators left out

- It writes `xs.join('')` of an array or an Iter of strings or chars as `xs.join()`.

## Last items written with `last`

- It writes `xs[xs.length - 1]` as `xs.last()!`, and `xs[..(xs.length - 1)]` as `xs.all_but_last()`, of an array `xs` that runs no code; but not `xs[xs.length - 1]` of optional items, as `!` would take out an item's nil too.
- `all_but_last` gives an empty array for an empty one, where the slice throws; so the rewrite changes what a program does only where it would throw.

## Pushes of each item written with `append`

- It writes `xs.push y for y in ys` as `xs.append ys`, where `xs` runs no code and is an array of the items of the array `ys`.
- Only of the postfix form; a loop in a block takes it first (see [Postfix forms](style.md#postfix-forms)).
- Not where `xs` is written as `ys`, a push of each item onto the array itself, which never ends, while `append` ends; one through another name, as `b := a` before `b.push x for x in a`, is not told apart, and ends once written so.

## Constants of joined lines written as literals

- It writes the list of a constant whose every read is `name.join("\n")` as one multi-line literal, and each read as `name`; a list joined at once is written so wherever the program does not check too.
- Not a top-level constant that the body of a generic function names, which its checking goes through only for its instances, where it may not see a read.

## Bytes compared as literals

- It writes `b'x'[0]` as `b'x'`, of a literal of one byte, where `==` or `!=` compares it with a `Byte`, which makes the literal one.

## Arrays of Iterables left out

- It writes `Set(xs.to_array())` as `Set(xs)`, and so for `Map()`, where `xs` is an array, an Iter, a map or a set, as they take any Iterable.

## Chars added themselves

- It writes `s + c.to_string()` of a `String` `s` and a `Char` `c` as `s + c`, and `s += c.to_string()` as `s += c`, as `+` of a `String` appends a `Char`.

## Found tests written with `any`

- It writes `xs.find(f) != nil` as `xs.any(f)`, and `xs.find(f) == nil` as `not xs.any(f)`, where `xs` is an array, an Iter or a map, whose items `find` takes only where they are not optional, so its nil is only that of none found.

## Membership tests written with `in`

- It writes `xs.contains(x)`, a call of `contains` of one argument, as `x in xs`, and `not xs.contains(x)` as `x not in xs`.
- Only where the object and the argument are names, `@`, fields of them or literals, which run no code, and the call gives a `Bool`.
- Not in an interpolation, which is kept as written.

## Membership lists written with `in`

- It writes a run of two or more tests of one value joined by `or`, `x == A or x == B`, as `x in [A, B]`, and by `and`, `x != A and x != B`, as `x not in [A, B]`, in a chain of `or`s or of `and`s, which may hold other tests before or after them.
- Only where `x` is a name, `@` or a field of them, which runs no code, of an integer, a `Char`, a `Bool`, an enum or a `String`, and each item is a literal, a member of an enum or a constant: `in` then evaluates `x` once and makes no array, and the items run no code that `or` would have skipped.

## Range tests written with `in`

- It reports two comparisons joined by `and` that test a value against a start and an end, `x >= a and x <= b` or `a <= x and x < b`, the second either way round, which may be written `x in a..=b` or `x in a..b`, after the `and`s before them in a chain. They are only reported.
- So for two joined by `or` that test it outside, `x < a or x > b` or `x < a or x >= b`, which may be written `x not in a..=b` or `x not in a..b`, after the `or`s before them.
- Only where the value, written the same in both, and the end are names, `@`, fields of them or literals, which run no code, as `and` evaluates the end only where the first holds, and `or` only where it fails, and the value is a number or a `Char`.
- Not in the places that [membership tests](#membership-tests-written-with-in) are not written in.

## Ranges written with fewer parts

- It writes a range `a..(b + 1)` as `a..=b` where `b` is an integer, as the ends of a range in a `for` or an index are. The range then no longer throws where `b + 1` would overflow.
- In an index, it leaves out:
  - a start `0`, but where no end follows;
  - an end that is the length of what it indexes, `xs[i..xs.length]` written `xs[i..]`, where that is a name, `@` or a field of them, written the same.

## Emptiness tests written with `is_empty`

- It writes these as `x.is_empty()` or `not x.is_empty()`:
  - a test of a length against 0, `x.length == 0`, `x.length != 0` or `x.length > 0`, the first two with the operands either way round;
  - a comparison of a `String` with `''`, `s == ''` or `s != ''`, either way round too.
- It writes `not (x.length != 0)` as `x.is_empty()`.
- Only where `x` is an array, a map, a set, a `Binary` or a `String`, whose `is_empty` std gives; not that of another type, nor of an optional.
- Not in an interpolation, which is kept as written.

## Arms of one body

- It reports arms of a `case` with a subject next to each other whose bodies are written alike, which may be one arm of their patterns, in their order. They are only reported.
- Not where the body may read the subject, whose type narrowing to the union of their types would change there:
  - a name, or a path of fields from one, where the body names that name;
  - a path of fields from `@`, which a method may read through;
  - any other subject but a call, or a path of fields from one.
- Not an arm of `nil`, nor arms with a comment from the line where the first starts, which the arm kept could not hold where it is.

## Cases of types written with `is`

- It writes a `case` of types with one arm that gives `true` and an `else` that gives `false`, `case x` / `when A, B then true` / `else false`, as `x is A | B`, and one that gives them the other way round as `x is not A | B`.
- Only a `case` that is a statement or the whole value of a declaration or an assignment, as `y := case x`, whose subject is a name, a path of fields, a call or an index, and whose patterns are on the line of `when`. One whose arms each return is first written as a `return` of it (see [Branches](style.md#branches)).
- Not an arm of `nil`, nor a `case` that holds a comment, which the test could not hold; that is only reported.

## Cases of one arm written with `if`

- It writes a `case` of one arm and `else` as an `if` and its `else`, which `else pass` is left out of:
  - one without a subject as an `if` of its condition;
  - one of types, `when A, B`, as `if x is A | B`;
  - one of values, `when a` or `when a, b`, as `if x == a` or `if x in [a, b]`.
- Only a `case` that is a statement or the whole value of a declaration or an assignment, whose subject is a name, a path of fields, a call or an index, and whose patterns are on the line of `when`; those of values only where each is a name, a path of fields from one or a literal, and the subject is not of an optional.
- Not a `case` without `else`, which handles each type or member of its subject; nor one with an arm of `nil`, or whose arm is `pass`; nor one that gives or returns a Bool literal in each branch, which for types is a test of their union (see [Cases of types written with `is`](#cases-of-types-written-with-is)).
- Not one with a comment before its first arm or its `else`, which would go elsewhere in the `if`; that is only reported.

## Copies written as spreads

- It reports a construction whose named arguments copy the fields of the same names of one value, `Point(x: 1, y: p.y)`, which may be written with a spread of that value first and the other arguments, `Point(p..., x: 1)`. It is only reported.
- Only where:
  - the value is a name, `@` or a path of fields from one;
  - it is of the type constructed;
  - the construction gives every argument, as the spread would give those it leaves to their defaults;
  - the arguments before the last copy that are not copies have no effects, which the spread, read first, could see.

## Casts left out

- It leaves out a cast that throws, `x as T!`, of a value that is a `T` already, as narrowing makes it, where the checking shows it.

## Returns alone left out

- It leaves out a `return` alone that ends a function where the statement before it gives no value, which would otherwise be the function's: `xs.pop()` keeps the `return` after it.
- A `return` with a value is left out whether or not the program checks; one before an `if`, a `case` or a `try` on the lines below it whose lines hold a `"""` or `'''` literal, which moving them would change, is only reported.

## Unused names left out

- It leaves out the names that an import takes and the module never uses, with the commas between them.
- An import that takes no name that is used, or a module alias that is not, is only reported, as the import runs the module's top-level code and brings its extends: `import 'module'` keeps them.
- So is one whose last name left out a comment follows, which would then follow a name kept.
- Not an import that exports its names, which the modules that import it use.

## Code kept as written

```lerta
identity := [  # fmt: skip
  1, 0
  0, 1
]
```

| Comment | Keeps |
|---|---|
| `# fmt: skip` that ends a line | that line |
| `# fmt: skip` on a line of its own | the next line of code |
| `# fmt: off` up to `# fmt: on`, or to the end of the file | the lines between |

- A line of a statement on lines of its own keeps all the lines of the statement, or of the innermost one, where statements in its blocks hold it:
  - a line of an `if`'s block keeps that statement alone;
  - one of a list keeps all of it;
  - an arm on the line of its `when` keeps the whole `case`, and a member the whole class.
- The statement keeps its gaps as written, and no rewrite is made in it.
- A statement on lines that hold a [`;`](syntax.md#statements) is not kept, as it shares a line with another.
- It is indented as its block is, and its lines after the first as much deeper or shallower than the first as they were, but none shallower than the first column.
- The blank lines and the comments between such statements are printed as elsewhere.
- A file in which `# fmt: off` comes before the code, and no `# fmt: on` after it, is not even parsed. It is left as it is written, blank lines and comments too, and reported in nothing, even if it does not parse.
