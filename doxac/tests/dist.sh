#!/bin/sh
# Test of a package (make dist): unpacked elsewhere, doxac must not need LLVM,
# Homebrew or the source directory, and must link programs with the c++ of the
# system.
# Usage: tests/dist.sh build/doxa-<version>-<system>-<processor>.tar.gz
cd "$(dirname "$0")/.." || exit 2
PKG=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
[ -f "$PKG" ] || { echo "dist: no package $1"; exit 2; }
OUT=$PWD/build/tests/dist
mkdir -p "$OUT/unpacked here" "$OUT/work"
bad() { echo "dist: FAILED: $1"; exit 1; }
tar xzf "$PKG" -C "$OUT/unpacked here" || bad "unpacking"
T=$(echo "$OUT/unpacked here"/doxa-*)
[ -x "$T/bin/doxac" ] || bad "no bin/doxac in the package"

# what doxac is linked with
if [ "$(uname)" = Darwin ]; then
  otool -L "$T/bin/doxac" | tail -n +2 | grep -v -E '^[[:space:]]*/usr/lib/|^[[:space:]]*/System/' && bad "doxac needs the libraries above"
  minos=$(otool -l "$T/bin/doxac" | awk '/minos/ { print $2; exit }')
  echo "dist: doxac runs on macOS $minos and later"
  SYSTEM_CXX=/usr/bin/c++ # the one of the Command Line Tools, which finds the SDK
else
  ldd "$T/bin/doxac" | grep -i -E 'llvm|zstd|xml|conda|/opt/' && bad "doxac needs the libraries above"
  SYSTEM_CXX=$(command -v c++ || command -v g++ || command -v clang++)
fi

cat > "$OUT/work/try.doxa" <<'P'
module try.
accumulate lists.
type twice  int -> int -> o.
twice X Y :- Y is X * 2.
main :- append [1] [2] L, print L, nl, map twice [1, 2, 3] M, print M, nl.
P
want='[1, 2]
[2, 4, 6]'
cd "$OUT/work" || exit 2
# only the package's doxac, and the system's linker
PATH="$T/bin:/usr/bin:/bin"
export DOXA_CXX="$SYSTEM_CXX"
[ "$(uname)" = Darwin ] && export DOXA_DSYMUTIL=/usr/bin/dsymutil
[ "$(doxac try.doxa --run 2>&1)" = "$want" ] || bad "doxac try.doxa --run with $DOXA_CXX"
doxac try.doxa -o try 2>&1 && [ "$(./try)" = "$want" ] || bad "an executable"
if [ "$(uname)" = Darwin ]; then
  pminos=$(otool -l try | awk '/minos/ { print $2; exit }')
  [ "$pminos" = "$minos" ] || bad "the program needs macOS $pminos, doxac $minos"
fi
doxac -g try.doxa -o try-g 2>&1 || bad "doxac -g"
./try-g --trace=twice 2>&1 | grep -q 'exit *twice 3 6' || bad "the tracer"
./try-g --profile 2>&1 | grep -q 'twice/2' || bad "the profiler"
echo "dist: ok ($(basename "$PKG"))"
