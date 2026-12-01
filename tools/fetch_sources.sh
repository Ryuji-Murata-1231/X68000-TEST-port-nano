#!/usr/bin/env bash
set -euo pipefail
root=${1:-/e/X68_DEV}
mkdir -p "$root/sources/nano" "$root/sources/newlib-nano-posix" "$root/sources/run68x-nano"
cd "$root/sources/nano"
curl --fail --location --connect-timeout 15 --max-time 120 https://nano-editor.org/dist/latest/nano-9.3.tar.xz -o nano-9.3.tar.xz
echo 'a9affc52c9596ee0682bcdd4ceb3c0b235eb221d83d733dfd9b0dff45897cb0d  nano-9.3.tar.xz' | sha256sum -c -
tar -xf nano-9.3.tar.xz
revision=1b7c72fdcc4bde7520407d2d3364146f04fb8312
cd "$root/sources/newlib-nano-posix"
for file in regcomp.c regexec.c regerror.c regfree.c collate.h utils.h regex2.h cname.h cclass.h engine.c glob.c; do
    curl --fail --location --connect-timeout 15 --max-time 60 "https://raw.githubusercontent.com/mirror/newlib-cygwin/$revision/newlib/libc/posix/$file" -o "$file"
done
cd "$root/sources"
curl --fail --location --connect-timeout 15 --max-time 120 https://github.com/kg68k/run68x/archive/fc28826dd795b1f0a3241f0b03fe2353e12e7233.tar.gz -o run68x-nano-pinned.tar.gz
tar -xf run68x-nano-pinned.tar.gz --strip-components=1 -C run68x-nano
