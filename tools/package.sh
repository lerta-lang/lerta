#!/bin/sh
# Builds the compiler for each target given, and packs it into
# build/release/lerta-<version>-<target>.tar.gz, or .zip for Windows, which the releases give (see
# CONTRIBUTING.md#releases): bin/lerta (bin/lerta.exe), and but for Windows, where the compiler's
# LLVM does not build yet, that LLVM and its runtime in lib/lerta, with which a build of a program
# needs no clang.
set -e
version=$(cat VERSION)
mkdir -p build/release

# Builds and runs a program with the compiler in the release's directory, on a PATH without clang,
# so that it goes through the compiler's LLVM: on macOS with xcrun alone, which finds the SDK.
check_without_clang() {
  release_dir=$(cd "$1" && pwd)
  check_dir=$(mktemp -d)
  mkdir "$check_dir/path"
  if [ "$(uname -s)" = Darwin ]; then ln -s /usr/bin/xcrun "$check_dir/path/xcrun"; fi
  printf "print 'hello'\n" > "$check_dir/hello.lerta"
  checked=0
  (
    cd "$check_dir"
    PATH="$check_dir/path" LERTA_CACHE_DIR="$check_dir/cache" "$release_dir/bin/lerta" build hello.lerta -O
    [ "$(./hello)" = hello ]
  ) || checked=$?
  rm -r "$check_dir"
  return "$checked"
}

for target in "$@"; do
  make TARGET="$target"
  dir=build/release/$target
  rm -rf "$dir"
  mkdir -p "$dir/bin"
  archive=build/release/lerta-$version-$target
  case $target in
    windows-*)
      cp "bin/lerta-$target.exe" "$dir/bin/lerta.exe"
      # Git Bash has no zip, but every Windows has PowerShell.
      powershell -NoProfile -Command \
        "Compress-Archive -Force -Path '$dir/bin' -DestinationPath '$archive.zip'"
      ;;
    *)
      cp "bin/lerta-$target" "$dir/bin/lerta"
      make shim TARGET="$target"
      cp -R "$(make -s shim-root TARGET="$target")/lib" "$dir/lib"
      # Only what the compiler reads: not make's mark, nor what Finder leaves.
      rm "$dir/lib/lerta/runtime/built"
      find "$dir/lib" -name .DS_Store -exec rm {} +
      check_without_clang "$dir"
      # Without it, macOS's tar adds the files' extended attributes as files of their own.
      COPYFILE_DISABLE=1 tar -czf "$archive.tar.gz" -C "$dir" bin lib
      ;;
  esac
  rm -rf "$dir"
done
