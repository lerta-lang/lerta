# Modules

```lerta
import read_file, stdout from 'std:io'
import argv, exit from 'std:process'
```

- A file is a module.
- Imports are written at the top level.
- Why: ESM style, so there is no `import *` and no `export default` (see [philosophy](../philosophy.md#non-goals)).

### Module names

| Name | Module |
|---|---|
| `'std:<name>'` | a [standard module](std.md) |
| `'std:builtins'` | the module of the [builtins](builtins.md) |
| `'./<path>'`, `'../<path>'` | another file, relative to the importing one, without the `.lerta` extension: `import Point from './lib/geometry'` |
| `'<alias>'`, `'<alias>/<path>'` | a module of the [package](#packages) that the alias names |

- A directory has no `index` resolution.

### Import forms

| Form | Makes available |
|---|---|
| `import a, b from 'module'` | the named exports, functions and methods included, in the whole module |
| `import a as c from 'module'` | `a` as `c` |
| `import 'module'` | no name, so it never warns: it only makes the module's [top-level code](#top-level-code-and-cycles) run, and brings its [extends](objects.md#extend), as any import of it does |
| `import 'module' as mod` | its exports as `mod.<export>` |
| `import './file' as NAME: Binary` | the file's contents as a `const` (see [embedded files](#embedded-files)) |

### Imports by name

- `as` lets two modules' exports of the same name be imported together. One export may be imported under several names. `as` is not a keyword.
- A type or a value may be imported under the name of a builtin, which it then shadows, as a declaration does (see [shadowing](control-flow.md#shadowing)).
- The names are separated by commas, and the last one, which no comma follows, by `from`, so `from` itself can be imported.
- An imported name that is never used is a warning (see [unused names](errors.md#unused-names)).
- The names may also be an indented block on the lines below `import`, separated as the items of a [bracketless block](syntax.md#bracketless-blocks), with `from 'module'` on the line after it:
  ```lerta
  import
    ArrayLiteral, Assignment, BinaryOperation, Call, Conditional, FunctionLiteral, Identifier,
    Await as wait
  from './ast'
  ```

### Qualified imports

- `import 'module' as mod` gives its exports as `mod.<export>`, alongside any names imported from it by name:
  - in values: `mod.distance(p, q)`, `mod.ORIGIN`, `mod.Point(x: 1, y: 2)`, `mod.Color.RED`;
  - in types: `p: mod.Point`, `<T: mod.Shaped>`.
- `mod` itself is no value: `'mod' is a module, which is no value: write mod.<export>`.
- A local of the name hides it in values, as it hides any other name, though not in types, whose names are apart from those of values.
- An export the module does not have is an error where `mod.<export>` names it.
- An unused `mod` warns as an unused name does.
- This is not the `import *` that [philosophy](../philosophy.md#non-goals) leaves out, which would bring the names in unqualified.

### Embedded files

```lerta
import './tables/letters.bin' as LETTERS: Binary
import './notice.txt' as NOTICE: String
```

- An import with a type after its name embeds the file in the program: the name is a top-level `const` of its contents, read as the program is compiled, which the program holds as a literal.
- The type is `Binary` or `String`. A `String`'s file must be valid UTF-8.
- The path starts with `./` or `../`, relative to the importing file, as a module's, or with the alias of a [package](#packages), but it is the file's whole name: no `.lerta` is added.
- `export './file' as NAME: Binary` embeds the file and exports the name, as `export` before the `const` would.
- An unused name warns as an unused `const` does.
- A standard module embeds a file of std among the compiler's files (see [the compiler's files](../internals/architecture.md#the-compilers-files)): its sources and its tables, `.bin` files.

## Exports

```lerta
export struct Point
  x: Int
  y: Int

export struct Circle
  center: Point
  radius: Int

export type Shape = Point | Circle

export origin := -> Point(x: 0, y: 0)
export unit := 1
```

- `export` before a top-level `const` (a function or a value), class, struct, enum, interface or type alias makes it importable.
- An imported value cannot be assigned, and is narrowed as a `const` is (see [narrowing](control-flow.md#narrowing)).
- An exported value is not warned about if its module does not use it (see [unused names](errors.md#unused-names)).
- Names are local to their module: other names cannot be imported, and different modules may use the same name.
- Classes, structs and enums of the same name in different modules are different types. Where a message would not tell them apart, it names their modules.

### Re-exports

- `export a, b as c from 'module'` exports names of another module as this module's own, under their aliases if they have them, in a line or in an indented block as an import's names.
  - The importers get the declarations themselves, so a type is the same through either module.
  - The names are not imported into this module, which imports them apart if it uses them.
  - It is an error to name a name the module does not export, to export a name twice, or for modules to export a name from each other.
- `export 'module'` exports no name.
- Both bring the module's extends, as an import does, and pass them on: an extend is also in effect in the modules that import one that exports from its module, by any export, and so on through modules that export from those.
- `export` of names or of a module is at the top level, and takes no `as name` of the module, except to [embed a file](#embedded-files).

## Packages

```lerta
dependencies:
  'geometry': '../geometry'
  'text': './vendor/text'
  'router': 'github.com/foo/router@2.1.0'
linked_files: ['native/glue.c']
c_flags: ['-Inative/include', '-DGLUE_THREADS=0']
targets:
  'macos':
    linked_files: ['native/audio.m']
    linker_flags: ['-framework,AVFoundation']
```

- **A package** is a directory that holds a manifest, `package.llit`, with the modules under it, but for a directory under it that holds a manifest of its own, which is another package. A module under no manifest is in no package.
- **The manifest** is a text of [llit](../internals/llit.md): its fields, written as those of a [bracketless block](syntax.md#bracketless-blocks), with literals as their values. An empty one only makes its directory a package.
  - `dependencies` maps an alias to a package: the path of its directory from the manifest's, starting with `./` or `../`, or its URL and version, `<URL>@<major>.<minor>.<patch>` (see [versions](#versions)).
  - `requires` lists packages by URL and version that no module imports from, whose versions the selection counts as those of `dependencies`: so a package that the package's dependencies depend on is taken at a version of its own choosing, `requires: ['github.com/foo/leaf@1.4.0']`, without an alias that no import uses.
  - An alias is written as a name is: of lower-case letters, digits and `_`, with no digit first.
  - `linked_files` and `linker_flags` are what [`build`](compiler.md#linked-files) takes after the source and by [`--linker-flag`](compiler.md#--linker-flag-flag), the files' paths from the manifest's directory. A build links them, a file that two packages give once, with every program that has a module in the package. Those of a package without `exports`, which only carries C files, are linked with every program that links a package that depends on it. A package with `exports` that the program has no module in is not linked, though another depends on it. So C functions that a package declares of another's C files are linked only if the program loads a module of that other package, or if that package has no `exports`.
    - Why: a package that gives one module for each of several others, as one for each database that it reads, depends on them all, and a program that imports one of its modules is not to link the C files of the others, as all of SQLite for a program that reads PostgreSQL.
  - `c_flags` are flags with which the package's own `.c` and `.m` files are compiled, as by clang, not those of other packages, as `-D` and `-I`; the path of `-I<path>`, written as one flag, is from the manifest's directory. The compiler's LLVM refuses flags that only a process of clang's compiler acts on, which build with [`--clang`](compiler.md#--clang): options of LLVM, given by `-mllvm` or by clang's driver for a flag such as `-moutline`; plugins; and flags with which the driver gives more than a compilation, as `-save-temps`.
  - `targets` maps the name of a system, `'linux'`, `'macos'` or `'windows'`, or of a [target](compiler.md#--target-target), as `'linux-amd64'`, to more of the fields above but `targets`, which add to the others for a build for it, those of both where both match. Without `--target`, they are matched against the host's, as they are by the commands that build nothing. A `macos-universal` build matches only `'macos'`.
  - A manifest is read when a module of its package is loaded, or when a build links the files of its package. A field that it does not have, and a dependency that is no package, are errors then, whether or not a module imports from it.
- **An alias** stands for `exports` in its package's directory:

  | Name | Module |
  |---|---|
  | `'geometry'` | `exports.lerta` |
  | `'geometry/<path>'` | `exports/<path>.lerta` |

  - A package may have either, or both. Nothing else of it can be imported from another package, and the path names no file outside `exports`, as by a `..`.
  - Why: most of a package is not for others, as its tests, its examples and how it is written, so what is for them is marked, rather than the rest.
  - A module there exports what the others declare by [re-exports](#re-exports), which give the declarations themselves.
  - An [embedded file](#embedded-files) is named so too: `import 'geometry/tables.bin' as TABLES: Binary` embeds `exports/tables.bin`. The alias alone names none.
- **An alias is known only in the package whose manifest declares it,** so a module imports only from the packages that the manifest of its own package names, not from those that they name.
  - Two aliases of one directory name one package, whose modules are loaded once.
  - Packages may name each other, as modules may [import each other](#cycles).
- **A relative path stays in the package:** it names no file of another package, nor of none, and a module in no package names no file of one.
- **An [extend](objects.md#scope) of a package** is in effect in another only if it is of a type that its own package declares.
- **What a package exports writes its return type,** on its literal or on its declaration, as `handle: Handler = (request) -> ...`: the functions that its modules export, the methods but private ones of the classes and structs that they export, and the methods of its extends of the types that they export. So do those of std, and std's extends of the builtin types.
  - It is decided by the module's own declarations, whether or not another package imports them.
  - Why: an `await` or a `yield` added to a body changes what the function gives, which another package sees only through its signature. [`fmt --fix`](fmt.md#exported-return-types) writes the type.
- A source given on standard input is in the package of the current directory, and an entry module given through a symbolic link in that of the file.

### Versions

- **A URL** is written without its scheme, as `github.com/foo/router`: a host with a dot, in lower case, then a path, of ASCII letters, digits and `._-~`, as a host's own name in Unicode is written in its ASCII form, `xn--...`. Its version is the tag `v<major>.<minor>.<patch>` of the git repository `https://<URL>`; git's `url.<base>.insteadOf` setting puts another place, as a mirror, a local directory or one reached by ssh, in place of it.
- **Versions of different majors are different packages,** which a program may hold together, as their types are different: a package is told by its URL and major.
  - 0 is a major like any other: 0.3 and 0.4 are versions of one package.
  - Why not as Cargo, where they are two: most packages start there, and two versions held together, where neither author meant to break the other, give two types of one name.
- **Selection** is Go's minimal version selection: the version a manifest writes is the least that its package needs, and of each package, a build takes the greatest version that a manifest it reaches from the entry module's package (for the language server, that of the first file whose package it reads) asks for, those of the versions not taken and those for every target included, so that neither the order they are read in nor the target matters.
  - Why: it needs no solver, and its result depends only on the manifests, not on what has been published since, so no file has to lock it.
- **A command that loads the program fetches,** as `build`, `run`, `test`, `fmt` and the `dump-` commands do, each version it reaches that the cache has not, with the `git` command, into `packages/<URL>@<version>` of the [cache](compiler.md#cache), which it then only reads; with all there, it uses no network.
- **`package.lock`**, beside the manifest of the entry module's package, records the hash of each tree reached, as git gives it, by `<URL>@<version>`, and has no effect on the selection. Such a command writes it with the trees that it reached, those it lacked added and those no longer reached removed; it is to be committed. Only the entry module's is read: a dependency's has no effect. A tree whose hash differs from the one recorded, as of a tag moved since, is an error. The first fetch is trusted. The [language server](compiler.md#lsp) neither checks nor writes it, so that opening a workspace changes no file.
- **A fetched package names others by version only,** as a path from its tree names what was not fetched with it. Its warnings are not shown, nor counted by `--werror`, as only its author can act on them.
- **Diagnostics and traces name a file of a fetched package** by its version and its path in the tree, `github.com/foo/router@2.1.0/src/tree.lerta`, not by its place in the cache; the [language server](compiler.md#lsp) shows the file itself.

| Error | Cause |
|---|---|
| `unknown module 'units'; a file is imported by a path that starts with ./ or ../` | The name starts with no alias, as `'names.txt'`, or the importing module is in no package. An embedded file's reads `a file is embedded by a path that starts with ./ or ../`. |
| `unknown package 'units'; package.llit names geometry, text` | The manifest of the importing module's package does not have the alias. |
| `'area' must write its return type, as its package exports it` | A function or a method that the package exports leaves out its return type. |
| `cannot find module 'geometry'` | The package has no `exports.lerta`, or no such file in `exports/`. |
| `'geometry/' has an empty name` | The name ends with `/`, or has two in a row. |
| `'geometry/../src/shapes' is outside the exports of its package` | The path after the alias leads out of `exports`, or an embedded file is named by the alias alone. |
| `'../other' is outside the package` | A relative path, or a path after an alias, names a file in no package. |
| `'./vendor/text/exports' is in another package` | It names a file of another package than its own, or than the one that the alias names. |
| `'./app/main' is in a package` | A module in no package names a file of one by a relative path. |
| `package.llit: 'Geo-metry' is not a name` | An alias of the manifest. |
| `package.llit: 'lib/text' is neither a path that starts with ./ or ../ nor <URL>@<version>` | A dependency written neither way. |
| `package.llit: '../shared' in requires is not <URL>@<version>` | An item of `requires`. |
| `...: write it without https://`, after either error above | A URL written with its scheme, `'https://github.com/foo/router@2.1.0'`. |
| `package.llit: '../text' is a path, by which a fetched package names no package` | A dependency by path of a fetched package. |
| `cannot fetch 'github.com/foo/router@2.1.0': <what git tells>` | git cannot fetch the tag, as one not published. |
| `package.llit: 'github.com/foo/router@2.1.0' has no package.llit` | The tree fetched is no package. |
| `package.lock: the tree of 'github.com/foo/router@2.1.0' is <hash>, not <hash>` | The tree fetched is not the one that `package.lock` records. |
| `package.llit: './text' is not a package: it has no package.llit` | A dependency's directory holds no manifest. |
| `package.llit: './' is the package itself` | A dependency on the manifest's own package, whose modules import each other by relative paths. |
| `package.llit: 'text' is named again under targets` | An alias of `targets` that the manifest, or another entry that matches the target, names too. |
| `package.llit: 'linux-sparc' in targets is neither a system nor a target` | A key of `targets`. |
| `package.llit: targets under targets 'linux'` | An entry of `targets` with `targets` of its own. |
| `package.llit: 'native/glue.c' is not a file` | A linked file that is not there, for a target that the entry of `targets` matches. |
| `package.llit: 'notes.txt' is not a file that clang links` | A linked file of none of the [kinds](compiler.md#linked-files). |
| `package.llit: '-I' is apart from its path` | A flag `-I` followed by its path as another flag of `c_flags`. |

- A build that fails to compile or to link while it links the files or flags of packages ends with a note that names them, as a header or a library that is missing tells that the machine lacks what a package needs.

- An error of the manifest's text, as a field that it does not have, is reported as [llit](../internals/llit.md) reports it, with its line and column.

## Top-level code and cycles

### Order

- A program runs the top-level code of its entry module from top to bottom; there is no `main`.
- Before it, that of every module it imports, directly or not, runs once, each after the modules it imports, except those that import it back.
- A module's top-level code that [awaits](functions.md#functions-that-await) is done only once it has stopped waiting.
- At the end of the program, the top-level values are released in the reverse order of their initialization, so that a `deinit` that runs then can still use those initialized before.
- Each is uninitialized again as it is released, so reading one already released, own or imported, throws an `InitError`. Some `const`s are never released (see [top-level values](functions.md#top-level-values)).

### Cycles

- Imports can be circular. The top-level code of a cycle of modules runs as that of one module would: that of its members one after another, in the order above. So in a cycle that the entry module enters at `a`, where `a` imports `b` and `b` imports `a`, `b` runs first.
- Within the cycle, the rules of one module's [top-level values](functions.md#top-level-values) carry over: functions can be used in any order, an inferred type is worked out where it is needed, and a value read through a function before it is initialized throws.
- The top-level code of a module cannot read a value of a module of its cycle that runs after it, as the value's type is not known yet. Nor can it call a function whose return type is inferred, or construct an object whose field type is inferred, that reads such a value.
- Functions whose return types are inferred cannot call each other across modules either: `'f' is recursive, so its return type must be written`.
- Type aliases cannot refer to each other in a cycle across modules, as within one.
- A cycle does not widen where an [extend](objects.md#extend) is in effect.
