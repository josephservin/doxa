/-
The scheduler (runtime/sched.cpp) against reduction in the pi-calculus.

Processes are run from a collection of ready ones; a process that reaches a
choice fires it with a waiting partner, or joins the waiting ones. `Step`
allows any ready process to go next, so it covers every scheduling policy of
the runtime: FIFO order, --seed, --quantum, and --workers (whose communications
are serialised by the scheduler's lock).

Reduction is defined on solutions (multisets of processes, as in the chemical
abstract machine), with restriction creating a name that was not used before.

* `step_sound`   every step of the scheduler is a reduction, or none at all
* `deadlock`     when no process is ready, no reduction is possible: the
                 "deadlock" report and normal termination are both right
* `progress`     while a process is ready the scheduler can go on
-/
namespace Edoxa.Pi

abbrev Name := Nat

mutual
  inductive Proc where
    | stop
    | sum (bs : List Branch)         -- guarded choice; one branch: a prefix
    | par (P Q : Proc)               -- P | Q, and spawn
    | new (P : Name → Proc)          -- nu x\ P
    | call (p : Nat)                 -- a recursive definition; bang is one
  inductive Branch where
    | send (c v : Name) (P : Proc)
    | recv (c : Name) (P : Name → Proc)
    | tau (P : Proc)
end

abbrev Defs := Nat → Proc

/-! ### Reduction -/

/-- A number above all names in use, and the processes side by side. -/
abbrev Soup := Nat × List Proc

inductive Red (D : Defs) : Soup → Soup → Prop
  | stop {n r} : Red D (n, .stop :: r) (n, r)
  | par {n P Q r} : Red D (n, .par P Q :: r) (n, P :: Q :: r)
  | new {n P r} : Red D (n, .new P :: r) (n + 1, P n :: r)
  | call {n p r} : Red D (n, .call p :: r) (n, D p :: r)
  | tau {n bs P r} : .tau P ∈ bs → Red D (n, .sum bs :: r) (n, P :: r)
  | comm {n bs cs c v P Q r} : .send c v P ∈ bs → .recv c Q ∈ cs →
      Red D (n, .sum bs :: .sum cs :: r) (n, P :: Q v :: r)
  | perm {n m l l' k k'} : l.Perm l' → Red D (n, l') (m, k') → k'.Perm k → Red D (n, l) (m, k)

/-- What a solution must contain in order to reduce. -/
inductive Redex : List Proc → Prop
  | stop {r} : Redex (.stop :: r)
  | par {P Q r} : Redex (.par P Q :: r)
  | new {P r} : Redex (.new P :: r)
  | call {p r} : Redex (.call p :: r)
  | tau {bs P r} : .tau P ∈ bs → Redex (.sum bs :: r)
  | comm {bs cs c v P Q r} : .send c v P ∈ bs → .recv c Q ∈ cs → Redex (.sum bs :: .sum cs :: r)

theorem Red.redex {D : Defs} {s t : Soup} (h : Red D s t) : ∃ l, s.2.Perm l ∧ Redex l := by
  induction h with
  | stop => exact ⟨_, .refl _, .stop⟩
  | par => exact ⟨_, .refl _, .par⟩
  | new => exact ⟨_, .refl _, .new⟩
  | call => exact ⟨_, .refl _, .call⟩
  | tau h => exact ⟨_, .refl _, .tau h⟩
  | comm h1 h2 => exact ⟨_, .refl _, .comm h1 h2⟩
  | perm hp _ _ ih =>
    obtain ⟨l, hl, hr⟩ := ih
    exact ⟨l, hp.trans hl, hr⟩

/-! ### The scheduler -/

structure State where
  next : Nat
  ready : List Proc
  wait : List (List Branch)

def State.soup (s : State) : Soup := (s.next, s.ready ++ s.wait.map .sum)

/-- The two choices can communicate. -/
def Match (bs cs : List Branch) : Prop :=
  ∃ c v P Q, (.send c v P ∈ bs ∧ .recv c Q ∈ cs) ∨ (.send c v P ∈ cs ∧ .recv c Q ∈ bs)

def HasTau (bs : List Branch) : Prop := ∃ P, .tau P ∈ bs

inductive Step (D : Defs) : State → State → Prop
  | stop {n q r w} : q.Perm (.stop :: r) → Step D ⟨n, q, w⟩ ⟨n, r, w⟩
  | par {n q r w P Q} : q.Perm (.par P Q :: r) → Step D ⟨n, q, w⟩ ⟨n, r ++ [P, Q], w⟩
  | new {n q r w P} : q.Perm (.new P :: r) → Step D ⟨n, q, w⟩ ⟨n + 1, P n :: r, w⟩
  | call {n q r w p} : q.Perm (.call p :: r) → Step D ⟨n, q, w⟩ ⟨n, D p :: r, w⟩
  | tau {n q r w bs P} : q.Perm (.sum bs :: r) → .tau P ∈ bs → Step D ⟨n, q, w⟩ ⟨n, P :: r, w⟩
  /-- the running process sends to a waiting one -/
  | send {n q r w w' bs cs c v P Q} : q.Perm (.sum bs :: r) → w.Perm (cs :: w') →
      .send c v P ∈ bs → .recv c Q ∈ cs → Step D ⟨n, q, w⟩ ⟨n, P :: r ++ [Q v], w'⟩
  /-- the running process receives from a waiting one -/
  | recv {n q r w w' bs cs c v P Q} : q.Perm (.sum bs :: r) → w.Perm (cs :: w') →
      .recv c Q ∈ bs → .send c v P ∈ cs → Step D ⟨n, q, w⟩ ⟨n, Q v :: r ++ [P], w'⟩
  /-- nothing can fire: it waits -/
  | block {n q r w bs} : q.Perm (.sum bs :: r) → ¬ HasTau bs → (∀ cs ∈ w, ¬ Match bs cs) →
      Step D ⟨n, q, w⟩ ⟨n, r, bs :: w⟩

/-- **Soundness**: a step of the scheduler is one reduction, or leaves the
solution unchanged (when a process starts to wait). -/
theorem step_sound {D : Defs} {s t : State} (h : Step D s t) :
    Red D s.soup t.soup ∨ (s.next = t.next ∧ s.soup.2.Perm t.soup.2) := by
  cases h with
  | stop hq => exact .inl (.perm (hq.append_right _) .stop (.refl _))
  | @par n q r w P Q hq =>
    refine .inl (.perm (hq.append_right _) .par ?_)
    have : (P :: Q :: r).Perm (r ++ [P, Q]) := List.perm_append_comm (l₁ := [P, Q]) (l₂ := r)
    exact this.append_right _
  | new hq => exact .inl (.perm (hq.append_right _) .new (.refl _))
  | call hq => exact .inl (.perm (hq.append_right _) .call (.refl _))
  | tau hq hm => exact .inl (.perm (hq.append_right _) (.tau hm) (.refl _))
  | @send n q r w w' bs cs c v P Q hq hw h1 h2 =>
    refine .inl (.perm (l' := .sum bs :: .sum cs :: (r ++ w'.map .sum)) ?_ (.comm h1 h2) ?_)
    · refine (hq.append (hw.map _)).trans ?_
      exact (List.perm_middle (l₁ := r)).cons _
    · simp only [List.cons_append, List.append_assoc]
      exact ((List.perm_middle (l₁ := r)).symm).cons _
  | @recv n q r w w' bs cs c v P Q hq hw h1 h2 =>
    refine .inl (.perm (l' := .sum cs :: .sum bs :: (r ++ w'.map .sum)) ?_ (.comm h2 h1) ?_)
    · refine (hq.append (hw.map _)).trans ?_
      exact ((List.perm_middle (l₁ := r)).cons _).trans (.swap _ _ _)
    · simp only [List.cons_append, List.append_assoc]
      exact (List.Perm.swap _ _ _).trans (((List.perm_middle (l₁ := r)).symm).cons _)
  | @block n q r w bs hq _ _ =>
    refine .inr ⟨rfl, ?_⟩
    exact (hq.append_right _).trans (List.perm_middle (l₁ := r)).symm

/-! ### Deadlock -/

theorem Match.symm {bs cs : List Branch} (h : Match bs cs) : Match cs bs := by
  obtain ⟨c, v, P, Q, h⟩ := h
  exact ⟨c, v, P, Q, h.symm⟩

/-- No two waiting processes can communicate, and none can go on alone. -/
def Inv (s : State) : Prop :=
  s.wait.Pairwise (fun bs cs => ¬ Match bs cs) ∧ ∀ bs ∈ s.wait, ¬ HasTau bs

theorem Inv.sub {n m q r w w'} {cs : List Branch} (h : Inv ⟨n, q, w⟩) (hw : w.Perm (cs :: w')) :
    Inv ⟨m, r, w'⟩ := by
  have hp := (hw.pairwise_iff (R := fun bs cs => ¬ Match bs cs) (fun h h' => h h'.symm)).1 h.1
  exact ⟨(List.pairwise_cons.1 hp).2, fun bs hb => h.2 bs (hw.mem_iff.2 (.tail _ hb))⟩

theorem step_inv {D : Defs} {s t : State} (hs : Inv s) (h : Step D s t) : Inv t := by
  cases h with
  | stop _ => exact hs
  | par _ => exact hs
  | new _ => exact hs
  | call _ => exact hs
  | tau _ _ => exact hs
  | send _ hw _ _ => exact hs.sub hw
  | recv _ hw _ _ => exact hs.sub hw
  | block _ ht hm =>
    refine ⟨List.pairwise_cons.2 ⟨hm, hs.1⟩, ?_⟩
    intro cs hc
    cases hc with
    | head => exact ht
    | tail _ hc => exact hs.2 cs hc

inductive Steps (D : Defs) : State → State → Prop
  | refl {s} : Steps D s s
  | step {s t u} : Steps D s t → Step D t u → Steps D s u

/-- The program starts with one ready process and nobody waiting. -/
def start (n : Nat) (P : Proc) : State := ⟨n, [P], []⟩

theorem reachable_inv {D : Defs} {n P s} (h : Steps D (start n P) s) : Inv s := by
  induction h with
  | refl => exact ⟨.nil, by simp [start]⟩
  | step _ hs ih => exact step_inv ih hs

/-- With the invariant and no process ready, the solution is irreducible. -/
theorem deadlock_of_inv {D : Defs} {s : State} (hs : Inv s) (hr : s.ready = []) :
    ¬ ∃ t, Red D s.soup t := by
  rintro ⟨t, ht⟩
  obtain ⟨hp, hτ⟩ := hs
  obtain ⟨l, hl, hx⟩ := ht.redex
  have hl : (s.wait.map Proc.sum).Perm l := by simpa [State.soup, hr] using hl
  have isSum : ∀ Q ∈ l, ∃ bs ∈ s.wait, Proc.sum bs = Q := fun Q hQ => by
    simpa using hl.mem_iff.2 hQ
  cases hx with
  | stop => obtain ⟨_, _, e⟩ := isSum _ (.head _); cases e
  | par => obtain ⟨_, _, e⟩ := isSum _ (.head _); cases e
  | new => obtain ⟨_, _, e⟩ := isSum _ (.head _); cases e
  | call => obtain ⟨_, _, e⟩ := isSum _ (.head _); cases e
  | tau hm =>
    obtain ⟨bs, hb, e⟩ := isSum _ (.head _)
    cases e
    exact hτ _ hb ⟨_, hm⟩
  | comm h1 h2 =>
    let R : Proc → Proc → Prop := fun A B => ∀ bs cs, A = .sum bs → B = .sum cs → ¬ Match bs cs
    have hR : (s.wait.map Proc.sum).Pairwise R := by
      rw [List.pairwise_map]
      exact hp.imp fun h bs cs e1 e2 => by cases e1; cases e2; exact h
    have hR := (hl.pairwise_iff (R := R) (fun h bs cs e1 e2 m => h cs bs e2 e1 m.symm)).1 hR
    exact (List.pairwise_cons.1 hR).1 _ (.head _) _ _ rfl rfl ⟨_, _, _, _, .inl ⟨h1, h2⟩⟩

/-- **Deadlock is real**: when no process is ready, the solution is irreducible. -/
theorem deadlock {D : Defs} {n P s} (h : Steps D (start n P) s) (hr : s.ready = []) :
    ¬ ∃ t, Red D s.soup t :=
  deadlock_of_inv (reachable_inv h) hr

/-- **Progress**: a ready process can always take a step. -/
theorem progress {D : Defs} (s : State) (hr : s.ready ≠ []) : ∃ t, Step D s t := by
  obtain ⟨n, q, w⟩ := s
  cases q with
  | nil => exact (hr rfl).elim
  | cons P r =>
    cases P with
    | stop => exact ⟨_, .stop (.refl _)⟩
    | par P Q => exact ⟨_, .par (.refl _)⟩
    | new P => exact ⟨_, .new (.refl _)⟩
    | call p => exact ⟨_, .call (.refl _)⟩
    | sum bs =>
      by_cases ht : HasTau bs
      · obtain ⟨P, hP⟩ := ht
        exact ⟨_, .tau (.refl _) hP⟩
      · by_cases hm : ∃ cs ∈ w, Match bs cs
        · obtain ⟨cs, hc, c, v, P, Q, hm⟩ := hm
          obtain ⟨a, b, rfl⟩ := List.append_of_mem hc
          have hw : (a ++ cs :: b).Perm (cs :: (a ++ b)) := List.perm_middle
          rcases hm with ⟨h1, h2⟩ | ⟨h1, h2⟩
          · exact ⟨_, .send (.refl _) hw h1 h2⟩
          · exact ⟨_, .recv (.refl _) hw h2 h1⟩
        · exact ⟨_, .block (.refl _) ht fun cs hc h => hm ⟨cs, hc, h⟩⟩

end Edoxa.Pi
