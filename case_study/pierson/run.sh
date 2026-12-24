#!/bin/sh
# Pierson v. Post as posed by Atkinson & Bench-Capon (2005), solved in Edoxa with
# the multi-agent model of "Towards a Formal Language in Law".
#
#   ./run.sh            build pierson_post.edoxa with edoxac, run it, and check
#                       1. its output against expected/pierson_post.out;
#                       2. that every comparison with the paper is "ok";
#                       3. the agents' final decisions against the
#                          generative model of the same agents in ../../atkinson
#   ./run.sh --update   rewrite expected/pierson_post.out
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

"$EDOXAC" pierson_post.edoxa -o "$OUT/pierson_post" || exit 1
"$OUT/pierson_post" > "$OUT/pierson_post.out" 2>&1
[ "${1:-}" = "--update" ] && cp "$OUT/pierson_post.out" expected/pierson_post.out
check pierson_post expected/pierson_post.out "$OUT/pierson_post.out"

# Every line compared with the paper (or with an expected answer) says "ok"
grep -n "DIFFERS" "$OUT/pierson_post.out" > "$OUT/differs.out"
: > "$OUT/none.out"
check paper "$OUT/none.out" "$OUT/differs.out"

# The same agents in Atkinson's generative model (../../atkinson/pierson.edoxa)
grep -E 'chooses find(Plaintiff|Defendant)' ../../atkinson/expected/pierson.out \
  | sed -e 's/ chooses / /' | sort > "$OUT/atkinson.out"
awk '/^=== Level 3/{l3=1} /^=== Resolution/{l3=0} l3 && /^  [a-z]+, audience/{n=$1; sub(",","",n)}
     l3 && /=> /{print n, $2}' "$OUT/pierson_post.out" | sort > "$OUT/verdicts.out"
check atkinson "$OUT/atkinson.out" "$OUT/verdicts.out"

echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
