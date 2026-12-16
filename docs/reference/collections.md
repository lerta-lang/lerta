# Collections

The builtin types that hold other values: arrays, maps and sets, `Iter`s, which give them one at a time, and `Promise`s, which give one later. The other types are in [Types](types.md).

## Array

```lerta
xs := [3, 1, 2]
names: String[]
names.push 'a'
print xs[0] + xs.length
```

- `T[]` is a growable sequence of items of type `T`, any type with values (not `void`).
- Arrays are mutable and shared: assigning or passing an array does not copy it.
- `==` and `!=` compare two arrays by their items, in order (see [equality](objects.md#equality-and-order)).

### Array literals

- `[a, b, c]` makes an array, over several lines too (see [continued lines](syntax.md#continued-lines)).
- Its item type comes from the expected type, or an optional one, if there is one: a type annotation, a parameter, a return type.
- Otherwise it comes from the first item whose type does not come from the context and that gives a value, so a `throw` does not count: `[1, c]` is a `Byte[]` when `c` is a `Byte` (see [Byte](types.md#literals-by-context)).
- `[]` needs an expected type.
- **Spread.** An item `xs...` gives in its place the items of `xs`, anything a `for` goes through: `[first, rest..., last]`, `[header.binary..., 0x0A]`.
  - Its items count as the array's items in the rules above.
  - A spread can be an item of an array literal or an argument of a [variadic parameter](functions.md), not a comprehension's element.

### `Array(n, value)`

- It makes an array of `n` copies of `value`, of the expected item type if there is one, otherwise of the value's type: `Array(n, false)`, `row: Float[] = Array(width, 0)`.
- A negative `n` throws a `ValueError`.
- Every item is the same value, so a value that changes and is shared is an error unless it is `nil`: a class object, an array, a map, an Iter, or an interface, union or optional value that may be one, or a struct, anonymous struct or tuple that may hold one. Make each item with a comprehension instead: `[[] for _ in 0..n]`.

### Indexing

- `xs.length` is the number of items.
- `xs[i]` reads an item and `xs[i] = value` replaces one; `+=` and so on work on items of the types they take.
- An index outside `0..xs.length` throws `index out of range`.

#### Slices

- `xs[start..end]` copies the items from `start` up to, not including, `end` into a new array, sharing the same items.
- `xs[start..=end]` includes `end`.
- It throws `slice out of range`, an `IndexError`, unless `0 <= start <= end <= xs.length`.
- A range there may leave out its start, which is then 0, or its end, which is then the length: `xs[i..]` from `i` on, `xs[..n]` the first `n`, `xs[..=n]` up to and including `n`.
- One without an end is written `a..` alone: whether it includes its end means nothing, and `a...` before `]` would read as a [spread](#array-literals).
- A `Binary` takes such an index too.

### Methods

| Method | Does |
|---|---|
| `xs.push(item)` | Appends an item. |
| `xs.pop()` | Removes and returns the last item; throws `pop from an empty array` if empty. |
| `xs.append(ys)` | Pushes the items that `ys` has when it is called, in order, so `xs.append(xs)` doubles `xs`. |
| `xs + ys` | A new array of the items of `xs`, then of `ys`. `xs += ys` assigns it to `xs`, so another name for the old array sees no change, and a loop of `+=` copies each time, O(n²) in all, where `append` is O(n). |
| `xs.truncate(n)` | Removes the items after the first `n`; a negative `n` throws a `ValueError`. |
| `xs.split_off(n)` | Removes the items from `n` on and returns them, in order; throws `slice out of range` unless `0 <= n <= xs.length`. |
| `xs.contains(x)` | Whether an item is `==` to `x`. |
| `xs.index_of(x)` | The place of the first item `==` to `x`, or nil. |
| `xs.remove(x)` | Removes the first item `==` to `x`, moving those after it down; tells whether there was one. |
| `xs.is_empty()` | Whether there is no item, as for a map, a set, a `Binary` and a `String`. |
| `xs.first()`, `xs.last()` | The first or the last item, or nil if empty. |
| `xs.get(i)` | The item at `i`, or nil out of range, where `xs[i]` throws. |
| `xs.reversed()` | The items in the reverse order. |
| `xs.all_but_last()` | The items but the last, in a new array; none if empty, where `xs[..(xs.length - 1)]` throws. |
| `xs.sorted(compare)` | A new array ordered by `compare`, an [`Ordering`](builtins.md#equatable-comparable-and-hashable) that is `LESS` when its first argument goes first, equal items keeping their order; without it, by the `compare` of [Comparable](builtins.md#equatable-comparable-and-hashable) items: `names.sorted()`. |
| `xs.sorted_by(key)` | Ordered as by `sorted`, by the Comparable key that `key` gives each item: `names.sorted_by((name) -> name.binary.length)`. |
| `xs.sort(compare)`, `xs.sort_by(key)` | Order the array itself as `sorted` and `sorted_by` order a copy, making no array but one copy of its items to merge into: `names.sort()`. A `compare` that throws leaves the items in some order, each once. |
| `parts.join(separator)` | A `String[]` or a `Char[]` joined into one `String`, or a `Binary[]` into one `Binary`; the separator may be left out (see [builtins](builtins.md#arrays)). |
| `xs.iter()` | An [`Iter`](#iter) of the items. |
| `xs.freeze()` | A [frozen](#frozen-arrays) copy of the items. |

- `contains`, `index_of` and `remove` take items that `==` compares; other items are an error.
- Of an array of optional items, `first`, `last` and `get` give nil for a nil item as for none (see [optional type arguments](functions.md#optional-type-arguments)): `is_empty` and `length` tell them apart.
- An array also has the lazy methods `map`, `filter`, `take` and `take_while`, and the other methods of an Iterable (see [Iter](#iter)).

### Frozen arrays

```lerta
DIRECTIONS: Frozen<Int[]> = [1, -1, 8, -8]

for d in DIRECTIONS
  print d * DIRECTIONS.length
```

- `Frozen<T[]>` is an array whose length and items never change once it is made. An item that is an object, as an array, is the same object always, though the object itself may change: `Frozen<Int[][]>` holds arrays that change.
- An array literal, a comprehension, `Array(n, value)` or a [spread](#array-literals) makes one where one is expected, also as an optional or a union's array; a slice of one is one.
- It is read by `fs[i]`, `fs[a..b]`, `fs.length` and `for`. `==` compares it with another frozen array, or a literal where one is expected, by their items; it is a map key and a set item, as an array is.
- It has the methods of an array that read it, as `contains`, `first` and `sorted`, and is an Iterable; those that give a new array give a frozen one. It has none that changes an array, as `push` (see [builtins](builtins.md#frozen-arrays)).
- `xs.freeze()` gives a frozen copy of an array's items, which no later change of the array changes; `fs.to_array()` gives an array of a frozen one's.
- Nothing changes it: `fs[i] = x` is an error, `a Frozen<Int[]> cannot be changed`.
- It is no `T[]`, and a `T[]` is no `Frozen<T[]>`: an error where one is expected for the other.
  - Why: a `T[]` taken as frozen would still change through its other names, and a frozen array taken as a `T[]` could be changed through it.
- `Array(n, value)` may fill an array with one, as it does not change, unless its items are values that change.
- A union holds no frozen array beside an array, as the two are told apart by no type in their header.
- A top-level `const` of a literal of integers or Bools that are each constant, as `DIRECTIONS` above, is a constant of the program: it is made by no code and read in place, so a loop over it reads constant items (see [top-level values](../internals/compiler.md#top-level-values)).
- Why a type of its own: the items of a table that never changes are constants that the compiler can read in place, and a value that never changes can be shared without a copy.

## Map

```lerta
ages := { 'ann': 31, 'bob': 27 }
squares: Map<Int, Int>
squares[3] = 9
print ages['ann'] else 0
```

- `Map<K, V>` maps keys of type `K` to values of type `V`. Like arrays, maps are mutable and shared.
- `K` is any type of values that `==` compares, but not an optional one: classes by identity; structs, anonymous structs, tuples and arrays by their contents; a class or struct with its own equality, only with its own `hash` (see [equality](objects.md#equality-and-order)). Maps and sets compare but are not keys, as they hash by no order.
- `V` is any type with values. Of an optional `V`, `m[k]` is nil for a nil value as for a missing key, which `k in m` tells apart.

### Construction

- `{ k: v, ... }` makes a map, over several lines too, as an array.
  - Its types come from the expected type if there is one. Otherwise the key type comes from the keys and the value type from the values, each as an [array](#array-literals)'s item type does: `{ 'a': 1, 'b': 2.5 }` is a `Map<String, Float>`.
  - Of entries with the same key, the last one wins.
  - Keys that are names make an [anonymous struct](types.md#anonymous-structs) instead, and the two kinds cannot be mixed. To use a name's value as a key, put it in parentheses: `{ (k): v }`.
  - **Spread.** An item `m...` gives in its place the entries of `m`, anything a `for` goes through that gives `(K, V)` [tuples](types.md#tuples), as a map does: `{ defaults..., 'port': 8080 }`. There may be any number of them, anywhere, and the last of a key wins, in the place of its first, as `Map(entries)` takes them.
  - A spread alone, `{ m... }`, is a copy of the map `m`, or the anonymous struct of an anonymous struct `m` (see [spread](types.md#spread)): it is a map where a map is expected, or where `m` is neither an anonymous struct nor a class or struct.
  - A map written as a [bracketless block](syntax.md#bracketless-blocks) takes no spread: there a spread comes first, once, and makes an array or an anonymous struct.
- The empty map is `Map<K, V>()`, or `Map()` or `{}` where a map type is expected, alone, as an optional one or as a member of a union that holds no anonymous struct. Where a set is expected, `{}` is an error that suggests `Set()`; elsewhere it is an [anonymous struct](types.md#anonymous-structs) of no fields.
- `Map(entries)` or `Map<K, V>(entries)` makes a map of the `(K, V)` [tuples](types.md#tuples) that `entries`, anything a `for` goes through, gives: `Map([(word, word.count()) for word in words])`. Of the same key, the last wins, in the place of the first, as in a literal.

### Indexing

- `m[k]` is the value of `k`, or nil if there is none, so its type is `V?`.
- `m[k] = v` adds the key or replaces its value.
- `+=` and so on do not apply to `m[k]`, since the key may be missing.

#### Default

- `m[k, default: d]` is the value of `k`, of type `V`. Where `k` is missing, `d` is evaluated, then and only then, and the map holds it under `k` first.
  - `counts[word, default: 0] += 1` counts, and `groups[key, default: []].push(item)` groups, each array made for its own key.
  - It is written only where the value is: as the target of `+=` and so on or of a field's assignment, or as the object of a method's call, as `push`, or what such a place is reached through, as `m[a, default: Map()][b, default: 0] += 1`. Elsewhere it is an error, which suggests `m[k] else d`, as reading a map changes nothing.
  - Why: a read that adds a key is a surprise, as `dict.get(k, d)` and `getOrDefault` change nothing. A method call counts as a write, as the method may change the value, which the compiler does not know.
  - To read a value without changing the map, write `m[k] else d`; to read it and add what is missing, as a cache does, `m.get_or_add(k, -> d)`.
- `+=` and so on read the value, or `d`, and add the key only once the result is written, so one that throws, as on overflow, leaves the map as it was.
- `m[k, default: d] = v` is an error, as the default would go unused.

- `m.length` is the number of keys.

### Methods

| Method | Does |
|---|---|
| `m.contains(k)`, `k in m` | Whether `k` is there. |
| `m.remove(k)` | Removes `k` if it is there; tells whether it was. |
| `m.iter()` | An `Iter<(K, V)>` of the keys and their values, as [tuples](types.md#tuples); `for (key, value) in m` goes through it, as a map is [Iterable](builtins.md#iterable). |
| `m.keys()` | An `Iter<K>` of the keys; `m.keys().to_array()` gives them as an array. |
| `m.values()` | An `Iter<V>` of the values. |

- `iter`, `keys` and `values` go in the order the keys were first added; a key removed and added again counts as new.
- They give the entries there when the Iter is made: one removed before the Iter reaches it is skipped, and one added meanwhile is not given, even under a key that was there before.

### Equality

- `a == b` tells whether two maps have the same keys, in any order, each with values equal by `==`, and two [sets](#set) whether they have the same items; `!=` the opposite. Maps whose values `==` does not compare cannot be compared.

## Set

```lerta
seen: Set<String>
seen.add 'a'
primes := Set([2, 3, 5])
print 4 in primes
```

- `Set<T>` holds distinct items of type `T`, which take the rules of a [map](#map)'s keys.
- It is a map without values: `a == b` tells whether two sets have the same items, in any order, and it cannot be a map key or a set item, as a map cannot.
- It has no indexing, no literal, and none of a map's other methods, nor those of an extend of `Map<K, V>`.

### Construction

- `Set<T>()` makes an empty set, or `Set()` where a set type is expected.
- `Set(xs)` or `Set<T>(xs)` makes one of the items of `xs`, anything a `for` goes through, in order, keeping the first of equal ones.

- `s.length` is the number of items.

### Methods

| Method | Does |
|---|---|
| `s.contains(x)`, `x in s` | Whether `x` is there. |
| `s.add(x)` | Adds `x` if it is not there; tells whether it was not, so `continue if not seen.add(x)` skips what was seen. |
| `s.remove(x)` | Removes `x` if it is there; tells whether it was. |
| `a.is_subset(b)` | Whether `b` has every item of `a`. |
| `s.iter()` | An `Iter<T>` of the items there when it is made, in the order they were first added, as `m.iter()` gives a map's; `for x in s` goes through it. |

### Operators

| Operator | Items |
|---|---|
| `a \| b` | Those of either. |
| `a & b` | Those of both. |
| `a - b` | Those of `a` that `b` has not. |
| `a ^ b` | Those of one that the other has not. |

- Each gives a new set, in the order of `a`, followed by the items taken from `b` in its order (see [operators](objects.md#operators)).
- `a |= b` and the like replace `a`.

## Iter

```lerta
squares := (x * x for x in 0..10 when x % 2 == 0)
print square for square in squares.take(3)
shouts := ['hi', 'yo'].map((w) -> w + '!').to_array()
```

- `Iter<T>` is a lazy sequence of items of type `T`, any type with values, an optional one too.
- It computes an item only when asked for it, so nothing happens until it is consumed. A statement that only makes an `Iter` is an error (see [discarded values](errors.md#discarded-values)).
- [Lazy comprehensions](control-flow.md#for-and-ranges), [functions that yield](functions.md#functions-that-yield) and the lazy methods below make one.
- `it.has_next()` tells whether there is an item left, and `it.next()` gives it; past the end, `next` throws `next past the end of an Iter`.
- `it.iter()` gives the `Iter` itself, so that it is [Iterable](builtins.md#iterable).

### Lazy methods

These methods of an array, a `Binary`, an `Iter` or any [Iterable](builtins.md#iterable) give an `Iter`:

| Method | Items |
|---|---|
| `xs.map(f)` | `f(x)` for each item `x`, of the type of `f`'s result. |
| `xs.filter(f)` | The items for which `f`, which gives a `Bool`, is true. |
| `xs.take(n)` | The first `n` items, or all if there are fewer; none if `n` is not positive. |
| `xs.take_while(f)` | The items before the first for which `f`, which gives a `Bool`, is false; it reads that item and none after it. |
| `xs.zip(ys)` | The items of `xs` and of the Iterable `ys` in pairs, as [tuples](types.md#tuples): `for (name, count) in names.zip(counts)`. |

- `zip` throws `zip of Iterables of different lengths` once one has no more items and the other has, so a missing item is not dropped silently. To pair an array `xs` with the first items of a longer `ys`, write `xs.zip(ys.take(xs.length))`.
- The `Iter` of an array reads the array as it goes, as a `for` does.
- The functions' parameter types may be left out: `(w) -> w + '!'`.

### Consuming methods

These methods of an Iterable go through its items and give a result:

| Method | Gives |
|---|---|
| `xs.any(f)` | Whether `f` is true for some item. |
| `xs.all(f)` | Whether `f` is true for every item; true for no items. |
| `xs.find(f)` | The first item for which `f` is true, or nil. |
| `xs.find_index(f)` | The place, from 0, of the first item for which `f` is true, or nil. |
| `xs.find_map(f)` | The first result of `f`, which gives an optional value, that is not nil, or nil: `lines.find_map((line) -> line.without_prefix('name: '))`. |
| `xs.sum(zero = 0)` | The items added to `zero` one after another. |
| `xs.min()`, `xs.max()` | The least or the greatest item, of [Comparable](builtins.md#equatable-comparable-and-hashable) items. |
| `xs.min_by(key)`, `xs.max_by(key)` | The item whose Comparable `key(x)` is the least or the greatest. |
| `xs.count()` | The number of items. |
| `xs.fold(initial, combine)` | `combine` applied to `initial` and the first item, then to that and the next, and so on; `initial` if there are none: `[3, 1, 2].fold(0, (sum, x) -> sum * 10 + x)` is 312. |
| `xs.to_array()` | The items as an array, of a `T` an array can hold. |

- `any`, `all`, `find`, `find_index` and `find_map` stop reading at the first item that decides the result; `f` of the first four gives a `Bool`.
- `find`, `min`, `max`, `min_by` and `max_by` give a `T?`, so for items of an optional type, nil for a nil item as for none (see [optional type arguments](functions.md#optional-type-arguments)). The last four give the first of equal items, and nil for no items.
- `sum` takes items whose `+` gives their own type ([`Add<T, T>`](builtins.md#operators)): `[1, 2, 3].sum()` is 6, `[0.5, 1.0].sum()` 1.5. Items of other types give their zero, as 0 is none of theirs: `['a', 'b'].sum('')` (see [defaults](functions.md)). It throws as `+` does, so `integer overflow` for a sum beyond its type.
- `count` counts as `for` goes through the items:
  - of a `String`, its `Char`s, which no `length` gives: `'héllo'.count()` is 5. These are code points, not what a reader takes for one character: `"e\u{301}".count()` is 2.
  - of an array, as many as its `length`, which gives the number without going through the items.

### Traversing once

- **An `Iter` can be traversed only once.** `has_next` and `next` traverse it, and so does each consumer:
  - `for`, and a comprehension over it;
  - the consuming methods above;
  - the lazy methods, whose `Iter` reads it.
- A consumer throws `an Iter can be traversed only once` if a traversal has started. To go through the items several times, keep them with `to_array()`.
- A `:=` local holding an `Iter` warns where a consumer reads it after another traversal, `'items' is an Iter, which this traverses again after another traversal`, as it would throw there. `has_next` and `next` go on with one traversal. Only the reads in the local's own block count, one after another; those in branches, loops and function literals do not, so a consumer that a loop repeats does not warn.

### Iters written in Lerta

A value of a type with `has_next(): Bool` and `next(): T` converts to an `Iter<T>` where one is expected, as a value converts to an [interface type](objects.md#interfaces), so it must be a reference. The `Iter` gives the items that its `has_next` and `next` give. The state is typically a `var` that the two functions capture:

```lerta
countdown := (n: Int): Iter<Int> ->
  var i = n
  has_next := -> i > 0
  next := ->
    i -= 1
    i + 1
  { has_next, next }
```

- Why a conversion into the builtin `Iter<T>`, rather than `Iter<T>` as an interface: the rule that an `Iter` can be traversed only once then holds for every `Iter`.

### Why

- Lazy: an `Iter` is not evaluated until consumed, the Rust approach, which avoids CoffeeScript's implicit arrays and the intermediate arrays of an eager `map` in Ruby and JS.
- `has_next()` / `next()` rather than `next(): T?`: with the latter, the end could not be told apart when `T` is optional. The generated code calls one function per item all the same (see [internals](../internals/iteration.md#iter)).
- A second traversal throws rather than silently giving nothing, as a Python generator does.

## Promise

- `Promise<T>` is the result of a [function that awaits](functions.md#functions-that-await). Once settled, it holds a value of type `T` or an exception, which `await` gives or throws.
- A `Promise` without a type argument holds no value, as `void` is no type of values.
- Its methods are `is_settled` and `cancel` (see [builtins](builtins.md#promise)). It cannot be compared, printed or a member of a union.
