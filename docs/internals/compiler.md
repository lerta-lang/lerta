# Compiler

## Modules

- A module's symbols are named by its path, rather than by its place among the modules, which changes as others are added:
  - from the entry module's directory (absolute if it is on another root, such as another drive): `lerta.fn.ast.lerta.parse`;
  - `std:name` for a standard module;
  - `./` and its file name for the entry module, which no other path starts with: `lerta.fn../main.lerta.main`.
- Names are quoted in the IR, with the bytes other than printable ASCII, `"` and `\` escaped as in strings.

### Top-level values

- Reading a top-level value through a function before it is initialized is detected with an initialized flag, and so is reading an imported value of a module of the same import cycle.
- The check is optimized away where initialization is certain: in top-level code, for the module's own values and those of modules outside the cycle, which have run.
- A function always checks, since a `deinit` can run while the values are released at exit, each unset before its release.
- A `const` whose value is a literal or a constant expression of its own type is read as that value, in place, in its module and in others, never through its global (`constant_of` in `compiler/codegen/top_level.lerta`). Nor is its global read as the values are released at exit, so that an optimized program, linked with LTO, keeps no such value that it does not read, as the tables of std's Unicode (see [representation](representation.md#unicode)).
- A `const` of a [frozen array](../reference/collections.md#frozen-arrays) literal whose items are each such a constant of an integer type or Bool is read as its array, defined in each module that reads it as a constant object, immortal as a String literal is, with its items (`shared_array_constant` in `compiler/codegen/items.lerta`). So a loop over a table reads a constant length and constant items, which LLVM folds: an Othello program's tables of directions, read in loops of eight, made its move generation 12% faster, and its endgame search 26%, than through the values' globals, whose initialization each read checks, and the arrays on the heap.
- The checker evaluates constant expressions in the compiler's own arithmetic of their types, as the program would, catching the `ArithmeticError` it throws for a compile error (`compiler/checker/constants.lerta`). It records their values in its facts, which codegen writes in their places; a top-level const's value goes with its local and its export.
- A [static value](../reference/objects.md#static-values) is a top-level `const` named by its key, `Type.name`, as a static function is, which no source can write: the loader declares it after its type (`compiler/static_values.lerta`), and the checker replaces `Type.name` by the name (`static_name`). So the checker and the code generator know it only as a top-level value, but for what tells it from one: its privacy, another module reading it by its type, and a static interface member that it satisfies.
- [`Partial<T>`](../reference/types.md#partial) is a generic struct of std:builtins declared without fields, whose instances the checker gives `T`'s fields, each optional, and `#given`, an `Int` whose bits tell the fields given, in `T`'s order (`compiler/checker/partials.lerta`). A record where one is expected is a construction of it that gives `#given`, which no source can write; so the code generator knows it as any struct, but for the derivations that write it, read it and give its text, which test the bits (`compiler/derive/`). A spread of Partials after a spread of `T`, `{ person..., changes... }`, is the construction whose argument of each field left out is `changes.#given & bit != 0 then changes.field! else person.field`, of the last Partial first, without the `!` for an optional field; the checker records these reads of the Partial in `made_partial_reads`, the only ones that it lets read one; the parser holds the spreads of Partials in `RecordLiteral.partials`, and spreads alone, which it parses as a map, are a record where a struct is expected (`spread_construction` in `compiler/checker/object.lerta`). Where a Partial is expected, the spreads make one whose argument of each field left out is that same choice, with `nil` in place of `person.field`, or `person.field` of a `T` spread first, and whose `#given` is the bits written, all of them after a `T`, or'd with each Partial's; the checker records those arguments' names in `spread_partial_fields`, whose values are of the Partial's optional fields rather than `T`'s (`partial_construction` in `compiler/checker/partials.lerta`). `Partial<T>(...)` is the record of its arguments where a `Partial<T>` is expected (`type_of_partial_call` in `compiler/checker/partials.lerta`). The checker records the constructions that it makes of a Partial in `made_constructions`, the only ones of it that it takes.
- [`Range<T>`](../reference/control-flow.md#ranges-as-values) is a generic struct of std:builtins. A range written where a value is expected, rather than after `in` or as an index, which make none, is the construction `Range(start: a, end: b, inclusive: false)` of the item type that the checker decides, recorded in `made_constructions` (`compiler/checker/ranges.lerta`); a test `x in a..b` of a type other than a number or a `Char` takes the range so, and calls its `contains`.

### Checking order

- The checker checks the modules step by step, each step for all of them before the next, so that the modules of a cycle can use each other's names:
  1. their names;
  2. their declarations;
  3. their extends (those of the modules of the cycle that run later last);
  4. their top-level code, in the order it runs;
  5. the bodies of their functions and the initializers of their fields.
- The bounds of the instances of generic classes and structs that declarations write, as a field's `Holder<Level>`, are checked after the top-level code (`check_early_bounds`): a type argument may satisfy a bound by an extend, or by a static value, whose type the top-level code gives.
- An export is worked out when an importer asks for it, and an inferred type on demand, across modules as within one.

## Generics

- Each module emits the instances that it uses, as `linkonce_odr`, so that the linker keeps one of each (see [per-module output](architecture.md#per-module-output)): those that its code names, and those that their bodies name in turn.
  - Instances of generic functions and methods, and of generic classes and structs: their layouts, constructors and types.
- An instance's body sees the names of the module that declares the generic one.
- An instance is named by the function's and the type arguments' names (`lerta.fn.std:builtins/text.print<Int>`), and for a method, the receiver's too (`lerta.extend.std:builtins/collections.Self.map<Array<Int>, Int, String>`).
- An instance checks the function literal with the type parameters standing for its type arguments, and keeps the types and other facts of the literal's nodes apart from those of the other instances.
- **Witnesses.** Besides its module's extends, an instance's body sees (`add_witnesses` in `compiler/checker/generic_call.lerta`):
  - the methods of the extends in effect at the call that satisfy the bounds;
  - in turn, those that satisfy the bounds of a generic method that satisfies a bound's member, an extend's or a class's or struct's own.
  - Instances of the same type arguments whose witnesses differ are told apart by a number after the name.
- **Optional type arguments.** An instance's body sees an optional type argument as an opaque `OptionalType` (`opaque_bindings` in `compiler/checker/generics.lerta`), so that it checks as the definition does (see [the reference](../reference/functions.md#optional-type-arguments)):
  - It is the same type as the plain one, of the same values, and equal to it, but `optional_type` of it nests rather than flattens.
  - Its callers see `caller_type`: the instance's type with the type arguments as they gave them, in which the result made optional of one is the type argument; codegen flattens the result so (`emit_as_caller`).

- **Defaults.** A call takes the defaults of the type parameters that nothing gave after the bounds, before the function literals (`bind_defaults` in `compiler/checker/type_argument_inference.lerta`); a written type, those of the type arguments left out (`with_defaults` in `compiler/checker/type_names.lerta`). Both resolve a default in the declaring module, which checks it where it is declared (`reject_bad_defaults`). An optional member that a type lacks gives the bound's type parameters in its type the interface's defaults (`infer_through_members` in `compiler/checker/satisfaction.lerta`).

### Checking a definition

- A generic function's body is checked once at its definition (`check_definition` in `compiler/checker/generics.lerta`): before its first instance, or, for one that no call instantiates, after the instances of every module.
- Each type parameter is then a `TypeParameterType` that is `standing`: a type of its own, which no type pattern binds, whose members come from its bound by `Resolver.bounds` (`bound_method` in `compiler/checker/member.lerta`), as an interface value's do.
- An error there is the generic's, and its instances are not checked.
- What that check finds goes to its own `Definition.facts`, which codegen never reads:
  - a call of a generic function with standing type arguments makes no instance but a signature: the callee's definition with the type arguments put in (`signature`, `substitute_standing`);
  - an instance of a generic class or struct of standing type arguments is a view kept apart from the instances (`ObjectInfo.standing`);
  - the type names it resolves are not recorded for an editor.

## Intrinsics

`intrinsic name` declares a function that the compiler gives, as it cannot be written in Lerta: `assert`, `unreachable`, `dbg` and `print_trace` of std:builtins, `serialize_value`, `deserialize_value`, `field_shapes` and `defaults` of std:serialize, `parse` and `members` of std:enums, and `atomic_load`, `atomic_store`, `atomic_compare_exchange`, `atomic_add` and `atomic_size` of std:shared, each of which codegen makes an instruction on the item at an address (`compiler/checker/intrinsics.lerta`, `compiler/checker/atomics.lerta`, `compiler/codegen/atomic.lerta`). `intrinsic name: Type` declares a value that the compiler gives, as only the build knows it: `optimized` of std:process, and `platform`, of std:internal/platform, which std:process exports and std:io reads (`VALUE_INTRINSICS`). `platform` is the member of its enum that the target's system names, which the enum must have for each system; a build for no target, as dump-llvm's, and so the seed, which builds on every system, reads it where the code runs (`lerta_platform_member`). `intrinsic interface Name` declares an interface without members, whose types the compiler tells: only `Serializable` of std:serialize (`compiler/checker/serializable.lerta`).

- Only a standard module declares one, and only of a name that the compiler knows, a value of the type that the compiler gives it. Its name is imported and exported as an extern's is, and a name of the module's own hides it.
- A read of a value is typed as its declaration says and recorded (`NodeFacts.intrinsic_values`), as the checker, which `fmt` and the language server run too, knows no build; codegen writes the value of the build in its place, so that an optimized build folds what it decides.
- A call of one is checked as the code that the checker makes in its place, in the scope of the call, so that what follows sees its locals and its narrowings; codegen generates that code (`NodeFacts.intrinsic_calls`).
  - Its locals have names that no source can write, of the call's position, as `assert@4:1.left`. They are defined as they are typed, not checked as declarations, which at the top level would take a function for one of the module's own.
  - The `throw` that it makes is marked as an assertion's: it takes the message, a `String`, and throws an `AssertionError` of it, which the checker could not construct by its name, as a program may take the name; or, with `--panic-on-assert`, codegen panics with the message there.
- The message quotes the call from the source, which the loader keeps (`Module.source`), lexed again.
- `assert c` is `if not c` followed by that `throw`, so that what follows is narrowed as after a guard. Of a comparison or an `is` test, or one that `not` negates, as `x is not T` is read, the test is checked first, as any is, with a copy of each path, which the guard checks itself; then each operand that the message shows, no literal and no path, is held first, in a local of the type that the check gave it, and the guard's test converts the local where the check converted the operand. The message, made in the branch where `c` fails, reads them again.
- `unreachable()` is that `throw` alone, which gives it its type, `never`.
- `serialize_value` and `deserialize_value` are checked as calls of the code that codegen makes for each type (see [representation](representation.md)), with no code in their place.
- `parse` and `members` are too, of the enum (`EnumQuery`): codegen makes `parse` as the deserializers read a member, through `lerta_enum_parse` and the table of the members' texts, and `members` as an array of the members' values, 0 up to their count. Where the generic is checked as it stands, the enum is a type parameter that `Enum` bounds.
- `field_shapes` and `defaults` are too, of the class or struct (`ShapeQuery`), which the lowering makes for each (`compiler/lower/shapes.lerta`): `field_shapes` as an array of a FieldShape of each field, each Shape constructed as the code that `compiler/derive/` makes writes and reads the type, its `fields` the value of a function that codegen makes for the type (`FieldsOf`, `fields_symbol`), which gives them as `field_shapes` does, so that a type that holds itself ends; `defaults` as the construction of a Partial of the fields whose defaults read no field with `@` (`FieldInfo.reads_this`), each the call of the function that computes the default for the constructor (`DefaultCallee`), given no object, as it reads none. That function has the constructor's linkage, so that another module calls it. Where the generic is checked as it stands, the type is a type parameter that `Serializable` bounds.
- `dbg(x)` holds `x`, typed where the call's value is expected, writes the line through `lerta_print_stderr` of std:builtins, whose reference the checker records itself, as a name of the program's own could hide it, and gives the local as the call's value.
- `print_trace(error)` calls `lerta_print_trace` with the error as an interface value, which no extern can take, typed and recorded by the checker as `dbg`'s call is: the C function takes its data and itab, and writes the trace only if the one that the runtime keeps is of that data.

## Defaults

- A function with [defaults](../reference/functions.md) takes every argument.
- For each number of arguments that a call may give, it has an entry, `<symbol>.given<k>`, which computes the defaults of the others and calls it, lowered to Core as a function of its own (`lower_default_entry`). A call that leaves arguments out calls the entry.
  - An instance of a generic function has them only if a call leaves arguments out, as only such a call has its defaults checked (`defaults_checked`).
- The function's value and the itabs refer to the function itself, which a default does not change.
- A constructor instead takes, after each argument with a default (see [members](../reference/objects.md#members)), an `i1` of whether it is given, and computes the default of one not given in its place among the initializers.

## Unpacked records

- A function written in Lerta, not a function literal, whose last parameter is an anonymous struct that is no [value](representation.md#values), as [named parameters](../reference/functions.md#named-parameters) mostly are, has an entry, `<symbol>.fields`, that takes the struct's fields one by one in its place (`compiler/core/unpacked.lerta`), so that a call need not make the struct on the heap.
  - The entry holds the body, whose reads of a field read its parameter; a body that uses the struct whole makes it once, first.
  - The function itself takes the struct apart and calls the entry: the function's value and the itabs refer to it.
  - One that yields keeps its body, as its Iter is made of its parameters; its entry makes the struct and calls it.
- The **unpacked calls** pass, after inline, has each direct call of such a function or method that gives every argument call the entry with the fields: those of the struct that the call makes, read from a struct in a variable, or else from the struct held in a const. Where the values are not in the fields' order and one of them could act, all the arguments are held in consts first, in the order that they are written.
- The entry is told by its number of arguments, more than the function's, so only a struct of two fields or more has one: a struct of one field is a value unless it reaches itself.

## Core verification

`lerta verify` checks each function's Core once its passes have run (`compiler/core/verify.lerta`) against the facts of the whole program that the checker recorded and the passes relied on, which a combination of features that no test reaches could break, as a pop through a union once left the array's items among those never taken out:

- each operation that takes an array's item out, a `pop` (builtin, of a member of a union, or in an itab) or an assignment of an item, is of an item type that `are_items_taken` tells;
- each assignment of a field of a class, or of each member of a union, is of one that `is_assigned_field` tells;
- a closure on the stack is a variable's value that its function only calls, or the function value of the call it is made for, and is never captured, as a Core generator once held one in its state past the next that made it;
- a read moved out of its variable is where nothing reads the variable after it: a block's value, a `return`'s value outside every `try`, the item of the push that ends its block, or the last read of the variable in the block that declares it;
- what is borrowed keeps its value: a variable that is not weak, nor a var that a closure shares or that is top-level; a field that is not weak nor taken out of a box, and, held by a const, that keeps its value as long as its object lives; an item of an array that code takes no item out of; and a const that holds its value borrowed, or a loop that borrows its items, is in code that does not suspend;
- a read of a variable as a type narrower than its own, of a top-level var or a var that closures share, is where, on every path to it, the code read or assigned the variable with no code since that may let other code assign it (`compiler/core/narrowed_reads.lerta`): no suspension in a function, which lets the top-level code run, and for a shared var that a closure assigns, or whose function yields and so a call may resume, no call either (`Var.assigned_in_calls`); a fused function's yield runs its loop's body in place, and a try's handler may start anywhere in its body, as a generator once read a var narrowed after a yield, while its caller had assigned nil to it.
- a read of a field as a type narrower than its own is through a path that cannot change: fields that keep their values (`fixed_field`), from a variable that is neither a var nor weak;
- a variable that the function declares and assigns is a var, as the passes borrow one that is not; the next of a generator assigns the consts that its Iter holds, once each round;
- a var that a closure captures is `shared`, and a shared var is `assigned_in_calls` where a closure assigns it, as a capture of its function, or where the block that declares it yields and so a call may resume it; a body put in place there yields only in the body of the loop that it is put in place of, if any.

It finds what the code does from the Core itself, apart from how the checker recorded the facts. Whether a borrowed var is assigned while its consumer uses it is not checked, as telling that would redo the ownership pass's own analysis. The leak checks of `make test`, whose stage2 runs `verify` on every source of the tests and examples, give it, so that every function of them and of std is verified.

## Formatter

`lerta fmt` (`compiler/format/`) decides each gap between the tokens and the comments of the source, which it reports with the rule of the decision where the source differs:

- **Rewrites.** Before them, `format/rewrites.lerta` finds the rewrites of tokens that do not depend on the layout, each an edit of the source under its rule (`format/edits.lerta`): a function for each rule, those of parentheses in `parentheses.lerta` and of negations in `conditions.lerta`, over the tokens of `tokens.lerta`. Those that need types, in `typed.lerta`, and the types written once, in `written_types.lerta`, read the facts that the checker records of the nodes that the formatter parsed, which `load_modules` takes as the entry module, and the imports that it never uses; a program that does not check gets none of them. `typed.lerta` checks the program and finds the rewrites of each node, those of the arguments of constructions and calls of named parameters in `typed_arguments.lerta`, of calls of the standard library in `typed_calls.lerta` and of tests in `typed_tests.lerta`; those of lines joined into a literal, in `joined_lines.lerta`, find a constant's reads by the declarations that the checker records of them. These find the tokens of an expression by `expression_tokens.lerta`. Each edit is reported where it is, and the layout of the innermost statement that holds one only once it is rewritten. The edits that overlap none apply together, and the source is parsed again and laid out for those that they enable, round after round until none is found and the layout keeps the source, for at most 32 rounds; those of a `;` go after the layout, which keeps no statement on a line that holds one. Each round checks that the rewrites that keep the syntax tree do, and the layout that it keeps the tree; once the rounds end, that a program that checked still does, as the rewrites that change the tree may not.
- **Types left out.** In `format/annotations.lerta`, a written type is a candidate where its value has it of its own (`declared_inferable` and `return_inferable` of `format/inferable.lerta`), or, for a parameter, where the checker records it inferable (`inferable_parameters`). A value that holds a part that another rewrite writes without what the type expected of it shows, as `{ x: 1 }` for `Point(x: 1)`, keeps the type for that round, and the next judges it anew. Once the rounds end, the types of the declarations and the function literals of the program rewritten, checked again, must be those of the source; where they are not, or where it does not check, the rounds run again without leaving out any type (`rewritten_text` in `format/format.lerta`).
- **Walk.** The first pass walks the syntax tree over the tokens and decides the gaps between them: the spaces inside a statement and the line start of each statement with its depth (`format/walk.lerta`, whose walker `walk_statements.lerta`, `walk_expressions.lerta`, `walk_comprehensions.lerta`, `walk_types.lerta` and `walk_lists.lerta` extend, asking `forms.lerta` about the syntax).
- **Lines.** Between them, `format/lines.lerta` breaks and joins the lines of each statement that the walk handles, top-down: the walk records the constructs that may break a line (`format/shapes.lerta`), and each stays on its line if it fits there from where it starts, and otherwise breaks by its rule, which its findings name. A statement that only a rewrite of its tokens would lay out, as one of the commas between items, the parentheses of a call, the brackets of a literal, the `then` of an arm or the postfix form of a statement, keeps its gaps as written, and the rewrite is found as an edit (`format/lines_edits.lerta`), which the rounds apply with the others; only the first of a statement applies in a round, as the source that another would change may be laid out otherwise once it applies, and where a rewrite would take out a comment, it is only reported.
- **Layout.** The second decides the gaps between the tokens and the comments, the indentation and the blank lines (`format/format.lerta`).
- A statement that holds a construct that the walk does not handle yet keeps its gaps as written, as does one that [`# fmt: skip` or `# fmt: off`](../reference/fmt.md#code-kept-as-written) marks: the walk asks `format/kept.lerta` about each statement on lines of its own once it has walked those inside it, which claim their marked lines first.

## The language server

`lerta lsp` is in `compiler/lsp/`.

- **Messages.** It reads each message's `method` and `id` first, as a `Header`, then decodes it again as a `Request<P>` or a `Notification<P>` of the method's params, with `std:json` in camel case (`protocol.lerta`).
- **Open documents.** Their texts are in `open_texts` of `compiler/source.lerta`, keyed by the real paths of their files, or by the path for one that is no file yet (`text_key`). `read_source` reads them in place of the files, so that the loader, the checker and the formatter take them as files.
- **Checks** (`diagnostics.lerta`):
  - It loads the program whose entry module is the document, each module with the statements that parse, in blocks too (`load_modules_partially`, `TokenStream.block_errors`), and checks it as `lerta build` does.
  - Warnings come through `check_modules`'s callback; errors from the `CompileError`, whose `errors` give them where they are found.
  - A file whose statements do not all parse has only its parse errors, since the checker's would mostly be of the names that the unparsed statements declare.
  - The server keeps what each open document's last check found of each file of its program (`documents.lerta`), and publishes a file's diagnostics as those of all of them.
  - It keeps each open document's program of its last check whose modules loaded, so that while a text does not load, as one being written, hover and going to a definition answer from the text before it, for the names that the new text still writes where they were.
- **Hover and definitions** (`locate.lerta`) look among the names of the facts of the module's code, and of the instances of its generic functions and classes, for those whose text the source writes at the position.
  - The checker records each expression's type, a name's reference, a member's target, and the declaration of the local that a name reads or assigns (`NodeFacts.local_declarations`), by which lowering finds its variable too, and what each type name of a module names (`Shared.type_names`, `Shared.alias_names`).
  - The parser's and the checker's own names, such as `?2:3` of `x?.y` or the `to_string` of an interpolation, are not written in the source, so they are not found.
  - Doc comments (`doc_comments.lerta`) come from the text that the declaring module was checked from (`Module.source`), whose positions the declaration's name has, lexed again for its comments, which the parser drops.
- **References** (`locate.lerta`, `workspace.lerta`) are the names whose declarations are the target's, compared by the keys of their files' texts and their positions; the target is the declaration of the name at the position, or else that name.
  - `references_in` finds them in a checked program, among the names of each module whose text writes the target's name.
  - For a target that other modules may name (`is_shared`), the workspace's files are parsed for their imports. Those that import the target's file, directly or not, write its name and are in no open document's program, are checked in the programs of entry modules picked one at a time, each the file that reaches the most of those that are left.
- **Completion** (`complete.lerta`) checks the program with the name under the cursor replaced by the checker's `COMPLETION_NAME`. Where the checker meets that name, as a name or as a member, it records in `ProgramWide.completion` the locals that the code there sees, or the type of the member's object, or the module or enum that the object names (`compiler/checker/completion_probe.lerta`). The items come from that.

