#!/bin/sh
# Builds the compiler for each target given, and packs it into
# build/release/lerta-<version>-<target>.tar.gz, or .zip for Windows, which the releases give (see
# CONTRIBUTING.md#releases): bin/lerta (bin/lerta.exe), and the compiler's LLVM and what it links
# with in lib/lerta, with which a build of a program needs no clang.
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
  case $target in windows-*) exe=.exe ;; *) exe= ;; esac
  cp "bin/lerta-$target$exe" "$dir/bin/lerta$exe"
  make shim TARGET="$target"
  cp -R "$(make -s shim-root TARGET="$target")/lib" "$dir/lib"
  # Only what the compiler reads: not make's marks, nor what Finder leaves.
  find "$dir/lib" \( -name built -o -name .DS_Store \) -exec rm {} +
  check_without_clang "$dir"
  archive=build/release/lerta-$version-$target
  case $target in
    windows-*)
      # Git Bash has no zip, but every Windows has PowerShell.
      powershell -NoProfile -Command \
        "Compress-Archive -Force -Path '$dir/*' -DestinationPath '$archive.zip'"
      ;;
    *)
      # Without it, macOS's tar adds the files' extended attributes as files of their own.
      COPYFILE_DISABLE=1 tar -czf "$archive.tar.gz" -C "$dir" bin lib
      ;;
  esac
  rm -rf "$dir"
done
