#!/bin/sh
# Explanations do not change what a program does: the programs of tests/ and
# examples/ are run with the proof of main being made (edoxac --explain-main), and
# again with a proof that looks into the library too. Their output must be that of
# tests/run.sh.
cd "$(dirname "$0")/.." || exit 2
EDOXAC=$PWD/build/edoxac
OUT=$PWD/build/tests/explain
names() { perl -pe 's/\b_(\d+)\b/"_" . ($n{$1} \/\/= ++$k)/ge'; }
one() { # file option
  n=$(basename "$1" .edoxa); o=$OUT/$n$2
  if "$EDOXAC" "$2" "$1" -o "$o" > "$o.out" 2>&1; then
    perl -e 'alarm 120; exec @ARGV' "$o" > "$o.out" 2>&1 < /dev/null
  fi
  names < "tests/expected/$n.out" > "$o.want"; names < "$o.out" > "$o.got"
  if diff -u "$o.want" "$o.got" > "$o.diff"; then echo "ok    $n $2"; else echo "FAIL  $n $2"; head -20 "$o.diff"; fi
  rm -f "$o"
}
if [ "$1" = one ]; then one "$2" "$3"; exit; fi
rm -rf "$OUT"; mkdir -p "$OUT"
# tls needs certificates, ffi a file to link; memory needs options
for f in tests/*.edoxa examples/*.edoxa; do
  case $(basename "$f" .edoxa) in tls | ffi | memory) continue ;; esac
  echo "$f --explain-main"
  # its proofs say what is not looked into
  case $f in tests/explain_*test.edoxa | tests/because_test.edoxa | tests/why_test.edoxa) ;; *) echo "$f --explain-main=all" ;; esac
done | xargs -P "${JOBS:-4}" -n 2 sh -c 'sh tests/explain.sh one "$1" "$2" > "$0/$(basename "$1")$2.log" 2>&1' "$OUT"
cat "$OUT"/*.log
echo "$(cat "$OUT"/*.log | grep -c '^ok ') passed, $(cat "$OUT"/*.log | grep -c '^FAIL ') failed"
! grep -q '^FAIL ' "$OUT"/*.log
