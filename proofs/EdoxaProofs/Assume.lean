import EdoxaProofs.Cps

/-
Implication goals `D => G` (src/codegen/codegen.cpp: Goal::Assume;
runtime/sched.cpp: edoxa_assume, edoxa_assumed, edoxa_ctx_get, edoxa_ctx_set).

`assume p d g` proves g with the clause `p :- d` added to the program. A call of
p tries the assumed clauses of p, newest first, then those of the program.

The generated code keeps the assumed clauses in a variable of the process
(`ctx`), not in an argument. For `D => G` it saves ctx, pushes D, and runs G
with a continuation that sets ctx back to the saved value while the goals after
the implication run, and to what it was inside G when they return (to look
for another solution of G). After G it sets ctx back to the saved value.

* `tr`              the meaning: a goal under a context is a goal of a program
                    whose predicates are pairs (p, context), so `Cps.lean` applies
* `sld_iff`         this meaning agrees with the proof rules of `=>` (the
                    context grows for G; a call may use an assumed clause)
* `assume_sound`, `assume_complete`  the search finds exactly those answers
* `machine_correct` **the code with a mutable ctx computes the same as the
                    goal under its context**, and leaves ctx as it found it
* `code_correct`    so it calls its continuation on the answers in order
-/
namespace Edoxa.Assume

open Edoxa.Cps (Cont Runs)

inductive AGoal (S : Type) where
  | prim (f : S → Option S)
  | conj (a b : AGoal S)
  | disj (a b : AGoal S)
  | ite (c t e : AGoal S)
  | call (p : Nat)
  | assume (p : Nat) (d g : AGoal S)

/-- The assumed clauses, newest first: a predicate and a body. -/
abbrev Ctx (S : Type) := List (Nat × AGoal S)

abbrev AProg (S : Type) := Nat → AGoal S

variable {S : Type}

/-- The clauses of p: those of L that are for p, in order, then the program's. -/
def alts (P : AProg S) (p : Nat) : Ctx S → AGoal S
  | [] => P p
  | (q, d) :: r => if q = p then .disj d (alts P p r) else alts P p r

/-- A goal under a context, as a goal whose calls name the context. -/
def tr (Γ : Ctx S) : AGoal S → Cps.Goal S (Nat × Ctx S)
  | .prim f => .prim f
  | .conj a b => .conj (tr Γ a) (tr Γ b)
  | .disj a b => .disj (tr Γ a) (tr Γ b)
  | .ite c t e => .ite (tr Γ c) (tr Γ t) (tr Γ e)
  | .call p => .call (p, Γ)
  | .assume p d g => tr ((p, d) :: Γ) g

/-- The program over pairs: p under Γ runs the clauses of p, under Γ. -/
def prog (P : AProg S) : Cps.Prog S (Nat × Ctx S) := fun pc => tr pc.2 (alts P pc.1 pc.2)

/-! ### The proof rules -/

inductive ASld (P : AProg S) : Ctx S → AGoal S → S → S → Prop
  | prim {Γ f s s'} : f s = some s' → ASld P Γ (.prim f) s s'
  | conj {Γ a b s m s'} : ASld P Γ a s m → ASld P Γ b m s' → ASld P Γ (.conj a b) s s'
  | left {Γ a b s s'} : ASld P Γ a s s' → ASld P Γ (.disj a b) s s'
  | right {Γ a b s s'} : ASld P Γ b s s' → ASld P Γ (.disj a b) s s'
  /-- a clause of the program -/
  | prog {Γ p s s'} : ASld P Γ (P p) s s' → ASld P Γ (.call p) s s'
  /-- an assumed clause -/
  | assumed {Γ p d s s'} : (p, d) ∈ Γ → ASld P Γ d s s' → ASld P Γ (.call p) s s'
  /-- `D => G`: G with D added -/
  | assume {Γ p d g s s'} : ASld P ((p, d) :: Γ) g s s' → ASld P Γ (.assume p d g) s s'

theorem alts_of_assumed {P : AProg S} {Γ : Ctx S} {p d s s'} :
    ∀ {L : Ctx S}, (p, d) ∈ L → Cps.Sld (prog P) (tr Γ d) s s' → Cps.Sld (prog P) (tr Γ (alts P p L)) s s'
  | (q, e) :: r, hm, h => by
    simp only [alts]
    rcases List.mem_cons.1 hm with he | hm
    · cases he; simp only [ite_true, tr]; exact .left h
    · split
      · simp only [tr]; exact .right (alts_of_assumed hm h)
      · exact alts_of_assumed hm h

theorem alts_of_prog {P : AProg S} {Γ : Ctx S} {p s s'} (h : Cps.Sld (prog P) (tr Γ (P p)) s s') :
    ∀ {L : Ctx S}, Cps.Sld (prog P) (tr Γ (alts P p L)) s s'
  | [] => h
  | (q, _) :: r => by
    simp only [alts]
    split
    · simp only [tr]; exact .right (alts_of_prog h)
    · exact alts_of_prog h

theorem to_sld {P : AProg S} {Γ g s s'} (h : ASld P Γ g s s') : Cps.Sld (prog P) (tr Γ g) s s' := by
  induction h with
  | prim hf => exact .prim hf
  | conj _ _ iha ihb => exact .conj iha ihb
  | left _ ih => exact .left ih
  | right _ ih => exact .right ih
  | prog _ ih => exact .call (alts_of_prog ih)
  | assumed hm _ ih => exact .call (alts_of_assumed hm ih)
  | assume _ ih => exact ih

theorem of_alts {P : AProg S} {Γ : Ctx S} {p s s'} :
    ∀ {L : Ctx S}, (∀ x ∈ L, x ∈ Γ) → ASld P Γ (alts P p L) s s' → ASld P Γ (.call p) s s'
  | [], _, h => .prog h
  | (q, d) :: r, hL, h => by
    simp only [alts] at h
    split at h
    · rename_i e
      subst e
      cases h with
      | left h => exact .assumed (hL _ (.head _)) h
      | right h => exact of_alts (fun x hx => hL x (.tail _ hx)) h
    · exact of_alts (fun x hx => hL x (.tail _ hx)) h

/-- Goals that do not begin with an implication. -/
def Plain : AGoal S → Prop
  | .assume _ _ _ => False
  | _ => True

/-- To prove something of every goal with a given translation, it is enough to
prove it of those that do not begin with an implication. -/
theorem peel {P : AProg S} {G : Cps.Goal S (Nat × Ctx S)} {s s'}
    (h : ∀ Γ g, Plain g → tr Γ g = G → ASld P Γ g s s') : ∀ Γ g, tr Γ g = G → ASld P Γ g s s'
  | _, .assume _ _ g, e => .assume (peel h _ g e)
  | Γ, .prim _, e => h Γ _ trivial e
  | Γ, .conj _ _, e => h Γ _ trivial e
  | Γ, .disj _ _, e => h Γ _ trivial e
  | Γ, .ite _ _ _, e => h Γ _ trivial e
  | Γ, .call _, e => h Γ _ trivial e

theorem of_sld {P : AProg S} {G s s'} (h : Cps.Sld (prog P) G s s') : ∀ Γ g, tr Γ g = G → ASld P Γ g s s' := by
  induction h with
  | prim hf =>
    refine peel fun Γ g hg e => ?_
    cases g <;> simp only [tr, Cps.Goal.prim.injEq, reduceCtorEq] at e <;> try exact hg.elim
    subst e; exact .prim hf
  | conj _ _ iha ihb =>
    refine peel fun Γ g hg e => ?_
    cases g <;> simp only [tr, Cps.Goal.conj.injEq, reduceCtorEq] at e <;> try exact hg.elim
    exact .conj (iha _ _ e.1) (ihb _ _ e.2)
  | left _ ih =>
    refine peel fun Γ g hg e => ?_
    cases g <;> simp only [tr, Cps.Goal.disj.injEq, reduceCtorEq] at e <;> try exact hg.elim
    exact .left (ih _ _ e.1)
  | right _ ih =>
    refine peel fun Γ g hg e => ?_
    cases g <;> simp only [tr, Cps.Goal.disj.injEq, reduceCtorEq] at e <;> try exact hg.elim
    exact .right (ih _ _ e.2)
  | @call pc _ _ _ ih =>
    refine peel fun Γ g hg e => ?_
    cases g <;> simp only [tr, Cps.Goal.call.injEq, reduceCtorEq] at e <;> try exact hg.elim
    subst e
    exact of_alts (fun x hx => hx) (ih _ _ rfl)

/-- **The meaning agrees with the proof rules of implication.** -/
theorem sld_iff {P : AProg S} {Γ g s s'} : ASld P Γ g s s' ↔ Cps.Sld (prog P) (tr Γ g) s s' :=
  ⟨to_sld, fun h => of_sld h Γ g rfl⟩

/-! ### The search -/

def PureA : AGoal S → Prop
  | .prim _ => True
  | .conj a b => PureA a ∧ PureA b
  | .disj a b => PureA a ∧ PureA b
  | .ite _ _ _ => False
  | .call _ => True
  | .assume _ d g => PureA d ∧ PureA g

def PureCtx (Γ : Ctx S) : Prop := ∀ x ∈ Γ, PureA x.2

theorem pure_alts {P : AProg S} (hP : ∀ p, PureA (P p)) {p} :
    ∀ {L : Ctx S}, PureCtx L → PureA (alts P p L)
  | [], _ => hP p
  | (q, d) :: r, h => by
    simp only [alts]
    have hr : PureCtx r := fun x hx => h x (.tail _ hx)
    split
    · exact ⟨h _ (.head _), pure_alts hP hr⟩
    · exact pure_alts hP hr

/-- The translations of goals without conditionals, under such contexts. -/
def Good (G : Cps.Goal S (Nat × Ctx S)) : Prop := ∃ Γ g, PureCtx Γ ∧ PureA g ∧ tr Γ g = G

theorem good_plain {G : Cps.Goal S (Nat × Ctx S)} :
    ∀ Γ (g : AGoal S), PureCtx Γ → PureA g → tr Γ g = G → ∃ Γ g, PureCtx Γ ∧ PureA g ∧ Plain g ∧ tr Γ g = G
  | Γ, .assume p d g, hΓ, hg, e => by
    refine good_plain ((p, d) :: Γ) g ?_ hg.2 e
    intro x hx
    rcases List.mem_cons.1 hx with rfl | hx
    · exact hg.1
    · exact hΓ x hx
  | Γ, .prim _, hΓ, hg, e => ⟨Γ, _, hΓ, hg, trivial, e⟩
  | Γ, .conj _ _, hΓ, hg, e => ⟨Γ, _, hΓ, hg, trivial, e⟩
  | Γ, .disj _ _, hΓ, hg, e => ⟨Γ, _, hΓ, hg, trivial, e⟩
  | Γ, .ite _ _ _, hΓ, hg, e => ⟨Γ, _, hΓ, hg, trivial, e⟩
  | Γ, .call _, hΓ, hg, e => ⟨Γ, _, hΓ, hg, trivial, e⟩

theorem closed {P : AProg S} (hP : ∀ p, PureA (P p)) : Cps.Closed (prog P) Good where
  conj := by
    rintro a b ⟨Γ, g, hΓ, hg, e⟩
    obtain ⟨Γ, g, hΓ, hg, hp, e⟩ := good_plain Γ g hΓ hg e
    cases g <;> simp only [tr, Cps.Goal.conj.injEq, reduceCtorEq] at e <;> try exact hp.elim
    exact ⟨⟨Γ, _, hΓ, hg.1, e.1⟩, ⟨Γ, _, hΓ, hg.2, e.2⟩⟩
  disj := by
    rintro a b ⟨Γ, g, hΓ, hg, e⟩
    obtain ⟨Γ, g, hΓ, hg, hp, e⟩ := good_plain Γ g hΓ hg e
    cases g <;> simp only [tr, Cps.Goal.disj.injEq, reduceCtorEq] at e <;> try exact hp.elim
    exact ⟨⟨Γ, _, hΓ, hg.1, e.1⟩, ⟨Γ, _, hΓ, hg.2, e.2⟩⟩
  ite := by
    rintro c t e ⟨Γ, g, hΓ, hg, h⟩
    obtain ⟨Γ, g, hΓ, hg, hp, h⟩ := good_plain Γ g hΓ hg h
    cases g <;> simp only [tr, reduceCtorEq] at h <;> first | exact hp.elim | exact hg.elim
  call := by
    rintro pc ⟨Γ, g, hΓ, hg, e⟩
    obtain ⟨Γ, g, hΓ, hg, hp, e⟩ := good_plain Γ g hΓ hg e
    cases g <;> simp only [tr, Cps.Goal.call.injEq, reduceCtorEq] at e <;> try exact hp.elim
    subst e
    exact ⟨Γ, _, hΓ, pure_alts hP hΓ, rfl⟩

/-- **Soundness**: every answer of a goal under its context is provable. -/
theorem assume_sound {P : AProg S} (hP : ∀ p, PureA (P p)) {Γ g} (hΓ : PureCtx Γ) (hg : PureA g)
    (n : Nat) (s : S) (l : List S) (h : Cps.ans (prog P) n (tr Γ g) s = some l) :
    ∀ s' ∈ l, ASld P Γ g s s' := fun s' hs =>
  sld_iff.2 (Cps.ans_sound_of (closed hP) n _ ⟨Γ, g, hΓ, hg, rfl⟩ s l h s' hs)

/-- **Completeness**: a finite search finds every provable answer. -/
theorem assume_complete {P : AProg S} {Γ g s s'} (d : ASld P Γ g s s') {n l}
    (h : Cps.ans (prog P) n (tr Γ g) s = some l) : s' ∈ l :=
  Cps.ans_complete (sld_iff.1 d) h

/-! ### The generated code: the context in a variable of the process

A continuation gets the barrier counter, the state and the context of the
process, and returns a status and the context as it leaves it. -/

abbrev MCont (S : Type) := Nat → S → Ctx S → Option (Nat × Ctx S)

def cpsM (P : AProg S) : Nat → AGoal S → S → Ctx S → Nat → MCont S → Option (Nat × Ctx S)
  | _, .prim f, s, c, b, k =>
    match f s with
    | some s' => k b s' c
    | none => some (0, c)
  | n, .conj a d, s, c, b, k => cpsM P n a s c b fun b' s' c' => cpsM P n d s' c' b' k
  | n, .disj a d, s, c, b, k =>
    match cpsM P n a s c b k with
    | some (0, c') => cpsM P n d s c' b k
    | r => r
  | n, .ite q t e, s, c, b, k =>
    match cpsM P n q s c (b + 1) fun b' s' c' =>
        match cpsM P n t s' c' b' k with
        | some (0, c'') => some (b + 1, c'')
        | r => r with
    | some (0, c') => cpsM P n e s c' (b + 1) k
    | some (st, c') => if st = b + 1 then some (0, c') else some (st, c')
    | none => none
  | 0, .call _, _, _, _, _ => none
  -- edoxa_assumed, then the clauses of the program, with the context of the process
  | n + 1, .call p, s, c, b, k => cpsM P n (alts P p c) s c b k
  | n, .assume p d g, s, c, b, k =>
    -- saved = ctx_get(); edoxa_assume(D); assumek: { inside = ctx_get();
    -- ctx_set(saved); st = k(); ctx_set(inside) }; Inner(G, assumek); ctx_set(saved)
    let assumek : MCont S := fun b' s' inside =>
      match k b' s' c with
      | some (st, _) => some (st, inside)
      | none => none
    match cpsM P n g s ((p, d) :: c) b assumek with
    | some (st, _) => some (st, c)
    | none => none
termination_by n g => (n, sizeOf g)

/-- A continuation of the code that, called with the context Γ, does what k
does and leaves the context as it was. -/
def Fits (K : MCont S) (k : Cont S) (Γ : Ctx S) : Prop := ∀ b s, K b s Γ = (k b s).map (·, Γ)

/-- **The code with the context in a variable computes what the goal under its
context computes, and leaves the context as it found it.** -/
theorem machine_correct (P : AProg S) (n : Nat) (g : AGoal S) (s : S) (Γ : Ctx S) (b : Nat)
    (K : MCont S) (k : Cont S) (hK : Fits K k Γ) :
    cpsM P n g s Γ b K = (Cps.cps (prog P) n (tr Γ g) s b k).map (·, Γ) := by
  match n, g with
  | _, .prim f =>
    simp only [cpsM, tr, Cps.cps]
    cases f s with
    | some s' => exact hK b s'
    | none => rfl
  | n, .conj a d =>
    simp only [cpsM, tr, Cps.cps]
    exact machine_correct P n a s Γ b _ _ fun b' s' => machine_correct P n d s' Γ b' K k hK
  | n, .disj a d =>
    simp only [cpsM, tr, Cps.cps]
    rw [machine_correct P n a s Γ b K k hK]
    cases h : Cps.cps (prog P) n (tr Γ a) s b k with
    | none => rfl
    | some st =>
      cases st with
      | zero => exact machine_correct P n d s Γ b K k hK
      | succ m => rfl
  | n, .ite q t e =>
    simp only [cpsM, tr, Cps.cps]
    have inner : Fits (fun b' s' c' =>
        match cpsM P n t s' c' b' K with
        | some (0, c'') => some (b + 1, c'')
        | r => r)
        (fun b' s' =>
          match Cps.cps (prog P) n (tr Γ t) s' b' k with
          | some 0 => some (b + 1)
          | r => r) Γ := by
      intro b' s'
      simp only
      rw [machine_correct P n t s' Γ b' K k hK]
      cases Cps.cps (prog P) n (tr Γ t) s' b' k with
      | none => rfl
      | some st => cases st <;> rfl
    rw [machine_correct P n q s Γ (b + 1) _ _ inner]
    cases Cps.cps (prog P) n (tr Γ q) s (b + 1) _ with
    | none => rfl
    | some st =>
      cases st with
      | zero => exact machine_correct P n e s Γ (b + 1) K k hK
      | succ m =>
        simp only [Option.map_some]
        split <;> rfl
  | 0, .call _ => simp [cpsM, tr, Cps.cps]
  | n + 1, .call p =>
    simp only [cpsM, tr, Cps.cps]
    exact machine_correct P n (alts P p Γ) s Γ b K k hK
  | n, .assume p d g =>
    simp only [cpsM, tr]
    have inner : Fits (fun b' s' inside =>
        match K b' s' Γ with
        | some (st, _) => some (st, inside)
        | none => none) k ((p, d) :: Γ) := by
      intro b' s'
      simp only [hK b' s']
      cases k b' s' <;> rfl
    rw [machine_correct P n g s ((p, d) :: Γ) b _ k inner]
    cases Cps.cps (prog P) n (tr ((p, d) :: Γ) g) s b k <;> rfl
termination_by (n, sizeOf g)

/-- **The code of a goal with implications** calls its continuation on the
answers in order until one returns a nonzero status, returns that status, and
leaves the context of the process as it was. -/
theorem code_correct (P : AProg S) (n : Nat) (g : AGoal S) (s : S) (Γ : Ctx S) (l : List S)
    (b st : Nat) (K : MCont S) (k : Cont S) (hK : Fits K k Γ)
    (h : Cps.ans (prog P) n (tr Γ g) s = some l) (hk : Runs k b l st) :
    cpsM P n g s Γ b K = some (st, Γ) := by
  rw [machine_correct P n g s Γ b K k hK, Cps.cps_correct (prog P) n _ s l b st k h hk b (Nat.le_refl _)]
  rfl

end Edoxa.Assume
