---
title: "Is LanguageInLaw.pdf enough to build a programming language?"
date: "2026-12-13"
mainfont: STIXGeneral
mathfont: STIX Two Math
monofont: DejaVu Sans Mono
monofontoptions: "Scale=0.8"
geometry: margin=2.2cm
fontsize: 11pt
colorlinks: true
---

> **Update.** This analysis answered the first version of the brief. Its
> verdict stands: the chapter alone is not enough to build a programming
> language. The language was then built from the sources named in the
> revised brief: λProlog (Miller & Nadathur) for the logic, the π-calculus
> for concurrency, Atkinson & Bench-Capon for the agent theory, and
> LLVM/Kaleidoscope for compilation. Which elements of the chapter Doxa now
> realises is listed in [What Doxa realises](#what-doxa-realises-of-the-chapter)
> at the end of this file. (The technical report that used to hold this, in
> its §2.4, is being rewritten.)

Source: Vidal-López, González-Ruíz, Marcial-Romero, Hernández-Servín, *Towards a Formal Language in Law*, ch. 4, IGI Global 2023 (pp. 77–92). Page numbers below are the book's page numbers.

## Verdict

**No, not on its own.** The chapter gives a **semantic foundation and design rationale** for the logic layer of an agent language. It does not give a language you can implement. It covers *what the formulas mean* (Kripke / sheaf / topos semantics, ontology as kinds). It does not cover *what a program is* (concrete syntax) or *how a program runs* (operational semantics, the agent reasoning cycle). The authors say so themselves:

- p. 88: "It would be ideal to introduce the prototype in more technical terms, but it might be given in the future."
- p. 90: "The next steps after this chapter would be to develop and implement the language."

It is enough to **start** a language, as long as the missing parts are filled in from the works the chapter cites (and a few standard ones). The chapter fixes the main design choices, so filling the gaps is engineering work, not research from scratch.

## What the chapter provides

| Component | Where | What is given | Usable as-is? |
|---|---|---|---|
| Many-sorted first-order signature | p. 80 | Types, relation symbols with arity, function symbols `f: X1×…×Xn→Y`, constants; terms and atomic formulas by induction; ∧ ∨ → ¬ ∀ ∃ | **Yes**: this is a complete abstract syntax for the base logic |
| Geometric formulas | p. 80 | Formulas built from ∧, ∨, ∃; axioms of the form ∀x(φ→ψ) | **Yes, as a hint**: geometric theories are the natural *executable* fragment (forward chaining) |
| Hybrid modal operators | pp. 80–81 | □, ◊, nominals (true at exactly one world), `@a φ`; nominals obtained via an operator Q | Mostly. The Q definition is garbled in the text and needs to be checked against Braüner & de Paiva 2006 |
| Kripke semantics | p. 81 | Frame ⟨W, ≺, α⟩, valuation extended by induction, clauses for □ and ◊ | Yes, apart from notation slips (see below) |
| IHL models | p. 82 | $\langle (S,\leq), \{W_s, \sim_s, \prec_s, \nu_s\} \rangle$: states of knowledge, monotone along ≤ | Yes. This is what a model checker would evaluate |
| Kelsenian normative system | pp. 80–81 | Three principles: norms are individuals; norm precedence is a reflexive, transitive relation; normative connections across systems. Model $\mathcal{K}$ = $\langle (N,<), \{D, R^n_{a,g}, \nu\} \rangle$ | **Partly**. The principles are clear, but the tuple is incomplete and there is no syntax for writing a norm |
| BDI / Cohen–Levesque | pp. 82–83 | Poss_a, After_a := ¬Poss_a¬, Happ_a, Bel; frame ⟨W, ≺, β, π⟩; Bratman's four properties of intention, including the three conditions for dropping one | **Partly**. Bel, Poss and After are defined. Desire/Goal and Intention operators are named but never defined |
| Deontic operators | p. 84 | O (obligation), P (permission), axiom OS1: Op ≡ ¬P¬p | Only one axiom given. The rest of the OS system is in Mascardi et al. 2003, §5.1 (OS0–OS4) |
| Time | p. 84 | $\mathrm{Bel}_g^t\,\varphi$ (AGENT-0); nominals as time points ("at five o'clock") | Idea only: no temporal operators are chosen |
| Ontology | pp. 85, 88 | FIPA requirement; ontologies = **kinds** (count nouns, modally constant); predicates on kind S are maps Δ(S)→Ω; sort grammar: basic sorts, 1, PROP, X×Y | **Yes, as a type-system design**: kinds are rigid sorts, predicates change between worlds |
| Topos semantics | pp. 86–88 | Category, functor, sheaf, topos, Δ ⊣ Γ, □ := δ∘γ, quantifiers as adjoints to pullback, interpretation of sorts | Yes, as theory. In practice, a presheaf model over a finite poset is a finite intuitionistic Kripke model, which can be computed |
| Case studies | pp. 83, 89 | Pierson v. Post (Atkinson & Bench-Capon 2005); citizenship example (Bench-Capon 1989); IP disputes | Good acceptance tests, but not worked out in the chapter |

## What is missing for a programming language

1. **Concrete syntax.** There is no grammar, no keywords and no program structure (what an agent file, a norm or a plan looks like).
2. **Operational semantics / execution model.** This is the biggest gap. There is no reasoning cycle, no plan library, no event or trigger model, no intention selection and no belief update. These are what turn a BDI *logic* into a BDI *programming language* (compare AgentSpeak(L)/Jason, GOAL, 2APL). The chapter notes that PRS lacks semantics (p. 84), but it does not give one of its own.
3. **Desire and intention operators.** Only Bel is defined. Goal and Int need to be taken from Cohen & Levesque or from Rao & Georgeff.
4. **Action language.** Actions are accessibility relations $\prec_a$, but nothing says how an action's preconditions or effects are specified.
5. **Norm syntax and conflict handling.** The Kelsenian precedence relation is the right tool for resolving conflicts between norms, but the chapter gives no rule for using it. Violations and sanctions are not covered. (Doxa adds both: `violations`, `breaches`, and sanctions attached to delicts with `upon`, after Kelsen.)
6. **Communication.** FIPA is the guiding standard, but the chapter covers only the FIPA *ontology* spec. There are no message primitives (inform, request, …, as in FIPA-ACL).
7. **Decidable fragment.** First-order intuitionistic hybrid modal logic is undecidable. The language needs a restricted core, such as geometric/Horn rules over finite domains, that can actually run.
8. **Ontology mapping.** The French/English fruit example (p. 85) names "strongly translatable" ontologies, but the chapter gives no definition of a translation between kinds.

## Notational problems to fix before formalising

Some of these may be artefacts of PDF text extraction, so each should be checked against the typeset original.

- p. 81: "⊤, ⊥ denote false and true, respectively". The two are swapped.
- p. 81: the □/◊ clauses quantify over w' with w ≡ w', but the frame relation is ≺. The relation should be ≺ (accessibility), not equivalence.
- p. 82: "Poss_a φ reads 'there is a possible execution of a after φ is true'". The formal clause on the same page says *a* executes and φ holds **afterwards**, so the prose reverses the order.
- p. 82: "M,u ⊨ u" should read M,u ⊨ φ.
- p. 88: the quantifiers "∃,∀ … as right adjoint functors". ∃ is the **left** adjoint to pullback and ∀ is the right adjoint.
- p. 80: the definition of geometric formulas is attributed to Mascardi et al. 2003. It belongs to Mac Lane & Moerdijk 1994.
- p. 81: the Q operator is missing its □ symbols in the extracted text, so the formula cannot be checked as printed.
- p. 82: the Kelsenian model tuple and $R^n_{a,g}$ are incompletely specified: the domain D, the index g, and ∅ have no stated role.

## Sources needed to fill the gaps

| Gap | Source |
|---|---|
| IHL syntax, natural deduction, models | Braüner & de Paiva 2006 (cited) |
| Kelsenian normative MAS | Braga, Haeusler & Santos 2017 (cited) |
| Goal / Int operators | Cohen & Levesque 1990; Wooldridge 1992 (cited) |
| Operational semantics, reasoning cycle | Rao 1996, AgentSpeak(L); Bordini et al., Jason (not cited) |
| Deontic OS axioms, IMPACT | Mascardi et al. 2003 (cited) |
| Kinds and reference | Reyes 1991 (cited) |
| Messaging | FIPA-ACL Communicative Act Library, SC00037 (not cited) |
| Legal case encoding | Atkinson & Bench-Capon 2005 (cited) |

## What Doxa realises of the chapter

The chapter's formalism for defining agents, element by element. The
libraries are pure Doxa modules in `doxac/lib/`, used with `accumulate`, and are
described in [dokumentation/doxalang.md](dokumentation/doxalang.md).

| Element of the chapter | Page | In Doxa | Status |
|---|---|---|---|
| Many-sorted first-order language: types, relation and function symbols, constants | 80 | `kind`, `type`, predicates and functions (λProlog, higher-order) | realised |
| Geometric formulas / axioms ∀(φ → ψ) as the executable fragment | 80 | clauses (hereditary Harrop formulas) | realised (another fragment) |
| An agent as a BDI system | 79–80 | agent blocks: ⟨W, A, D, V⟩ and an audience (Atkinson), run as π-calculus processes | realised, from Atkinson rather than the chapter |
| Hybrid operators: □, ◊, nominals, @, the operator Q | 80–81 | `hybrid` (chapter 9): nominals name moments of a timeline (`moment` items in agent blocks); `model` blocks (chapter 11): `box`, `dia`, `@a`, nominals, `single p` (Q) | realised; Q is evaluated by its meaning ("p denotes a singleton set"), not by its second-order formula |
| IHL models $(S, \leq), \{W_s, \sim_s, \prec_s, \nu_s\}$ | 82 | `ihl` (chapter 11): a model checker on finite models; `model` blocks, which grow monotonically by construction | realised |
| Kelsenian normative system: norms as individuals, reflexive and transitive precedence, normative connections; the model $\mathcal{K}$ = $\langle (N, <), \{D, R^n_{a,g}, \nu\} \rangle$ | 80–82 | `kelsen` (chapter 8): norms, precedence, validity derived from basic norms, connections between systems; `system` blocks and norm items in agent blocks; $R^n_{a,g}$ as `norm_relation`; $\mathcal{K}$ as an IHL model with `kelsen_model`, `s_model` and `a_model` (norms as states of knowledge, ∅ as the identification ∼) | realised; the order is the validity hierarchy, and D holds one-step transitions |
| Deontic operators O, P with (OS1) Op ≡ ¬P¬p | 84 | `kelsen`: O, P, F | realised, with the whole system OS (OS0–OS4) for states of affairs and actions, when the norms can all be complied with |
| Cohen and Levesque: Poss, After, Bel | 82–83 | `karo` (chapter 6): ⟨α⟩, [α], B | realised |
| Cohen and Levesque: Happ, preference, AGoal, PGoal, Intend | 82–83 | `cl` (chapter 10), over finite runs | realised; finite runs, weak until |
| Bratman's four properties of intention and the three conditions for dropping one | 82 | `bratman` (chapter 7) | realised |
| Time: $\mathrm{Bel}_g^t\,\varphi$, nominals as moments | 84 | `hybrid`: `bel_at`, named moments | realised; linear, discrete time |
| Ontology as kinds; sorts 1, PROP, X × Y | 85, 88 | `kind` declarations, `o`, `pair`; agents typed by their ontology | realised (□φ is not a term of type o) |
| FIPA ontologies, "strongly translatable" | 85 | — (see Appendix B of the manual) | not realised: waits for the knowledge-graph analysis |
| Topos / sheaf / Kripke-Joyal semantics | 86–88 | — | not realised: a research question |
| *Pierson v. Post* | 83 | `atkinson/pierson.doxa`; `kelsen_test.doxa` | realised |
