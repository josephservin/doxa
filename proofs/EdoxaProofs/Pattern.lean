/-
Higher-order patterns (runtime/term.cpp: solveApp, newLam).

F(c 0, ..., c (n-1)) = t, where the c i are distinct constants that F may not
contain, is solved by the abstraction over new parameters p i whose body is t
with c i replaced by p i. Applying an abstraction replaces its parameters.
The theorems: this is a solution, it is the only one (so it is most general),
and there is none when t contains a constant that is neither visible to F nor
among the c i.

Terms are trees over constants. Nested binders are not modelled: the runtime
represents them with parameters that occur nowhere else, for which replacement
is the same structural recursion.
-/
namespace Edoxa.Pattern

inductive Tm where
  | const (c : Nat)
  | app (f a : Tm)

def Tm.consts : Tm → Nat → Prop
  | .const c, x => x = c
  | .app f a, x => f.consts x ∨ a.consts x

def Tm.map (r : Nat → Nat) : Tm → Tm
  | .const c => .const (r c)
  | .app f a => .app (f.map r) (a.map r)

open Classical in
/-- Replace `a i` by `b i` and leave the rest. -/
noncomputable def repl {n : Nat} (a b : Fin n → Nat) (x : Nat) : Nat :=
  if h : ∃ i, a i = x then b h.choose else x

variable {n : Nat} {a b c p : Fin n → Nat}

def Inj (a : Fin n → Nat) : Prop := ∀ i j, a i = a j → i = j

theorem repl_at (ha : Inj a) (i : Fin n) : repl a b (a i) = b i := by
  have h : ∃ j, a j = a i := ⟨i, rfl⟩
  unfold repl
  rw [dite_eq_left h, ha _ _ h.choose_spec]

theorem repl_off {x : Nat} (h : ∀ i, a i ≠ x) : repl a b x = x := by
  unfold repl
  rw [dite_eq_right (fun ⟨i, hi⟩ => h i hi)]

/-- Replacing `a` by `b` and back is the identity where `b` does not occur. -/
theorem map_back (ha : Inj a) (hb : Inj b) (t : Tm) (h : ∀ i, ¬ t.consts (b i)) :
    (t.map (repl a b)).map (repl b a) = t := by
  induction t with
  | const x =>
    simp only [Tm.map]
    congr 1
    by_cases hx : ∃ i, a i = x
    · obtain ⟨i, rfl⟩ := hx
      rw [repl_at ha, repl_at hb]
    · have h1 : repl a b x = x := repl_off fun i hi => hx ⟨i, hi⟩
      rw [h1]
      exact repl_off fun i hi => h i hi.symm.symm
  | app f g ihf ihg =>
    simp only [Tm.map]
    rw [ihf fun i hi => h i (.inl hi), ihg fun i hi => h i (.inr hi)]

/-- The body of the solution. -/
noncomputable def body (c p : Fin n → Nat) (t : Tm) : Tm := t.map (repl c p)

/-- `(p 0 \ ... p (n-1) \ u)` applied to `c 0, ..., c (n-1)`. -/
noncomputable def apply (u : Tm) (p c : Fin n → Nat) : Tm := u.map (repl p c)

/-- **It solves the equation** (the parameters are new: not in t). -/
theorem solution (hc : Inj c) (hp : Inj p) (t : Tm) (new : ∀ i, ¬ t.consts (p i)) :
    apply (body c p t) p c = t := map_back hc hp t new

/-- **It is the only solution**: any body without the constants c i. -/
theorem unique (hc : Inj c) (hp : Inj p) (t u : Tm) (scope : ∀ i, ¬ u.consts (c i))
    (h : apply u p c = t) : u = body c p t := by
  subst h
  exact (map_back hp hc u scope).symm

theorem consts_map {r : Nat → Nat} {t : Tm} {y : Nat} (h : (t.map r).consts y) :
    ∃ x, t.consts x ∧ y = r x := by
  induction t with
  | const x => exact ⟨x, rfl, h⟩
  | app f g ihf ihg =>
    rcases h with h | h
    · obtain ⟨x, hx, e⟩ := ihf h; exact ⟨x, .inl hx, e⟩
    · obtain ⟨x, hx, e⟩ := ihg h; exact ⟨x, .inr hx, e⟩

/-- The solution respects the scope of F: every constant of its body is a
parameter or a constant of t other than the c i. -/
theorem body_scope (hc : Inj c) {t : Tm} {y : Nat} (h : (body c p t).consts y) :
    (∃ i, y = p i) ∨ (t.consts y ∧ ∀ i, c i ≠ y) := by
  obtain ⟨x, hx, rfl⟩ := consts_map h
  by_cases hi : ∃ i, c i = x
  · obtain ⟨i, rfl⟩ := hi
    exact .inl ⟨i, repl_at hc i⟩
  · have e : repl c p x = x := repl_off fun i h' => hi ⟨i, h'⟩
    rw [e]
    exact .inr ⟨hx, fun i h' => hi ⟨i, h'⟩⟩

/-- **Failure is right**: if t contains a constant d that F may not contain and
that is not an argument, there is no solution. -/
theorem no_solution (hp : Inj p) (t u : Tm) (visible : Nat → Prop) (d : Nat) (hd : t.consts d)
    (hv : ¬ visible d) (hc : ∀ i, c i ≠ d)
    (scope : ∀ x, u.consts x → visible x ∨ ∃ i, p i = x) : apply u p c ≠ t := by
  intro h
  subst h
  obtain ⟨x, hx, e⟩ := consts_map hd
  rcases Classical.em (∃ i, p i = x) with ⟨i, rfl⟩ | hn
  · rw [repl_at hp] at e; exact hc i e.symm
  · rw [repl_off fun i h' => hn ⟨i, h'⟩] at e
    subst e
    exact (scope d hx).elim hv hn

end Edoxa.Pattern
