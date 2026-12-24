import EdoxaProofs.Pi

/-
Cancellation (runtime/sched.cpp: beginWait, claim, cancelOne).

A process that waits says so in its state: WAITING while anybody may wake it.
Whoever changes WAITING to CLAIMED (a compare-and-swap) wakes it, alone.
Cancelling sets `cancelled` and then tries to claim the process; a process
that is about to wait first says WAITING and then looks at `cancelled`, and
claims itself if it was cancelled. The atomic operations are sequentially
consistent, so their interleavings are the behaviours.

The model has the process that waits (W), one that cancels it (C) and a partner
on a channel (Q), each at any point of its code.

* `one_waker`      at most one of them claims W
* `no_lost_wakeup` once C is done, W is not asleep unless it has been claimed:
                   a cancelled process cannot sleep for ever

In the scheduler model of `Pi.lean`, cancelling a process removes it, ready or
waiting (it is woken, and ends):

* `cancel_sound`   such a step takes exactly one process out of the solution
* `deadlock_c`     the deadlock theorem still holds with cancellation
-/
namespace Edoxa.Cancel

inductive St where
  | idle | waiting | claimed
  deriving DecidableEq

/-- W: before it says WAITING, before it reads `cancelled`, before it claims
itself (it was cancelled), running again without waiting, asleep. -/
inductive WPc where
  | start | stored | sawCancel | running | asleep
  deriving DecidableEq

/-- C: before it sets `cancelled`, before it claims W, done. -/
inductive CPc where
  | start | flagged | done
  deriving DecidableEq

structure M where
  st : St
  cancelled : Bool
  claims : Nat -- successful claims
  w : WPc
  c : CPc
  q : Bool -- the partner has tried
  /-- a successful claim that was not W's own: W will be made ready -/
  wokenByOther : Bool

def init : M := ⟨.idle, false, 0, .start, .start, false, false⟩

inductive Step : M → M → Prop
  /-- W: `P->state = WAITING` -/
  | wStore {m} : m.w = .start → Step m { m with st := .waiting, w := .stored }
  /-- W: `P->cancelled` is false: it waits -/
  | wNotCancelled {m} : m.w = .stored → m.cancelled = false → Step m { m with w := .asleep }
  | wCancelled {m} : m.w = .stored → m.cancelled = true → Step m { m with w := .sawCancel }
  /-- W: `claim(P)` succeeds: it does not wait -/
  | wClaim {m} : m.w = .sawCancel → m.st = .waiting →
      Step m { m with st := .claimed, claims := m.claims + 1, w := .running }
  /-- W: somebody claimed it first, and will wake it -/
  | wClaimFails {m} : m.w = .sawCancel → m.st ≠ .waiting → Step m { m with w := .asleep }
  /-- C: `P->cancelled.exchange(true)` -/
  | cFlag {m} : m.c = .start → Step m { m with cancelled := true, c := .flagged }
  /-- C: `claim(P)`, then `makeReady(P)` if it succeeded -/
  | cClaim {m} : m.c = .flagged → m.st = .waiting →
      Step m { m with st := .claimed, claims := m.claims + 1, c := .done, wokenByOther := true }
  | cClaimFails {m} : m.c = .flagged → m.st ≠ .waiting → Step m { m with c := .done }
  /-- Q: a partner claims W to communicate with it -/
  | qClaim {m} : m.q = false → m.st = .waiting →
      Step m { m with st := .claimed, claims := m.claims + 1, q := true, wokenByOther := true }
  | qClaimFails {m} : m.q = false → m.st ≠ .waiting → Step m { m with q := true }

inductive Reach : M → Prop
  | init : Reach init
  | step {m m'} : Reach m → Step m m' → Reach m'

/-- What holds in every reachable state. -/
structure Inv (m : M) : Prop where
  claims : (m.st = .claimed ∧ m.claims = 1) ∨ (m.st ≠ .claimed ∧ m.claims = 0)
  idle : m.st = .idle ↔ m.w = .start
  flag : m.cancelled = true ↔ m.c ≠ .start
  /-- a claim that was not W's own was made by C or Q -/
  byOther : m.st = .claimed → m.w ≠ .running → m.wokenByOther = true
  asleep : m.w = .asleep → m.st = .waiting → m.c ≠ .done

theorem inv_init : Inv init := by
  refine ⟨.inr ⟨by decide, rfl⟩, ?_, ?_, ?_, ?_⟩ <;> simp [init]

theorem inv_step {m m'} (h : Inv m) (s : Step m m') : Inv m' := by
  obtain ⟨hc, hi, hf, hb, ha⟩ := h
  cases s <;> constructor <;> simp_all

theorem Reach.inv {m} (h : Reach m) : Inv m := by
  induction h with
  | init => exact inv_init
  | step _ s ih => exact inv_step ih s

/-- **At most one claims the waiting process**, so it is woken once. -/
theorem one_waker {m} (h : Reach m) : m.claims ≤ 1 := by
  rcases h.inv.claims with ⟨_, e⟩ | ⟨_, e⟩ <;> omega

/-- **No lost wakeup**: when the cancelling process is done and the waiting one
is asleep, another process has claimed it, and makes it ready. -/
theorem no_lost_wakeup {m} (h : Reach m) (hw : m.w = .asleep) (hc : m.c = .done) :
    m.st = .claimed ∧ m.wokenByOther = true := by
  have i := h.inv
  have hs : m.st = .claimed := by
    cases e : m.st with
    | idle => exact absurd (i.idle.1 e) (by simp [hw])
    | waiting => exact absurd hc (i.asleep hw e)
    | claimed => rfl
  exact ⟨hs, i.byOther hs (by simp [hw])⟩

/-! ### Cancellation in the scheduler -/

open Edoxa.Pi

/-- A step of the scheduler, or the cancellation of a process. -/
inductive StepC (D : Defs) : State → State → Prop
  | step {s t} : Pi.Step D s t → StepC D s t
  | ready {n q r w P} : q.Perm (P :: r) → StepC D ⟨n, q, w⟩ ⟨n, r, w⟩
  | waiting {n q w w' bs} : w.Perm (bs :: w') → StepC D ⟨n, q, w⟩ ⟨n, q, w'⟩

/-- **Cancelling takes one process out of the solution, and changes nothing else.** -/
theorem cancel_sound {n q r w P} (h : q.Perm (P :: r)) :
    (State.soup ⟨n, q, w⟩).2.Perm (P :: (State.soup ⟨n, r, w⟩).2) :=
  h.append_right _

theorem cancel_sound' {n q w w' bs} (h : w.Perm (bs :: w')) :
    (State.soup ⟨n, q, w⟩).2.Perm (Proc.sum bs :: (State.soup ⟨n, q, w'⟩).2) := by
  simp only [State.soup]
  exact ((List.Perm.append_left q (h.map _)).trans List.perm_middle)

inductive StepsC (D : Defs) : State → State → Prop
  | refl {s} : StepsC D s s
  | step {s t u} : StepsC D s t → StepC D t u → StepsC D s u

theorem stepC_inv {D : Defs} {s t : State} (hs : Pi.Inv s) (h : StepC D s t) : Pi.Inv t := by
  cases h with
  | step h => exact step_inv hs h
  | ready _ => exact hs
  | waiting hw => exact hs.sub hw

/-- **Deadlock is still real** when processes may be cancelled. -/
theorem deadlock_c {D : Defs} {n P s} (h : StepsC D (start n P) s) (hr : s.ready = []) :
    ¬ ∃ t, Red D s.soup t := by
  have reach : ∀ {u}, StepsC D (start n P) u → Pi.Inv u := by
    intro u h
    induction h with
    | refl => exact ⟨.nil, by simp [start]⟩
    | step _ hs ih => exact stepC_inv ih hs
  exact deadlock_of_inv (reach h) hr

end Edoxa.Cancel
