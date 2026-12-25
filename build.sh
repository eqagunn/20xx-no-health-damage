#!/bin/sh
set -eu
cd "$(dirname "$0")"
name=20XXNoHealthDamage
mkdir -p build
obj=$(mktemp)
trap 'rm -f "$obj"' EXIT
${WINDRES:-i686-w64-mingw32-windres} --preprocessor="${CC:-i686-w64-mingw32-gcc}" --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED "$name.rc" -O coff -o "$obj"
${CC:-i686-w64-mingw32-gcc} -std=c11 -Os -Wall -Wextra -Werror -fno-builtin -nostdlib -shared -s \
  -Wl,--entry,_DllMain@12,--exclude-all-symbols,--dynamicbase,--nxcompat,--no-insert-timestamp \
  -o "build/$name.asi" "$name.c" "$obj" -lkernel32
cp "$name.ini" LICENSE build/
cp readme-release.htm build/readme.htm
