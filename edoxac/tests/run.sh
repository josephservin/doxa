#!/bin/sh
# Test suite of the Edoxa compiler (edoxac): compile and run every program in tests/ and
# compare its output with tests/expected/<name>.out; compile (and, for
# run-time errors, run) every program in tests/errors/ and compare the
# diagnostics with tests/expected/<name>.err.
# Some programs are then run again with runtime options (the collector at
# every opportunity, preemption, parallel workers): the output must not change.
# Usage: tests/run.sh [--update]
cd "$(dirname "$0")/.." || exit 2
EDOXAC=build/edoxac
OUT=build/tests
mkdir -p "$OUT"
limit() { perl -e 'alarm 120; exec @ARGV' "$@"; } # a program that hangs is an error
pass=0; fail=0
names() { perl -pe 's/\b_(\d+)\b/"_" . ($n{$1} \/\/= ++$k)/ge'; }
check() { # name actual expected
  if [ "$UPDATE" = 1 ]; then cp "$2" "$3"; fi
  # the numbers in the names of unbound variables depend on the options: they
  # are replaced by 1, 2, ... in the order of appearance
  names < "$3" > "$OUT/$1.want"; names < "$2" > "$OUT/$1.got"
  if diff -u "$OUT/$1.want" "$OUT/$1.got" > "$OUT/$1.diff" 2>&1; then
    pass=$((pass + 1)); echo "ok    $1"
  else
    fail=$((fail + 1)); echo "FAIL  $1"; cat "$OUT/$1.diff"
  fi
}
[ "$1" = "--update" ] && UPDATE=1
for f in tests/*.k tests/*.edoxa examples/*.k examples/*.edoxa; do
  [ -e "$f" ] || continue
  n=$(basename "$f"); n=${n%.k}; n=${n%.edoxa}
  case $n in tls | ffi) continue ;; esac # below; ffi.sh
  if $EDOXAC "$f" -o "$OUT/$n" > "$OUT/$n.out" 2>&1; then
    case $n in
    memory) args="--heap-mb 128" ;;  # needs gigabytes without a collector
    *) args= ;;
    esac
    limit "$OUT/$n" $args > "$OUT/$n.out" 2>&1 < /dev/null
  fi
  check "$n" "$OUT/$n.out" "tests/expected/$n.out"
done
again() { # name options...
  n=$1; shift
  tag=$(echo "$n $*" | tr -d ' ')
  limit "$OUT/$n" "$@" > "$OUT/$tag.out" 2>&1 < /dev/null
  case $tag in
  procs*workers*) # tau may run before or after the sender: both are right
    sed 's/^got 7$/tau/' "$OUT/$tag.out" > "$OUT/$tag.o" && mv "$OUT/$tag.o" "$OUT/$tag.out" ;;
  esac
  UPDATE= check "$tag" "$OUT/$tag.out" "tests/expected/$n.out"
}
for n in patterns procs court logic parallel files miller_patterns faults watch_late data network numbers delayed assume substitution scope conversation_test text http_client bytes dest; do
  again "$n" --gc-stress
  again "$n" --quantum 50
  again "$n" --workers 8
  again "$n" --workers 8 --quantum 100 --gc-stress
done
again memory --workers 4 --quantum 1000 --heap-mb 128
again fair --quantum 1000
again fair --workers 3
again preempt --workers 2
again cancel_race --workers 8
again network --quantum 20 # preemption while a term is decoded
again many --workers 4
again data_large --quantum 50 # no --gc-stress: too slow
again data_large --workers 8 --quantum 100
again numbers --stack-mb 1 # its loops need no stack
again matching --stack-mb 1 # nor does building a list
again matching --quantum 50 # no --gc-stress: too slow
again matching --workers 8 --quantum 100
# encrypted connections, with certificates made for the occasion
certificate() { # file host
  openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj "/CN=$1" -addext "subjectAltName=$2" \
    -keyout "$OUT/$1.key" -out "$OUT/$1.pem" > /dev/null 2>&1
}
if certificate here IP:127.0.0.1 && certificate other DNS:example.invalid; then
  $EDOXAC tests/tls.edoxa -o "$OUT/tls" > "$OUT/tls.out" 2>&1
  for o in "" "--workers 8" "--workers 8 --quantum 50 --gc-stress"; do
    # the two directions may end in any order
    limit "$OUT/tls" "$OUT/here.pem" "$OUT/here.key" "$OUT/other.pem" "$OUT/other.key" $o 2>&1 < /dev/null |
      sed 's/^sent received$/received sent/' > "$OUT/tls.out"
    check "tls$(echo "$o" | tr -d ' ')" "$OUT/tls.out" tests/expected/tls.out
    # the HTTP client over TLS, against a server with that certificate
    limit "$OUT/http_client" "$OUT/here.pem" "$OUT/here.key" $o > "$OUT/https.out" 2>&1 < /dev/null
    check "https$(echo "$o" | tr -d ' ')" "$OUT/https.out" tests/expected/https.out
  done
else
  echo "skipped: tls (openssl cannot make certificates)"
fi
$EDOXAC -O0 tests/numbers.edoxa -o "$OUT/numbers-O0" > "$OUT/numbers-O0.out" 2>&1 && limit "$OUT/numbers-O0" > "$OUT/numbers-O0.out" 2>&1
UPDATE= check numbers-O0 "$OUT/numbers-O0.out" tests/expected/numbers.out
for n in patterns procs court logic faults data miller numbers delayed assume substitution scope; do # compiled for the debugger
  f=tests/$n.edoxa; [ -e "$f" ] || f=examples/$n.edoxa
  if $EDOXAC -g "$f" -o "$OUT/$n-g" > "$OUT/$n-g.out" 2>&1; then
    limit "$OUT/$n-g" > "$OUT/$n-g.out" 2>&1 < /dev/null
  fi
  UPDATE= check "$n-g" "$OUT/$n-g.out" "tests/expected/$n.out"
done
$EDOXAC -g tests/debugger/ports.edoxa -o "$OUT/ports" > "$OUT/trace.out" 2>&1 && { # the tracer
  limit "$OUT/ports" --trace
  limit "$OUT/ports" --trace=likes/2,append
  limit "$OUT/ports" --trace=like; echo "exit status $?"
  limit "$OUT/hello" --trace; echo "exit status $?"
} > "$OUT/trace.out" 2>&1
check trace "$OUT/trace.out" tests/expected/trace.out
{ # the debugger built into the runtime, with commands from a file
  limit "$OUT/ports" --debug=tests/debugger/steps.txt; echo "exit status $?"
  printf 'b color\nc\nq\n' | limit "$OUT/ports" --debug; echo "exit status $?"
  limit "$OUT/hello" --debug; echo "exit status $?"
} > "$OUT/run_debug.out" 2>&1
check run_debug "$OUT/run_debug.out" tests/expected/run_debug.out
$EDOXAC -g tests/data.edoxa -o "$OUT/data-g" && limit "$OUT/data-g" --trace-all --gc-stress --quantum 50 > "$OUT/data-trace.out" 2> /dev/null
UPDATE= check data-trace "$OUT/data-trace.out" tests/expected/data.out
{ # the profiler: its percentages vary, the numbers of calls do not
  limit "$OUT/ports" --profile 2>&1 > /dev/null | awk 'NF >= 4 && $3 ~ /^[0-9]+$/ { print $3, $4, $5 }' | LC_ALL=C sort -k2
  limit "$OUT/ports" --profile --trace=likes/2 2>&1 | sed '/^$/,$d' # the same trace as without it
  limit "$OUT/hello" --profile; echo "exit status $?"
} > "$OUT/profile.out" 2>&1
check profile "$OUT/profile.out" tests/expected/profile.out
limit "$OUT/data-g" --profile --gc-stress --workers 4 --quantum 50 > "$OUT/data-profile.out" 2> /dev/null
UPDATE= check data-profile "$OUT/data-profile.out" tests/expected/data.out
# --dump: inferred procedures, and why a procedure is nondet
for f in tests/dump/*.edoxa; do
  n=$(basename "$f" .edoxa)
  $EDOXAC "$f" --check --dump > "$OUT/$n-dump.out" 2>&1
  check "$n-dump" "$OUT/$n-dump.out" "tests/expected/$n-dump.out"
done
for f in tests/errors/*.k tests/errors/*.edoxa; do
  [ -e "$f" ] || continue
  n=$(basename "$f"); n=${n%.k}; n=${n%.edoxa}
  if $EDOXAC "$f" -o "$OUT/$n" > "$OUT/$n.err" 2>&1; then
    limit "$OUT/$n" > "$OUT/$n.err" 2>&1
    echo "exit status $?" >> "$OUT/$n.err"
  fi
  sed -e "s|^.*/tests/errors/||" -e "s|^tests/errors/||" "$OUT/$n.err" > "$OUT/$n.err2"
  check "$n" "$OUT/$n.err2" "tests/expected/$n.err"
done
echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
