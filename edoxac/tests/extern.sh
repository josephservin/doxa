#!/bin/sh
# Extern blocks: programs that call C, C++ and SQLite without a wrapper in C, and
# mistakes that must be reported at the declaration in the .edoxa file.
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT" || exit 2
EDOXAC="$ROOT/build/edoxac"
OUT="$ROOT/build/tests/extern"
mkdir -p "$OUT"
rm -f "$OUT"/*.log
ok() { echo "ok    $1"; }
bad() { echo "FAIL  $1"; }
run() { # name options-of-edoxac... -- options-of-the-program...
  n=$1; shift; copts=
  while [ $# -gt 0 ] && [ "$1" != -- ]; do copts="$copts $1"; shift; done
  [ $# -gt 0 ] && shift
  if $EDOXAC $copts "tests/extern/$n.edoxa" -o "$OUT/$n" > "$OUT/$n.out" 2>&1; then
    "$OUT/$n" "$@" >> "$OUT/$n.out" 2>&1
  fi
  if diff -u "tests/expected/extern_$n.out" "$OUT/$n.out"; then ok "$n$copts $*"; else bad "$n$copts $*"; fi
}
wrong() { # name line text
  if $EDOXAC "tests/extern/errors/$1.edoxa" -o "$OUT/$1" > "$OUT/$1.err" 2>&1; then
    bad "errors/$1: accepted"
  elif grep -q "$1.edoxa:$2:" "$OUT/$1.err" && grep -q -- "$3" "$OUT/$1.err"; then
    ok "errors/$1"
  else
    bad "errors/$1"; cat "$OUT/$1.err"
  fi
}
# Every program, and the mistakes in three groups, at the same time; a log for each
for n in c cpp sqlite more owned used sqlite_free; do
  {
    run $n
    run $n -g
    run $n -- --gc-stress --quantum 50 --workers 4
    run $n -- --gc-full --workers 8
  } > "$OUT/$n.log" 2>&1 &
done
{
  wrong wrong_result 4 "declared string in Edoxa"
  wrong wrong_args 4 "labs"
  wrong placeholder 4 "names an argument that does not exist"
  wrong not_closed 3 "has no '}'"
  wrong format 4 "format"
  wrong free_value 4 "only a kind that is a pointer"
} > "$OUT/errors0.log" 2>&1 &
{
  wrong status 4 "must\|needs C code that returns void or bool"
  wrong lossy 4 "float-conversion"
  wrong unused_arg 4 "does not use \$2"
  wrong handles 9 "has type div but is expected to have type file"
  wrong callback_args 6 "another number of arguments"
  wrong free_mode 5 "mode free is for a kind"
} > "$OUT/errors1.log" 2>&1 &
{
  wrong missing 4 "no_such_function"
  wrong list_arg 4 "has no C type"
  wrong no_ctype 4 "needs its C type"
  wrong variadic 4 "\.\.\.\|variadic"
  wrong callback_type 6 "declared string in Edoxa"
} > "$OUT/errors2.log" 2>&1 &
wait
{ [ -z "$(find "$OUT" -name '*.extern.*')" ] && ok "no files left behind" || bad "files left behind"; } > "$OUT/files.log"
cat "$OUT"/*.log
pass=$(cat "$OUT"/*.log | grep -c '^ok '); fail=$(cat "$OUT"/*.log | grep -c '^FAIL ')
echo "$pass passed, $fail failed"
[ $fail = 0 ]
