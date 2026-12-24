#!/bin/sh
# The missions of 2017 planned by Edoxa (schedules) and by clingo, to compare them.
#
#   ./compare.sh [UNIT [SECONDS]]    UNIT: minutes of a step (default 5);
#                                    SECONDS: the limit for clingo on each case (default 60)
#
# For each case of mission_facts.edoxa: the utility, the end and the number of actions
# must be equal, and the plan of clingo, judged by the definitions of Edoxa, must be
# possible and worth what clingo says. The times are those of the search in Edoxa, and of all of
# clingo (which also has to ground the problem). Needs clingo; Edoxa does not.
# CLINGO_OPTIONS replaces the options of clingo: with its default ones (bb) most
# cases have no proof in 20 s.
set -u
cd "$(dirname "$0")/.." || exit 2
command -v clingo > /dev/null || { echo "clingo is not installed: nothing to compare"; exit 0; }
UNIT=${1:-5}; LIMIT=${2:-60}; OPTIONS=${CLINGO_OPTIONS:---opt-strategy=bb,inc}
OUT=build/planner
mkdir -p "$OUT"
# accumulate finds the modules next to the program
cp planner/mission_facts.edoxa mission2017.edoxa "$OUT/" || exit 2
rm -f "$OUT/mission_facts"
../../edoxac/build/edoxac "$OUT/mission_facts.edoxa" -o "$OUT/mission_facts" || exit 1
fail=0
printf '%4s  %-30s %8s  %8s  %s\n' case "utility, end, actions" "Edoxa s" "clingo s" ""
for c in 1 2 3 4 5 6 7 8 9 10 11 12 13 14; do
  "$OUT/mission_facts" data $c "$UNIT" facts > "$OUT/$c.lp"
  "$OUT/mission_facts" data $c "$UNIT" plan > "$OUT/$c.edoxa.out"
  # shellcheck disable=SC2086
  clingo planner/mission2017.lp "$OUT/$c.lp" -c ties=1 --quiet=1,2 --time-limit="$LIMIT" $OPTIONS > "$OUT/$c.clingo.out" 2>&1
  # the plan of clingo as lines team,start,end,action: the starts and the ends of an action
  # by a team, each in order of time, go together
  for w in start end; do
    tr ')' '\n' < "$OUT/$c.clingo.out" | sed -n "s/^ *$w(\"\([^\"]*\)\",\"\([^\"]*\)\",\([0-9]*\)\$/\1,\2,\3/p" |
      sort -t, -k1,1 -k2,2 -k3,3n > "$OUT/$c.$w"
  done
  paste -d, "$OUT/$c.start" "$OUT/$c.end" | awk -F, '{ print $1 "," $3 "," $6 "," $2 }' > "$OUT/$c.csv"
  edoxa=$(sed -n 's/^utility \([-0-9]*\) end \([0-9]*\) jobs \([0-9]*\) .*/\1 \2 \3/p' "$OUT/$c.edoxa.out")
  asp=$("$OUT/mission_facts" data $c "$UNIT" check "$OUT/$c.csv" | sed -n 's/^utility \([-0-9]*\) end \([0-9]*\) jobs \([0-9]*\) .*/\1 \2 \3/p')
  said=$(tr ' ' '\n' < "$OUT/$c.clingo.out" | sed -n 's/^most(\([0-9]*\))$/\1/p' | tail -1)
  said="$said $(sed -n 's/^Optimization : //p' "$OUT/$c.clingo.out")"
  said=$(echo "$said" | awk '{ print $1 - $2, $3, $4 }')
  if grep -q "^OPTIMUM" "$OUT/$c.clingo.out"; then
    if [ -n "$edoxa" ] && [ "$edoxa" = "$asp" ] && [ "$said" = "$asp" ]; then note="equal"
    else note="DIFFERS: clingo $said, its plan judged by Edoxa: ${asp:-not possible}"; fail=1; fi
  elif [ -n "$asp" ] && [ "$said" = "$asp" ]; then
    note="no proof by clingo in time; its best: $asp"
    # without a proof it may be worse than the best, never better
    echo "$edoxa $asp" | awk '{ exit !($4 > $1) }' && { note="DIFFERS: clingo has a better one: $asp"; fail=1; }
  else note="no usable plan by clingo in time"; fi
  printf '%4s  %-30s %8s  %8s  %s\n' $c "$edoxa" "$(awk '/^milliseconds/ { printf "%.2f", $2 / 1000 }' "$OUT/$c.edoxa.out")" \
    "$(sed -n 's/^Time *: \([0-9.]*\)s.*/\1/p' "$OUT/$c.clingo.out" | awk '{ printf "%.2f", $1 }')" "$note"
done
[ $fail = 0 ]
