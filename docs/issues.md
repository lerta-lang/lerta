# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A file on a network share gets a URI of four slashes (*unverified*)

- Where: `uri_of_path` in `compiler/lsp/uri.lerta` writes the root of `\\server\share\` into the URI's path, and `path_of_uri` reads a host other than `localhost` as no file.
- How to see it: references in a file whose real path is on a share, as one of a mapped drive may be, give `file:////server/share/a.lerta`, where `file://server/share/a.lerta` is meant.
- How to fix it: write a share as the URI's host, and read a host as a share on Windows.

## Finding references skips the files of an entry module whose program does not load

- Where: `references` in `compiler/lsp/requests.lerta` checks each entry that `entries_for` picks once, and takes nothing from one whose modules cannot be loaded, as one that imports a missing file.
- How to see it: in a workspace where `main.lerta` imports `./missing` and `./mid`, and `mid.lerta` imports and uses `helper` of the open `lib.lerta`, references of `helper` leave out `mid.lerta`, which would check alone.
- How to fix it: give the wanted files of a failed entry back to `entries_for`, to be held by other entries or checked as entries themselves.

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

## The reference names an option `-e` of `lerta run` that does not exist

- Where: `docs/reference/syntax.md` and `docs/reference/style.md` say that `;` is for a program given on the command line, and link to `-e` in [the compiler](reference/compiler.md#run), which has no such option.
- How to see it: `lerta run -e 'print 1'` answers `unknown option -e`.
- How to fix it: give `run` the option, or name standard input (`lerta run -`) there instead.

## The check that dump-llvm reads platform passes on std's reads alone

- Where: `platform_dump_check` in `test/cli/build.lerta` looks for any call of `lerta_platform_member` in the dump, which std makes on its own, in `std/io.lerta`, `std/process.lerta` and `std/path.lerta`.
- How to see it: a program that imports `std:process` but never reads `platform` dumps such calls too, so the check would pass if a read of `platform` in the program were compiled to a constant.
- How to fix it: look for the call in the function of the program's top level, or compare the count with that of a program that does not read `platform`.

## The language server finds no declaration for an imported type alias where a type names it

- Where: `add_type_names` in `compiler/lsp/locate.lerta` leads a type name that names an alias to a declaration in the module of the name, where an imported alias is declared in another.
- How to see it: with `export type Pair = (Int, Int)` in `b.lerta` and `import Pair from './b'` then `p: Pair = (1, 2)` in `a.lerta`, the definition of `Pair` in the declaration is null, and the references of the alias leave it out, where those of `Pair` in the import lead to `b.lerta`.
- How to fix it: lead the alias to the module that declares it, as `top_level_declaration` follows an import.
