#!/bin/sh
# Builds a fuzzer of tools/fuzz/ with the sanitizers, and runs it once for each seed, at once, in
# the current directory (see CONTRIBUTING.md#sanitizers-and-fuzzing). Exits with 1 if any run fails.
#   tools/fuzz/run.sh <json|http|text> <inputs> <seed>...
set -eu
[ $# -ge 3 ] || { echo "usage: $0 <json|http|text> <inputs> <seed>..." >&2; exit 2; }
name=$1
inputs=$2
shift 2
# Each run's files are named by its seed.
[ "$(printf '%s\n' "$@" | sort -u | wc -l)" -eq $# ] || { echo "the seeds must differ" >&2; exit 2; }
root=$(cd "$(dirname "$0")/../.." && pwd)
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT

LERTA_SANITIZE=1 "$root/bin/lerta" build -O "$root/tools/fuzz/$name.lerta" -o "$dir/$name"

# The runtime handles SIGSEGV itself, to tell a stack overflow; leaks are the memory checks' to find.
export ASAN_OPTIONS=allow_user_segv_handler=1:detect_leaks=0:allocator_may_return_null=1
export UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1
for seed in "$@"; do
  "$dir/$name" "$seed" "$inputs" > "$dir/$seed.out" 2>&1 && echo ok > "$dir/$seed.status" &
done
wait
failed=0
for seed in "$@"; do
  if [ -f "$dir/$seed.status" ]; then
    echo "seed $seed: $(tail -n 1 "$dir/$seed.out")"
  else
    failed=1
    echo "seed $seed failed:"
    cat "$dir/$seed.out"
  fi
done
exit $failed
