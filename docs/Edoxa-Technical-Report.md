---
title: "Edoxa: a logic programming language for agents, based on the π-calculus"
subtitle: "Technical report on the formalism and the implementation"
date: "2026-12-16"
mainfont: STIXGeneral
mathfont: STIX Two Math
monofont: DejaVu Sans Mono
monofontoptions: "Scale=0.8"
geometry: margin=2.2cm
fontsize: 11pt
colorlinks: true
header-includes:
  - \usepackage{fvextra}
  - \RecustomVerbatimEnvironment{verbatim}{Verbatim}{breaklines,breakanywhere}
  - \DefineVerbatimEnvironment{Highlighting}{Verbatim}{breaklines,breakanywhere,commandchars=\\\{\}}
---

*Edoxa project, December 2026. Language reference:
[../edoxac/docs/reference.md](../edoxac/docs/reference.md). Grammar:
[../edoxagrammar.md](../edoxagrammar.md). Manual:
[../dokumentation/edoxalang.md](../dokumentation/edoxalang.md).*

---

## Abstract

Edoxa is a compiled logic programming language for multi-agent systems. It
combines three parts:

- the higher-order logic programming of λProlog;
- the π-calculus, whose processes are goals in Edoxa;
- declarative blocks for agents, legal orders and models of intuitionistic
  hybrid logic.

The project started from the chapter *Towards a Formal Language in Law*
(Vidal-López et al. 2023; "the chapter", `LanguageInLaw.pdf`). This report
covers:

- what the chapter supplies, and what had to come from other sources;
- the formal basis of each layer;
- the compiler `edoxac`, written in C++ on LLVM;
- the runtime;
- the standard library;
- two case studies:
  - Atkinson and Bench-Capon's theory of practical reasoning;
  - *Pierson v. Post* as a multi-agent hearing.

All 119 automated checks pass, and 28 theorems about models of the compilation
scheme, implication, the scheduler, cancellation and unification are checked by
Lean (§9.1).

---

## 1. Aims

The brief (CLAUDE.md) asked for these:

1. Decide whether `LanguageInLaw.pdf` contains enough to build a
   programming language.
2. Base the language on the π-calculus. Agents are concurrent processes that
   communicate by passing names.
3. Take the syntax from *Programming with Higher-Order Logic* (Miller &
   Nadathur). Edoxa is a logic programming language.
4. Compile with LLVM. The compiler is a separate project (`edoxac/`).
5. Implement Atkinson's theory, with agents defined in Edoxa and all logical
   operators.
6. Document the language and report on the formalism and the
   implementation (this document).

## 2. Is the chapter enough? (summary of [ANALYSIS.md](../ANALYSIS.md))

**Verdict: no, not alone.** The chapter sketches a logic for legal agents:

- a many-sorted first-order language;
- hybrid modal operators (□, ◇, nominals, @, Q);
- models of intuitionistic hybrid logic (IHL);
- a Kelsenian normative system read as such a model:
  $\mathcal{K}$ = $\langle (N, <), \{D, \emptyset, R^n_{a,g}, \nu\} \rangle$;
- Cohen and Levesque's Poss, After and Bel;
- Bratman's properties of intention;
- the deontic law OS1: Op ≡ ¬P¬p (and, through the paper it cites, the system OS);
- *Pierson v. Post* as a motivating example.

A programming language needs four things the chapter does not give:

- an operational semantics;
- a concrete syntax;
- a type discipline for programs;
- a model of communication.

These came from other sources:

| Need | Source |
|---|---|
| Executable logic, types, higher-order terms | Miller & Nadathur, *Programming with Higher-Order Logic* (λProlog) |
| Concurrency and communication | Milner, the π-calculus; Miller & Nadathur ch. 11 (π-calculus in λProlog) |
| Agents and practical reasoning | Atkinson, Bench-Capon & McBurney; Atkinson & Bench-Capon 2005, 2007 |
| Norms | Kelsen; Braga, Haeusler & Santos 2017 (Kelsenian systems in IHL) |
| IHL | Braüner & de Paiva 2006; Braüner 2011 |
| Intention, BDI | Cohen & Levesque 1990; Bratman 1987; Meyer, Broersen & Herzig (KARO) |

[ANALYSIS.md](../ANALYSIS.md) maps each element of the chapter to Edoxa.

- **Realised:**
  - the language and its axioms (clauses);
  - the hybrid operators;
  - IHL models;
  - the Kelsenian system and $\mathcal{K}$;
  - O and P with the laws of OS;
  - Cohen–Levesque;
  - Bratman;
  - time through nominals;
  - ontologies as kinds;
  - *Pierson v. Post*.
- **Not realised:**
  - the FIPA ontology translation;
  - the topos, sheaf and Kripke–Joyal semantics, which remain research
    questions.

---

## 3. The formalism

### 3.1 Logic: hereditary Harrop formulas

Edoxa's logic is λProlog's: simply typed λ-terms with polymorphism, and
clauses that are *hereditary Harrop formulas*:

```
G ::= ⊤ | A | G ∧ G | G ∨ G | ∃x.G | ∀x.G | D ⊃ G
D ::= A | G ⊃ A | ∀x.D | D ∧ D
```

In Edoxa, these are written as:

| Formula | Edoxa |
|---|---|
| G ∧ G | `,` |
| G ∨ G | `;` |
| ∃x.G | `sigma X\ G` |
| ∀x.G | `pi x\ G` |
| D ⊃ G | `D => G` |
| a clause D | `A :- G` |

Proofs are uniform proofs: goal-directed search with left-to-right goals,
clauses tried in order, and backtracking.

- `pi` introduces a fresh constant (an eigenvariable).
- `=>` adds clauses to the program for the proof of a goal.

Negation as failure, if-then-else and `once` are the usual extra-logical
controls.

**Types.** These follow λProlog:

- kinds declare type constructors;
- `type` declarations give polymorphic types to predicates (result `o`) and
  constructors (result a kind);
- functions (`func`) are defined by equations and evaluated eagerly.

λProlog and Mercury require mode and determinism declarations. Edoxa infers both
(§5.4). Only `foreign` primitives declare them.

**Abstractions.** `X\ t` is λX.t. Abstractions are values: they are passed
to and called by higher-order predicates. Abstractions over terms are also
*matched*, by Miller's higher-order pattern unification (§6.1).

### 3.2 Processes are goals

Edoxa takes the encoding of Miller & Nadathur ch. 11 literally: a π-calculus
process is a goal of type `o`.

| π-calculus | Edoxa | Logic reading |
|---|---|---|
| 0 | `true` | ⊤ |
| x̄⟨v⟩.P | `X ! V, P` | conjunction with a communication atom |
| x(y).P | `X ? Y, P` | the same; `Y` is bound by unification |
| P \| Q | `P \| Q` | concurrent conjunction |
| P + Q | `(g1, P) + (g2, Q)` | guarded choice |
| (νx)P | `nu x\ P` | like `pi`: a fresh name, here a channel |
| !x(y).P | `bang (X ? Y, P)` | replication |

The reduction rules implemented by the runtime are:

```
(X ! V, P) | (X ? Y, Q)  →  P | Q{V/Y}                   (communication)
(g1, P1) + … + (gn, Pn)  →  Pi        when gi can fire   (choice)
nu x\ P | Q  ≡  nu x\ (P | Q)         x not free in Q    (scope extrusion)
```

Communication is synchronous and typed: a `channel A` carries values of
type `A`. Channels are values, so they can be sent over channels. This is
name passing, which lets a network of agents reconfigure itself.

**Logic and communication.** The two layers meet at one rule:
communication is committed.

- A process may backtrack between communications.
- A communication that has taken place is never undone.
- The same holds for `spawn` and `nu`.

This keeps the semantics of proof search within each process and gives
π-calculus semantics between processes.

**Beyond the π-calculus.** Practical programs need a few things the calculus
does not have: a guard `after N` that fires when a time has passed, channels
with a buffer, closing a channel, and handles with which a process can watch or
cancel another (module `processes`). They are additions. A program that does not
use them keeps to the rules above.

### 3.3 Agents: practical reasoning

An agent, following Atkinson, Bench-Capon and McBurney, is
⟨W, A, D, V⟩ with an audience:

- W, its beliefs: propositions with a certainty in [−1, 1];
- A, its actions: preconditions and effects;
- D, its desires: goal formulas;
- V: how satisfying a desire promotes or demotes values;
- the audience: a strict order on values.

**Satisfaction (Definition 6) has two strengths:**

- `sat_s`: a condition is *known* when the certainty passes its threshold;
- `sat_a`: a condition is *assumable* when the certainty does not
  contradict it.

**Argument scheme AS1.**

> In circumstances R we should do A, which results in S, which realises G,
> which promotes V.

The critical questions CQ1–CQ16 are the objections to AS1. (In the argumentation literature, after Dung, an objection is called an *attack*.) A value-based
argumentation framework (VAF; Bench-Capon 2003, after Dung 1995) evaluates
the arguments for an audience:

- an objection is a *defeat* unless the audience prefers the value of the
  argument objected to to the value of the objector;
- the accepted arguments form the grounded extension.

The 2007 paper adds:

- AATS (action-based alternating transition systems);
- argument scheme AS2;
- critical questions CQ1–CQ17.

The library `agents` holds the agent model, satisfaction and a BDI cycle:

- `options`, `deliberate`, `execute`, `pursue`;
- `execute` steps an intention and returns `acted`, `succeeded`, `failed` or
  `idle`.

The theory of argument is in [../atkinson/atkinson.edoxa](../atkinson/atkinson.edoxa).

An **agent block** is the concrete syntax of ⟨W, A, D, V⟩ plus an audience
and message handlers. The compiler desugars it:

- `a K` gives the knowledge term;
- `a_handle` holds the handlers;
- `a_start Inbox` runs the agent as a π-calculus server on its inbox.

So an agent is literally a process, as the brief asks.

### 3.4 Norms: the Kelsenian legal order and $\mathcal{K}$

A legal order (`lorder P`, module `kelsen`; `system` blocks) is a set of
norms. Each norm has:

- a modality: O, P or F;
- a target: ought-to-be (a formula), or ought-to-do (`g does a`);
- a condition;
- the norms it derives its validity from (`under`).

The order has three properties:

- **Validity.** A norm is valid when a chain of `under` links leads from it
  to a basic norm (*Grundnorm*).
- **Normative connections.** A norm may derive its validity from a norm of
  another system (the chapter's principle III).
- **Precedence.** The order is the validity hierarchy plus the declared
  `precedence`, closed reflexively and transitively. `prevailing` resolves
  conflicts (antinomies).

`is_obliged`, `is_permitted` and `is_forbidden` implement O, P and F with the
laws of von Wright's system OS (OS0–OS4; Mascardi, Martelli & Sterling 2003, §5.1).
Let $G_1, \dots, G_n$ be the states forbidden by the prevailing norms about states,
where O φ counts as the prohibition of ¬φ. Then

- if the norms can all be complied with, i.e. $\bigvee G_i$ is not a tautology, F φ holds
  when n > 0 and $\varphi \models G_1 \vee \dots \vee G_n$; P φ is ¬F φ, and O φ is F ¬φ;
- otherwise F φ holds when $\varphi \models \bigvee S$ for some non-empty
  $S \subseteq \{G_1, \dots, G_n\}$ with $\bigvee S$ not a tautology.

The second case keeps a conflict from spreading: with the first definition alone,
two contradictory norms would forbid, and oblige to, everything.

OS1 holds by definition, OS4 because $\models$ does not depend on the wording, and OS3,
in a coherent order, because φ ∨ ψ entails a formula just when φ and ψ do. (In a conflict, φ and
ψ may be forbidden by different sets S, and only Pφ ∨ Pψ → P(φ ∨ ψ) remains.) OS2 says that not both φ and ¬φ
entail $\bigvee G_i$, which is the case just when $\bigvee G_i$ is not a tautology, i.e. when
all the norms can be complied with (`coherent`). The condition n > 0 keeps
O(φ ∨ ¬φ) from being a law, which von Wright rejected; it is the only difference
from the standard system KD. With n > 0 the laws leave no choice: if P ⊥ held, OS3 and OS4
would give P φ for every φ.

A permission of E that strictly precedes the prohibition of G, with $E \models G$,
replaces G by $G \wedge \neg E$: an exception. The targets of norms about actions are formulas too (`to_act`), whose atoms say that the
agent does an action; they have the same laws, and $\{a\} \models \bigvee S$ decides whether
the next action a is lawful. `breaches` evaluates them on a finished course of conduct,
where what was not done is false.

A course of conduct is the agent at the beginning of a period with the actions it
has done since, $D = \{d_1, \ldots, d_k\}$. The next action a is against the norms when a
consistent least set S of bans covers $D \cup \{a\}$ but not D alone: a norm that the
past already breaks does not stand against what follows. A ban G is broken for good
when $D \models G$, and outstanding when it holds of D with everything else false
but not for good. A sanction is a norm with target upon(Δ, T): it takes part in
nothing until some agent has broken a norm of Δ, and then it is the norm with target
T. `sanctions` repeats this until nothing changes, so the organ that does not apply a
sanction commits a delict in its turn (Kelsen's chain of norms); the number of
sanctions bounds the rounds. `deontic_test` checks the laws, and the agreement
with a separate definition by truth tables, in all 465 legal orders of one or two
norms built from five states over two propositions.

**The chapter's model $\mathcal{K}$ = $\langle (N, <), \{D, \emptyset, R^n_{a,g}, \nu\} \rangle$** is built as an
IHL model by `kelsen_model` and by the generated `s_model` and `a_model`:

- the states of knowledge are the norms N, ordered by validity (a norm lies
  below the norm it derives from);
- D is the set of worlds: the agents' belief states;
- $R^n_{a,g}$ (`norm_relation`) relates two worlds when norm n allows agent g
  to perform a between them. In the frame `cumulative`, n is taken with every norm it
  derives from; in `resolved`, only as far as these norms prevail, with their exceptions;
- ν is the agents' beliefs;
- the identification is ∅.

In the frame `resolved` the model agrees with the order: an action complies just when
its transition is in $R^n_{a,g}$ for every valid n. `frames_test` checks this, also
after a first action, and that both frames give IHL models, in 3,375 orders of two
norms.

`joint_kelsen_model` unrolls the actions of several agents over one shared
world, so one agent's action can trigger or defeat norms for the others.

Under this reading, Cohen and Levesque's operators become modal formulas:

- $\mathrm{Poss}_a$ is ⟨g:a⟩;
- $\mathrm{After}_a$ is [g:a];
- $\mathrm{Bel}_g^t$ is $@_t\,p$, with a nominal t for the world of g at time t.

### 3.5 Intuitionistic hybrid logic

The module `ihl` is a model checker for finite IHL models (Braüner & de
Paiva):

- a preorder (S, ≤) of states;
- for each state s, the worlds $W_s$, the identification $\sim_s$, the
  accessibility $\prec_s$ and the valuation $\nu_s$.

The forcing relation `isat` covers:

- ∧, ∨, → and ¬, intuitionistic: they quantify over the states t ≥ s;
- □ and ◇;
- nominals and @;
- the operator Q (`single`). Q is evaluated by its meaning, "p holds at
  exactly one world", rather than by its second-order formula.

`ihl_problems` checks the conditions for a structure to be an IHL model,
monotonicity along ≤ among them. Multi-agent models (`mkstate`) add two
things:

- labelled transitions `iedge(w, g, a, w')`, with the formulas
  [g:a] and ⟨g:a⟩;
- epistemic relations per agent, with $K_g$.

Communication is modelled as refinement (`comm_step`): a message moves to a
higher state in which the receiver distinguishes fewer worlds. Transitions
grow along ≤ (they are covariant), while epistemic indistinguishability
shrinks along ≤ (it is contravariant). `ihl_problems` checks both
conditions.

The builder `comm_ihl_model` makes such a model from data:

- each agent g has a set $\mathit{Obs}(g)$ of observed propositions;
- $w \approx_{s,g} w'$ holds exactly when w and w′ agree on every
  proposition in $\mathit{Obs}(g)$ at s (`build_ieqs`);
- a step `comm_step(t, a, b, p)` makes a state t ≥ s. An agent says only what
  it knows, so the message can be sent just in the worlds
  $D = \{w \mid s, w \models K_a\,p\}$, and b learns whether the actual world
  is one of them: $w \approx_{t,b} w'$ holds when $w \approx_{s,b} w'$ and
  $w \in D \iff w' \in D$. If D is empty there is no model.

This has three consequences. After the step, b knows p in every world of D. Since D
is a union of classes of $\approx_{s,a}$, b learns no more than a and b knew
together: ${\approx_{s,a}} \cap {\approx_{s,b}} \subseteq {\approx_{t,b}}$. And when
a knows everywhere whether p holds, D is the set of p-worlds. `comm_test` checks the first two with the model checker for all 1,884
conversations of up to three messages between three agents; the 316 that are
possible have a model, and all of them satisfy both. `comm_problems` reports the steps that
cannot have been sent in a given actual world.

The steps can be derived from a run. In the module `conversation`, an agent notes
each claim when it receives it, before its handler runs, on the channel of a recorder.
The send to the recorder is synchronous, so if receiving m leads to
sending m′, m is recorded before m′, whatever the scheduler does. The record is
one linearisation of the causal order of the messages, and an honest relay
(a tells b, then b tells c) is never recorded in the wrong order.

$K_g\,\varphi$ holds at (s, w) when $\varphi$ holds at (t, w′) for every
t ≥ s and every $w' \approx_{t,g} w$ (`iknow`). Since $\approx$ only shrinks,
knowledge only grows. All agents share the worlds: communication does not
give an agent access to another agent's worlds; it removes the receiver's
uncertainty between worlds both already have. Only a proposition passes:
transitions, decisions and values are unchanged.

**Model blocks** declare such models directly. A state that `extends`
another inherits all its worlds and relations, so monotonicity holds by
construction.

### 3.6 Time and intention

Four libraries cover time and intention:

| Module | Realises |
|---|---|
| `hybrid` | moments of an agent's timeline named by nominals (`moment` / `@t` items in agent blocks); `hsat` over timelines; $\mathrm{Bel}_g^t$ as `bel_at` |
| `cl` | Cohen and Levesque's Happ, AGoal, PGoal and Intend, over finite runs with weak until |
| `bratman` | intentions as partial plans: refinement by `method` items, consistency, admissibility, inertia, three conditions for dropping an intention |
| `karo` | the KARO logic: B, K, D, [α], ⟨α⟩, ability, opportunity, Can, commit and uncommit |

### 3.7 Why both: π-calculus and λProlog

Edoxa does not choose between the two formalisms. Each one answers a different
question, and the language needs both answers.

| | λProlog | π-calculus |
|---|---|---|
| Question answered | What does an agent know, and what follows from it? | Who communicates with whom, and how does that structure change? |
| Basic unit | A goal proved by search | A process that interacts |
| Computation | One proof search (uniform proofs) | Concurrent reduction of many processes |
| Names | Eigenvariables (`pi`), bound within one proof | Channels (`nu`), created, sent and shared between processes |
| Semantics | Proof theory: entailment, hypothetical reasoning | Behaviour: reduction, bisimulation |
| Typical use in Edoxa | Atkinson's argument schemes, norms, hybrid logic, BDI reasoning | Agents, messages, objections exchanged between agents |

**What π-calculus provides that λProlog does not.**

- Concurrency, mobility and a changing topology are native. A process can
  create a channel, send it to another process, and so change who can talk
  to whom. A λProlog program is a single proof search and has no such
  notion.
- Independent agents, each with its own state, exist only at this level.
  The agent paradigm of the brief needs them.
- It has a theory of behaviour (bisimulation, session types) that a logic
  of truth does not have.

**What λProlog provides that π-calculus does not.**

- Knowledge representation and inference: types, higher-order terms,
  binders, the connectives of §3.1 and hypothetical implication `D => G`.
- A logical semantics. π-calculus alone has no notion of entailment, so it
  cannot say that an action *follows from* the facts and norms in force.
- The reasoning that Atkinson's theory consists of: practical reasoning,
  argument schemes and critical questions are inference, not interaction.

**Neither subsumes the other in practice.** Miller & Nadathur (ch. 11)
encode the π-calculus inside λProlog, and §3.2 takes that encoding
literally. The encoding shows that a process *can* be written as a goal. It
does not give a concurrent, efficient execution. In a pure logic program the
communication would be simulated inside one proof search. Edoxa therefore keeps
the logical reading of processes and gives them a concurrent runtime (§6).

**How the two layers divide the work.**

- *Inside an agent*, λProlog-style proof search decides what to believe,
  which argument holds and what to do next. Backtracking is allowed.
- *Between agents*, π-calculus communication carries claims, objections and
  channel names. A communication that has taken place is never undone
  (§3.2).
- The one rule where the layers meet is *communication is committed*.

For the agent paradigm of the brief, the π-calculus layer is the part that
cannot be dropped: without it there are no agents. The λProlog layer is the
part that makes the agents' reasoning, and so Atkinson's theory,
expressible. Edoxa implements λProlog's higher-order *programming* but not its
full higher-order unification (it has the pattern fragment, §6.1), and it implements the π-calculus
reduction rules of §3.2 in the runtime and not as a library.

---

## 4. Language design

Several decisions shape Edoxa's concrete syntax:

1. **λProlog syntax, with a standard-notation alternative.**
   - Application is by juxtaposition, `f a b`.
   - `f(a, b)` with no space before the parenthesis is the same term. This
     is what makes clauses written in standard notation readable.
   - `f (a, b)` with a space has one argument.
2. **Comments.** They are `--` and `/* */`. `%` is rejected so that `%` can
   appear in format strings.
3. **No mode or determinism declarations.** They are inferred (§5.4). This
   keeps Edoxa programs as λProlog programs while the compiler generates
   Mercury-style specialised code.
4. **Blocks are syntax, not semantics.** Every `agent`, `template`,
   `system` and `model` block desugars into ordinary kinds, types and
   clauses that call library predicates. The semantics of an agent is
   therefore the semantics of a Edoxa program, and every block can also be
   written by hand.
5. **Context-sensitive keywords.** Block words (`believe`, `obliges`,
   `sees`, …) are operators only inside their blocks. Ordinary programs keep
   these names free.
6. **Nominals everywhere.** `@a` and `@a(F)` are part of the term syntax.
   The formula is always in parentheses, which avoids the ambiguity of
   `@a F` under juxtaposition.
7. **Propositions typed by an ontology.**
   - `agent a : fact` types the agent's beliefs by the kind `fact`.
   - Two agents, or an agent and a system, can share propositions only
     when they share the ontology.
   - This realises the chapter's "ontology as sorts".

---

## 5. The compiler

### 5.1 Pipeline

```
source ─lexer─▶ tokens ─reader─▶ terms ─front end─▶ declarations, clauses, goals
       ─resolve─▶ ─typecheck─▶ ─flatten─▶ ─infer─▶ HLDS (procedures)
       ─codegen─▶ LLVM IR ─opt (O2)─▶ object ─link with libedoxart.a─▶ executable
```

| Stage | Files | Lines |
|---|---|---|
| Lexer | `src/lexer/` | 349 |
| Reader (operator precedence, juxtaposition, `\`) | `src/reader/` | 862 |
| Front end (declarations, goals, processes, blocks, desugaring) | `src/front/` | 2187 |
| HLDS (types, predicates, procedures, goals) | `src/hlds/` | 425 |
| Analyses (resolution, types, flattening, inference) | `src/check/` | 1923 |
| Code generation | `src/codegen/` | 921 |
| Driver | `src/main.cpp` | 313 |
| Runtime | `runtime/` | 1396 |

A hand-written lexer and a reader build the terms of a module, the front end
turns them into declarations and goals, code generation goes through LLVM's
`IRBuilder`, and the driver runs the optimisation pipeline and emits an object
file. A logic language needs much analysis between reading and code, so a
high-level data structure (HLDS, after Mercury's compiler) sits between the
terms and the IR.

### 5.2 Reading terms

The reader is an operator-precedence parser over a dynamic operator table
(ISO priorities, `xfx`, `xfy`, `yfx`, `fy`, …). It extends the classic
Prolog reader in three ways:

- it supports application by juxtaposition;
- it supports λ-abstraction `X\ t`, whose scope extends as far right as
  possible;
- blocks push their own operators while they are read (`pre`, `post`,
  `obliges`, `sees`, …).

The period ends a clause only before layout. Adjacency decides between
`f(a,b)` and `f (a,b)`.

### 5.3 Front end and blocks

The front end classifies terms as declarations, clauses, equations, DCG
rules or blocks. It translates bodies into goals and processes. It
desugars:

- equations into clauses with a result argument;
- DCG rules into clauses with two list arguments;
- blocks into declarations and clauses.

| Block | Generates |
|---|---|
| `agent a : T receives M uses t…` | `a` (knowledge), `a_handle`, `a_start`; with methods `a_methods`, `a_mind`; with moments `a_timeline`; with norms or `obeys`, `a_order` and `a_model` |
| `template t` | nothing by itself; its items are copied into the agents that use it (the agent's own items win) |
| `system s : T` | `s` (the `lorder`), `s_model` |
| `model m` | `m` (the `ihl_model`), `m_formula` |

A module that contains blocks accumulates the libraries they need.

### 5.4 Analyses

1. **Resolution.** This stage resolves:
   - module scopes, with `accumulate` transitive as in λProlog;
   - kinds, in one global namespace;
   - constructors, predicates and functions.
2. **Type checking.** Each clause is checked against a rigid instance of its
   predicate's declared type. Every call and constructor takes a fresh
   instance of its polymorphic type.
   - Names may be overloaded. The checker carries a *set* of consistent type
     assignments, one per combination of readings, and requires exactly one
     to survive.
3. **Flattening.** This stage does two things:
   - Function calls and higher-order applications inside terms become
     separate goals with a result variable.
   - λ-abstractions are lifted to fresh predicates whose closures capture
     their free variables (λ-lifting).
4. **Mode and determinism inference.** This replaces Mercury's
   declarations with three analyses:
   - **Procedures by call pattern.** A predicate is compiled once per set of
     ground arguments at a call. Procedures are created on demand from
     `main`. Closures, and predicates that `=>` may extend, use the
     generic procedure.
   - **Groundness on success.** A greatest fixpoint: at first every argument
     is assumed to be ground when the predicate succeeds, and what a clause does
     not bear out is withdrawn. A call that succeeds has a finite derivation, so
     the assumption about a recursive call is about a shorter one. A least
     fixpoint would never find that a recursive predicate such as `append`
     binds its result. The result of `findall` is ground only if the goal
     grounds its solutions; a closure is called ground only if it grounds its
     arguments.
   - **At most one solution.** A greatest fixpoint. A procedure has at most
     one solution when two conditions hold:
     - its clauses are mutually exclusive on a ground input, by different
       constructors or constants;
     - each clause body has at most one solution.

   The analysis is conservative, so committing to the first solution never
   loses an answer. Builtins that need ground inputs check them at run time
   and raise an instantiation error otherwise.

### 5.5 Code generation

Procedures are compiled in **continuation-passing style**:

```
i64 @proc(ptr args, ptr cont)    -- calls cont once per solution
i32 @proc$d(ptr args)            -- direct entry, at most one solution: 1 = success
i64 @proc$t(ptr args)            -- its body: 0, 1, or 2 = a last call to perform
```

**Clauses and continuations.**

- A clause runs in a frame [args, cont, variables, barrier slots] on the C
  stack of its function.
- The goals after a call that may succeed more than once become
  continuation functions. These continuations use the clause's frame,
  because they run while the clause function is still active, above it on
  the stack.
- Goals with at most one solution are compiled inline, with a branch to a
  failure block.
- Procedures inferred to have at most one solution get a direct entry and
  leave no choice point.

**Last calls.** A clause passes the address of its frame to the code it
calls, so LLVM cannot turn its last call into a jump. Instead, the body of a
procedure with at most one solution *returns* its last call (status 2,
`edoxa_tail`), and the direct entry performs it in a loop (`edoxa_run`) after the
frame is gone. The status travels like a barrier, so this also works from
inside a conditional or a choice. Recursive servers run in constant stack.

**Numbers.** A term of type `int` or `real` is an object in the heap. Inside a
clause, the compiler keeps such values as machine numbers for as long as it can:

- At each point of a clause it knows, for every variable of these types, whether
  the variable is still unused, whether its number is known, and whether it
  exists as a term. Arithmetic works on the numbers. A term is made only when
  something needs one: a list, a message, a closure, a call of another kind.
  Where branches meet again, only what holds in all of them is kept.
- A procedure with at most one solution, with arguments of these types, and with
  clauses that need no continuation functions also gets *native entries*:

```
{i32, numbers..} @proc$n(args..)  -- ground numbers in registers; returns the others
i32 @proc$b(args..)               -- the same, but the other numbers are terms
i32 @proc$dst(args..)             -- as $b, but each output is the address where to store it
```

- Which results `$n` can return is a greatest fixpoint: all are assumed to be
  computed, the procedures are compiled, and those that may end without a
  result lose it, until nothing changes.
- The last call from one native entry to another is a jump (`musttail`). Where
  that is not possible, the call is recorded as above and the status is 2.
- That an argument is inferred to be ground does not prove that it is a number:
  it may come from a list with an unbound variable in it, or be a constant of
  `pi`. Unless the number is known, the caller tests it, and calls the ordinary
  entry if it is not one.

**Matching.** An equation with a constructor, in the head of a clause or in its
body, is compiled for both of its uses:

- If the other side is bound, its constructor is compared and its arguments are
  matched one by one, without building a term. Otherwise the term is built and
  the variable is bound to it. Patterns with more than eight constructors are
  always built and unified, to keep the code short.
- A variable is created only when something needs one. Until then an equation
  with it, or the result of a call, only gives it a value. The exception is `pi`:
  the unused variables of the clause are created before its constant, so that
  they count as older.
- Bindings are undone only where a goal that failed may have bound something.
- *Tests on ground terms.* The mode analysis (§5.4) records, for each equation,
  which side is ground before it; an argument of a procedure that is ground at
  the call is ground in its clauses. An equation of a ground term with a
  constructor or a number follows bound variables and compares: it binds
  nothing, so a condition such as `(Ps = nil, J = C1 -> ...)` needs no mark
  and no undo. A term that is not known to be ground is unified as before.
- *Constant string literals.* A string literal is a constant cell of the module
  (its tag, its length and the address of its bytes), not a cell made at each
  use. The CSV reader in Edoxa, quoted fields with full collections: 4.2 to
  3.3 s for 10 parses.
- Every procedure with at most one solution has native entries if its clauses need
  no continuation functions, also without numbers. `$n` can return terms, but
  only if that does not turn a last call into an ordinary one.
- If the clauses have different constructors for one argument, and this is bound
  at the call, a native entry jumps to the right clause, and to failure if that
  clause fails.
- *Destination passing* (`$dst`). A procedure that gives an output a term with
  an argument that a call computes, as `L = X :: M, upto J N M`, also gets an
  entry that takes for each output the address where to store it. `L = X :: M`
  then builds the cell with an empty slot for `M`, stores the cell at the
  address of `L`, and the last call jumps to `$dst` with the address of the
  slot. A list built front to back is one cell for each element: no variable for
  its tail, no unification, nothing on the trail. Until the slot is filled,
  nothing else may see the term: any other use of `L` or `M` (a goal that reads
  them, a branch that does not fill the slot, a function of its own) first
  fills it with a new variable, which is what `$b` would have had. A clause that
  fails after a store leaves the address to the next clause, or the whole call
  fails and nobody sees what was stored; this is why only procedures with at
  most one solution have it. A caller whose output is a variable not yet used
  calls `$dst` with the address of a local slot. A loop of 5 million elements:
  382 to 159 ms, 512 to 256 MB; the CSV reader in Edoxa (`edoxac/tests/csv_edoxa.edoxa`): 150 to 125 ms for
  plain fields, 145 to 85 ms for mixed ones.
- *Inline string primitives.* `byte_at` and `size` are `foreign native`, and
  their wrapper calls, instead of the runtime function, a function of the
  module that LLVM inlines: it follows bound variables, takes a string cell
  (its tag, its length in `arity`, its bytes at offset 8, a slice included)
  and reads it; a term of any other kind, or a string of 2^31 bytes or more,
  goes to the runtime function, which reports the error. A loop over the bytes
  of 189 MB: 284 to 191 ms (the same loop in C: 97 ms). The first version did
  not follow bound variables, and so took the call for nearly every byte: the
  string of a loop is usually a variable bound to it.
- *Inline allocation* (after Appel, *Modern Compiler Implementation*, §13.7).
  A structure is built in the generated code: one call of `edoxa_alloc_cell`
  for its memory, whose fast path is about twenty instructions (a slot of the
  worker's block, the slow path in a function of its own), and every field
  stored in place. An integer from -256 to 1023 is taken from the shared cells
  without a call (`edoxa.box_int`, which LLVM inlines). Before, a list cell
  went through `edoxa_struct`, `heapAlloc` and `currentWorker()`. With full
  collections: 5 million list cells 150 to 128 ms; the CSV reader in Edoxa,
  quoted fields, 330 to 310 ms.

Together with the inference of results (§5.4), this lets ordinary list programs
run without choice points: `append` builds a list of any length in constant
stack.

Native code allocates nothing by itself, so each native entry also checks whether a
collection, a cancellation or another process is waiting, if there can be any.

With `-g` all this is switched off, so the debugger and the tracer see terms.

The times in seconds, on one core of an Apple M2 Ultra, before and after this
change, and of the same program in Go 1.27:

| Program | Before | After | Go |
|---|---|---|---|
| Fibonacci of 40, 331 million calls | 24.16 | 0.38 | 0.31 |
| Mandelbrot set, 600 × 600 points, `real` | 3.79 | 0.04 | 0.04 |
| 1,000,000 messages between two processes | 0.37 | 0.24 | 0.11 |
| 20,000 processes, one message from each | 0.19 | 0.19 | 0.01 |
| 8 processes with maps of strings (8 workers) | 2.83 | 2.31 | — |

These programs mostly compute. The next table is about lists and trees. It gives
seconds and megabytes in a virtual machine with Linux on the same computer (best
of 5 runs): before and after matching was compiled in place, and for the same
program in SWI-Prolog 9.0.4 with `-O`.

| Program | Before | After | SWI-Prolog |
|---|---|---|---|
| Fibonacci of 36 | 0.05 s, 3 MB | 0.05 s, 3 MB | 2.25 s, 7 MB |
| Reversing a list of 30 naively, 200,000 times | 1.50 s, 2485 MB | 1.92 s, 49 MB | 3.40 s, 7 MB |
| Quicksort of 100,000 numbers, 10 times | 1.57 s, 2595 MB | 1.34 s, 118 MB | 1.45 s, 25 MB |
| All solutions of the 12 queens | 1.96 s, 47 MB | 0.87 s, 47 MB | 1.64 s, 12 MB |
| Search tree: 100,000 insertions, 1,000,000 look-ups | 5.46 s, 3497 MB | 0.39 s, 81 MB | 1.98 s, 791 MB |
| Symbolic derivatives, 300,000 times | 1.69 s, 2469 MB | 0.96 s, 46 MB | 4.69 s, 7 MB |

Before, three of these programs ended with a stack overflow on macOS, and the
gigabytes are mostly stack. Two things still cost time when a list is built: a
list cell takes 64 bytes, and each tail is first a variable, which is then
bound and recorded on the trail.

**Other languages.** The same programs, with more rounds, were then timed against
Mercury, SWI-Prolog and ELPI, an interpreter of λProlog: seconds from start to
end, best of 5 runs, on the same virtual machine. The programs and the script are
in `benchmarks/`. SICStus Prolog needs a licence and has not been measured; the
script includes it.

| Program | Edoxa | Mercury 22.01.8 | SWI-Prolog 9.0.4 | ELPI 4.1.1 |
|---|---|---|---|---|
| Fibonacci of 36 | 0.06 | 0.03 | 2.26 | 49.2 |
| Reversing a list of 31 naively, 500,000 times | 4.84 | 1.67 | 9.00 | 43.9 |
| Quicksort of 100,000 numbers, 10 times | 1.25 | 0.45 | 1.50 | > 120 |
| All solutions of the 11 queens | 0.14 | 0.02 | 0.30 | 4.19 |
| Search tree: 100,000 insertions, 3,000,000 look-ups | 1.02 | 0.33 | 4.65 | > 120 |
| Symbolic derivatives, 1,000,000 times | 3.04 | 1.10 | 15.75 | 102.5 |
| Normal forms of λ-terms (Church numerals) | 0.10 | — | — | 0.21 |
| Types of λ-terms with 60 nested binders | 0.13 | — | — | 0.60 |

- Mercury, whose programs declare types, modes and determinism, is 1.7 to 9 times
  faster. It stores a list cell in 16 bytes, and its variables need no trail.
- Edoxa is 1.2 to 40 times faster than SWI-Prolog.
- ELPI is much slower on first-order programs. On the last two, which use `pi` and
  `=>`, it was faster at first: they took Edoxa 0.29 and 1.14 s. Indexing the assumed
  clauses (see below) brought 0.20 and 0.64 s, and lazy substitution and
  remembered scopes (§6.1) the numbers in the table.

**Backtracking.**

- Returning 0 from a procedure means "no more solutions".
- To cut (if-then-else, `not`, `once`, committed calls), the code returns a
  *barrier id*. A nonzero status unwinds every procedure on the C stack
  until the frame that created the barrier catches it.
- Variable bindings are recorded on a trail and undone on backtracking.

**Primitives.**

- Unification, term construction, `pi` (`edoxa_fresh`), `=>` (`edoxa_assume`, see
  below), choice (`edoxa_select`) and
  parallel composition (`edoxa_par_spawn`, `edoxa_par_join`) are calls into the
  runtime.

**Assumed clauses.** Each process has a context of the clauses assumed with `=>`.
It is never changed: adding a clause makes a new context that shares the old one, so
that leaving `D => G`, also by backtracking, only restores a pointer.

- The compiler chooses for each predicate the argument by which its clauses are
  indexed: the one that is known outside the clause in most of the program's
  implications.
- A clause is found by a number computed from the constructor, constant or value of
  that argument. Clauses with a variable there are kept apart, and both are tried
  together, the newest first, as without an index.
- The other arguments (up to eight) are compared in the same way before a clause is
  called.
- The index is a hash trie in which every clause is one node, so adding a clause
  allocates once. 300,000 calls took 0.12 s with 100 clauses assumed and 0.15 s with
  10,000; one by one, they took 0.6 s and 54 s.

The module is verified, optimised with the LLVM pass pipeline (`-O2` by
default) and emitted for the host target. The driver links it with
`libedoxart.a`.

### 5.6 Debug information

With `-g` the compiler describes lines, predicates and variables in DWARF, and
LLDB is the debugger. Two
things differ from a language with a call stack:

- **Variables** are slots of the clause frame, which the clause function and its
  continuation functions share. Each of them keeps the address of the frame, and
  the variables are described relative to it.
- **Stepping** cannot follow the C stack, because a continuation runs on top of
  the predicate that calls it. The address of the frame identifies an activation
  of a clause: the debugger's `next` stops at the next line whose function has
  the same frame, or that of a caller. The callers are found by skipping the C
  frames between a continuation and the beginning of its own clause; those are
  predicates that have succeeded but may have more solutions.

The script `edoxac/debug/edoxa_lldb.py` reads terms and processes directly from
memory, so it also works when the program has stopped in the middle of the
runtime.

**The tracer** (`--trace`) reports the four events of Byrd's box model: call,
exit, redo and fail. With `-g`, every procedure tests a switch of its predicate
when it begins.

- A procedure with several solutions is called with a continuation of the tracer
  in front of its own. When that is entered, the procedure has succeeded (exit);
  when the rest of the program returns 0 to it, another solution is wanted (redo);
  when the procedure itself returns 0, it has failed. Another status is a cut, and
  is not reported.
- A procedure with at most one solution may end in a jump to another (§5.5). The
  tracer keeps the open calls in a list in the heap. The loop that performs the
  jumps closes them together, the innermost first, so the stack does not grow.

Showing an abstraction evaluates it, so tracing is off meanwhile, and the numbers
of the variables this makes are used again. A traced program therefore prints
exactly what it prints otherwise.

## 6. The runtime

- **Terms** are heap cells:
  - variables, integers, reals, strings and atoms;
  - structures: a header of 16 bytes (tag, arity, the number of the
    constructor, a cached level for §6.1) and the arguments, so a list cell is
    32 bytes. Each pair of a constructor name and its index in its type has a
    number; the compiler numbers the program's constructors and the program
    registers their names at its start; the runtime numbers the others when it
    meets them. Unification and clause selection compare numbers; names are
    looked up only to print. A constructor without arguments is a cell of the
    module;
  - closures (a code pointer, a direct entry, an arity and captured terms);
  - abstractions found by unification, and applications of unbound functions
    (§6.1).

  Unification binds variables and records them on the trail.
- **Processes** are coroutines, each with its own C stack and trail, so a
  process can backtrack internally while others are suspended. This covers
  `main`, every `spawn` and every branch of `|`. Worker threads, one by default,
  run the processes that are ready.
- **Scheduling** (§6.3) is cooperative by default: one process runs at a
  time, until it blocks or ends, in FIFO order. Execution is then
  deterministic. Preemption and parallel execution are options of the
  compiled program.
- **Channels** are rendezvous points. `edoxa_select` offers several prefixes
  at once and commits to one. A plain send or receive is the one-branch
  case. A channel may have a buffer, and may be closed.
- **Waiting.** One poller thread wakes the processes that wait for a time or for
  a socket. A process that waits occupies no worker.
- **Termination.**
  - If `main` succeeds, the exit status is 0.
  - If `main` fails, the program prints `main failed` and exits with
    status 1.
  - If every process is blocked, it reports `deadlock` and exits with
    status 1.
  - If another process failed and nobody could learn of it, the program reports
    that and exits with status 1 (§6.4).

### 6.1 Higher-order pattern unification

The equation $F\,c_1 \dots c_n = t$, with $F$ unbound and the $c_i$ distinct
constants that $F$ may not contain, has the unique solution
$F = \lambda c_1 \dots c_n.\,t$, provided every other constant of $t$ is
visible to $F$ (Miller's pattern fragment).

- **Scope.** Constants of `pi` carry increasing stamps, and a variable
  remembers the newest stamp at its creation. It may contain only constants
  that are not newer. Binding an older variable to a term also restricts the
  newer variables in the term; a variable that could see some of the $c_i$
  becomes $H\,c_i\dots$ with $H$ older (*raising*), and $G\,d$ loses an
  argument $d$ that $F$ may not contain (*pruning*).
- **Fast path.** While no constant was created after a variable, binding it
  needs no scope check and costs what it did before.
- **Remembered scopes.** Otherwise the whole term must be looked at, and a term that
  grows step by step under a `pi` would be looked at again at every step. So a
  compound cell keeps the stamp of the newest constant or unbound variable in it,
  and a later check stops there if the variable may contain that. Binding a variable
  never makes the value wrong; undoing a binding may, so a value that depends on one
  is on the trail. The occurs check is not lost: a term that contains the variable
  has at least its stamp. Substitution uses the same value to skip subterms that are
  older than the constant it replaces.
- **Representation.** A compiled abstraction is a closure, inspected by
  applying it to new constants. A solution is a cell with its own parameters
  and body. Parameters occur nowhere else, so substitution cannot capture.
- **Substitution is lazy.** Opening an abstraction copies four levels of its body. The
  subterms below become cells that hold a term and a substitution, and are evaluated
  when something looks at them. A substitution that meets such a cell is merged with
  that of the cell, so that opening $n$ nested abstractions does not copy the
  innermost body $n$ times. A cell that is met twice belongs to a term in repeated
  use, and is evaluated completely.

`edoxac/examples/miller_patterns.edoxa` states the π-calculus of Miller and
Nadathur's chapter 11 with the rules of the book. Its traces equal those of
`miller.edoxa`, which has to manage generic names and substitution by itself.

- **Delayed equations.** An equation outside the fragment, such as $F\,a = t$,
  may have many solutions. It is put into a list that belongs to the trail, so
  backtracking removes it, and its variables are marked. Binding a marked
  variable makes the next step of unification try it again; by then it may be a
  pattern. The compiler must not rely on it: an argument that the analysis (§5.4)
  takes for bound may depend on an open equation. The only place where that could
  lose answers is the choice of a clause by a constructor, so the procedures that
  make one check for it, once the first equation has been delayed. Conditions,
  negations and `findall` check that none of their equations is open. Programs
  that never apply an unbound function contain no such checks.

### 6.2 The garbage collector

Continuations live in frames on the C stack, so the collector scans the stacks
conservatively: a word that looks like a pointer keeps its object alive, and
objects do not move. Heap cells are traced exactly. The heap is divided into
64 KB blocks of one object size, whose mark bitmaps are also the allocation
bitmaps.

The trail does not keep variables alive. An entry whose variable is reachable
from nowhere else is dropped; positions on the trail only grow, so the marks
held by compiled code stay valid.

On a sequential benchmark (Fibonacci and all permutations of 8 elements) the
time is the same as with the former bump allocator, 0.18 s, and the memory
falls from 496 MB to 65 MB.

A collection stops every process. In a parallel program, the other workers
therefore help with it instead of waiting:

- **Marking.** The stacks of the processes are shared out among the workers. A
  worker that has nothing left takes objects that another one has found but not
  yet followed, so one process with much data does not hold up the rest.
- **Trails.** The trail has an entry for nearly every variable that was bound
  since the last collection. In a program with little live data, dropping the
  dead entries takes most of the time of a collection. Workers share the trails
  too.

Two other changes matter less. Memory that is about to be used again is no
longer given back to the system, and collections are rarer when there are 8
workers or more.

The table gives seconds, before and after these changes, on an Intel Xeon Gold
6148 with 2 sockets of 20 cores. They were measured before numbers were kept in
registers (§5.5), which by now leaves *little* with almost nothing to collect. In
*little*, the processes compute and keep
almost nothing; in *much*, each of 32 processes keeps a map of 20,000 entries;
in *one*, a single process out of 8 keeps a map of 400,000.

| Workers | *little* | *much* | *one* |
|---|---|---|---|
| 1 | 19.50 → 18.38 | 10.19 → 9.73 | 11.94 → 11.91 |
| 4 | 7.85 → 5.47 | 8.88 → 3.59 | 13.33 → 5.98 |
| 16 | 4.36 → 2.14 | 8.80 → 1.16 | 21.98 → 4.75 |
| 32 | 4.07 → 1.86 | 9.01 → 0.94 | 22.50 → 4.58 |

With many workers the rarer collections cost memory: on an Apple M2 Ultra,
*little* with 16 workers uses 248 MB instead of 76 MB.

To test this, a special version of the runtime repeated the marking of every
collection on one worker and compared all the marks, then overwrote the memory
that was found free. The marks were the same in 179,000 collections of the test
programs, 73,000 of them shared. The same check reported an error that was put
into the sharing on purpose.

**Generations.** Most terms die young, but every collection used to mark all
that was live, such as a table that a program reads once and keeps. The
collector now has a young generation, and still moves nothing. The marks are
kept after a collection: what survived it is old, and what was allocated since,
unmarked, is young. A *minor* collection marks from the roots as before, but
marking stops at an old object, so it traces only the young ones that are
still reachable. That is enough if it also traces the old objects that now
point to young ones. Three kinds of store make such pointers:

- **Binding a variable.** Every binding is on the trail of its process, so the
  entries since the last collection are this remembered set at no extra cost
  (a process that ends leaves its entries to the collector).
- **The runtime's own records** (channels, offers, environments: the H_PTRS
  objects). They change in many places, so a minor collection traces all of
  them; they are few.
- **Filling an empty slot** of a structure that already exists: destination
  passing (§5.5) and the decoder of `decode_term`. The store marks a byte in a
  *card table*, one byte for 512 bytes of heap, with four inline instructions
  and no branch; a minor collection traces the old objects of the marked
  cards.

A minor collection first traces these, and then the roots. Which objects are
old is found before anything is marked: afterwards a young object that marking
has reached would look old, and be traced a second time (a young list built
through its holes, all of it twice: a minor collection in which everything
survived cost as much as a major one). Most dirty cards hold only young objects:
one test of the mark bits of a card skips them. A *major*
collection clears the marks and marks everything when the old data has doubled
since the last one. When most of the young objects survived a minor collection,
it saved nothing: the next 1, 3, 7, ... collections are major ones, with the
budget of a major one, until a minor collection frees most of what it looks at.
`--gc-full` turns minor collections off, and `--gc-stress` makes 7 of 8 of its
collections minor, which tests the remembered set.

The table gives milliseconds on an Apple M2 Ultra. *Churn* keeps a table of
262,144 rows (62 MB) and builds and drops 20 million list cells beside it; the
CSV reader in Edoxa reads 262,144 rows 3 times in three forms, keeping each
result while it reads the next.

| Program | full collections | generations |
|---|---|---|
| Churn: total | 361 | 120 |
| Churn: collecting (22 collections) | 265 | 27 |
| 5 million list cells kept: total | 128 | 122–129 |
| CSV in Edoxa: collecting | 980 | 900 |
| CSV in Edoxa: memory at most | 690 MB | 1,040 MB |

(These include the inline allocation of §5.5.) When most data lives on, as in
the CSV benchmark, generations save little, and the garbage among the old data
waits for a major collection, which costs memory.

### 6.3 Preemption and parallelism

A process runs on a worker thread until it waits, ends or is preempted.

- A process is preempted after 1,000,000 steps, or the number given with
  `--quantum N`: allocations, and calls that work on machine numbers (§5.5).
  Steps are deterministic, so the execution still is. While no other process can
  run, calls are not counted, so programs with one process pay nothing.
- `--workers N` starts N workers. Each has a queue of ready processes, and an
  idle worker takes from the others. Processes that may share logic variables
  form a group, and one process of a group runs at a time, so bindings need no
  locks. A spawned process gets a copy of its terms and its own group; a
  branch of `P | Q` gets its own group if the variables it shares are ground.

On a program with eight independent processes, 8 workers took 0.15 s instead
of 0.52 s (Apple silicon, 16 cores).

### 6.4 Failure and cancellation

A process that fails, or makes an error, ends alone. Its outcome goes to the
processes that watch it.

- **Unwatched failures.** The failure of a `spawn`ed process is reported at once,
  since no handle exists. For a process begun with `start` the runtime keeps the
  failure until somebody watches the process. It is reported when the collector
  finds that the handle can no longer be reached, or when the program ends.
  Reporting it at once would be a race: the process may fail before its parent
  reaches `await`.
- **Cancellation** marks a process and those it has started, and wakes them if
  they wait. A marked process ends when it next communicates, waits or allocates.
- **Parallel composition.** When a branch of `P | Q` fails, the others are
  cancelled and the composition fails.
- **Deadlock detection** counts the processes that are running, ready, or waiting
  for a time or a socket. At zero, either `main` has ended and so does the
  program, or every process is blocked.

### 6.5 Terms between programs

`send_term` and `receive_term` (module `net`) transmit terms as text. Types do
not exist at run time, so the compiler passes a description of the type
(`typerep A`) to these primitives. The receiver checks each constructor against
it. A term that arrives from another program therefore has the type that the
receiving program was checked with, or is rejected.

### 6.6 Speed for text and data

On 2026-12-23 the compiler and the runtime were tuned against one measure: a
CSV reader written in Edoxa (`edoxac/tests/csv_edoxa.edoxa`, run with the argument
`bench`), checked against the reader of the runtime, in C++, on 262,144 rows.
The work was then closed. The result, against the compiler of the day before
(commit `cf21b6b`), on the same machine:

| Program | Before | After | C or C++ |
|---|---|---|---|
| CSV reader in Edoxa, plain fields | 490 ms | 55 ms | 50–60 ms |
| CSV reader in Edoxa, mixed fields | 405 ms | 75 ms | 70 ms |
| CSV reader in Edoxa, quoted fields | 655 ms | 170 ms | 70–80 ms |
| A list of 5 million elements, built front to back | 300 ms | 112 ms | — |
| A loop over the bytes of 189 MB | 370 ms | 230 ms | 97 ms |

The steps, in the order they were made, with what each gave when it was made:

| Step | Where | Effect |
|---|---|---|
| `foreign native`: primitives called with machine numbers | §5.5, reference §4 | a `byte_at` loop 78 to 2.4 ns a byte |
| No backtracking state for conditions that bind nothing | §5.5 | the CSV reader 430–700 to 130–390 ms |
| `csv_table`: rows as arrays of strings | `csv` | 195 to 142 MB live |
| Slices that share the bytes of their string | §6 | 142 to 118 MB |
| The integers -256 to 1023 made once and shared | §6 | 118 to 102 MB |
| An array of at most 32 elements in one cell | `arrays` | 102 to 86 MB |
| A string in a cell of 16 bytes, its bytes behind it | §6 | 86 to 62 MB |
| Destination passing (`$dst`) | §5.5 | 5 million list cells 382 to 159 ms, 512 to 256 MB |
| A young generation that moves nothing | §6.2 | much garbage beside live data: 400 to 165 ms |
| Inline allocation | §5.5 | 5 million list cells 150 to 128 ms |
| `byte_at` and `size` inline | §5.5 | 189 MB of bytes 284 to 191 ms |
| String literals as constant cells | §5.5 | quoted fields, 10 parses: 4.2 to 3.3 s |
| Tests of ground terms bind nothing | §5.5 | no mark for `Ps = nil`; no time to measure |
| Structures with a header of 16 bytes | §6 | the CSV benchmark 2.13 to 1.80 s, 461 to 325 MB |
| Minor collections that trace the young once | §6.2 | a minor collection of 128 MB 58 to 30 ms |

Tried and dropped: a smaller growth step for the collector's threshold (1.75,
1.5 or 1.33 instead of 2), slower almost everywhere (§6.2); and full
collections after every minor one in which most survived, which helped some
sizes and hurt others.

What remains is mostly the collector. Collecting is still about two thirds of
the time of the quoted fields: they make many small pieces that live until the
field is joined. The further steps are each a project of their own:

- exact roots from LLVM's stack maps, and then a young generation that copies
  (allocation by a pointer increment, a cost in proportion to what survives);
- integers kept in the pointer instead of a cell;
- marking shared by every worker, since a collection stops them all already;
- a young generation per process, so that a collection stops only one.

A lesson of the work: each step was measured before it was kept, and a
diagnosis was checked against a trace of each collection, not taken from the
totals alone. Two diagnoses made from the totals were wrong.

## 7. The standard library

The library is written in Edoxa (`edoxac/lib`, about 2,000 lines without the Atkinson
libraries).

| Module | Lines | Contents |
|---|---|---|
| `builtin` | 151 | basic types, arithmetic, strings, I/O, `solutions`/`findall`, channels and processes (mostly `foreign`) |
| `lists` | 85 | list predicates, higher-order `map`/`filter`/`foldl`, `phrase` |
| `processes` | 51 | handles and outcomes, time limits, supervision, buffered channels |
| `net` | 40 | TCP connections, typed terms between programs |
| `maps`, `arrays` | 30, 17 | persistent maps (treaps) and arrays (trees of width 32) |
| `json`, `dates` | 26, 61 | JSON texts; the clock and the calendar |
| `agents` | 277 | ⟨W, A, D, V⟩, satisfaction, `perform`, `adopt`, planning, the BDI cycle, `serve_agent` |
| `karo` | 144 | KARO logic |
| `bratman` | 256 | Bratman's intentions |
| `cl` | 105 | Cohen and Levesque |
| `hybrid` | 77 | nominals and time |
| `kelsen` | 760 | legal orders, O/P/F with the laws of OS, conduct and sanctions, $\mathcal{K}$, joint models |
| `ihl` | 377 | IHL model checking, multi-agent models, communication |
| `conversation` | 58 | the steps of a model from the messages agents received |

## 8. Case studies

### 8.1 Atkinson's theory ([../atkinson](../atkinson))

`atkinson.edoxa` (700 lines) implements:

- AS1 and its objections;
- VAFs and their evaluation by an audience;
- choice and explanation;
- AATS, AS2 and its critical questions.

Three programs use it:

| Program | Shows |
|---|---|
| `diet.edoxa` | two agents argue about dieting |
| `pierson.edoxa` | *Pierson v. Post*, with the frameworks generated from the objections of the 2006 paper |
| `trains.edoxa` | the two trains and the social law SL1 (AATS, AS2) |

### 8.2 *Pierson v. Post* in the multi-agent model ([../case_study/pierson/__pierson_post_case.md](../case_study/pierson/__pierson_post_case.md))

[../case_study/pierson/pierson_post.edoxa](../case_study/pierson/pierson_post.edoxa) solves the case as
posed by Atkinson & Bench-Capon (2005), in the chapter's multi-agent model.

**Agents.** There are four agents, built from three templates (`judge`,
`public_minded`, `humane`):

| Agent | Audience |
|---|---|
| Livingston (L) | publicBenefit > lessLitigation > economicBenefit |
| Tompkins (T) | lessLitigation > economicBenefit |
| Banks (B) | humaneness > publicBenefit > lessLitigation > economicBenefit |
| Trollope (A) | publicBenefit > lessLitigation > economicBenefit |

Their beliefs are those of the paper's Table III.

**Law.** Three system blocks hold the law:

- `new_york`, the received law: occupancy, remedy, no title;
- `english`, the precedent *Keeble v. Hickeringill*, which is valid under
  `reception`;
- `livingston_law`, Livingston's pursuit rule, which takes precedence over
  occupancy.

**The hearing.** The hearing is a π-calculus program:

- each judge runs as `j_start inbox`;
- at each of the three levels, the court process sends `propose L r` and
  `decide L r`, each with a fresh reply channel `r`;
- the judges reply with the arguments they can make;
- the court hands every judge all the arguments put forward at that level
  (`decide L Heard r`), so the judges hear each other;
- each judge replies with its ruling.

A judge weighs a heard objection against its own knowledge. It dismisses the
objection when the objection rests on a factual disagreement or denies a desire or
value the judge holds. It acts only on arguments for values in its own
ordering.

A judge's `decide` handler changes its knowledge:

- it performs the chosen action;
- it adopts the derived desire that the action realises;
- it serves the next level with the new knowledge.

So each decision is a premise of the judge's next level. The judges share
arguments but not beliefs.

**Results.**

- **Paper decisions.** All 12 per-level decisions and the argument each
  judge relies on agree with the paper.
- **Who makes each argument.** For each of the 22 arguments of Figures
  1–3, the judges the paper names are among those the program computes. In
  5 cases the program also finds judges that the figures do not name; this
  never changes a decision.
- **Final rulings.** L and A find for the plaintiff; T and B find for the
  defendant.
- **Resolution after deliberation.** The four judges divide 2–2, but Banks
  and Trollope are the paper's hypothetical judges, not members of the
  court. The court's opinion, by Tompkins, is judgment for the defendant,
  Pierson. Livingston dissents.
- **The court record.** The program holds the historical resolution as fixed
  facts and prints it to standard output:
  - the citation: *Pierson v. Post*, 3 Cai. R. 175 (N.Y. Sup. Ct. 1805);
  - the judgment: for the defendant, Pierson, reversing the judgment below
    for Post;
  - the opinion of the court by Tompkins, and Livingston's dissent;
  - the holding: pursuit alone gives no property in a wild animal, and
    possession needs mortal wounding, capture or certain control.

  It then checks the computed rulings against the record. Tompkins's
  ruling, Livingston's ruling and the judgment all agree.
- **The resolution in words.** For each of the four judges, the program
  prints an opinion to standard output. At each level the opinion gives:
  - the question and the judge's decision;
  - the accepted argument the decision rests on: the one whose value ranks
    best in the judge's ordering, by the same rule that decided;
  - each rejected argument for another decision, with the accepted
    arguments that defeat it.

  Every word is a string written in the program:
  - the argument texts;
  - four phrase tables (`decision_words`, `value_words`, `level_question`,
    `role_words`);
  - the sentence templates.

  The computed rulings choose which strings appear. The program adds no
  other words, and it prints a note saying so. For example, Tompkins's
  opinion reads at Level 3:

  ```
  Decision: judgment for the defendant, Pierson.
  Because: "where there is no ownership: find for defendant" (Arg7; value: less litigation).
  Rejected: "where there is malicious interference by the defendant: find for plaintiff,
    condemning immoral behaviour" (Arg8; value: public benefit),
    defeated by "where there is no ownership: find for defendant" (Arg7; value: less litigation)
    defeated by "given the facts of Keeble (productive activity), finding for the defendant
    demotes economic benefit" (Arg10; value: economic benefit)
    defeated by "public benefit is not a value the law should promote" (V1c; value: no value)
  ```

  Long lines of the program's output are broken here to fit the page.
- **Legal order.**
  - Livingston's course of action (to encourage hunting, find ownership and
    then find for the plaintiff) is allowed only under his own pursuit
    rule.
  - Trollope's verdict is forbidden by `no_remedy`.
  - OS1 holds for every judge.
- **Model $\mathcal{K}$.** The model of the hearing has 8 states (norms) and 15
  worlds, and it meets every condition of an IHL model.
- **Model formulas.** 16 formulas are checked: Poss, After and $\mathrm{Bel}_g^t$
  along each judge's decisions. All are as expected.

In total the program prints 69 comparisons, and all of them are `ok`:
66 against the paper and the model, and 3 against the court record. The
final decisions also agree with the generative model in
`atkinson/pierson.edoxa`.

### 8.3 Communication between judges in the IHL model (exploratory)

This subsection explores what the IHL model and Edoxa can do. It changes
nothing in `pierson_post.edoxa`, whose output and checks are those of 8.2.
The full account is section 9 of
[../case_study/pierson/__pierson_post_case.md](../case_study/pierson/__pierson_post_case.md).

**No judge enters another judge's world.** In the model of the hearing all
judges share one set of worlds; they differ in which relations they may
follow:

| Mechanism | In `ihl.edoxa` | In `pierson_post.edoxa` |
|---|---|---|
| Action access $\prec$, [g:a], ⟨g:a⟩ | `iedge(D, Ag, Act, E)`, `acc_act`, `ibox_act` | each judge has only its own path `N@facts`, `N@level1`, ...; no edge joins two judges |
| Indistinguishability $\approx_{s,g}$, $K_g$ | `ieq(Ag, D, E)`, `ep_same`, `iknow` | empty (`mkstate N Worlds nil Edges nil Val`): each judge knows what holds in its own world |
| Identity $\sim_s$ | the third field of `mkstate` | empty |
| @ | `iat(Nom, F)` | used by `verify`; it belongs to the observer, not to a judge |

So the judges do not communicate inside the model of the hearing: they
share arguments in the π-calculus hearing (8.2), not knowledge in the model.

**What Edoxa can do.** A separate test, `case_study/pierson/conference.edoxa`, shows that
the current language and libraries model communication between judges:

- the court passes Trollope the channel of Livingston's inbox (name
  passing), and Trollope then argues with Livingston directly;
- Livingston, with no view on malice, adopts Trollope's: `set_belief`,
  then `drop` of its intention to find for the defendant and a new
  intention to find for the plaintiff;
- the same exchange as an IHL model, whose `comm_step` from Trollope to
  Livingston is derived from the message that Livingston received.

```
  livingston before: certainty of malice 0.0, intentions [intention "forDefendant" ["findDefendant"]]
  livingston after : certainty of malice 1.0, intentions [intention "forPlaintiff" ["findPlaintiff"]]
  heard: [heard "trollope" "livingston" "malice"]
  IHL model: 0 problems
  at before: K_livingston malice = no
  at message 1: K_livingston malice = yes
```

| State | Livingston observes | Livingston tells `w_malice` from `w_innocent` | $K_{\mathit{livingston}}$ malice |
|---|---|---|---|
| before | nothing | no | no |
| message 1 | that Trollope knows malice | yes | yes |

The modeller must still write the persuasion rule (when a judge changes its
view), fix the protocol order (synchronous sends between two judges at the
same moment deadlock), and say what the judges know at the start. A communicating hearing in `pierson_post.edoxa`
would fill the empty `ieq` field, for instance with `comm_ihl_model`;
keeping the edges $\prec$ would keep the paper's decisions. It is a
possible scenario, not implemented.

## 9. Verification

| Suite | Command | Result |
|---|---|---|
| Compiler and library | `sh edoxac/tests/run.sh` | 166 passed, 0 failed |
| Atkinson | `make -C atkinson test` | 4 passed, 0 failed |
| *Pierson v. Post* | `sh case_study/pierson/run.sh` | 3 passed, 0 failed |
| Proofs (Lean 4) | `sh proofs/check.sh` | 28 proved, 0 failed |

**Compiler and library tests.**

- 42 programs are compared with their expected output, apart from the numbers in
  the names of unbound variables. They cover:
  - syntax, kinds, standard notation, comments;
  - logic: `pi`, `sigma`, `=>`, higher order;
  - processes: outcomes, cancellation, time limits, closed channels, TCP;
  - every library;
  - agent, system and model blocks;
  - Miller & Nadathur ch. 11, without and with pattern unification;
  - pattern unification, memory, files, fairness and parallelism;
  - maps, arrays, JSON and dates;
  - the `edoxac/examples` programs.
- Encrypted connections: 60 clients at once, 40 MB in both directions, a client
  that never begins the handshake, and nine cases that must be refused, such as a
  certificate for another host.
- 12 negative tests check the diagnostics:
  - bad kind, type error, undeclared name, undeclared function, undefined
    predicate;
  - block errors, nominal without parentheses;
  - failure, instantiation error, deadlock, an equation that stays
    open, a process failure that nobody watches.
- 68 runs repeat some of the programs with the collector at every opportunity,
  with preemption and with parallel workers. The output must not change. The
  test with large maps and arrays (`data_large`) is left out of the runs with the
  collector at every opportunity, where it would take minutes.

- 9 programs are also compiled with `-g`, and one with `-O0`. Their output must
  not change.
- The trace of one program is compared with the expected one, and the output of
  another must not change when all its calls are traced.

Delayed equations (§6.1) were tested with 8,640 random systems of equations over
three unknown functions. Each was solved three times: with the functions chosen
first, so that nothing is delayed, with them chosen last, and in a random order.
The solutions were always the same.

Keeping numbers in registers (§5.5) was also tested with random programs, which
were compiled with the compiler before and after the change: 8,800 programs with
numbers as arguments, results and list elements, unbound variables, alternatives,
negation, processes and errors. About a quarter of them do not end or exhaust the
stack; the others had the same output and the same errors, except for the numbers
in the names of unbound variables (`_12`). Four mistakes that were put into the
compiler on purpose were all found.

Matching was tested in the same way, with 5,500 programs that also have
constructors of their own, nested patterns, and structures with variables inside.
The only other differences were in programs that make a cyclic term
(`X = 1 :: X`) after a `pi`. Edoxa has no occurs check, and whether such an equation
fails there depends on the age of the variable. Of six planted mistakes, the tests
found five. The sixth, variables created too late for `pi`, led to a new case in
`edoxac/tests/matching.edoxa`, which finds it.

The index of assumed clauses (§5.5) was tested with 1,013 random programs that nest
`=>` and `pi`, with clauses that have bodies, variables of their own and variables of
the goal. They gave the same answers in the same order as with the compiler before,
except for the numbers in the names of unbound variables.

Lazy substitution (§6.1) was tested with 2,365 random programs that build λ-terms with
functions of one and two arguments, apply them to each other, solve for functions and
backtrack. Output and errors were those of the runtime before, again except for the
names of unbound variables. Seven programs with shapes that might suit it badly (large
bodies without the variable, long chains, 400 nested binders) were never slower, and
the nested one five times faster.

Remembered scopes (§6.1) were tested with 1,199 random programs that nest `pi` and
`sigma`, bind variables of different ages and backtrack, and print after each step
whether it succeeded, several million times in all. No answer differed from that of
the runtime before. Of nine mistakes planted on purpose, one turned out to be harmless;
`edoxac/tests/scope.edoxa` finds the other eight.

A session in the debugger (`edoxac/tests/debugger.sh`) is a separate test, since
LLDB needs the permission of the system.

**The Pierson suite** checks three things:

- the output against the expected output;
- that no comparison with the paper or the court record differs;
- the final rulings against `atkinson/pierson.edoxa`.

### 9.1 Proofs

The directory [../proofs](../proofs) contains theorems checked by Lean 4. They
use only Lean's standard axioms.

| File | Theorem |
|---|---|
| `Cps.lean` | When the search for a goal is finite, the compiled code calls its continuation on exactly the answers of depth-first search, in order, until it is cut (`cps_correct`). For programs without conditionals these are exactly the answers derivable by SLD resolution (`ans_sound`, `ans_complete`). |
| `Cps.lean` | Performing last calls in a loop gives the same answer (`dir_correct`). |
| `Trail.lean` | Undoing the trail restores the bindings (`undo_restores`), and restores every live variable after the collector has dropped the entries of dead ones (`undo_live`). |
| `Pi.lean` | Every step of the scheduler is a π-calculus reduction or only makes a process wait, under any scheduling policy (`step_sound`). When no process is ready, no reduction is possible (`deadlock`); otherwise the scheduler can go on (`progress`). |
| `Pattern.lean` | The solution of a pattern equation is correct, unique and well scoped (`solution`, `unique`, `body_scope`), and failure for scope means there is none (`no_solution`). |
| `Assume.lean` | `D => G` agrees with the proof rules of implication: G is proved with D added, and a call may use an assumed clause, newest first (`sld_iff`); the search finds exactly those answers (`assume_sound`, `assume_complete`). The generated code keeps the assumed clauses in a variable of the process, saved and restored around the goals after the implication; it computes the same as the goal under its context and leaves the variable as it found it (`machine_correct`, `code_correct`). |
| `Scope.lean` | The scope check of `pi` (stamps of constants, scopes of variables, lowered when a variable is bound) keeps every constant reachable from a variable within its scope (`reach_scope`, `bind_ok`), so the constant of a `pi` never becomes part of the value of a variable that existed before it, whatever is bound or undone later (`no_escape`); a binding the check refuses would make it so (`check_needed`). |
| `Cancel.lean` | In every interleaving of the process that waits, the one that cancels it and a partner, at most one claims it (`one_waker`), and once cancellation is done the process is not asleep unless another has claimed it, to wake it (`no_lost_wakeup`). In the scheduler, cancelling takes exactly one process out of the solution (`cancel_sound`), and the deadlock theorem still holds (`deadlock_c`). |

The theorems are about models written by hand. That the C++ code and the
generated LLVM code follow the models is supported by inspection and by the
tests, not by proof. The models leave out nested binders in pattern
equations, the collector's marking of the heap, the indexing of assumed clauses
(which only skips clauses that cannot match), and the additions to the
π-calculus: `after`, and buffered and closed channels.

## 10. Limitations and further work

| Limitation | Consequence | Direction |
|---|---|---|
| A delayed equation may stay open where its result matters (§6.1) | an error, where λProlog would show it with the answer | continue with the alternatives that remain |
| The collector is conservative | a number that looks like a pointer may keep garbage alive | stack maps from LLVM |
| Collecting is most of the time of programs that make many small terms (§6.6) | quoted CSV fields in Edoxa are 2–3 times slower than in C++ | a copying young generation over exact roots |
| Loops that leave choice points use stack | a long-running loop must be written with `once` | determinism analysis of higher-order calls |
| Branches of `P \| Q` that share an unbound variable are not parallel | no speed-up for them | run them on copies and unify at the end |
| TLS needs the OpenSSL library of the system, and servers do not ask for certificates of clients | a program must identify its clients itself | client certificates |
| The order of actions is not in the norms | "warn before leaving" cannot be written; the model $\mathcal{K}$ looks at the next action alone | norms of a temporal logic over the record of conduct |
| Q evaluated by its meaning | the second-order definition is not checked | — |
| FIPA ontologies, topos/sheaf semantics | not realised | analysis first (manual, Appendix B) |
| The resolution in words is built from fixed phrases | it states the computed rulings, but it cannot rephrase or summarise them | — |
| Judges in *Pierson* share arguments, not beliefs | hearing an argument never changes what a judge believes | belief revision from testimony, e.g. `comm_step` refinement in the hearing |
| What agents know at the start of a conversation is written by hand | `Worlds`, `Val` and `Obs` may not agree with the agents' beliefs | derive them from the agents, with a place for false beliefs |
| The proofs are about models | the step from model to code is not verified | relate the models to the generated LLVM code |

## References

- Atkinson, K., Bench-Capon, T. (2005). Legal case-based reasoning as
  practical reasoning. *Artificial Intelligence and Law* 13.
- Atkinson, K., Bench-Capon, T. (2007). Practical reasoning as presumptive
  argumentation using action based alternating transition systems.
  *Artificial Intelligence* 171.
- Atkinson, K., Bench-Capon, T., McBurney, P. (2006). Computational
  representation of practical argument. *Synthese*.
- Bench-Capon, T. (2003). Persuasion in practical argument using
  value-based argumentation frameworks. *Journal of Logic and Computation*.
- Braga, C., Haeusler, E. H., Santos, B. C. (2017). Kelsenian legal systems
  in intuitionistic hybrid logic. *JURIX 2017*.
- Bratman, M. E. (1987). *Intention, Plans, and Practical Reason*.
- Braüner, T. (2011). *Hybrid Logic and its Proof-Theory*.
- Braüner, T., de Paiva, V. (2006). Intuitionistic hybrid logic.
- Cohen, P. R., Levesque, H. J. (1990). Intention is choice with commitment.
- Dung, P. M. (1995). On the acceptability of arguments and its fundamental
  role in nonmonotonic reasoning, logic programming and n-person games.
- Kelsen, H. (1967). *Pure Theory of Law*.
- Mascardi, V., Martelli, M., Sterling, L. (2003). Logic-based specification
  languages for intelligent software agents. arXiv:cs/0311024.
- Meyer, J.-J. Ch., Broersen, J., Herzig, A. (2015). BDI logics. In
  *Handbook of Epistemic Logic*.
- Miller, D., Nadathur, G. (2012). *Programming with Higher-Order Logic*.
- Milner, R. (1999). *Communicating and Mobile Systems: the π-Calculus*.
- Vidal-López, R., González-Ruíz, J. L., Marcial-Romero, J. R.,
  Hernández-Servín, J. A. (2023). Towards a Formal Language in Law. In
  *Handbook of Research on Applied Artificial Intelligence and Robotics for
  Government Processes*.
