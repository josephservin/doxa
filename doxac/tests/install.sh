#!/bin/sh
# Test of make install: the installed toolchain must use its own files and must
# work after it has been moved, also to a path with spaces.
# Usage: tests/install.sh
cd "$(dirname "$0")/.." || exit 2
OUT=$PWD/build/tests/install
rm -rf "$OUT"; mkdir -p "$OUT/work"
bad() { echo "install: FAILED: $1"; exit 1; }
make -s install PREFIX="$OUT/first" > "$OUT/log" 2>&1 || { cat "$OUT/log"; bad "make install"; }
mv "$OUT/first" "$OUT/moved here"
T="$OUT/moved here"
# a module that only the installed library has
printf 'module only_here.\ntype mark  string -> o.\nmark "installed library".\n' > "$T/share/doxa/lib/only_here.doxa"
cat > "$OUT/work/try.doxa" <<'P'
module try.
accumulate lists.
accumulate only_here.
main :- append [1] [2] L, print L, nl, mark M, print M, nl.
P
cd "$OUT/work" || exit 2
PATH="$T/bin:$PATH"
want='[1, 2]
installed library'
[ "$(doxac try.doxa --run 2>&1)" = "$want" ] || bad "doxac"
ln -s "$T/bin/doxac" link
[ "$(./link try.doxa --run 2>&1)" = "$want" ] || bad "doxac through a link"
doxac -g try.doxa -o try || bad "doxac -g"
./try --trace=mark/1 2>&1 | grep -q 'exit mark "installed library"' || bad "the tracer"
if command -v "${LLDB:-lldb}" > /dev/null; then
  echo 'doxa help' | doxa-lldb ./try 2>&1 | grep -q 'doxa step' || bad "doxa-lldb"
fi
mv "$T/lib/libdoxart.a" "$T/lib/away" # it must not find another one
doxac try.doxa 2>&1 | grep -q 'libdoxart.a is missing' || bad "a runtime from elsewhere was used"
echo "install: ok"
