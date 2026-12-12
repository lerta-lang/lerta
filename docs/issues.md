# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A test of cancelling a run fails now and then on macOS

*Flaky.* `of a program that ends by itself with code 0 as it is stopped is still a cancel` in `tests/process/process.test.lerta` failed on CI's macos-amd64 for e7f9387d, three times in one run with both builds, and passed on a rerun: the shell printed `ready` but not `term`, and the cancel ended only after `sleep 5`, as if the shell, between `echo ready` and `wait`, did not run its trap at once. To fix: find out how the shell handles a SIGTERM that comes before `wait`, and have the test cancel only once the shell waits.

## The compiler's LLVM aborts on IR that only Xcode's LLVM reads

A build without [`--clang`](reference/compiler.md#--clang) compiles a linked `.ll` file with the compiler's LLVM, and lld optimizes with it a linked `.o` or `.a` that holds LLVM bitcode, as `clang -flto -c` writes (the latter *unverified*). Xcode's clang writes attributes of Apple's own into them, which the upstream LLVM does not take: on arm64 Macs, `"probe-stack"="__chkstk_darwin"` aborts the compiler with `LLVM ERROR: Unsupported stack probing method` and exit status 134, rather than failing the build with a message that tells of `--clang`. To fix: have the library install LLVM's handler of fatal errors, which reports the error and fails the build, and add that the file may need `--clang`.

## A build may remove a linked object that another build is about to link

*Unverified.* `remove_other_objects` in `compiler/linked_cache.lerta` removes a linked file's objects of other contents once it keeps its own. A build that ran at the same time and found one of those in the cache, but has not linked it yet, fails to link: two builds of one C file, one started before and one after a header of it changed. To fix: remove only objects older than some age, or keep the one that a build found by linking a copy of it.

## The compiler's LLVM ignores some of clang's flags for linked files

`compile_file` in `shim/llvm.cpp` runs clang's compiler on the arguments that clang's driver gives it, but not as `cc1_main` does, so a flag that only `cc1_main` acts on does nothing: `c_flags: ['-mllvm', '-inline-threshold=1000']`, or `-Xclang -load`, builds as if it were not there, while a build by clang takes it. A flag with which the driver gives more than one job fails: `-save-temps` stops the build with `clang's driver gives a compilation other than into an object or IR`. To fix: refuse such flags with a message that names them, or have clang compile the files that a build gives them; `-mllvm` cannot be given to one file alone, as LLVM's options are the process's and files compile at once.

## Fetched packages whose URLs differ only in the case of their paths share a tree

`fetched_root` in `compiler/package.lerta` names a version's directory in the cache by its URL as written, whose host is in lower case but whose path is not. On a file system that ignores case, as macOS's and Windows's by default, `example.com/Lib@1.0.0` then finds the tree that `example.com/lib@1.0.0` fetched, and records its hash under its own name, though a host that tells paths by case may serve another repository there. To fix: record the URL in `<URL>@<version>.tree` and fetch again where it differs, or name the directory by a hash of the URL.

## A local file named as a file of a fetched package is taken for it

`fetched_files` in `compiler/source.lerta`, which the loader fills, maps how diagnostics name a file of a fetched package, `<URL>@<version>/<path>`, to the file, for the whole process. A file of the program reached by a relative path whose path from the entry module's directory is that same name, `example.com/x@1.0.0/m.lerta` beside a fetched `example.com/x@1.0.0`, is then named without that directory, and the language server, which keeps the map across programs, publishes its diagnostics on the fetched file. To fix: keep where a module's diagnostics point on the module, set by the loader, rather than in a map of the process.
