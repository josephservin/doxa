/-
The trail (runtime/term.cpp: bindRaw, edoxa_mark, edoxa_undo) and the collector's
treatment of it (runtime/sched.cpp: collect).

Compiled code updates bindings in place. These theorems justify reading the
states `S` of `Cps.lean` as immutable: undoing to a mark restores the store,
and it still does, for every variable that can be reached, after the collector
has dropped the trail entries of dead variables.
-/
namespace Edoxa.Trail

variable {T : Type}

/-- The bindings of the variables. -/
abbrev Store (T : Type) := Nat → Option T

def set (σ : Store T) (v : Nat) (x : Option T) : Store T := fun w => if w = v then x else σ w

/-- Binding unbound variables one after another, each recorded on the trail
(newest first). -/
inductive Binds : Store T → List Nat → Store T → List Nat → Prop
  | refl {σ tr} : Binds σ tr σ tr
  | step {σ tr σ' tr' v x} : Binds σ tr σ' tr' → σ' v = none →
      Binds σ tr (set σ' v (some x)) (v :: tr')

/-- Reset the variables of the given trail entries. -/
def undo : List Nat → Store T → Store T
  | [], σ => σ
  | v :: vs, σ => undo vs (set σ v none)

/-- A store with fewer bindings than the entries account for. -/
theorem undo_apply (vs : List Nat) (σ : Store T) (w : Nat) :
    undo vs σ w = if w ∈ vs then none else σ w := by
  induction vs generalizing σ with
  | nil => simp [undo]
  | cons v vs ih =>
    simp only [undo, ih, set, List.mem_cons]
    by_cases h1 : w ∈ vs <;> by_cases h2 : w = v <;> simp [h1, h2]

/-- What a run of bindings did: the trail grew by `vs`, which are exactly the
variables that changed, and they were unbound. -/
theorem Binds.grow {σ σ' : Store T} {tr tr'} (h : Binds σ tr σ' tr') :
    ∃ vs, tr' = vs ++ tr ∧ (∀ v ∈ vs, σ v = none) ∧ ∀ v, v ∉ vs → σ' v = σ v := by
  induction h with
  | refl => exact ⟨[], rfl, by simp, by simp⟩
  | @step _ _ v x _ hv ih =>
    obtain ⟨vs, rfl, h1, h2⟩ := ih
    refine ⟨v :: vs, rfl, ?_, ?_⟩
    · intro w hw
      by_cases hm : w ∈ vs
      · exact h1 w hm
      · have : w = v := by simpa [hm] using hw
        subst this; rw [← h2 w hm]; exact hv
    · intro w hw
      simp only [List.mem_cons, not_or] at hw
      simp [set, hw.1, h2 w hw.2]

/-- **Backtracking restores the store**: popping the entries made since the
mark undoes exactly the bindings made since the mark. -/
theorem undo_restores {σ σ' : Store T} {tr tr'} (h : Binds σ tr σ' tr') :
    ∃ vs, tr' = vs ++ tr ∧ undo vs σ' = σ := by
  obtain ⟨vs, e, h1, h2⟩ := h.grow
  refine ⟨vs, e, funext fun w => ?_⟩
  rw [undo_apply]
  by_cases hw : w ∈ vs
  · simp [hw, h1 w hw]
  · simp [hw, h2 w hw]

/-- **The weak trail**: if the collector keeps only the entries of live
variables, undoing still restores every live variable. -/
theorem undo_live {σ σ' : Store T} {tr tr'} (live : Nat → Bool) (h : Binds σ tr σ' tr') :
    ∃ vs, tr' = vs ++ tr ∧ ∀ w, live w = true → undo (vs.filter live) σ' w = σ w := by
  obtain ⟨vs, e, h1, h2⟩ := h.grow
  refine ⟨vs, e, fun w hl => ?_⟩
  rw [undo_apply]
  by_cases hw : w ∈ vs
  · simp [hw, hl, h1 w hw]
  · simp [hw, h2 w hw]

end Edoxa.Trail
