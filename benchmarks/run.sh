#!/bin/bash
# Times Edoxa against Mercury, SICStus Prolog, SWI-Prolog and ELPI: the same
# programs, each written in the usual way of its language.
#
#   ./run.sh [program...]      e.g. ./run.sh nrev queens; default: all
#
# The numbers are seconds from start to end, the best of 5 runs (RUNS=n changes
# that). Systems that are not installed are left out. A run that takes more than
# two minutes is given up. The answers must be equal.
# Other locations: EDOXAC, MMC, SICSTUS, SWIPL, ELPI.
cd "$(dirname "$0")" || exit 2
EDOXAC=${EDOXAC:-../edoxac/build/edoxac} MMC=${MMC:-mmc} SICSTUS=${SICSTUS:-sicstus} SWIPL=${SWIPL:-swipl} ELPI=${ELPI:-elpi}
RUNS=${RUNS:-5}
OUT=$(pwd)/build
mkdir -p "$OUT"
TIMEFORMAT=%R
have() { command -v "$1" > /dev/null; }

# the command that runs program $2 in system $1, compiling it first
prepare() {
  case $1 in
  edoxa) have "$EDOXAC" && "$EDOXAC" "$2.edoxa" -o "$OUT/$2.edoxa" >&2 && echo "$OUT/$2.edoxa" ;;
  mercury) have "$MMC" && [ -e "${2}_m.m" ] && cp "${2}_m.m" "$OUT" &&
    (cd "$OUT" && "$MMC" --make -O5 --intermodule-optimization "${2}_m" > "$2.mmc.log" 2>&1) && echo "$OUT/${2}_m" ;;
  sicstus) have "$SICSTUS" && [ -e "$2.pl" ] && echo "$SICSTUS --nologo --noinfo -l $2.pl --goal main,halt." ;;
  swi) have "$SWIPL" && [ -e "$2.pl" ] && "$SWIPL" -O -g main -t halt -o "$OUT/$2.swi" -c "$2.pl" 2> /dev/null >&2 && echo "$OUT/$2.swi" ;;
  elpi) have "$ELPI" && echo "$ELPI -test $2.elpi" ;;
  esac
}

measure() { # command...
  best=
  for _ in $(seq "$RUNS"); do
    t=$( { time perl -e 'alarm 120; exec @ARGV' "$@" > "$OUT/answer" 2> "$OUT/errors"; } 2>&1 | tail -1)
    [ "${t%.*}" -ge 120 ] && { best='>120'; return; }
    [ -s "$OUT/answer" ] || { best=failed; return; }
    if [ -z "$best" ] || [ "$(echo "$t < $best" | bc)" = 1 ]; then best=$t; fi
    [ "$(echo "$t > 20" | bc)" = 1 ] && break # once is enough
  done
}

printf '%-8s' program
for s in edoxa mercury sicstus swi elpi; do printf '%10s' "$s"; done; echo
for p in ${*:-fib nrev qsort queens tree deriv norm typing}; do
  printf '%-8s' "$p"
  want=
  for s in edoxa mercury sicstus swi elpi; do
    c=$(prepare "$s" "$p")
    if [ -z "$c" ]; then printf '%10s' -; continue; fi
    measure $c
    got=$(grep -m1 . "$OUT/answer" | tr -d ' ') # ELPI prints more
    if [ "$best" != failed ] && [ "$best" != '>120' ]; then
      want=${want:-$got}
      [ "$got" = "$want" ] || best="WRONG"
    fi
    printf '%10s' "$best"
  done
  echo
done
