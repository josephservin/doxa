# Dizzy ideas

Ideas and suggestions for Edoxa that are under consideration and **not
implemented**. Each one is kept here until it is decided: implemented, moved
into the manual ([edoxalang.md](edoxalang.md)), or dropped.

## Contents

1. [An agent's knowledge in modal logic](#1-an-agents-knowledge-in-modal-logic)

---

## 1. An agent's knowledge in modal logic

*Status: an analysis, not implemented.* This idea shows how the knowledge
premises P1–P6 of the judge `livingston` (see the deduction in
[Example 3](edoxalang.md#example-3-a-message-to-a-judge-and-its-reply-pierson-v-post-level-1))
can be written in a propositional multi-modal logic, and how the relations of
`agents.edoxa` and `atkinson.edoxa` become modal formulas.

The logic has three kinds of operator:

- a doxastic modality **B** (KD45) for the agent's beliefs;
- one deterministic dynamic modality **[a]** for each of its actions;
- a desire modality **D** (KD) for its desires.

The model is exact for *Pierson v. Post* because every certainty there is −1,
0 or 1. With only these three values, every relation used becomes a modal
formula and nothing numerical is left.

### The language

- **Atoms** (fluents): `fk` foxesKill, `ff` fewerFoxes, `fp`
  farmersProtected, `h` hunting, `fpr` foxesPreserved, …
- **B φ**: the agent believes φ. ◇φ := ¬B¬φ, "φ is consistent with its
  beliefs".
- **[a] φ**: after the action a, φ holds (a ∈ {enc, disc, …}).
- **D φ**: the agent desires φ.
- Value links and the audience order are **static atoms** (P5, P6).

### From certainty to modality

| K (`agents.edoxa`) | Modal formula |
|---|---|
| c(p) = 1 | B p |
| c(p) = −1 | B ¬p |
| c(p) = 0 (`unknown`) | ¬B p ∧ ¬B ¬p |
| known(p ≥ 1) | B p |
| assumable(p ≥ 1), i.e. c(p) ≥ 0 | ◇p (= ¬B¬p) |
| assumable(p ≤ −1), i.e. c(p) ≤ 0 | ◇¬p |

So `sat_s` is □ and `sat_a` is its dual ◇: *known* means believed, and
*assumable* means not believed false.

Two points need care, because the code works literal by literal:

- `sat_a` and `possible_in` of a conjunction are ◇p ∧ ◇q, not ◇(p ∧ q). The
  second is stronger and is not what the code computes.
- `true_in` of a disjunction is Bp ∨ Bq, not B(p ∨ q). `neg F` is
  translated through `dual`, which pushes the negation onto the literals; it
  is not ¬B F.

τ□(F) and τ◇(F) denote the translation of a goal formula F in which each
literal ℓ is replaced by Bℓ or ◇ℓ respectively.

### Livingston's premises

**P1, beliefs:**
```
B fk    B ¬ff    B ¬fp    ¬B h ∧ ¬B ¬h    ¬B fpr ∧ ¬B ¬fpr    (B pursuit, B ¬possession, …)
```

**P2 and P3, the effects of the actions:**
```
[enc] B h     [enc] B ff     [enc] B fp
[disc] B ¬h
```

**Frame axioms.** Modal logic has no inertia, whereas `set_belief` gives it
for free. For each action a and each fluent q that a does not affect:
```
(B q → [a] B q)  ∧  (B ¬q → [a] B ¬q)  ∧  (¬B q ∧ ¬B ¬q → [a](¬B q ∧ ¬B ¬q))
```

**Determinism.** `after` is a function and does not check preconditions, so
each action always has exactly one outcome:
```
⟨a⟩φ ↔ [a]φ
```

**Preconditions.** These are abbreviations, not axioms, because `after`
ignores them:
```
Pre_enc := fk      known: B fk      assumable: ◇fk
Pre_disc := ⊤
```

**P4, the desire:**
```
γ_LT := ff ∧ fp      D γ_LT
```

**P5, value links.** Atoms prom⁺(d, v) and prom⁻(d, v), with their
**explicit completion**:
```
prom⁺(lessThreat, publicBenefit)    prom⁻(pestsPreserved, publicBenefit)
¬prom⁺(d, humaneness) ∧ ¬prom⁻(d, humaneness)   for every desire d   (… every pair not listed)
```
Edoxa uses negation as failure, and modal logic is monotonic. What the program
concludes from the *absence* of a fact must therefore be written as an
axiom. The vocabulary is finite, so this is a finite list (Clark's
completion).

**P6, the audience.** Atoms pref(v, w) with the instances of a strict order:
```
pref(pB, lL)   pref(lL, eB)   pref(pB, eB)   ¬pref(v, v)   (the other pairs negated)
```
P6 is a parameter of the *audience*, not a belief about the world. A
preference modality (van Benthem & Liu) could carry it, but the finite atoms
are enough here.

**The Atkinson relations as defined formulas:**
```
brings_about(a, F)  :=  [a] τ□(F) ∧ ¬τ□(F)
holds_2b(a, Post)   :=  [a] ¬τ◇(Post)
holds_3a(a, d)      :=  [a] ¬τ◇(γ_d)
holds_6(b, d)       :=  τ◇(Pre_b) ∧ brings_about(b, γ_d)
```

### The deduction of Example 3, in modal logic

**A8 (2b on A3).** ff is not among the effects of disc, so the frame axiom
applies:
1. B¬ff → [disc] B¬ff (frame axiom).
2. [disc] B¬ff is [disc] ¬◇ff.
3. Hence [disc] ¬(◇¬h ∧ ◇ff ∧ ◇fp), which is holds_2b(disc, Post_A3). ∎

**A12 (6 on A3).**
1. B fk → ◇fk, by axiom **D** (Bφ → ◇φ).
2. [enc] B ff ∧ [enc] B fp gives [enc] τ□(γ_LT).
3. B¬ff gives ¬B ff (by D), so ¬τ□(γ_LT).
4. Together: holds_6(enc, lessThreat). ∎

**A14 (2b on A1) is dropped.** In the program the objection *fails*. Here its
**negation is derivable**:
1. [enc] B ff → [enc] ◇ff (D under [enc]), and likewise for h and fp.
2. So [enc] τ◇(Post_A1), which gives ¬holds_2b(enc, Post_A1). ∎

The modal theory needs no negation as failure for this fragment. Every
fluent has a definite status (believed, disbelieved or neither), and the
actions are deterministic, so the premises *decide* every formula built from
B, ◇ and [a] over literals.

**Several agents.** With indexed modalities B_L, B_T, B_Ba and B_Tr, "the
audience livingston entertains an objection" means "the objection formula is
provable with B_L". A14 is valid with B_Ba and B_T, because in their models
[enc] leaves B¬ff in place, and refutable with B_L. That is the whole
content of "livingston could not make it".

### Kripke semantics

- A belief state with certainties in {−1, 0, 1} is the set of valuations
  that agree with its non-zero literals (a *cube*).
- B φ holds when φ is true in every valuation of the cube; ◇φ when it is
  true in at least one.
- R_a maps a cube to the cube obtained by fixing the effects of a.
- This model satisfies KD45 for B, and determinism and the frame axioms for
  [a]. It is exactly what `after`, `known` and `assumable` compute.

### Where pure modal logic stops

- **Graded certainties.** A belief `b = 0.5` or a threshold `p >= 0.5` needs
  graded or probabilistic modalities B^{≥r}. *Pierson* does not use them,
  but `agents.edoxa` allows them.
- **Evaluating the framework.** The premises describe one agent. The step
  from objections to IN/OUT (defeat, the grounded extension) is a fixed point
  over the objection graph. It is expressible in the **modal μ-calculus**, with
  the objection relation as accessibility (D. Grossi, "On the logic of
  argumentation theory", AAMAS 2010), but not in Edoxa or KD45 alone.
- **AS2 and transition systems.** The [a] operators are the single-agent
  case of the action-based alternating transition systems of Atkinson &
  Bench-Capon (2007). Their natural modal logic is ATL, with the operator
  ⟨⟨i⟩⟩○φ ("agent i can make φ true next").

### Open questions

1. **Graded beliefs:** extend B to B^{≥r} (graded or probabilistic modal
   logic), or keep certainties in {−1, 0, 1} wherever a modal reading is
   wanted. See [Graded beliefs: implementing B^{≥r}](#graded-beliefs-implementing-br)
   below.
2. **Frame axioms:** write them by hand, generate them from the action
   declarations, or replace them with a logic that has inertia built in
   (e.g. dynamic epistemic logic with postconditions).
3. **Completion:** generate the completion axioms (P5, P6) from the agent
   block, so that the modal theory and the Edoxa program agree by construction.
4. **Use in Edoxa:** check the modal theory against the Edoxa program. See
   [Checking the translation: is Lean meant?](#checking-the-translation-is-lean-meant) below.

### Checking the translation: is Lean meant?

*Question: "Are you suggesting for point 4 something like the Lean
language?"*

Not exactly. Point 4 meant an **automated** checker. Lean fits a different,
more ambitious version of the same idea. Which tool fits depends on what is
to be proved.

#### Two different goals

**(a) Check one agent's conclusions**, e.g. "livingston entertains A8 but
not A14".

The fragment of §1 is finite and propositional, and livingston's premises fix
the status of every fluent. That makes it decidable: the formulas can simply
be evaluated on the one Kripke model (the cube). No interactive proof is
needed. Suitable tools:

- a **modal model checker**, or a few lines of code that evaluate B, ◇ and
  [a] on the cube;
- an **automated modal prover**, such as the tableau-based ones, or the
  standard translation to first-order logic followed by a prover like E or
  Vampire;
- **Edoxa itself**: a small evaluator for the modal formulas, written as
  clauses.

This is what point 4 meant: a second, independent check of each conclusion.

**(b) Prove that the translation is correct in general**, e.g. "for *every*
agent block, K proves `holds(T, K, X)` exactly when the modal theory proves
the corresponding formula".

This is a meta-theorem about Edoxa. It needs induction over formulas, actions and
belief states, so it is a job for a proof assistant. **Lean** fits here, and
so do Rocq (formerly Coq) and Isabelle. In Lean one would formalise:

- Edoxa's belief states, `after`, `known` and `assumable`;
- the modal language and its Kripke semantics;
- the translation τ□ / τ◇;

and then prove soundness and completeness once. After that, every agent the
compiler accepts is covered, and per-agent checks are no longer needed.

There are community libraries of modal logic in Lean 4, such as the
FormalizedFormalLogic project. Check how mature they are before relying on
one.

#### An option closer to Edoxa: Abella

Edoxa is built on λProlog. **Abella**, from Dale Miller's group (Miller co-wrote
the book Edoxa takes its syntax from, *Programming with Higher-Order Logic*), is a
proof assistant designed to reason *about* λProlog specifications. Its
specification logic is λProlog's hereditary Harrop formulas.

This means `agents.edoxa` and `atkinson.edoxa` could be used almost as they are, as
specifications, and theorems about them proved directly. In Lean they would
first have to be re-encoded in Lean's type theory. The cost is that Abella
has a far smaller ecosystem than Lean.

| Tool | For | Against |
|---|---|---|
| **Abella** | designed to reason about λProlog specifications; `agents.edoxa` and `atkinson.edoxa` could serve almost as they are | a small ecosystem |
| **Lean 4** | large ecosystem and libraries; community modal-logic libraries exist | Edoxa's semantics must first be re-encoded in Lean's type theory |
| Rocq (Coq), Isabelle | mature, with logic libraries | the same re-encoding cost as Lean |

#### Recommendation

- **To check the judges' conclusions:** use (a). A model checker on the cube
  is enough, and it is cheap.
- **To give the language a verified link between Edoxa and modal logic** (a
  stronger claim for the technical report): use (b). Choose **Abella** to
  stay close to Edoxa's λProlog semantics, or **Lean** for the larger ecosystem
  and libraries.

### Graded beliefs: implementing B^{≥r}

*Status: for review, not implemented.* *Question: "Extend the suggestion of
extending B to graded modalities B^{≥r}: how can we implement that?"*

Edoxa's agents already use graded *known*. What is missing is a graded
*assumable*, a semantics that justifies both, and possibly inference over
graded beliefs. The recommendation is **possibilistic semantics**,
implemented in about a dozen lines of [agents.edoxa](../edoxac/lib/agents.edoxa), with no
compiler change at first.

#### What Edoxa already has

The front end accepts graded beliefs and thresholds, and
[diet.edoxa](../atkinson/diet.edoxa) uses them:

```prolog
believe overweight = 0.5, not hungry.
action diet pre overweight >= 0.5 post not overweight, hungry.
```

In `agents.edoxa`, `known(W, cond(P, T))` tests `X >= T`. That is already
**B^{≥T} p**. What is missing:

| | Today | Problem |
|---|---|---|
| known | c(p) ≥ t, which is B^{≥t} | fine, but it has no stated semantics |
| assumable | c(p) ≥ 0, **ignoring t** | no graded dual: "assumable" has only one strength |
| inference | none; beliefs come only from declarations and effects | fine for now, but graded rules would need a combination law |

#### The semantics: possibility theory

Read the signed certainty as two necessity degrees:

  N(p) = max(c(p), 0)   N(¬p) = max(−c(p), 0)

**Model.** A possibility distribution π over valuations, with max π = 1. The
belief base determines the *least specific* π: a valuation is penalised only
for the literals it violates, by 1 − N of that literal. Then

  N(φ) = 1 − sup{π(w) : w ⊭ φ}   Π(φ) = sup{π(w) : w ⊨ φ}

**Modalities.** Nested spheres R_r = {w : π(w) > 1 − r}; larger r gives
larger spheres.

- **B^{≥r} φ** ⇔ N(φ) ≥ r ⇔ φ holds on all of R_r. Each B^{≥r} is a normal
  KD modality.
- **◇_θ φ** := ¬B^{>θ}¬φ ⇔ c(φ) ≥ −θ: "not believed false with strength
  above θ".

**At θ = 0 this is exactly today's `assumable`** (c ≥ 0), so the graded
version is a conservative extension.

**Axioms**, for grades r, s in a finite set G:

- **Monotonicity:** B^{≥s}φ → B^{≥r}φ when r ≤ s.
- **Conjunction:** B^{≥r}(φ ∧ ψ) ↔ B^{≥r}φ ∧ B^{≥r}ψ, because
  N(φ ∧ ψ) = min.
- **Consistency:** B^{>0}φ → ¬B^{>0}¬φ, because π is normalised. This is
  what Edoxa's single signed value per proposition guarantees.
- **Effects:** an action with post p = x gives [a](B^{≥x}p ∧ ¬B^{>x}p).
- **Frame axioms:** one per grade in G, as in §1.

**This removes two caveats of §1.** In this model class (literal beliefs
over distinct atoms), N(p ∨ q) = max(N p, N q) and Π(p ∧ q) = min(Π p, Π q).
So the code's literal-by-literal `any_of` and `possible_in(all_of)` are
**exact**, not approximations. As general axiom schemas they are still
invalid; they hold only in models of this kind.

**Finiteness.** G only needs the constants that occur in the program, their
negatives (`dual` negates thresholds), and θ. The logic is then a finite
multi-modal logic: decidable, and on literals model checking is just
comparing c with r.

#### Implementation in Edoxa, step by step

**Step 1: library only, no compiler change.** In `agents.edoxa`:

```prolog
-- B^{>=R} p, B^{>=R} not p, and the dual: p is assumable at caution Theta
-- unless it is believed false with strength above Theta
type bel, bel_not, may, may_not  list (belief P) -> P -> real -> o.
bel(W, P, R)     :- certainty(W, P, X), X >= R.
bel_not(W, P, R) :- certainty(W, P, X), X =< 0.0 - R.
may(W, P, Th)     :- certainty(W, P, X), X >= 0.0 - Th.
may_not(W, P, Th) :- certainty(W, P, X), X =< Th.

known(W, cond(P, T)) :- if (T > 0.0) then bel(W, P, T) else bel_not(W, P, 0.0 - T).
assumable_at(Th, W, cond(P, T)) :- if (T > 0.0) then may(W, P, Th) else may_not(W, P, Th).
assumable(W, C) :- assumable_at(0.0, W, C).        -- today's behaviour
```

`sat_a`, `possible_in` and the Atkinson objections keep calling `assumable`, so
`make test` should give byte-identical output. That is the regression check.

**Step 2: the caution θ as part of the agent.** A new agent item
`caution 0.3.`, with θ threaded through `sat_a` and `possible_in`. In
Atkinson's theory θ makes an agent more or less credulous. A higher θ means
more preconditions are assumable, so:

- more AS1 arguments are posted;
- fewer objections of types 1b, 2a and 3a.

This touches about 17 call sites in [atkinson.edoxa](../atkinson/atkinson.edoxa).
There are two ways to store θ:

- **An 8th field** in `agent(…)`. Clean, but 13 clauses take the 7-tuple
  apart (11 in `agents.edoxa`, 2 in [bdi.edoxa](../edoxac/examples/bdi.edoxa)); they would
  need accessors first.
- **A generated fact** `caution(Name, θ)`. No change to the tuple, but θ
  becomes a global property rather than part of the agent's state, so a
  message could not change it.

Recommended: the 8th field, after replacing the destructuring with accessors
(a refactor worth doing anyway).

**Step 3: inference, only if Edoxa ever gets belief rules.** For rules `p ⇒ q`
with a weight w, possibilistic modus ponens N(q) ≥ min(N(p), w), computed as
a forward closure over W. Nothing to do until such rules exist.

**Step 4: the modal side** (the checker of point 4):

- translate lit(p, t) as B^{≥t}p;
- translate the assumable form as ◇_θ p;
- collect G from the program.

A model checker on the graded cube is then trivial on literals. Possibilistic
ASP is the matching ASP option.

**Tests.** A variant of `diet.edoxa` or `pierson.edoxa` in which raising θ changes
which AS1 arguments exist, with its expected output recorded.

#### Decisions to make

1. **Where θ lives:** in the agent (the recommended 8th field), as a global
   setting, or per audience.
2. **Strict or non-strict grades:** ◇_θ is defined with B^{>θ}, which is
   what makes θ = 0 coincide with today's behaviour. B^{≥θ} would shift the
   boundary.
3. **Probability instead of possibility:** not recommended. Atkinson's
   certainty is a degree of belief, and the theory never adds certainties or
   conditions on them, which a probabilistic reading would need.
