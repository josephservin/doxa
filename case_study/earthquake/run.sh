#!/bin/sh
# The earthquake of Shams, De Vos, Padget & Vasconcelos (2017), with a team of
# agents, solved in Edoxa.
#
#   ./run.sh            build earthquake.edoxa with edoxac, run it, and check
#                       1. its output against expected/earthquake.out;
#                       2. that every comparison with the paper is "ok";
#                       3. that the output is the same however the processes
#                          are scheduled (8 workers, short quanta)
#                       4. that the trace for the headquarters (hq/) is the same
#                          under both schedules
#                       5. the scenario on the data of 2017 (puebla2017.edoxa),
#                          and that data which do not agree are refused
#                       6. headquarters and teams as agents (field2017.edoxa),
#                          under both schedules; and that to be told at once is
#                          never worse than to find out, whatever closes, also
#                          when a team on the road has to turn back
#                       7. news that may be false (rumour2017.edoxa), under both
#                          schedules; and that what headquarters foresee is what
#                          happens, and to weigh a rumour never worse, on average,
#                          than to believe or to ignore it
#   ./run.sh --update   rewrite the files of expected/
set -u
cd "$(dirname "$0")" || exit 2
EDOXAC=../../edoxac/build/edoxac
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

if [ ! -x "$EDOXAC" ]; then echo "building the compiler..."; make -C ../../edoxac || exit 2; fi

"$EDOXAC" earthquake.edoxa -o "$OUT/earthquake" || exit 1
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

# The earthquake of 19 September 2017: the scenario read from data/
"$EDOXAC" puebla2017.edoxa -o "$OUT/puebla2017" || exit 1
"$OUT/puebla2017" data > "$OUT/puebla2017.out" 2>&1
[ "${1:-}" = "--update" ] && cp "$OUT/puebla2017.out" expected/puebla2017.out
check puebla2017 expected/puebla2017.out "$OUT/puebla2017.out"

# ... and refused when the files do not agree, or a number is not a number
mkdir -p "$OUT/bad"
cp data/*.csv "$OUT/bad/"
grep -v '^atzala' data/towns.csv > "$OUT/bad/towns.csv"
{ "$OUT/puebla2017" "$OUT/bad"; echo "exit $?"
  sed 's/,18867,/,many,/' data/towns.csv > "$OUT/bad/towns.csv"
  "$OUT/puebla2017" "$OUT/bad"; echo "exit $?"; } > "$OUT/refused.out" 2>&1
[ "${1:-}" = "--update" ] && cp "$OUT/refused.out" expected/refused.out
check refused expected/refused.out "$OUT/refused.out"

# News that may be false: the case of the program, and others for the numbers only
# (started now, looked at below)
"$EDOXAC" rumour2017.edoxa -o "$OUT/rumour2017" || exit 1
"$OUT/rumour2017" data > "$OUT/rumour2017.out" 2>&1 &
"$OUT/rumour2017" data --workers 8 --quantum 50 > "$OUT/rumour2017-schedule.out" 2>&1 &
i=0
for what in "0 jojutla-cholula 60" "30 IZUCAR 60" "150 ZACATEPEC 35" "390 IZUCAR 70"; do
  i=$((i + 1))
  "$OUT/rumour2017" data $what > "$OUT/rumour2017-$i.out" 2>&1 &
done

# Headquarters and teams as agents: the case of the program, and one in which only the
# radio saves a town
"$EDOXAC" field2017.edoxa -o "$OUT/field2017" || exit 1
"$OUT/field2017" data > "$OUT/field2017-a.out" 2>&1 &
"$OUT/field2017" data 60 jojutla-atzala,jojutla-cholula > "$OUT/field2017-b.out" 2>&1 &
# (and one in which a road closes while a team is on it)
"$OUT/field2017" data 325 jojutla-cholula > "$OUT/field2017-c.out" 2>&1 &
"$OUT/field2017" data --workers 8 --quantum 50 > "$OUT/field2017-schedule.out" 2>&1 &
i=0
for what in "0 jojutla-atzala" "0 ZACATEPEC,IXTLA" "180 IZUCAR" "310 jojutla-cholula" "0 jojutla-atzala,atzala-cholula" "305 ZACATEPEC" "20 jojutla-atzala"; do
  i=$((i + 1))
  "$OUT/field2017" data ${what%% *} "${what#* }" > "$OUT/field2017-$i.out" 2>&1 &
done
# (here a team gets orders from who does not know yet what it knows)
"$OUT/field2017" data 60 "jojutla-atzala,jojutla-cholula" 240 400 > "$OUT/field2017-8.out" 2>&1 &
wait
cat "$OUT/field2017-a.out" "$OUT/field2017-b.out" "$OUT/field2017-c.out" > "$OUT/field2017.out"
[ "${1:-}" = "--update" ] && cp "$OUT/field2017.out" expected/field2017.out
check field2017 expected/field2017.out "$OUT/field2017.out"
check field-schedule "$OUT/field2017-a.out" "$OUT/field2017-schedule.out"
# the utilities of each run: as planned, told at once, by radio, no radio, late, silence;
# and no team does what another does at the same time, or relies on what was never so
for i in a b c 1 2 3 4 5 6 7 8; do
  grep -H "in conflict\|it is not so\|it is so" "$OUT/field2017-$i.out"
  sed -n 's/.*utility \([-0-9.]*\)$/\1/p' "$OUT/field2017-$i.out" | tr '\n' ' ' |
    awk -v r="$i" '{ if (NF != 6 || $2 > $1 || $3 > $2 || $4 > $2 || $5 > $2 || $6 > $2) print "run " r ": " $0 } END { if (NR == 0) print "run " r ": nothing" }'
done > "$OUT/told.out"
check told "$OUT/none.out" "$OUT/told.out"

# News that may be false
[ "${1:-}" = "--update" ] && cp "$OUT/rumour2017.out" expected/rumour2017.out
check rumour2017 expected/rumour2017.out "$OUT/rumour2017.out"
check rumour-schedule "$OUT/rumour2017.out" "$OUT/rumour2017-schedule.out"
# the better of the two worths that headquarters expect is the one of the table; and no
# team does what another does at the same time
for f in "$OUT/rumour2017.out" "$OUT/rumour2017-1.out" "$OUT/rumour2017-2.out" "$OUT/rumour2017-3.out" "$OUT/rumour2017-4.out"; do
  grep -H "in conflict" "$f"
  awk -v f="$f" '
    $1 == "believe" || $1 == "ignore" { if ($4 > other) other = $4 }
    $1 == "weigh" { weigh = $4 }
    / hq +expects relying on it / && !seen {
      seen = 1; line = $0; sub(/.*relying on it /, "", line); split(line, v, /, as if it were so |: /)
      best = v[1] + 0 > v[2] + 0 ? v[1] + 0 : v[2] + 0 }
    END { d = best - weigh
      if (!seen || weigh + 0 < other - 0.011 || d > 0.011 || d < -0.011) print f ": expects " best ", weigh " weigh ", others " other }' "$f"
done > "$OUT/foreseen.out"
check foreseen "$OUT/none.out" "$OUT/foreseen.out"

echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
