#!/bin/sh
# The earthquake of Shams, De Vos, Padget & Vasconcelos (2017), with a team of
# agents, solved in Doxa.
#
#   ./run.sh            build earthquake.doxa with doxac, run it, and check
#                       1. its output against expected/earthquake.out;
#                       2. that every comparison with the paper is "ok";
#                       3. that the output is the same however the processes
#                          are scheduled (8 workers, short quanta)
#                       4. that the trace for the headquarters (hq/) is the same
#                          under both schedules
#   ./run.sh --update   rewrite expected/earthquake.out
set -u
cd "$(dirname "$0")" || exit 2
DOXAC=../../doxac/build/doxac
OUT=build
mkdir -p "$OUT"
pass=0; fail=0
check() { # name expected actual
  if diff -u "$2" "$3" > "$OUT/$1.diff"; then
    pass=$((pass + 1)); echo "ok    $1"
  else
    fail=$((fail + 1)); echo "FAIL  $1"; cat "$OUT/$1.diff"
  fi
}

if [ ! -x "$DOXAC" ]; then echo "building the compiler..."; make -C ../../doxac || exit 2; fi

"$DOXAC" earthquake.doxa -o "$OUT/earthquake" || exit 1
"$OUT/earthquake" > "$OUT/earthquake.out" 2>&1
[ "${1:-}" = "--update" ] && cp "$OUT/earthquake.out" expected/earthquake.out
check earthquake expected/earthquake.out "$OUT/earthquake.out"

# Every line compared with the paper says "ok"
grep -n "DIFFERS" "$OUT/earthquake.out" > "$OUT/differs.out"
: > "$OUT/none.out"
check paper "$OUT/none.out" "$OUT/differs.out"

# The same output under other schedules
"$OUT/earthquake" --workers 8 --quantum 50 > "$OUT/earthquake-schedule.out" 2>&1
check schedule expected/earthquake.out "$OUT/earthquake-schedule.out"

# The trace for the headquarters, under both schedules
EARTHQUAKE_TRACE="$OUT/trace.jsonl" "$OUT/earthquake" > /dev/null 2>&1
EARTHQUAKE_TRACE="$OUT/trace-schedule.jsonl" "$OUT/earthquake" --workers 8 --quantum 50 > /dev/null 2>&1
check trace "$OUT/trace.jsonl" "$OUT/trace-schedule.jsonl"

echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
