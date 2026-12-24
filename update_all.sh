#!/bin/sh
# update_all.sh — bring every generated file of Edoxa up to date at once.
#
#   ./update_all.sh            build edoxac, run every test suite, and rebuild the
#                              PDFs whose Markdown source is newer than the PDF
#   ./update_all.sh --force    the same, but rebuild every PDF
#   ./update_all.sh --docs     only the PDFs (stale ones; add --force for all)
#   ./update_all.sh --tests    only the compiler build and the test suites
#   ./update_all.sh --help     this text
#
# What it updates:
#   1. the compiler          make -C edoxac all
#   2. the tests             edoxac/tests/run.sh, proofs/check.sh (if Lean is installed)
#   3. the PDFs              pandoc + xelatex, one command per document (below)
#
# What it never touches:
#   - any .edoxa program or .md source.
set -u
cd "$(dirname "$0")" || exit 2
ROOT=$(pwd)

do_tests=1; do_docs=1; force=0
for a in "$@"; do
  case "$a" in
    --force) force=1 ;;
    --docs)  do_tests=0 ;;
    --tests) do_docs=0 ;;
    -h|--help) sed -n '2,23p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "unknown option: $a (try --help)"; exit 2 ;;
  esac
done

LOG="$ROOT/build_logs"; mkdir -p "$LOG"
ok=0; failed=0; skipped=0; FAILED_LIST=""
pass() { ok=$((ok + 1)); printf '  ok       %s\n' "$1"; }
fail() { failed=$((failed + 1)); FAILED_LIST="$FAILED_LIST $1"; printf '  FAILED   %s  (log: %s)\n' "$1" "$2"; }
skip() { skipped=$((skipped + 1)); printf '  current  %s\n' "$1"; }

# run NAME LOGFILE COMMAND...: run a command, record pass/fail
run() {
  name=$1; logf="$LOG/$2.log"; shift 2
  if "$@" > "$logf" 2>&1; then pass "$name"; else fail "$name" "$logf"; fi
}

# ---------------------------------------------------------------------------
if [ $do_tests = 1 ]; then
  echo "== 1. Compiler"
  run "edoxac (make -C edoxac all)" kc_build make -C edoxac all
  if [ ! -x edoxac/build/edoxac ]; then echo "edoxac/build/edoxac is missing; stopping."; exit 1; fi

  echo "== 2. Tests"
  # each suite prints "N passed, M failed"; a suite passes only with 0 failed
  suite() {
    name=$1; logf=$2; shift 2
    "$@" > "$LOG/$logf.log" 2>&1
    summary=$(grep -E '[0-9]+ passed, [0-9]+ failed' "$LOG/$logf.log" | tail -1)
    if echo "$summary" | grep -q ' 0 failed'; then pass "$name: $summary"
    else fail "$name: ${summary:-no summary}" "$LOG/$logf.log"; fi
  }
  suite "compiler and library" kc_tests  sh edoxac/tests/run.sh

  if [ -x "$HOME/.elan/bin/lake" ] || command -v lake > /dev/null; then
    logf="$LOG/proofs.log"
    if sh proofs/check.sh > "$logf" 2>&1; then pass "proofs (Lean): $(tail -1 "$logf")"
    else fail "proofs (Lean)" "$logf"; fi
  else
    echo "  skipped  proofs (Lean is not installed)"
  fi
fi

# ---------------------------------------------------------------------------
if [ $do_docs = 1 ]; then
  echo "== 3. PDFs"
  if ! command -v pandoc > /dev/null || ! command -v xelatex > /dev/null; then
    echo "pandoc and xelatex are needed for the PDFs; skipping them."
  else
    # pdf DIR SOURCE.md [PANDOC OPTIONS...]: rebuild DIR/SOURCE.pdf if stale.
    # Pandoc runs inside DIR so relative links and resources resolve.
    pdf() {
      dir=$1; src=$2; shift 2
      out="${src%.md}.pdf"; name="$dir/$out"; name=${name#./}
      if [ $force = 0 ] && [ -f "$dir/$out" ] && [ ! "$dir/$src" -nt "$dir/$out" ]; then
        skip "$name"; return
      fi
      logf="$LOG/$(echo "$name" | tr '/' '_').log"
      if (cd "$dir" && pandoc "$@" "$src" --pdf-engine=xelatex -o "$out") > "$logf" 2>&1; then
        if grep -qi "warning" "$logf"; then
          pass "$name (with warnings, see $logf)"
        else
          pages=$(command -v pdfinfo > /dev/null && pdfinfo "$dir/$out" 2>/dev/null | awk '/^Pages/ {print $2}')
          pass "$name${pages:+ ($pages pages)}"
        fi
      else
        fail "$name" "$logf"
      fi
    }
    GFM="-f markdown+gfm_auto_identifiers"   # for documents with internal #anchor links

    pdf docs          Edoxa-Technical-Report.md
    pdf edoxac/docs       reference.md          $GFM
    pdf dokumentation edoxalang.md              $GFM
    pdf .             edoxagrammar.md        $GFM
  fi
fi

# ---------------------------------------------------------------------------
echo "== Summary: $ok ok, $failed failed, $skipped already current (logs in build_logs/)"
[ $failed = 0 ] || { echo "failed:$FAILED_LIST"; exit 1; }
