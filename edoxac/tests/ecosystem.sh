#!/bin/sh
# Ecosystem library smoke tests: regex, crypto, zlib (C FFI), sqlite (C FFI), edoxa fmt, edoxa doc.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
EDOXAC="$ROOT/build/edoxac"
EDOXA="$ROOT/build/edoxa"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

# 1. regex
"$EDOXAC" "$ROOT/tests/regex_test.edoxa" -o "$TMP/regex_t"
"$TMP/regex_t" > "$TMP/regex.out"
diff -u "$ROOT/tests/expected/regex_test.out" "$TMP/regex.out"
echo "ok    regex"

# 2. crypto
"$EDOXAC" "$ROOT/tests/crypto_test.edoxa" -o "$TMP/crypto_t"
"$TMP/crypto_t" > "$TMP/crypto.out"
diff -u "$ROOT/tests/expected/crypto_test.out" "$TMP/crypto.out"
echo "ok    crypto"

# 3. zlib (via C FFI)
"$EDOXAC" --link "$ROOT/lib/zlib_ext.c" -lz "$ROOT/tests/zlib_test.edoxa" -o "$TMP/zlib_t"
"$TMP/zlib_t"

# 4. sqlite (via C FFI)
"$EDOXAC" --link "$ROOT/lib/sqlite_ext.c" -lsqlite3 "$ROOT/tests/sqlite_test.edoxa" -o "$TMP/sqlite_t"
"$TMP/sqlite_t"

# 5. edoxa fmt & doc
(
  cd "$TMP"
  "$EDOXA" new demo >/dev/null
  printf 'module demo.   \n\n\n\n-- greet: says hi\ntype main o.\nmain :- print "hi\\n".   \n' > demo/src/demo.edoxa
  cd demo
  ! "$EDOXA" lint >/dev/null 2>&1
  "$EDOXA" fmt >/dev/null
  ! grep -q '   $' src/demo.edoxa
  "$EDOXA" lint >/dev/null
  "$EDOXA" doc >/dev/null
  grep -q "greet: says hi" docs/api.md
  echo "ok    edoxa fmt, lint & doc"
)
