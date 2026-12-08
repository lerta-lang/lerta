# Issues

Known defects. Each says where it is, how to see it and how to fix it. An issue marked *unverified* was found by reading the code and has not been reproduced.

## A release's compiler for macOS needs the macOS of the runner that built it

`bin/lerta` and `lib/lerta/liblerta_llvm.dylib` of a release for macOS are built with no deployment target, so they take the macOS of the CI runner, 15 on `macos-15`: `otool -l bin/lerta` shows `minos` of that version, and an older macOS does not run them. Programs that the compiler builds are not affected, as their link takes the macOS they are built on. To fix: build both for the oldest macOS supported, 11.0 as the runtime that the shim links with, with `MACOSX_DEPLOYMENT_TARGET` in the release's build.
