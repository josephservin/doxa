/-
The compilation scheme of edoxac (src/codegen/codegen.cpp) against SLD resolution.

`Goal` abstracts from terms: a state `S` is whatever the bindings are, and a
primitive goal (unification, a builtin) maps a state to at most one new state.

* `ans`  the answers of a goal in order, by depth-first left-to-right search
* `Sld`  derivability (SLD resolution, any order, any clause)
* `cps`  the generated code: success continuations, status 0 to backtrack, and
         barriers to cut the choices of a condition
* `tl`, `dir`, `run`  the direct entries with last calls performed in a loop
-/
namespace Edoxa.Cps

inductive Goal (S : Type) (ι : Type) where
  | prim (f : S → Option S)
  | conj (a b : Goal S ι)
  | disj (a b : Goal S ι)
  | ite (c t e : Goal S ι)
  | call (p : ι)

/-- A program gives each predicate (of any type ι) its body: the disjunction of its clauses. -/
abbrev Prog (S ι : Type) := ι → Goal S ι

variable {S ι : Type}

/-- Apply `f` to each state and concatenate the answers. -/
def collect (f : S → Option (List S)) : List S → Option (List S)
  | [] => some []
  | x :: xs =>
    match f x, collect f xs with
    | some a, some b => some (a ++ b)
    | _, _ => none

/-- The answers in order; `none` when the search is deeper than `n` calls. -/
def ans (P : Prog S ι) : Nat → Goal S ι → S → Option (List S)
  | _, .prim f, s => some (f s).toList
  | n, .conj a b, s =>
    match ans P n a s with
    | some l => collect (ans P n b) l
    | none => none
  | n, .disj a b, s =>
    match ans P n a s, ans P n b s with
    | some x, some y => some (x ++ y)
    | _, _ => none
  | n, .ite c t e, s =>
    match ans P n c s with
    | none => none
    | some [] => ans P n e s
    | some (x :: _) => ans P n t x
  | 0, .call _, _ => none
  | n + 1, .call p, s => ans P n (P p) s
termination_by n g => (n, sizeOf g)

/-! ### Agreement with SLD resolution, for programs without conditionals -/

inductive Sld (P : Prog S ι) : Goal S ι → S → S → Prop
  | prim {f s s'} : f s = some s' → Sld P (.prim f) s s'
  | conj {a b s m s'} : Sld P a s m → Sld P b m s' → Sld P (.conj a b) s s'
  | left {a b s s'} : Sld P a s s' → Sld P (.disj a b) s s'
  | right {a b s s'} : Sld P b s s' → Sld P (.disj a b) s s'
  | call {p s s'} : Sld P (P p) s s' → Sld P (.call p) s s'

def Pure : Goal S ι → Prop
  | .prim _ => True
  | .conj a b => Pure a ∧ Pure b
  | .disj a b => Pure a ∧ Pure b
  | .ite _ _ _ => False
  | .call _ => True

theorem mem_collect {f : S → Option (List S)} {l r : List S} (h : collect f l = some r) (y : S) :
    y ∈ r ↔ ∃ x ∈ l, ∃ a, f x = some a ∧ y ∈ a := by
  induction l generalizing r with
  | nil => simp [collect] at h; subst h; simp
  | cons x xs ih =>
    simp only [collect] at h
    split at h
    · rename_i a b ha hb
      cases h
      simp only [List.mem_append, ih hb, List.mem_cons, exists_eq_or_imp, ha, Option.some.injEq,
        exists_eq_left']
    · cases h

/-- Every element reached by `collect` has answers. -/
theorem collect_some {f : S → Option (List S)} {l r : List S} (h : collect f l = some r)
    {x : S} (hx : x ∈ l) : ∃ a, f x = some a := by
  induction l generalizing r with
  | nil => cases hx
  | cons z zs ih =>
    simp only [collect] at h
    split at h
    · rename_i a b ha hb
      cases hx with
      | head => exact ⟨a, ha⟩
      | tail _ hx => exact ih hb hx
    · cases h

/-- Goals without conditionals, closed under their parts and under calls. -/
structure Closed (P : Prog S ι) (G : Goal S ι → Prop) : Prop where
  conj : ∀ {a b}, G (.conj a b) → G a ∧ G b
  disj : ∀ {a b}, G (.disj a b) → G a ∧ G b
  ite : ∀ {c t e}, ¬ G (.ite c t e)
  call : ∀ {p}, G (.call p) → G (P p)

/-- Soundness: every answer is derivable. -/
theorem ans_sound_of {P : Prog S ι} {G : Goal S ι → Prop} (hG : Closed P G) (n : Nat) (g : Goal S ι)
    (hg : G g) (s : S) (l : List S) (h : ans P n g s = some l) : ∀ s' ∈ l, Sld P g s s' := by
  match n, g with
  | _, .prim f =>
    simp only [ans, Option.some.injEq] at h; subst h
    intro s' hs; exact .prim (by simpa using hs)
  | n, .conj a b =>
    simp only [ans] at h
    split at h
    · rename_i la ha
      intro s' hs
      obtain ⟨x, hx, r, hr, hm⟩ := (mem_collect h s').1 hs
      exact .conj (ans_sound_of hG n a (hG.conj hg).1 s la ha x hx) (ans_sound_of hG n b (hG.conj hg).2 x r hr s' hm)
    · cases h
  | n, .disj a b =>
    simp only [ans] at h
    split at h
    · rename_i x y hx hy
      cases h
      intro s' hs
      rcases List.mem_append.1 hs with hs | hs
      · exact .left (ans_sound_of hG n a (hG.disj hg).1 s x hx s' hs)
      · exact .right (ans_sound_of hG n b (hG.disj hg).2 s y hy s' hs)
    · cases h
  | _, .ite _ _ _ => exact (hG.ite hg).elim
  | 0, .call _ => simp [ans] at h
  | n + 1, .call p =>
    simp only [ans] at h
    intro s' hs
    exact .call (ans_sound_of hG n (P p) (hG.call hg) s l h s' hs)
termination_by (n, sizeOf g)

/-- Soundness: every answer is derivable. -/
theorem ans_sound {P : Prog S ι} (hP : ∀ p, Pure (P p)) (n : Nat) (g : Goal S ι) (hg : Pure g) (s : S)
    (l : List S) (h : ans P n g s = some l) : ∀ s' ∈ l, Sld P g s s' := by
  match n, g with
  | _, .prim f =>
    simp only [ans, Option.some.injEq] at h; subst h
    intro s' hs; exact .prim (by simpa using hs)
  | n, .conj a b =>
    simp only [ans] at h
    split at h
    · rename_i la ha
      intro s' hs
      obtain ⟨x, hx, r, hr, hm⟩ := (mem_collect h s').1 hs
      exact .conj (ans_sound hP n a hg.1 s la ha x hx) (ans_sound hP n b hg.2 x r hr s' hm)
    · cases h
  | n, .disj a b =>
    simp only [ans] at h
    split at h
    · rename_i x y hx hy
      cases h
      intro s' hs
      rcases List.mem_append.1 hs with hs | hs
      · exact .left (ans_sound hP n a hg.1 s x hx s' hs)
      · exact .right (ans_sound hP n b hg.2 s y hy s' hs)
    · cases h
  | _, .ite _ _ _ => exact hg.elim
  | 0, .call _ => simp [ans] at h
  | n + 1, .call p =>
    simp only [ans] at h
    intro s' hs
    exact .call (ans_sound hP n (P p) (hP p) s l h s' hs)
termination_by (n, sizeOf g)

/-- Completeness: when the search is finite it finds every derivable answer. -/
theorem ans_complete {P : Prog S ι} {g : Goal S ι} {s s' : S} (d : Sld P g s s') :
    ∀ {n l}, ans P n g s = some l → s' ∈ l := by
  induction d with
  | prim hf => intro n l h; simp only [ans, Option.some.injEq] at h; subst h; simp [hf]
  | conj _ _ iha ihb =>
    intro n l h
    simp only [ans] at h
    split at h
    · rename_i la ha
      obtain ⟨r, hr⟩ := collect_some h (iha ha)
      exact (mem_collect h _).2 ⟨_, iha ha, r, hr, ihb hr⟩
    · cases h
  | left _ ih =>
    intro n l h
    simp only [ans] at h
    split at h
    · rename_i hx hy; cases h; exact List.mem_append_left _ (ih hx)
    · cases h
  | right _ ih =>
    intro n l h
    simp only [ans] at h
    split at h
    · rename_i hx hy; cases h; exact List.mem_append_right _ (ih hy)
    · cases h
  | call _ ih =>
    intro n l h
    cases n with
    | zero => simp [ans] at h
    | succ n => simp only [ans] at h; exact ih h

/-! ### The generated code

A continuation gets the barrier counter and the state, and returns a status:
0 asks for another solution, anything else unwinds the stack up to the code
that recognises it. A conditional takes the next barrier `b + 1`; when the
`then` branch has no more solutions, its continuation returns the barrier,
which cuts the remaining solutions of the condition. -/

abbrev Cont (S : Type) := Nat → S → Option Nat

def cps (P : Prog S ι) : Nat → Goal S ι → S → Nat → Cont S → Option Nat
  | _, .prim f, s, b, k =>
    match f s with
    | some s' => k b s'
    | none => some 0
  | n, .conj a c, s, b, k => cps P n a s b fun b' s' => cps P n c s' b' k
  | n, .disj a c, s, b, k =>
    match cps P n a s b k with
    | some 0 => cps P n c s b k
    | r => r
  | n, .ite c t e, s, b, k =>
    match cps P n c s (b + 1) fun b' s' =>
        match cps P n t s' b' k with
        | some 0 => some (b + 1)
        | r => r with
    | some 0 => cps P n e s (b + 1) k
    | some st => if st = b + 1 then some 0 else some st
    | none => none
  | 0, .call _, _, _, _ => none
  | n + 1, .call p, s, b, k => cps P n (P p) s b k
termination_by n g => (n, sizeOf g)

/-- Passing the answers to `k` in order, until a nonzero status, gives `st`.
The statuses of `k` are barriers that existed before (at most `b`). -/
inductive Runs (k : Cont S) (b : Nat) : List S → Nat → Prop
  | nil : Runs k b [] 0
  | stop {x xs st} : (∀ b', b ≤ b' → k b' x = some st) → st ≠ 0 → st ≤ b → Runs k b (x :: xs) st
  | next {x xs st} : (∀ b', b ≤ b' → k b' x = some 0) → Runs k b xs st → Runs k b (x :: xs) st

theorem Runs.le {k : Cont S} {b l st} (h : Runs k b l st) : st ≤ b := by
  induction h with
  | nil => exact Nat.zero_le _
  | stop _ _ h => exact h
  | next _ _ ih => exact ih

theorem Runs.mono {k : Cont S} {b c l st} (h : Runs k b l st) (hb : b ≤ c) : Runs k c l st := by
  induction h with
  | nil => exact .nil
  | stop h h0 hl => exact .stop (fun b' hb' => h b' (Nat.le_trans hb hb')) h0 (Nat.le_trans hl hb)
  | next h _ ih => exact .next (fun b' hb' => h b' (Nat.le_trans hb hb')) ih

theorem Runs.split {k : Cont S} {b st} {x y : List S} (h : Runs k b (x ++ y) st) :
    (Runs k b x st ∧ st ≠ 0) ∨ (Runs k b x 0 ∧ Runs k b y st) := by
  induction x with
  | nil => exact .inr ⟨.nil, h⟩
  | cons z zs ih =>
    cases h with
    | stop h h0 hl => exact .inl ⟨.stop h h0 hl, h0⟩
    | next h hr =>
      rcases ih hr with ⟨h1, h0⟩ | ⟨h1, h2⟩
      · exact .inl ⟨.next h h1, h0⟩
      · exact .inr ⟨.next h h1, h2⟩

/-- **Correctness of the scheme.** If the search for `g` is finite with answers
`l`, the compiled goal calls its continuation on the elements of `l`, in order,
until one returns a nonzero status, and returns that status (0 after the last
one). -/
theorem cps_correct (P : Prog S ι) (n : Nat) (g : Goal S ι) (s : S) (l : List S) (b st : Nat)
    (k : Cont S) (h : ans P n g s = some l) (hk : Runs k b l st) :
    ∀ c, b ≤ c → cps P n g s c k = some st := by
  intro c hc
  match n, g with
  | _, .prim f =>
    simp only [ans, Option.some.injEq] at h; subst h
    simp only [cps]
    cases hf : f s with
    | none => simp only [hf, Option.toList] at hk ⊢; cases hk; rfl
    | some x =>
      simp only [hf, Option.toList] at hk ⊢
      cases hk with
      | stop h _ _ => exact h c hc
      | next h hr => cases hr; exact h c hc
  | n, .conj a d =>
    simp only [ans] at h
    split at h
    · rename_i la ha
      simp only [cps]
      refine cps_correct P n a s la b st _ ha ?_ c hc
      clear ha
      induction la generalizing l with
      | nil => simp only [collect, Option.some.injEq] at h; subst h; cases hk; exact .nil
      | cons x xs ih =>
        simp only [collect] at h
        split at h
        · rename_i r1 r2 h1 h2
          cases h
          rcases hk.split with ⟨hk1, h0⟩ | ⟨hk1, hk2⟩
          · exact .stop (cps_correct P n d x r1 b st k h1 hk1) h0 hk1.le
          · exact .next (cps_correct P n d x r1 b 0 k h1 hk1) (ih _ hk2 h2)
        · cases h
    · cases h
  | n, .disj a d =>
    simp only [ans] at h
    split at h
    · rename_i x y hx hy
      cases h
      simp only [cps]
      rcases hk.split with ⟨h1, h0⟩ | ⟨h1, h2⟩
      · rw [cps_correct P n a s x b st k hx h1 c hc]
        cases st with
        | zero => exact (h0 rfl).elim
        | succ _ => rfl
      · rw [cps_correct P n a s x b 0 k hx h1 c hc]
        exact cps_correct P n d s y b st k hy h2 c hc
    · cases h
  | n, .ite q t e =>
    simp only [ans] at h
    simp only [cps]
    split at h
    · cases h
    · rename_i hq
      rw [cps_correct P n q s [] (c + 1) 0 _ hq .nil (c + 1) (Nat.le_refl _)]
      exact cps_correct P n e s l b st k h hk (c + 1) (Nat.le_succ_of_le hc)
    · rename_i x xs hq
      have ht := cps_correct P n t x l b st k h hk
      have hst := hk.le
      by_cases h0 : st = 0
      · subst h0
        rw [cps_correct P n q s (x :: xs) (c + 1) (c + 1) _ hq
          (.stop (fun b' hb' => by simp [ht b' (by omega)]) (by omega) (Nat.le_refl _))
          (c + 1) (Nat.le_refl _)]
        simp
      · rw [cps_correct P n q s (x :: xs) (c + 1) st _ hq
          (.stop (fun b' hb' => by
            rw [ht b' (by omega)]
            cases st with
            | zero => exact (h0 rfl).elim
            | succ _ => rfl) h0 (by omega))
          (c + 1) (Nat.le_refl _)]
        cases st with
        | zero => exact (h0 rfl).elim
        | succ m => simp only; rw [ite_eq_right (by omega)]
  | 0, .call _ => simp [ans] at h
  | n + 1, .call p =>
    simp only [ans] at h
    simp only [cps]
    exact cps_correct P n (P p) s l b st k h hk c hc
termination_by (n, sizeOf g)

/-- Committing to the first solution (`main`, calls of closures): the status is
1 exactly when there is an answer. -/
theorem commit_correct (P : Prog S ι) (n : Nat) (g : Goal S ι) (s : S) (l : List S)
    (h : ans P n g s = some l) :
    cps P n g s 1 (fun _ _ => some 1) = some (if l = [] then 0 else 1) := by
  refine cps_correct P n g s l 1 _ _ h ?_ 1 (Nat.le_refl _)
  cases l with
  | nil => exact .nil
  | cons x xs => exact .stop (fun _ _ => rfl) (by simp) (by simp)

/-! ### Procedures with at most one solution: last calls in a loop

The direct entry of such a procedure runs its body; a call in the last position
is not made but returned (status 2, `edoxa_tail`), and `edoxa_run` performs it after
the frame of the body is gone. -/

inductive Res (S ι : Type) where
  | fail
  | ok (s : S)
  | tail (p : ι) (s : S)

mutual
  /-- The body, in last position. -/
  def tl (P : Prog S ι) : Nat → Goal S ι → S → Option (Res S ι)
    | _, .prim f, s =>
      match f s with
      | some x => some (.ok x)
      | none => some .fail
    | n, .conj a b, s =>
      match dir P n a s with
      | some (some x) => tl P n b x
      | some none => some .fail
      | none => none
    | _, .disj _ _, _ => none -- not a procedure with at most one solution
    | n, .ite c t e, s =>
      match dir P n c s with
      | some (some x) => tl P n t x
      | some none => tl P n e s
      | none => none
    | _, .call p, s => some (.tail p s)
  termination_by n g => (n, sizeOf g + 1, 0)

  /-- A goal that is not in last position: its first solution. -/
  def dir (P : Prog S ι) : Nat → Goal S ι → S → Option (Option S)
    | n, g, s =>
      match tl P n g s with
      | some (.ok x) => some (some x)
      | some .fail => some none
      | some (.tail p x) => run P n p x
      | none => none
  termination_by n g => (n, sizeOf g + 1, 1)

  /-- `edoxa_run`: the loop. -/
  def run (P : Prog S ι) : Nat → ι → S → Option (Option S)
    | 0, _, _ => none
    | n + 1, p, s => dir P n (P p) s
  termination_by n => (n, 0, 0)
end

def NoDisj : Goal S ι → Prop
  | .prim _ => True
  | .conj a b => NoDisj a ∧ NoDisj b
  | .disj _ _ => False
  | .ite c t e => NoDisj c ∧ NoDisj t ∧ NoDisj e
  | .call _ => True

/-- The loop computes the same single answer as the search. -/
theorem dir_correct {P : Prog S ι} (hP : ∀ p, NoDisj (P p)) (n : Nat) (g : Goal S ι) (hg : NoDisj g)
    (s : S) (l : List S) (h : ans P n g s = some l) :
    ∃ r : Option S, l = r.toList ∧ dir P n g s = some r := by
  match n, g with
  | n, .prim f =>
    simp only [ans, Option.some.injEq] at h
    refine ⟨f s, h.symm, ?_⟩
    simp only [dir, tl]
    cases f s <;> rfl
  | n, .conj a b =>
    simp only [ans] at h
    split at h
    · rename_i la ha
      obtain ⟨r, hr, hd⟩ := dir_correct hP n a hg.1 s la ha
      subst hr
      cases r with
      | none =>
        simp only [Option.toList, collect, Option.some.injEq] at h
        exact ⟨none, h.symm, by rw [dir, tl]; simp [hd]⟩
      | some x =>
        simp only [Option.toList, collect] at h
        split at h
        · rename_i u v hu hv
          cases hv; cases h
          obtain ⟨r, hr, he⟩ := dir_correct hP n b hg.2 x u hu
          refine ⟨r, by simpa using hr, ?_⟩
          rw [dir] at he ⊢; rw [tl]; simpa [hd] using he
        · cases h
    · cases h
  | _, .disj _ _ => exact hg.elim
  | n, .ite c t e =>
    simp only [ans] at h
    split at h
    · cases h
    · rename_i hc
      obtain ⟨r, hr, hd⟩ := dir_correct hP n c hg.1 s [] hc
      cases r with
      | some x => simp at hr
      | none =>
        obtain ⟨r, hr, he⟩ := dir_correct hP n e hg.2.2 s l h
        refine ⟨r, hr, ?_⟩
        rw [dir] at he ⊢; rw [tl]; simpa [hd] using he
    · rename_i x xs hc
      obtain ⟨r, hr, hd⟩ := dir_correct hP n c hg.1 s _ hc
      cases r with
      | none => simp at hr
      | some y =>
        simp only [Option.toList, List.cons.injEq] at hr
        obtain ⟨rfl, _⟩ := hr
        obtain ⟨r, hr, he⟩ := dir_correct hP n t hg.2.1 x l h
        refine ⟨r, hr, ?_⟩
        rw [dir] at he ⊢; rw [tl]; simpa [hd] using he
  | 0, .call _ => simp [ans] at h
  | n + 1, .call p =>
    simp only [ans] at h
    obtain ⟨r, hr, hd⟩ := dir_correct hP n (P p) (hP p) s l h
    exact ⟨r, hr, by rw [dir, tl]; simpa [run] using hd⟩
termination_by (n, sizeOf g)

end Edoxa.Cps
