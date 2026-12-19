# Functions

## Declaring functions

```lerta
gcd := (a: Int, b: Int): Int ->
  return a if b == 0
  gcd b, a % b

square := (x: Int) -> x * x
greet := -> print 'hello'
```

- A function is declared as a top-level `const` whose value is a [function literal](#function-literals): `(<parameters>): <return type> -> <body>`.
- A function literal held by a local `const` is a [function value](#function-values) instead. Unlike a top-level function, it cannot be generic.
- Where its return type is written, on it or on the declaration, which then gives its type before its body is checked, it is seen from the start of its block, as top-level functions are from anywhere: it calls itself, local functions call each other in whichever order, and the block reads it before its declaration.
  - Read before its declaration, it is a closure made there, of what it captures. So what it captures of the block must be declared there, or where the block makes the function literal reading it: `'later' is read before 'base', which it captures, is declared`. And what it captures must there be as narrow as its declaration sees it: `'g' is read where 'o' is String?, but captures it as String`.
- Parameters are `name: Type`. With no parameters, `()` may be omitted.

### A declared function type

A top-level function's declaration may write its type, a function type, as any `const` may: `greet: Handler = (name) -> "hello, #{name}"`.

- The function then has that type, and its literal is checked against it, as a local's literal is checked against the type expected:
  - the literal may leave out the types of its parameters;
  - its results need only fit the return type, which may be wider, as `Int?`;
  - a `Promise` there is settled (see [functions that await](#functions-that-await)).
- The types that the literal writes must agree with the declared one.
- The literal cannot be generic, variadic or have defaults, which a function type cannot tell.

### Defaults

A parameter of a top-level function or a method may have a default, `name: Type = value`, which a call may leave out: `greet('a')` calls `greet := (name: String, greeting = 'hello') -> ...` with `'hello'`.

- The parameters after one with a default must have defaults too. A call leaves out some of them from the last.
- The type may be left out when the default is an `Int`, `Float`, `String` or `Bool` literal.
- A default is computed at each call that leaves it out, in order, before the body runs.
- It sees the names of the function's module, `@` in a method and the parameters before it. It cannot `return`, `break` or `continue`.
  - It does not see the names of a parameter taken apart (see [destructuring](types.md#destructuring)), which are declared as the body starts.
- A default of a generic function or method is checked for an instance only where a call leaves it out, so that it need fit only the type arguments of such calls. With `total := <T: Add<T, T>>(xs: T[], zero: T = 0)`:
  - `total([1, 2])` takes 0 as an `Int`;
  - `total(['a'], '')` gives its own zero;
  - `total(['a'])` is an error at the call, `expected String, got Int (in the defaults of total<String>)`.
- A default belongs to the declaration, not to the function's type: a function used as a value takes every argument. A [named parameter](#named-parameters)'s does not.
- A function literal elsewhere cannot have defaults so far.
- A last parameter of an anonymous struct has no default, as a call gives its fields as [named arguments](#named-parameters), one by one: `a last parameter of an anonymous struct has no default`. A default of the whole would apply only where every field is left out, and those of an optional type left out are nil instead. Its fields have defaults where they are named parameters, `{ a = 1 }`.
  - One of an optional anonymous struct may have a default, as nil, and so may a parameter of an anonymous struct that is not last.
- For a class's or struct's constructor arguments, see [members](objects.md#members).

### Named parameters

The last parameters may be named, written in `{}`: `fetch := (url: String, { method = 'GET', body: Binary? }) -> ...`. A call gives them as named arguments, in any order, or in a record (see [anonymous structs](types.md#as-arguments)), and leaves out those with a default or an optional type: `fetch(url)`, `fetch(url, body: data, method: 'POST')`, `fetch(url, { body })`.

- Each has a default, `name = value` or `name: Type = value`, or an optional type, `name: Type?`, which a call may leave out, or neither, `name: Type`, which it must give: `missing argument 'name'`.
- One left out is given nil. Inside the function, one with a default is the default where it is nil, of `Type` alone; one without is nil.
  - So a nil given is the same as leaving it out: `fetch(url, method: nil)` uses `'GET'`.
  - So one of an optional type has no default other than nil: `a named parameter of an optional type defaults to nil`.
  - An option on by default that a call may turn off is of a union with an enum instead: `{ frame: String | Off = 'DENY' }`, turned off by `frame: OFF` of `enum Off` whose member is `OFF`, which tells turning it off from leaving it out.
- They are a parameter of an anonymous struct, whose fields are optional but for those that must be given, `{ method: String?, body: Binary? }` (see [anonymous structs](types.md#as-arguments)), which is the function's type: `(String, { method: String?, body: Binary? }) -> Response`.
  - A call through a function value or an interface gives them, or leaves them out, as a direct call does.
  - Two functions whose defaults differ are of one type.
  - Why: the default belongs to the function, which computes it, so the type tells only what a call may give.
- A default is computed in the function, as its body starts, at each call that leaves its parameter out, in order. It sees what the body sees before it: the names of the module, `@` in a method, the other parameters, and the named parameters before it.
- The type may be left out when the default is an `Int`, `Float`, `String` or `Bool` literal, as for a [default](#defaults).
- They come last, in one `{}`, after a [variadic parameter](#variadic-parameters) too. The other parameters have no defaults so far.
- A named parameter cannot be named `_`, nor be of a type parameter of a generic function or method so far, as instances could differ in it: `a generic function takes named arguments only where no type parameter is named`. A record there is then the value of the anonymous struct, every field given.

### Variadic parameters

The last parameter of a top-level function or a method may be variadic, `rest: Type...`, or the one before the [named parameters](#named-parameters). It takes the arguments after the others, none or more, as a `Type[]`: `sum(1, 2, 3)` calls `sum := (first: Int, rest: Int...) -> ...` with `[2, 3]` as `rest`.

- Among those arguments, a spread `xs...` gives the items of `xs`, anything a `for` goes through, as in an [array literal](collections.md#array), which they make.
- The array is new, so the function changing it changes nothing of the caller's.
- Its type must be written.
- A variadic function has no defaults.
- A spread is an argument only of a variadic parameter.
- Being variadic belongs to the declaration, as a default does: a variadic function used as a value takes the array, `(Int, Int[]) -> Int`.
- A function literal elsewhere cannot be variadic so far.

### The body and the result

- The body follows `->` on the same line, as a statement with its postfix forms (see [control flow](control-flow.md#if-and-while)), or as an indented block.
- Its last statement, if an expression, is the return value. `return <value>` returns early, and `return` alone returns without a value.
- In a function whose return type is `void`, written or given by a `return` alone before its last statement, the last statement's value is discarded, as that of any statement is (see [discarded values](errors.md#discarded-values)).
- The return type may be omitted. It is then the type of the returned values, which must all agree, or `void` if there are none:
  - a mix of `T`, `T?` and `nil` gives `T?`;
  - a mix of a union and some of its members gives the union;
  - `nil` alone does not give a type, so the return type must then be written.
- A recursive function must write its return type.
- A function whose return type is not `void` must end with its return value or a `return`. This is decided by the last statement alone: a body ending in an `if` or `case` whose branches all return or throw ends so, while one ending in `while true` still needs a final value.

## Top-level values

- Top-level functions can be used anywhere in the module, before their declaration too, so they can call each other recursively.
- A top-level function's body sees its parameters, its own locals, the top-level functions, `const`s and `var`s of its module, and builtins. It does not see the locals of blocks at the top level, such as those of an `if`.

### Use before initialization

- A top-level value read or assigned by a function or a method before the top-level code has initialized it throws an `InitError`, `'<name>' is used before it is initialized`.
- So does an imported value of a module of the same import cycle (see [modules](modules.md#top-level-code-and-cycles)).
- Its type must be known where it is used:
  - top-level code above its declaration cannot read it;
  - top-level code that calls a function whose return type is inferred, or constructs an object whose field type is inferred from an initializer, where that function or initializer uses the value, is an error. Move the declaration up, or write the type of the function or field.
- A `const` whose value is one of these is initialized from the start and never released, so that reading it never throws:
  - a literal of its own type, a `Bool`, a number, a `String` or a `Binary` that interpolates nothing, as `LIMIT := 3`, or a file [embedded](modules.md#embedded-files);
  - a [constant expression](types.md#constant-expressions) of its own type, as `SIZE := 64 * 1024`.

## Function values

```lerta
double := (x: Int) -> x * 2
square := (x: Int) -> x * x
apply := (f: (Int) -> Int, x: Int) -> f(x)
print apply(double, 4)
steps := [double, square]
```

### Function types

- A function is a value of the function type `(<parameter types>) -> <return type>`, such as `(Int, String) -> Bool` or `() -> void`.
- To make it optional, put it in parentheses: `((Int) -> Int)?`.
- As a function literal's return type, the `->` after it starts the body, so a function type there is written in parentheses: `(n: Int): ((Int) -> Int) -> (x) -> x + n`. Two or more types in parentheses are a [tuple](types.md#tuples): `(x: Int): (Int, Int) -> (x, x)`.

### Functions as values

- The name of a top-level function, or a [static member](objects.md#static-members) named by its type (`Point.origin`), without a call, is its value. It can be stored, passed, returned and kept in arrays, maps and fields like any value, but not compared or printed.
- Where a function type is expected, these are function values too: a method of an object (`other.contains`), a method or a field named by its type (`Char.is_digit`, `Span.unused`), a [C function](#c-functions) and a generic function.
  - Each is the function literal that calls it, which takes its parameter types from the expected type, as a generic function's type arguments do too: `files.all(is_file)` and `s.all(Char.is_digit)` are `files.all((file) -> is_file(file))` and `s.all((c) -> c.is_digit())`.
  - A method named by its type takes the receiver as its first argument. The type is a class, a struct or a builtin type of no type arguments, so far, not an enum, an interface, an alias or a generic type.
  - A field named by its type takes the object alone and reads the field: `spans.find(Span.unused)` is `spans.find((span) -> span.unused)`. A field that holds a function is called instead, as a method is; one that holds an optional function is read.
  - A method of an object captures the object, which is `@` or a name that cannot be assigned, so far. One of `@` stored where `@` holds it makes a cycle, as a literal that captures `@` does (see [cycles](errors.md#cycles)).
- Elsewhere, as for a `const` without a type, generic functions, C functions and methods can only be called, and builtins (`print`) everywhere, so far.
- Calling a value of a function type calls the function it holds: `f(x)`, `make()(x)`, and `button.on_press(x)` for a field that holds a function.

### Fitting a function type

- A function value fits only where its type is expected exactly: `(Int) -> Int` does not fit where `(Int) -> Int?` is expected.
- The one exception is a function that returns a `Promise` of its result (see [functions that await](#functions-that-await)). A `(Request) -> Response` where a `(Request) -> Promise<Response>` is expected, or a `() -> void` where a `() -> Promise` is, or such a function optional, becomes a function that calls it and returns a `Promise` settled with its result, or rejected with what it throws.

## Function literals

```lerta
make_adder := (n: Int): ((Int) -> Int) -> (x) -> x + n
print [1, 2, 3].map((x) -> x * x).to_array().length
```

- A function literal can be written wherever a value is expected. Each evaluation gives a function with the values captured then.
- Where a function type is expected (a parameter, an annotation, a return type), the literal's parameter types and return type may be left out and are taken from it: `(x) -> x * 2`. A literal called where it is written takes those left out from its arguments, and its result the type expected of the call: `((x) -> x * 2)(3)`. Otherwise the parameters' types must be written.
- A literal that writes its return type writes its parameters' types too: `(x): T -> x` does not parse.
- `return` in a function literal returns from the literal; `break` and `continue` cannot leave a loop around it.

### Implicit parameter

```lerta
struct Person
  name: String
  age: Int

people: Person[] = [{ name: 'Ann', age: 30 }, { name: 'Bob', age: 12 }]
LEAST := 18
print people.filter(.age >= LEAST).map(.name).to_array()
```

```output
['Ann']
```

- An argument in parentheses that reads a member of no object, `.name`, is a function of one parameter, whose member it is: `people.filter(.age >= LEAST)` is `people.filter((person) -> person.age >= LEAST)`.
- The function is the whole argument, positional or named, and each `.name` in it reads the one parameter: `.age >= 18 and .name != 'Bob'`. So does one in an array, a struct, a tuple, parentheses or an interpolation in it: `people.map({ id: .age, label: "#{.name}!" })`.
- The innermost argument is the function: in `teams.filter(.people.any(.age >= 60))`, `.age` reads a person and `.people` a team. So an argument of a call inside reads none of the parameter: `people.filter(.name == normalize(.nick))` makes `.nick` a function, an error there; write the parameter, `(person) -> person.name == normalize(person.nick)`.
- The parameter has no name, so the argument reads it by its members alone, and hides no name around it.
- Its type is the one expected, as that of a parameter written without it; where none is, as for an argument that is no function, it is an error: `the type of what `.name` reads is not known here`.
- Outside such an argument, a `.name` that continues no value is an error: in a function literal written with `->`, even one in the argument, and in the arguments of a call [without parentheses](syntax.md#calls-without-parentheses) or [in a block](syntax.md#arguments-in-a-block).
- In a block inside the argument, as of an `if`, a line that starts with `.name` after another is a [member line](syntax.md#member-lines) of the value above it, as anywhere. Among arguments on lines of their own, it is an argument, as each line is: `f(` and then `-4` and `.abs()` on a line each is `f(-4, .abs())`.
- The argument is one value, so it cannot `return`, and is no spread.
- Why: a function of one value that reads its members, as a condition or a key, is the most common argument, and its parameter's name tells nothing there.

### Captures

- A function literal sees the locals around it.
- It captures the value of a `const`, a parameter, a loop variable or, in a method, `@`, narrowed as it is there, when it is evaluated: `n` above keeps the value it had when `make_adder` was called.
- It shares a `var` with the function that declares it, and with the other literals that capture it: each can read and assign it, and sees the others' assignments, even after that function has returned.
- It reads and assigns a top-level `var` where it is, as declared, even where a check narrows it, rather than capturing it.
- It cannot capture two locals of one name: `this function literal captures two locals named 'x'; rename one`. That happens where a block hides a name and its literal calls a local function declared after the block, which captures the outer one:

  ```lerta
  h := (x: Int) ->
    if x > 0
      x := 5
      k := -> x * 10 + g()  # the inner x, and g's outer x
      print k()
    g := (): Int -> x
  ```
- The language does not prevent cycles through closures (`@button.listen -> @count += 1`), and there are no capture lists. The typical one gets a [warning](errors.md#cycles).

### Weak function literals

`weak -> body`, written in a method of a class, captures `@` without keeping it alive, so that `@` may hold it: `@on_press = weak -> @count += 1`.

- A call while the object lives runs the body with `@` as usual, holding the object until the body ends, across `await` too.
- A call once the object is gone runs none of it. So the literal gives no value: its result is `void`, or a `Promise` of none if it awaits.
- It must use `@`, which it is for.
- A literal inside it captures `@` from it as any literal does.
- `weak` is not a [keyword](syntax.md#contextual-words).
- To capture another object weakly, use a [weak local](objects.md#weak-references).

## Functions that yield

```lerta
countdown := (n: Int) ->
  var i = n
  while i > 0
    yield i
    i -= 1

print x for x in countdown(3)
```

- A function whose body has a `yield <value>` of its own, outside the function literals in it, returns an [`Iter`](collections.md#iter) of the values it yields.
  - Why no keyword marks such a function, as `function*` does in JS: the `yield` and the return type already tell (the CoffeeScript approach).
- Calling it runs none of the body. Asking the `Iter` for an item runs the body from where it stopped to its next `yield`, which gives the item, or to its end, which ends the `Iter`.
- Its return type is an `Iter`, as in `(): Iter<Int> ->`, whose item type the yielded values must fit. Left out, it is an `Iter` of the yielded values' type, worked out as a return type is from returned values; `nil` alone does not give one.
- `return` alone ends the `Iter`. A `return` with a value is an error, and the last statement gives no value.
- `yield` is a statement, written only where `return` may be (see [control flow](control-flow.md#if-and-while)), and not in a `try` that has a `finally` so far.
- `init` and `deinit` cannot yield.
- The body holds its parameters, `@` and what it captures until the `Iter` ends or is dropped. An `Iter` dropped before its end releases what the body holds where it stopped, without running the rest of the body.
- An exception thrown in the body goes to the code that asked for the item, and ends the `Iter`.
- Asking the `Iter` for an item from within its own body throws `an Iter cannot be read while its function runs`.

## Functions that await

```lerta
import sleep from 'std:time'

fetch := (name: String) ->
  await sleep(1)
  "#{name} fetched"

main := ->
  a := fetch('a')
  b := fetch('b')
  print "#{await a}, #{await b}"

await main()
```

- A function, or a function literal, whose body has an `await <promise>` of its own, outside the function literals in it, returns a `Promise` of its result.
  - Why `await` alone marks such a function, with no `async`: as for [`yield`](#functions-that-yield).
- Calling it runs the body at once, up to an `await` of a promise that is not settled yet. The body then waits, and the call returns the `Promise`. So `a` and `b` above wait at the same time.
- Its return type is a `Promise`, as in `(): Promise<Int> ->`, whose type the returned values must fit. Left out, it is a `Promise` of the returned values' type, worked out as for any function.
- An exception that leaves the body settles the `Promise` with it.
- `await` is an expression, written anywhere in the body but in a default, or in the top-level code (below). It cannot be in a [lazy comprehension](control-flow.md#for-and-ranges), whose items are computed elsewhere.
- A function cannot both yield and await yet. `init` and `deinit` cannot await.
- A statement that only makes a `Promise` is an error (see [discarded values](errors.md#discarded-values)): an exception it would throw could be lost.

### Promises

- A `Promise<T>` is settled once: with a value of type `T`, or with an exception.
- `await` gives the value of a settled promise, or throws its exception, and can be applied to the same promise again. On one that is not settled, it waits for it first.
- `promise.is_settled()` tells whether it is settled, without waiting: a call that does not wait gives one that is.
- A function without a result returns a `Promise` with no type argument, which is settled without a value.
- A `Promise` dropped with an exception that no `await` has taken ends the program as an uncaught exception does.

### A Promise return type without await

A function that does not await, but whose return type is a `Promise`, written or expected (as that of a function literal passed where a `(Request) -> Promise<Response>` is expected), settles that `Promise` with its result as a function that awaits does, unless it returns `Promise`s.

- Its first result that does not end it, as a `throw` does, tells which. One with no other result settles it.
- `(): Promise<Int> -> 1` returns a `Promise` settled with 1, and rejected with what the body throws, which the call then does not throw.
- `(): Promise<Int> -> other()` returns the `Promise` that `other` gives.
- A function of a `Promise` with no value settles it unless its last statement gives a `Promise`.
- Until its first result tells, a result's type comes from the `Promise`'s value, as `[]` or the arms of `then` need. So a function that returns `Promise`s through `then` writes its type.

### The event loop

- The waiting bodies go on in the event loop, which runs once the program's top-level code has run, or has come to wait, until nothing is left to wait for. The top-level values are released after it.
- **Top-level code awaits too**, that of any module: a module's top-level code then waits as a function's body does, and the modules that import it run once it is done (see [modules](modules.md#top-level-code-and-cycles)).
- If the program's top-level code still waits when nothing is left to run, the program ends with the error `the top-level code awaits a promise that is never settled`.

### Cancellation

- `promise.cancel()` says that what a promise waits for is not wanted any more.
- It goes down the promises that the body awaits, through the bodies awaiting them, to the deepest body. There its `await` throws a `CancelledError`, `cancelled`, which unwinds it, through its `finally` blocks, and the bodies that await it, as any exception does, unless a `catch` takes it: one that names `CancelledError`, a union of it, or `Error` (see [try and catch](errors.md#try-and-catch)).
- The `sleep`, the read of a file, of stdin or of a socket, the accept or the connect of a socket, or the `Deferred` that it waits for is cancelled too: its `Promise` is rejected with the `CancelledError`.

  | Work cancelled | What happens |
  |---|---|
  | a sleep | stops |
  | a read or a write of a file | goes on to its end, unseen |
  | the read of stdin under way | gives its chunk to the next read |
  | a read, an accept or a connect of a socket | gives up, losing nothing (see [std:net](std-net.md#stdnet)) |
  | a program that `run` started | is stopped, its `Promise` rejected once it has ended (see [std:process](std-io.md#stdprocess)) |

- A body whose promise has been settled but which has not resumed yet throws on resuming, and that promise's value or error is dropped for it. An error so dropped does not end the program when the promise is released, though another `await` of the promise still takes it.
- A promise already settled is not changed.
- `awaited`, `race` and `timeout` cancel the promises they were given (see [std:async](std.md#stdasync)).
- A `Promise` that a cancel has gone through ends nothing when it is dropped rejected with a `CancelledError`, as nothing need take that of work that was given up. These still end the program as any uncaught error does:
  - another error that rejects it, as one that a `finally` block throws;
  - a `CancelledError` that a program throws in a `Promise` that no cancel has gone through.

### Signals

- Once the program's top-level code awaits, SIGINT, SIGTERM and SIGHUP cancel it, as `cancel` does (above), so that its `finally` blocks run; on Windows, Ctrl-C, Ctrl-Break and the closing of the console do, as SIGINT, SIGBREAK and SIGHUP.
- Code that runs without awaiting takes the cancel only once it awaits. Before the top-level code first awaits, after it is settled, as the loop still runs the work that it left, or in a program whose top-level code awaits nowhere, a signal ends the program at once, as it does by default.
- Once the top-level code is settled, the program ends by the signal, as it would by default, without waiting for the loop; on Windows, with the exit code 128 plus its number. So it does even if the code took the `CancelledError` and went on to its end. An error other than the cancel's that rejects the code ends the program as any uncaught error does instead.
- A second signal ends the program at once, its cleanup cut short.
- A signal that the program's parent left ignored, as `nohup` does SIGHUP or a shell SIGINT for a program in the background, stays ignored.

## Generic functions

```lerta
struct Point
  x: Int
  y: Int
  to_string := -> "(#{@x}, #{@y})"

first := <T>(xs: T[]): T -> xs[0]
show := <T: Stringable>(label: String, x: T) -> print "#{label}: #{x}"
empty := <T>(): T[] -> []

print first(['a', 'b'])
show 'point', Point(x: 1, y: 2)
xs := empty<String>()
```

- A top-level function may declare type parameters before its parameters: `<T, U>`. So may a method of a class, struct or extend (see [generic methods](objects.md#generic-methods)). A function literal elsewhere cannot so far.
- A type parameter cannot have the name of a type, builtin ones included, as `<Int>` would read as a function for `Int` alone.
- A generic function can be exported and imported.
- For named arguments in a call of it, see [named parameters](#named-parameters).

### Bounds

- `T: Shape` bounds a type parameter by an [interface](objects.md#interfaces): its type argument must satisfy it, with the extends in effect where the function is called. `Stringable` is a builtin one (see [Stringable](builtins.md#stringable)).
- A bound is checked at the call, so an argument that does not satisfy it is an error there.
- The type parameter calls the bound's [static members](objects.md#static-interface-members) as a type calls its own, `T.parse(text)`.
- `T: Table & Serializable` bounds it by each of several interfaces, which its type argument must satisfy each of: its members are those of all of them.
  - Why: a function may need both what a type declares and what the compiler tells of it, as a `static table` and [Serializable](std-data.md#serializable), which no one interface can name together.
  - One written twice is an error, `Named bounds T twice`.
  - Members of one name in two of them must be of one type, and so must static members: `the bounds of T have 'name' of two types: () -> String in Named, () -> Int in Numbered`. They are compared as written, so `K` of `Keyed<K>` is not `Int`, though a type argument could make it one.
- The bound of a generic interface may name the type parameters, as in `<T, S: Source<T>>`. The type argument of `S` then gives `T` by its members, as a `Counter` whose `next_value` is of type `() -> Int` gives `T = Int`.
- A parameter of an interface type, `(s: Source<T>)` or `(s: Source<T>?)`, gives its type arguments so from the argument's type too, but not one in which the interface type is a part, as in `Source<T>[]`.

### Type arguments

Type arguments are inferred from the arguments, matched against the parameters' types: an `Int[]` passed as a `T[]`, or an `Int?` as a `T?`, gives `T = Int`. They come, in this order, from:

1. the arguments that have a type of their own;
2. the type the call is expected to have (`xs: String[] = copy([])`);
3. the literals whose type depends on what is expected of them (`[]`, `nil`, `1`, `'a'`, maps, anonymous structs and tuples), each checked against its parameter once the type arguments in it are known;
4. last, function literals, whose parameters may take the types the others give, even where the result's type is still to be inferred from them, as in `xs.map((x) -> x * 2)`.

- A function passed where a function type returning a `Promise` is expected gives the type argument of the `Promise` its result, as it converts to one returning a `Promise` of it (see [fitting a function type](#fitting-a-function-type)): `(n) -> n + 1` passed as a `(Int) -> Promise<T>` gives `T = Int`. One of a `void` result gives none.
- An array literal, and the arguments of a variadic parameter, which are one, give the type arguments that their items do: the first item that decides its own type, or else the first, takes what the parameter tells of it, as an argument alone does, and the others take its type. With `count := <V>(readers: ((Person) -> V)...)`, `count(Person.age, (p) -> p.name)` gives `V = Int` from `Person.age`, and the function literal, whose parameter takes `Person` so, is an error, `expected a return value of type Int, got String`.
- An argument for a parameter whose type names no type parameter, a named one too, takes that type as in any call, so that a member of an enum may stand alone there (`encode_json(value, keys: CAMEL_CASE)`).
- The first type given decides a type argument; the others are checked against it: `pair(1, 'a')` is an error at `'a'`.
- The exception: `X?` after `X` makes it `X?`, unless the receiver of a generic method gave `X` (`[1].contains(m[k])` with `m[k]` an `Int?` is an error), or the expected type gives `X?` and it does not satisfy the type parameter's bounds: `min(n, 1)` of an `Int` `n`, expected to be an `Int?`, keeps `T = Int`, which `Comparable` takes, and its `Int` converts to `Int?`.
- `nil`, a `throw` and similar values give no type, but a value that never returns, as a `throw` or a call of a function of `never` result, gives `never` to a type argument that nothing else gives and that has no bound (`assert_throws error, -> exit(256)`). A type argument that nothing gives must be written.
- Written type arguments come right after the name: `empty<String>()`, or for a [generic method](objects.md#generic-methods) its own, `xs.map<String>(...)`. A call with arguments may then go without parentheses where any call may (see [calls without parentheses](syntax.md#calls-without-parentheses)), as `deserialize<Config> reader`.
  - The first ones may be written alone, and the others are inferred: `deserialize<Config>(reader)` of `deserialize<T, D>(deserializer: D)` takes `D` from `reader`.
- The types that the type arguments make in the parameters and the result must be valid where the call is. `Set<T>` with `T = Int?`, a set that cannot hold its items, or `Map<K, V>` with a key type that a [map](collections.md#map) cannot have, is an error at the call.
- A type parameter cannot stand for a union member so far.

### Defaults

```lerta
empty := <T = Int>(): T[] -> []
applied := <T, R = Bool>(value: T, f: (T) -> R): R -> f(value)

xs := empty()                    # an Int[]
strings := empty<String>()       # a String[]
print applied(1, (n) -> n > 0)   # R is Bool
```

- `<T = Type>` gives a type parameter a default: its type argument where a call writes none and nothing else gives one. A bound comes before it: `<T: Stringable = Int>`.
- It is taken after the arguments, the expected type, the literals and the bounds have given theirs, and before function literals take their parameters' types (see [type arguments](#type-arguments)), so that they may name it. A function literal's result therefore does not give it: `applied(1, (n) -> n * 2)` is an error, as its `R` is `Bool`.
- Type parameters with defaults come after those without, as written type arguments are the first ones: `U has no default, after T of one`.
- It is a type of the declaring module, wherever the function is called, and names no type parameter so far: `a default names no type parameter, so far`, of a method's type's either.
- A default of a generic type that leads back to the type, as `class Node<T = Node>` would without end, is an error: `the defaults of 'Node' lead back to it`.
- It must satisfy the bounds, which are checked at the call, as any type argument's are.
- [Generic classes, structs](objects.md#generic-classes-and-structs) and [interfaces](objects.md#generic-interfaces) take defaults too; the type parameters of an [extend](objects.md#generic-extends) take none, as the extended type gives them.

### Optional type arguments

```lerta
memo := <T>(make: () -> T): (() -> T) ->
  var cache: T?
  ->
    cache = make() if cache == nil
    cache!

find_user := memo((): String? -> nil)
```

- The body sees an optional type argument, `T = String?`, as the type parameter it is checked with at its definition, a type that is not optional. So `T?` there is optional again, and its nil is apart from a nil of the type argument: `cache == nil` above holds until `make` has run, whatever it gave.
- A result of type `T?` gives the caller a `T`, nil for either nil: `[nil, 'a'].first()` is nil, as is `[].first()`.
- The caller sees no other type that holds `T?` of an optional type argument: a result `(T?, Int)`, a parameter `T?`, or a function that gives `U?` with `U = Int?` is an error at the call, `Int? cannot be optional again: its nil would be ambiguous`.
- In the body, an array or a map cannot hold one, `an array cannot hold an optional type argument Int? made optional again`, as its item would not fit.
- A generic class or struct sees an optional type argument as it is, so its `T?` is the type argument.

### Checking at the definition

The body is checked at its definition, called or not, with each type parameter standing for itself: a type of its own, whose members are its bounds' alone.

- So `x * 2` in `twice := <T>(x: T) -> x * 2` is an error, `T has no mul, by which * applies`, and `"#{x}"` is one without `T: Stringable`.
- The operators apply to it through the builtin interfaces that give them:

  | Operators | Interface |
  |---|---|
  | `+` and the like | [Add](builtins.md#operators) and the others |
  | `==` | `Equatable` |
  | `<` and the like | `Comparable`, whose `compare` gives `==` too, so that `T: Comparable` satisfies `Equatable` |


### Checking per instance

The function is also checked once for each distinct set of type arguments, with the type parameters standing for them, as C++ templates are.

- That check gives the instance what its type arguments make of the body, as their members, operators and conversions to interface values.
- It checks what the definition cannot: such calls through a function value, and the types that the body writes, as `Set<T>` for a `T` without hash.
- An error found there names the instance and the calls that made it, each instance from the one whose body first called it, down to a call outside any instance, as in `(in call<Int>, from relay<Int> at lib.lerta:4:3, from main.lerta:9:1)`.
- An instance whose return type is written is checked once the calling module is, as a function is. So its body may use a top-level value declared after the call (which throws if it is not initialized when the body runs).
- One whose return type is inferred is checked at its first call.

#### Limits

| Limit | Error |
|---|---|
| A type argument nests types at most 32 deep, as `Int[][]` nests 3. Instances that call instances of ever deeper type arguments, as `f<T>` calling `f<T[]>`, would never end. | `'f' needs instances without end, each with type arguments nested deeper` |
| A generic function has at most 1000 instances. This stops instances that each call more than one of deeper type arguments, as `f<T>` calling `f<T[]>` and `f<Map<String, T>>`, long before they nest too deep. | `'f' needs more than 1000 instances` |

### Instances

- Each instance is compiled once, as a function of its own (monomorphization).
- Its body reaches a type argument only through its bound, whose members are those of the type argument where it is called, extends in effect there included. These are the instance's witnesses.
- Calls of the same type arguments whose witnesses differ make different instances.

## C functions

```lerta
extern lerta_float_to_string as text_of: (Float) -> String
export extern lerta_unix_time as time: () -> Float
```

- `extern <symbol> as <name>: <function type>` declares a C function by its C symbol, as `name` in the module. Without `as <name>`, its name is the symbol.
- The function is of the runtime or of a file that `lerta build` links with the program (see [the compiler](compiler.md)), which may include the runtime's header, `lerta.h` (see [`lerta cflags`](compiler.md#cflags)).
- An extern is declared at the top level and can be exported like a function.
- It is a function value only where a function type is expected (see [function values](#functions-as-values)).

### C types

Its type gives its parameters and result:

| Lerta type | C type |
|---|---|
| `Int` | `int64_t` |
| `Float` | `double`; a NaN argument is observed, and a NaN that the function gives goes on as arithmetic's does (see [where NaN is checked](types.md#where-nan-is-checked)) |
| `Float32` | `float`, likewise |
| `Byte` | `uint8_t` |
| `Bool` | `bool` |
| an enum | `uint8_t`, its member's place among the members |
| a reference | a pointer; an optional one is NULL for nil |
| any other optional value, such as `Int?` or `Bool?` | none: rejected |
| a struct, an anonymous struct or a tuple of at most 16 bytes, which is a value rather than a reference | none: rejected |

- Arguments are borrowed, and a returned reference is owned.
- The result may be `void`, or `never` for a C function that does not return, or returns only after throwing (see [lerta_raise](../internals/execution.md#exceptions)), as `exit` of a code out of range does.

### Agreement

- All the externs of one C symbol in the program, `std:builtins` included, must agree on its C type. An error names the module of the first declaration.
- A `String` and a `Binary`, both pointers, may stand for the same parameter.
- The compiler does not check that the C function exists or has that type: a wrong declaration fails when the program is linked, or misbehaves.
- A wrong type for a runtime function that the compiler also calls itself can make the compiler fail with an internal error.
