#!/bin/sh
# Check the proofs with Lean (installed through elan), and that they use no
# unproved assumption: only Lean's standard axioms.
cd "$(dirname "$0")" || exit 2
PATH="$HOME/.elan/bin:$PATH"
command -v lake > /dev/null || { echo "Lean is not installed (https://lean-lang.org)"; exit 2; }
lake build || exit 1
cat > .lake/axioms.lean <<'L'
import EdoxaProofs
open Edoxa
#print axioms Cps.ans_sound
#print axioms Cps.ans_complete
#print axioms Cps.cps_correct
#print axioms Cps.commit_correct
#print axioms Cps.dir_correct
#print axioms Trail.undo_restores
#print axioms Trail.undo_live
#print axioms Pi.step_sound
#print axioms Pi.deadlock
#print axioms Pi.progress
#print axioms Pattern.solution
#print axioms Pattern.unique
#print axioms Pattern.body_scope
#print axioms Pattern.no_solution
#print axioms Cps.ans_sound_of
#print axioms Assume.sld_iff
#print axioms Assume.assume_sound
#print axioms Assume.assume_complete
#print axioms Assume.machine_correct
#print axioms Assume.code_correct
#print axioms Scope.reach_scope
#print axioms Scope.bind_ok
#print axioms Scope.no_escape
#print axioms Scope.check_needed
#print axioms Cancel.one_waker
#print axioms Cancel.no_lost_wakeup
#print axioms Cancel.cancel_sound
#print axioms Cancel.deadlock_c
L
out=$(lake env lean .lake/axioms.lean 2>/dev/null) || { echo "$out"; exit 1; }
echo "$out"
n=$(echo "$out" | grep -c "axioms")
if echo "$out" | tr ',[]' '\n\n\n' | grep -q -E "sorryAx|ofReduceBool|trustCompiler"; then
  echo "0 proved, 1 failed"; exit 1
fi
echo "$n proved, 0 failed"
