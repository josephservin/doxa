#!/bin/sh
# Test of the debugger: a session in LLDB with debug/edoxa_lldb.py, compared with
# tests/expected/debugger.out. Not part of run.sh, since LLDB needs the
# permission of the system (on macOS: Developer Mode).
# Usage: tests/debugger.sh [--update]
cd "$(dirname "$0")/.." || exit 2
OUT=build/tests/debugger
mkdir -p "$OUT"
LLDB=${LLDB:-lldb}
command -v "$LLDB" > /dev/null || { echo "skipped: there is no lldb"; exit 0; }
build/edoxac -g tests/debugger/trip.edoxa -o "$OUT/trip" || exit 1
perl -e 'alarm 120; exec @ARGV' "$LLDB" --batch -o "command script import debug/edoxa_lldb.py" -o "edoxa errors" \
  -s tests/debugger/session.txt "$OUT/trip" > "$OUT/raw" 2>&1 < /dev/null
grep -q 'stop reason' "$OUT/raw" || { tail -5 "$OUT/raw"; echo "skipped: LLDB cannot run programs here"; exit 0; }
# only what does not depend on LLDB, the machine or addresses
awk '/^\(lldb\) (edoxa|continue|kill)/ { p = /edoxa/ && !/errors/; if (!/errors/) print; next }
     /^\(lldb\)/ { p = 0 } /^Edoxa error/ { print } p && !/^Edoxa error/ { print }' "$OUT/raw" > "$OUT/out"
[ "$1" = "--update" ] && cp "$OUT/out" tests/expected/debugger.out
if diff -u tests/expected/debugger.out "$OUT/out"; then echo "debugger: ok"; else echo "debugger: FAILED"; exit 1; fi
