/-
The scope of the constants of pi (runtime/term.cpp: Stamp, tooNew, bindRaw).

`pi x\ G` binds x to a new constant and proves G. The constants carry increasing
stamps; a variable remembers the stamp of the newest constant that existed when
it was created (its scope), and may only be bound to a term whose constants are
not newer. Binding it lowers the scope of the unbound variables of the term to
its own, since they become part of its value.

Here constants are their stamps, and `sc v` is the scope of the variable v.
A constant made by `pi` after v was created is above `sc v`.

* `reach_scope`  with the invariant `Ok`, every constant reachable from a
                 variable through the bindings is within its scope
* `bind_ok`      a binding that passes the check keeps the invariant
* `no_escape`    **the constant of a pi never becomes part of the value of a
                 variable that existed before it**, whatever is bound later
* `check_needed` a binding that fails the check would make it so
-/
namespace Edoxa.Scope

inductive Tm where
  | const (c : Nat)
  | var (v : Nat)
  | app (f a : Tm)

def Tm.consts : Tm → Nat → Prop
  | .const c, x => x = c
  | .var _, _ => False
  | .app f a, x => f.consts x ∨ a.consts x

def Tm.vars : Tm → Nat → Prop
  | .const _, _ => False
  | .var v, x => x = v
  | .app f a, x => f.vars x ∨ a.vars x

/-- The bindings of the variables. -/
abbrev Store := Nat → Option Tm

def set (σ : Store) (v : Nat) (t : Tm) : Store := fun w => if w = v then some t else σ w

/-- Every binding respects the scope of its variable: its constants are not
newer, and its variables have no larger scope. -/
def Ok (σ : Store) (sc : Nat → Nat) : Prop :=
  ∀ v t, σ v = some t → (∀ c, t.consts c → c ≤ sc v) ∧ (∀ w, t.vars w → sc w ≤ sc v)

/-- The constants in the value of a variable, following the bindings. -/
inductive Reach (σ : Store) : Nat → Nat → Prop
  | here {v t c} : σ v = some t → t.consts c → Reach σ v c
  | there {v t w c} : σ v = some t → t.vars w → Reach σ w c → Reach σ v c

theorem reach_scope {σ sc} (h : Ok σ sc) {v c : Nat} (r : Reach σ v c) : c ≤ sc v := by
  induction r with
  | here ht hc => exact (h _ _ ht).1 _ hc
  | there ht hw _ ih => exact Nat.le_trans ih ((h _ _ ht).2 _ hw)

/-- The check of the runtime (`tooNew` fails): no constant of t is newer than v. -/
def Fits (sc : Nat → Nat) (v : Nat) (t : Tm) : Prop := ∀ c, t.consts c → c ≤ sc v

/-- The term is dereferenced: its variables are unbound. -/
def Resolved (σ : Store) (t : Tm) : Prop := ∀ w, t.vars w → σ w = none

open Classical in
/-- The scopes after binding a variable of scope l to t. -/
noncomputable def lower (t : Tm) (l : Nat) (sc : Nat → Nat) : Nat → Nat :=
  fun w => if t.vars w then min (sc w) l else sc w

theorem lower_le (t : Tm) (l : Nat) (sc : Nat → Nat) (w : Nat) : lower t l sc w ≤ sc w := by
  unfold lower; split <;> omega

/-- **A binding that passes the check keeps the invariant**: v is unbound, t is
dereferenced and does not contain v (the occurs check). -/
theorem bind_ok {σ sc v t} (h : Ok σ sc) (hv : σ v = none) (hr : Resolved σ t) (hocc : ¬ t.vars v)
    (hf : Fits sc v t) : Ok (set σ v t) (lower t (sc v) sc) := by
  have lv : lower t (sc v) sc v = sc v := by simp [lower, hocc]
  intro u tu hu
  by_cases e : u = v
  · subst e
    simp only [set, ite_true, Option.some.injEq] at hu
    subst hu
    rw [lv]
    refine ⟨hf, fun w hw => ?_⟩
    simp only [lower, hw, ite_true]
    omega
  · simp only [set, e, ite_false] at hu
    have hu' : ¬ t.vars u := fun hw => by simp [hr u hw] at hu
    have lu : lower t (sc v) sc u = sc u := by simp [lower, hu']
    rw [lu]
    obtain ⟨h1, h2⟩ := h u tu hu
    exact ⟨h1, fun w hw => Nat.le_trans (lower_le t (sc v) sc w) (h2 w hw)⟩

/-- What a run of the program does to the bindings: bindings that pass the
check, and undoing bindings on backtracking (which keeps the lowered scopes). -/
inductive Run : Store → (Nat → Nat) → Store → (Nat → Nat) → Prop
  | refl {σ sc} : Run σ sc σ sc
  | bind {σ sc σ' sc' v t} : Run σ sc σ' sc' → σ' v = none → Resolved σ' t → ¬ t.vars v →
      Fits sc' v t → Run σ sc (set σ' v t) (lower t (sc' v) sc')
  | undo {σ sc σ' sc' v} : Run σ sc σ' sc' → Run σ sc (fun w => if w = v then none else σ' w) sc'

theorem Run.ok {σ sc σ' sc'} (r : Run σ sc σ' sc') (h : Ok σ sc) : Ok σ' sc' ∧ ∀ w, sc' w ≤ sc w := by
  induction r with
  | refl => exact ⟨h, fun _ => Nat.le_refl _⟩
  | bind _ hv hr hocc hf ih =>
    exact ⟨bind_ok ih.1 hv hr hocc hf, fun w => Nat.le_trans (lower_le _ _ _ w) (ih.2 w)⟩
  | @undo σ' sc' v _ ih =>
    refine ⟨fun u tu hu => ?_, ih.2⟩
    by_cases e : u = v
    · simp [e] at hu
    · simp only [e, ite_false] at hu; exact ih.1 u tu hu

/-- **The constant of a pi does not escape**: if c is newer than the variable v,
no run makes c part of the value of v. -/
theorem no_escape {σ sc σ' sc' v c} (h : Ok σ sc) (r : Run σ sc σ' sc') (newer : sc v < c) :
    ¬ Reach σ' v c := by
  intro hr
  obtain ⟨h', hle⟩ := r.ok h
  have := reach_scope h' hr
  have := hle v
  omega

/-- **The check is needed**: a binding that fails it would put a constant newer
than v into the value of v. -/
theorem check_needed {σ sc v t} (hf : ¬ Fits sc v t) : ∃ c, Reach (set σ v t) v c ∧ sc v < c := by
  unfold Fits at hf
  obtain ⟨c, hc⟩ := Classical.not_forall.1 hf
  obtain ⟨hc, hlt⟩ := Classical.not_imp.1 hc
  exact ⟨c, .here (by simp [set]) hc, by omega⟩

end Edoxa.Scope
