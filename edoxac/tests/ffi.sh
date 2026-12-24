#!/bin/sh
# C FFI test: compiles and runs tests/ffi.edoxa linked against tests/ffi_ext.c and -lm.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
EDOXAC="$ROOT/build/edoxac"
OUT="$ROOT/build/tests/ffi_bin"
mkdir -p "$ROOT/build/tests"
"$EDOXAC" --link "$ROOT/tests/ffi_ext.c" -lm "$ROOT/tests/ffi.edoxa" -o "$OUT"
GOT=$("$OUT")
WANT="hypot=5 triple_add=35"
if [ "$GOT" = "$WANT" ]; then
  echo "ok    ffi ($GOT)"
else
  echo "FAIL  ffi: got '$GOT', want '$WANT'"
  exit 1
fi
