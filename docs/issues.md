# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A file on a network share gets a URI of four slashes (*unverified*)

- Where: `uri_of_path` in `compiler/lsp/uri.lerta` writes the root of `\\server\share\` into the URI's path, and `path_of_uri` reads a host other than `localhost` as no file.
- How to see it: references in a file whose real path is on a share, as one of a mapped drive may be, give `file:////server/share/a.lerta`, where `file://server/share/a.lerta` is meant.
- How to fix it: write a share as the URI's host, and read a host as a share on Windows.

## The language server finds no declaration for an imported enum or an aliased import's name

- Where: `add_imported_names` in `compiler/lsp/locate.lerta` takes the names that `imports.names` holds by an `ExportRef`, which an imported enum is not, and the name of `import a as b` is held as `b` alone.
- How to see it: in `import Shade, shared as other from './b'`, going to the definition of `Shade`, an enum, or of `shared` gives nothing, so finding references from them gives nothing, and does not list them.
- How to fix it: lead an imported enum's name to its declaration, and the name before `as` too.

## Finding references skips the files of an entry module whose program does not load

- Where: `references` in `compiler/lsp/requests.lerta` checks each entry that `entries_for` picks once, and takes nothing from one whose modules cannot be loaded, as one that imports a missing file.
- How to see it: in a workspace where `main.lerta` imports `./missing` and `./mid`, and `mid.lerta` imports and uses `helper` of the open `lib.lerta`, references of `helper` leave out `mid.lerta`, which would check alone.
- How to fix it: give the wanted files of a failed entry back to `entries_for`, to be held by other entries or checked as entries themselves.

## fmt rewrites a two-way value in a function literal that a `then` value ends with

- Where: the rewrite of a long two-way value in `compiler/format/two_way.lerta`, where the value is the body of a function literal that is the `then` value of another two-way value: its tokens run on to the `else` of the outer value.
- How to see it: `y := x > 0 then (z: Int) -> z > 1 then 1 else 2 else (q: Int) -> 3` in a function: `lerta fmt` says its rewrites would make the program fail to check.
- How to fix it: end the inner value before the `else` of the outer one, or leave a value inside a function literal of a part to the rewrite of the outer value.

## A heading's anchor drops the combining marks

- Where: `slug` in `site/markdown.lerta` keeps the letters and numbers of a heading, and `_`, but not its combining marks (general category M) nor its connector punctuation (Pc) but `_`, which GitHub keeps too, as std tells no class of them.
- How to see it: `# Cafe\u{301}`, with U+0301 after the `e`, gets the anchor `cafe`, where GitHub gives `cafe\u{301}`, so that a link written for GitHub does not reach the heading on the site.
- How to fix it: keep the marks and the connector punctuation, once std tells them.

## The site renders emphasis closed by a longer run of `*` as its text

- Where: `closing_emphasis` in `site/markdown.lerta` closes emphasis only at a run of as many `*` as open it.
- How to see it: `**x***` and `a *b***` come out as their text, without an error, where GitHub renders `<strong>x</strong>*` and `a <em>b</em>**`.
- How to fix it: close at the first `*`s of a longer run, as GitHub does, or fail on such a run.

## The site renders an email address as its text, where GitHub links it

- Where: `unsupported_inline` in `site/markdown.lerta` fails on a bare URL, but not on an email address, which GitHub links as well.
- How to see it: `mail me@lerta.org` comes out as its text, without an error, where GitHub links the address. None is in `docs/` so far.
- How to fix it: fail on a word with an `@` between a name and a domain, as on a bare URL.

## A regular expression literal in an interpolation is cut at a `}` or a `"` in it

- Where: `find_interpolation_end` in `compiler/lexer/string_literal.lerta` passes over a string literal in `#{...}`, but not over a regular expression literal.
- How to see it: `print "#{/}/.test('}')}"` fails with `unterminated regular expression`, and `print "#{/"/.test('"')}"` with `unterminated interpolation`, where `"#{'}'}"` gives `}`.
- How to fix it: pass over a regular expression literal there as over a string, where a `/` starts one as the lexer tells it.

## The reference names an option `-e` of `lerta run` that does not exist

- Where: `docs/reference/syntax.md` and `docs/reference/style.md` say that `;` is for a program given on the command line, and link to `-e` in [the compiler](reference/compiler.md#run), which has no such option.
- How to see it: `lerta run -e 'print 1'` answers `unknown option -e`.
- How to fix it: give `run` the option, or name standard input (`lerta run -`) there instead.

## The build tool and the test driver are not rebuilt when only `site/` changes

- Where: `BUILD_TOOL_SOURCES` in the `Makefile`, and the sources of `bin/test` in `tools/build/inputs.lerta`, leave out `site/*.lerta`, which `tools/build/samples.lerta` and `test/run.lerta` import.
- How to see it: after a change to `site/markdown.lerta` alone, `make check` and the sample checks of `make test` run with the old code.
- How to fix it: count `site/*.lerta` among the sources of both.

## fmt fails on a long list whose method is called, on a line of its own under `:=`

- Where: not located; one of the rewrites that `lerta fmt` makes of a long line (`compiler/format/`).
- How to see it: a declaration whose value, on the next line, is a list of strings that `.join("\n")` follows and that is longer than the line, as `X :=` over `  ['usage: plain <command> [<argument>...]', '', 'commands:', '  one', '  two', ''].join("\n")`: `lerta fmt` says that its rewrites would not parse, for an indentation that matches no outer block.
- How to fix it: find the rewrite that the line takes, and write the items of the list on lines of their own with the call after them, or report the line as one to shorten by hand.

## fmt fails on a call with its arguments in a block that a member line follows

- Where: not located; the layout of a call whose arguments are in a block (`compiler/format/`), when a member line follows that block.
- How to see it: `y := make` over a block of `5` and `'f'`, then `.count()` on a line of its own at the indentation of `y`: the program runs, but `lerta fmt` says its rewrites would not parse, as it puts the arguments on the line of `make` and leaves `.count()` alone.
- How to fix it: keep the arguments in their block when a member line follows it, or join the member to the call in parentheses.

## fmt fails on a long call ended by a function literal whose body holds a long awaited call

- Where: not located; the layout of a call whose arguments go on lines of their own when its last argument is a function literal (`compiler/format/`), together with that of a long line in the literal's body.
- How to see it: `t 'a name of some ninety characters…', ->` over `  await f('a long string', f('another', 'string'))`, each line longer than 100 columns: `lerta fmt` says that its rewrites would not parse. Either line alone is laid out, and so is the body line as `x := f(…)`.
- How to fix it: find the rewrite that the body line takes, and lay it out at the indentation that the literal's body has once the call's arguments are on lines of their own.

## fmt takes the parentheses off a call that ends a branch of an `if` that is a value

- Where: `result_calls` and `possible_result_calls` in `compiler/format/typed.lerta`, which find the calls that give a function's result, but not those that give the value of an `if` or a `try` in a declaration.
- How to see it: `n :=` over an `if` whose branches end with `make(1)` and `make(2)`, too long for `c then a else b`: `lerta fmt` asks for `make 1` and `make 2`, which no longer give the value; so does it for a `try` whose block ends with a call.
- How to fix it: count the last values of an `if`, a `case` or a `try` that is a value among the results, as `add_result_calls` does for the arms of one that gives a function's result.

## fmt cannot fix a postfix statement whose condition holds a multi-line literal

- Where: Postfix forms, in `compiler/format/`: a statement written postfix whose condition holds a `'''` or `"""` literal is only reported, as is one that Joined lines writes so.
- How to see it: `print 1 if ['a', 'b'].join("\n") == 'x'` in a function: `lerta fmt --fix` writes the literal, then reports `write a statement of three leaves at most postfix if it fits, and otherwise in a block (Postfix forms)`.
- How to fix it: write such a statement in a block, its condition on the line of `if`.

## fmt cannot lay out a multi-line literal in a function body inside brackets

- Where: the layout of a function literal inside the brackets of its statement whose body, on the line of `->`, holds a `'''` or `"""` literal, which Function bodies would move below the `->`.
- How to see it: `print [1, 2].map((n) -> '''` with the lines `  a` and `  b'''` and a `)` after: `lerta fmt` says its layout would not parse. Joined lines leaves a list inside brackets as it is for this.
- How to fix it: keep such a body on the line of `->`, or close the brackets on the line after the block.

## Joined lines leaves a list in a block inside a body of one statement in brackets

- Where: `bracketed_body` in `compiler/format/joined_lines.lerta` takes the whole body of a function of one statement inside brackets, the blocks in it too: those of a function nested in it, or of a `for`, an `if` or a `while` that is that statement.
- How to see it: in `[1].map((n) -> [2].map((q) ->` with a body of `y := q` and `['h', 'i'].join("\n")`, or in `[1].each((n) ->` with a body of `for i in 0..2` and `print ['a', 'b'].join("\n")`, the list stays a list, unreported, though a literal would lay out there.
- How to fix it: test only a body that the layout may write on the line of its `->`: the innermost function that holds the list, of a statement that is no block.

## Joined lines reports a list that a round puts inside brackets, and leaves it

- Where: `bracketed_body` in `compiler/format/joined_lines.lerta` reads the brackets of the source of the round, which another rewrite of that round may change.
- How to see it: `handlers: ((Int) -> String)[] =` with the items `(n) -> ['a', 'b'].join("\n")` and `(n) -> 'x'` below it: `lerta fmt` reports Joined lines, but `--fix` writes the list in brackets first, inside which the rewrite is left out, and nothing is reported after.
- How to fix it: leave out the report of a function that is an item of a list or a map written without brackets too.

## An assert cannot compare a union of which a member is an array or a map

- Where: `literal_text` in `compiler/checker/intrinsics.lerta` shows each side of a failed comparison by its `to_literal`, which `is_literal` allows on such a union, but `to_literal` of an array or a map is generic, and the checker calls no generic method on a union (`generic_problem` in `compiler/checker/member.lerta`).
- How to see it: `u: Int[] | String = [1]` then `assert u == [1]` fails to compile: "'to_literal' is a generic method, or one of a generic type, of Int[], a member of Int[] | String".
- How to fix it: show a side of such a union by a `case` over its members, each by its own `to_literal`, or leave its value out of the message.

## A literal argument decides the type parameter of an interface's extend over the receiver

- Where: `infer_type_arguments` in `compiler/checker/type_argument_inference.lerta` binds only `Self` from the receiver of a method of an extend of an interface; the extend's own type parameters are bound through its bound by `bind_from_bounds`, after the literal arguments are checked, so a literal's type comes first.
- How to see it: with `extend<T: Add<T, T>> Iterable<T>` giving `added := (zero: T = 0): T`, and `small: Int8[] = [1, 2]`, `print small.added(10)` fails to compile: "Int8[] does not satisfy Iterable<Int>". It compiles where the call's expected type is Int8, as in `n: Int8 = small.added(10)`.
- How to fix it: bind the extend's type parameters through the receiver's bound before the arguments are checked, as `receiver_type_arguments` does with `infer_through_members`.

## Found tests rewrites a find of optional items, whose nil is no proof of none found

- Where: `found_test` in `compiler/format/typed_tests.lerta` rewrites `xs.find(f) == nil` as `not xs.any(f)`, and `!= nil` as `xs.any(f)`, for any Iterable, whatever its item type.
- How to see it: `names: String?[] = ['ann', nil]` then `names.find((name) -> name == nil) == nil` is true, as the item found is nil, but `lerta fmt --fix` makes it `not names.any((name) -> name == nil)`, which is false.
- How to fix it: leave the rewrite out where the items' type is optional, and correct the comment of `found_test`, which says that the items cannot be optional for `find`.

## A type argument is not inferred from a function literal that never returns

- Where: `bind_at` in `compiler/checker/type_argument_inference.lerta` binds nothing from `never`, as it tells nothing where other values give the type, but leaves the type argument unbound where `never` is all there is.
- How to see it: `assert_throws ValueError('exit code out of range (0 to 255)'), -> exit(256)`, with `assert_throws` of `tests/lib/test.lerta`, fails with `cannot infer the type argument T of 'assert_throws'`, as `exit` ends with a call of `lerta_exit`, which returns `never`; `tests/process/process.lerta` writes `assert_throws<ValueError, Int>` for it.
- How to fix it: bind a type argument that nothing else binds to `never`, then take the written types out of the test.

## The check that dump-llvm reads platform passes on std's reads alone

- Where: `platform_dump_check` in `test/cli/build.lerta` looks for any call of `lerta_platform_member` in the dump, which std makes on its own, in `std/io.lerta`, `std/process.lerta` and `std/path.lerta`.
- How to see it: a program that imports `std:process` but never reads `platform` dumps such calls too, so the check would pass if a read of `platform` in the program were compiled to a constant.
- How to fix it: look for the call in the function of the program's top level, or compare the count with that of a program that does not read `platform`.

## `to_literal` leaves the C1 control characters unescaped

- Where: `to_literal` of String in `std/builtins/text.lerta` escapes what `is_control` in `std/internal/chars.lerta` calls a control character, which is below U+0020 or U+007F alone, so U+0080 to U+009F stay as they are.
- How to see it: `print "\u{80}".to_literal()` prints `'`, the invisible U+0080 and `'`; the old `tests/regex/long_text.out` held such a line, which looked like `["\u{7F}"]` where the String was `"\x7F\u{80}"`.
- How to fix it: escape U+0080 to U+009F in `to_literal` as `\u{...}`, with a `to_literal` of its own or a wider test than `is_control`, which the HTTP code also uses for what it rejects.

## A function literal that captures a narrowed top-level var fails to compile

- Where: `captured` in `compiler/checker/closure.lerta` captures a top-level `var` that a function narrows, as a shared var, `is_var`, which has no cell; `generate_closure` in `compiler/codegen/function.lerta` then finds none (lowering leaves such a function to it, see `captured` in `compiler/lower/closure.lerta`).
- How to see it: `var g: Int? = 5` and `f := -> if g then (-> g)() else 0`: building fails with `unwrapped nil` in the compiler.
- How to fix it: capture no top-level var, which the literal can read where it is, as it reads as declared.

## A function literal that captures two locals of one name reads one of them for both

- Where: `captured` in `compiler/checker/closure.lerta` adds a capture only if none of its name is there, so a literal that reads a local and calls a local function, not declared yet, that captures another local of that name, which the first hides, keeps one capture for both; codegen reads it for both, and lowering leaves such a function to it (see `HIDDEN_CAPTURE` in `compiler/lower/closure.lerta`).
- How to see it: in `h := (x: Int) ->`, a block that declares `x := 5` and then `k := -> x * 10 + g()`, with `g := (): Int -> x` declared after the block: `k()` gives 55, not 51.
- How to fix it: tell captures apart by their declarations, `Capture.declaration`, rather than by their names, in the checker and in codegen.

## A local function called before a narrowing that its declaration sees reads the value as narrowed

- Where: `captured` in `compiler/checker/closure.lerta` takes a capture's type where the literal is declared, which may be narrowed there; a local function called before its declaration makes its closure where it is called (see `LocalFunction`), and reads the capture with that type, which may not hold there.
- How to see it: `f := (o: String?) ->` that calls `r := g()`, then returns unless `o`, then declares `g := (): String -> o + '!'`: `f(nil)` reads nil as a String, and the program crashes.
- How to fix it: give a local function called before its declaration the capture's type where it is called, or reject a call before a narrowing that the function's declaration sees.

## A generator that a loop in a generator runs in place may borrow across the outer `yield` (*unverified*)

- Where: `holds_borrowed` in `compiler/codegen/statement.lerta` and `borrows_items` in `compiler/codegen/control_flow.lerta` hold a const's value or a loop's item rather than borrow it in a body that suspends, but test `g.coroutine != nil`, which the generator of a function that `generate_fused_loop` runs in place does not have. Its loop body, which the outer generator's code is, may `yield` while the function's const or item is borrowed.
- How to see it: a generator whose `for` goes through a generator literal called in place, whose body borrows a const from an array, `yield`s an item, and reads the const after it, while the consumer changes the array between the calls of `next`.
- How to fix it: test `g.suspends`, as `defers_declaration` does, which a fused function's generator takes from the loop's.

## bin/test takes an allowed failure of a check that the target does not run for one that is gone

- Where: `stale_keys` in `test/main.lerta` reports an allowed key of a suite that ran but not among its checks, and the run tests do not give `select` the checks of the directories that the target does not run (`skipped_dirs` in `test/run.lerta`), so that they are not known.
- How to see it: list `run tests: tests/io/windows/<test>` in `tests/allowed_failures.txt` and run `bin/test run` on macOS: it says the list names a check that its suite does not have, and exits with 1.
- How to fix it: have the run tests make the skipped directories' checks known without selecting them, or take an allowed key of a skipped directory as known.
