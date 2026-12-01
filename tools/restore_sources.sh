#!/usr/bin/env bash
set -euo pipefail
project=$(cd "$(dirname "$0")/.." && pwd)
root=${1:-/e/X68_DEV}
mkdir -p "$root/sources/nano" "$root/sources/newlib-nano-posix" "$root/sources/run68x-nano"
tar -xf "$project/vendor/nano-9.3.tar.xz" -C "$root/sources/nano"
cp "$project"/vendor/newlib-nano-posix/*.[ch] "$root/sources/newlib-nano-posix/"
tar -xf "$project/vendor/run68x-nano.tar.gz" -C "$root/sources/run68x-nano"
