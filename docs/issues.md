# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## The compiler's LLVM links bitcode objects that only Xcode's LLVM reads

*Unverified.* A build without `.ll` files links with the compiler's LLVM even when a linked `.o` or `.a` holds LLVM bitcode, as `clang -flto -c` writes, which lld optimizes with the compiler's LLVM. Xcode's clang writes attributes of Apple's own into it, which the upstream LLVM does not take: on arm64 Macs, `"probe-stack"="__chkstk_darwin"` stops the link with `LLVM ERROR: Unsupported stack probing method`, as a `.ll` file did before such builds went to clang. To fix: have clang build when a linked object or an archive's member starts with bitcode's magic.

## lerta run of a standard module fails on Windows

`program_name` in `compiler/build.lerta` names the executable of `lerta run std:math` after the source as given, `std:math.exe` in the temporary directory, which Windows does not take: lld fails with `failed to write output '<dir>/executable/std:math.exe': Invalid argument`. `lerta build std:math -o <path>` builds. To fix: name it after the module's short name, `math`.

## A build may remove a linked object that another build is about to link

*Unverified.* `remove_other_objects` in `compiler/linked_cache.lerta` removes a linked file's objects of other contents once it keeps its own. A build that ran at the same time and found one of those in the cache, but has not linked it yet, fails to link: two builds of one C file, one started before and one after a header of it changed. To fix: remove only objects older than some age, or keep the one that a build found by linking a copy of it.

## The compiler's LLVM ignores some of clang's flags for linked files

`compile_file` in `shim/llvm.cpp` runs clang's compiler on the arguments that clang's driver gives it, but not as `cc1_main` does, so a flag that only `cc1_main` acts on does nothing: `c_flags: ['-mllvm', '-inline-threshold=1000']`, or `-Xclang -load`, builds as if it were not there, while a build by clang takes it. A flag with which the driver gives more than one job fails: `-save-temps` stops the build with `clang's driver gives a compilation other than into an object or IR`. To fix: refuse such flags with a message that names them, or have clang compile the files that a build gives them; `-mllvm` cannot be given to one file alone, as LLVM's options are the process's and files compile at once.

## Fetched packages whose URLs differ only in the case of their paths share a tree

`fetched_root` in `compiler/package.lerta` names a version's directory in the cache by its URL as written, whose host is in lower case but whose path is not. On a file system that ignores case, as macOS's and Windows's by default, `example.com/Lib@1.0.0` then finds the tree that `example.com/lib@1.0.0` fetched, and records its hash under its own name, though a host that tells paths by case may serve another repository there. To fix: record the URL in `<URL>@<version>.tree` and fetch again where it differs, or name the directory by a hash of the URL.

## A local file named as a file of a fetched package is taken for it

`fetched_files` in `compiler/source.lerta`, which the loader fills, maps how diagnostics name a file of a fetched package, `<URL>@<version>/<path>`, to the file, for the whole process. A file of the program reached by a relative path whose path from the entry module's directory is that same name, `example.com/x@1.0.0/m.lerta` beside a fetched `example.com/x@1.0.0`, is then named without that directory, and the language server, which keeps the map across programs, publishes its diagnostics on the fetched file. To fix: keep where a module's diagnostics point on the module, set by the loader, rather than in a map of the process.
