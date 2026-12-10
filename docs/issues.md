# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A release's compiler for macOS needs the macOS of the runner that built it

`bin/lerta` and `lib/lerta/liblerta_llvm.dylib` of a release for macOS are built with no deployment target, so they take the macOS of the CI runner, 15 on `macos-15`: `otool -l bin/lerta` shows `minos` of that version, and an older macOS does not run them. Programs that the compiler builds are not affected, as their link takes the macOS they are built on. To fix: build both for the oldest macOS supported, 11.0 as the runtime that the shim links with, with `MACOSX_DEPLOYMENT_TARGET` in the release's build.

## A build may remove a linked object that another build is about to link

*Unverified.* `remove_other_objects` in `compiler/linked_cache.lerta` removes a linked file's objects of other contents once it keeps its own. A build that ran at the same time and found one of those in the cache, but has not linked it yet, fails to link: two builds of one C file, one started before and one after a header of it changed. To fix: remove only objects older than some age, or keep the one that a build found by linking a copy of it.

## The compiler's LLVM ignores some of clang's flags for linked files

`compile_file` in `shim/llvm.cpp` runs clang's compiler on the arguments that clang's driver gives it, but not as `cc1_main` does, so a flag that only `cc1_main` acts on does nothing: `c_flags: ['-mllvm', '-inline-threshold=1000']`, or `-Xclang -load`, builds as if it were not there, while a build by clang takes it. A flag with which the driver gives more than one job fails: `-save-temps` stops the build with `clang's driver gives a compilation other than into an object`. To fix: refuse such flags with a message that names them, or have clang compile the files that a build gives them; `-mllvm` cannot be given to one file alone, as LLVM's options are the process's and files compile at once.

## Fetched packages whose URLs differ only in the case of their paths share a tree

`fetched_root` in `compiler/package.lerta` names a version's directory in the cache by its URL as written, whose host is in lower case but whose path is not. On a file system that ignores case, as macOS's and Windows's by default, `example.com/Lib@1.0.0` then finds the tree that `example.com/lib@1.0.0` fetched, and records its hash under its own name, though a host that tells paths by case may serve another repository there. To fix: record the URL in `<URL>@<version>.tree` and fetch again where it differs, or name the directory by a hash of the URL.
