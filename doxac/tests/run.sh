#!/bin/sh
# Test suite of the Doxa compiler (doxac): compile and run every program in tests/ and
# compare its output with tests/expected/<name>.out; compile (and, for
# run-time errors, run) every program in tests/errors/ and compare the
# diagnostics with tests/expected/<name>.err.
# Usage: tests/run.sh [--update]
cd "$(dirname "$0")/.." || exit 2
KC=build/doxac
OUT=build/tests
mkdir -p "$OUT"
pass=0; fail=0
check() { # name actual expected
  if [ "$UPDATE" = 1 ]; then cp "$2" "$3"; fi
  if diff -u "$3" "$2" > "$OUT/$1.diff" 2>&1; then
    pass=$((pass + 1)); echo "ok    $1"
  else
    fail=$((fail + 1)); echo "FAIL  $1"; cat "$OUT/$1.diff"
  fi
}
[ "$1" = "--update" ] && UPDATE=1
for f in tests/*.k tests/*.doxa examples/*.k examples/*.doxa; do
  [ -e "$f" ] || continue
  n=$(basename "$f"); n=${n%.k}; n=${n%.doxa}
  if $KC "$f" -o "$OUT/$n" > "$OUT/$n.out" 2>&1; then
    "$OUT/$n" > "$OUT/$n.out" 2>&1
  fi
  check "$n" "$OUT/$n.out" "tests/expected/$n.out"
done
for f in tests/errors/*.k tests/errors/*.doxa; do
  [ -e "$f" ] || continue
  n=$(basename "$f"); n=${n%.k}; n=${n%.doxa}
  if $KC "$f" -o "$OUT/$n" > "$OUT/$n.err" 2>&1; then
    "$OUT/$n" > "$OUT/$n.err" 2>&1
    echo "exit status $?" >> "$OUT/$n.err"
  fi
  sed -e "s|^.*/tests/errors/||" -e "s|^tests/errors/||" "$OUT/$n.err" > "$OUT/$n.err2"
  check "$n" "$OUT/$n.err2" "tests/expected/$n.err"
done
echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
