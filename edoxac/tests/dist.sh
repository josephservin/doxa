#!/bin/sh
# Test of a package (make dist): unpacked elsewhere, edoxac must not need LLVM,
# Homebrew or the source directory, and must link programs with the c++ of the
# system.
# Usage: tests/dist.sh build/edoxa-<version>-<system>-<processor>.tar.gz
cd "$(dirname "$0")/.." || exit 2
PKG=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
[ -f "$PKG" ] || { echo "dist: no package $1"; exit 2; }
OUT=$PWD/build/tests/dist
mkdir -p "$OUT/unpacked here" "$OUT/work"
bad() { echo "dist: FAILED: $1"; exit 1; }
tar xzf "$PKG" -C "$OUT/unpacked here" || bad "unpacking"
T=$(echo "$OUT/unpacked here"/edoxa-*)
[ -x "$T/bin/edoxac" ] || bad "no bin/edoxac in the package"

# what edoxac is linked with
if [ "$(uname)" = Darwin ]; then
  otool -L "$T/bin/edoxac" | tail -n +2 | grep -v -E '^[[:space:]]*/usr/lib/|^[[:space:]]*/System/' && bad "edoxac needs the libraries above"
  minos=$(otool -l "$T/bin/edoxac" | awk '/minos/ { print $2; exit }')
  echo "dist: edoxac runs on macOS $minos and later"
  SYSTEM_CXX=/usr/bin/c++ # the one of the Command Line Tools, which finds the SDK
else
  ldd "$T/bin/edoxac" | grep -i -E 'llvm|zstd|xml|conda|/opt/' && bad "edoxac needs the libraries above"
  SYSTEM_CXX=$(command -v c++ || command -v g++ || command -v clang++)
fi

cat > "$OUT/work/try.edoxa" <<'P'
module try.
accumulate lists.
type twice  int -> int -> o.
twice X Y :- Y is X * 2.
main :- append [1] [2] L, print L, nl, map twice [1, 2, 3] M, print M, nl.
P
want='[1, 2]
[2, 4, 6]'
cd "$OUT/work" || exit 2
# only the package's edoxac, and the system's linker
PATH="$T/bin:/usr/bin:/bin"
export EDOXA_CXX="$SYSTEM_CXX"
[ "$(uname)" = Darwin ] && export EDOXA_DSYMUTIL=/usr/bin/dsymutil
[ "$(edoxac try.edoxa --run 2>&1)" = "$want" ] || bad "edoxac try.edoxa --run with $EDOXA_CXX"
edoxac try.edoxa -o try 2>&1 && [ "$(./try)" = "$want" ] || bad "an executable"
if [ "$(uname)" = Darwin ]; then
  pminos=$(otool -l try | awk '/minos/ { print $2; exit }')
  [ "$pminos" = "$minos" ] || bad "the program needs macOS $pminos, edoxac $minos"
fi
edoxac -g try.edoxa -o try-g 2>&1 || bad "edoxac -g"
./try-g --trace=twice 2>&1 | grep -q 'exit *twice 3 6' || bad "the tracer"
./try-g --profile 2>&1 | grep -q 'twice/2' || bad "the profiler"
echo "dist: ok ($(basename "$PKG"))"
