---
title: "*Pierson v. Post* in Edoxa"
subtitle: "Atkinson & Bench-Capon (2005) in the multi-agent model of *Towards a Formal Language in Law*"
date: "2026-12-13"
mainfont: STIXGeneral
mathfont: STIX Two Math
monofont: Menlo
monofontoptions: "Scale=0.8"
geometry: margin=2.2cm
fontsize: 11pt
colorlinks: true
header-includes:
  - \usepackage{fvextra}
  - \RecustomVerbatimEnvironment{verbatim}{Verbatim}{breaklines,breakanywhere}
  - \DefineVerbatimEnvironment{Highlighting}{Verbatim}{breaklines,breakanywhere,commandchars=\\\{\}}
---

*Test case of the Edoxa language (PLAN.md, "Testing"). Sources: this folder, [case_study/pierson/](./).*

The problem is the one posed by K. Atkinson and T. Bench-Capon, *Legal
case-based reasoning as practical reasoning* (Artificial Intelligence and
Law 13, 2005, pp. 93–131). It is solved with the multi-agent model of the
chapter *Towards a Formal Language in Law* (LanguageInLaw.pdf, pp. 80–84).

## 1. The problem

*Pierson v. Post* (Supreme Court of New York, 1805). Post was hunting a fox
on waste land. Pierson, knowing this, killed the fox and carried it off.
Did pursuit give Post a property in the fox?
Tompkins delivered the opinion of the court, for Pierson. Livingston
dissented.

Atkinson and Bench-Capon reconstruct the case with four BDI agents:

- **L**, Livingston: hunting rids farmers of a pest, so it is of public
  benefit.
- **T**, Tompkins: only clear law counts.
- **A**, Anthony Trollope: hunters preserve foxes, and Pierson's interference
  was malicious.
- **B**, Tony Banks: hunting is cruel.

The agents' knowledge is given in three tables:

- Table I: desires 1–9, each with the value it promotes or demotes and its
  condition.
- Table II: the derivable desires 10 and 11.
- Table III: the beliefs of each agent about seven propositions F1–F7.

Each agent instantiates the argument scheme AS1 ("in circumstances R we
should do A, to bring about S, which realises goal G and promotes value V")
and objects to the arguments of the others by critical questions. The objections
used are 1a, 2a, 4b, 6, 7b, 8, 10, 11a, 15 and 16, with the pre-conditions
of the paper's §2.1.

The reasoning runs at three levels (Figures 1–3), and a conclusion at one
level is a premise at the next:

| Level | Question | Arguments |
|---|---|---|
| 1 | Should fox hunting be encouraged? (the world) | Arg1, Arg2, and objections by T, B, A, L |
| 2 | Did pursuit give ownership? (legal concepts) | Arg3, Arg4, Arg5 |
| 3 | For whom should the court find? (legal consequences) | Arg6–Arg10 |

Each agent evaluates the frameworks as an audience, that is, with its own
ordering of values. The paper's answers are:

| Level | L | T | B | A |
|---|---|---|---|---|
| 1 | encourage hunting (Arg1) | neither | discourage (Arg2) | discourage |
| 2 | ownership (Arg3) | no ownership (Arg5) | no ownership (Arg5) | no ownership (Arg5) |
| 3 | plaintiff (Arg6) | defendant (Arg7) | defendant (Arg7) | plaintiff (Arg8) |

## 2. The model: what the chapter adds

The chapter defines a multi-agent system from a Kelsenian point of view:

- **Norms as individuals**, ordered by a reflexive and transitive precedence,
  with **normative connections** between systems (principles I–III, p. 80).
- **The normative system as an IHL model**: $\mathcal{K}$ = $\langle (N, <), \{D, \emptyset, R^n_{a,g}, \nu\} \rangle$
  with $R^n_{a,g} = \bigcup \prec_i \subseteq D \times a \times D$. This is an intuitionistic hybrid model
  ⟨(S, ≤), {W_s, ∼_s, ≺_s, ν_s}⟩ whose states of knowledge are the norms
  (p. 81–82).
- **Agents in Cohen and Levesque's terms**: $\mathrm{Poss}_a\,\varphi$, $\mathrm{After}_a\,\varphi = \neg\mathrm{Poss}_a\neg\varphi$,
  Bel. Nominals and @ name moments ($\mathrm{Bel}_g^t\,\varphi$, p. 84).
- **Deontic operators O and P** with (OS1) Op ≡ ¬P¬p (p. 84).

The solution has the four parts the chapter calls for.

| Part | Chapter | In [pierson_post.edoxa](pierson_post.edoxa) |
|---|---|---|
| 1. Agents | BDI agents | Four `agent` blocks, built from three `template`s: `judge` (desires 1–3, the decisions, the hearing protocol), `public_minded` (desires 4–7 and 10) and `humane` (desires 8, 9 and 11). Beliefs exactly as in Table III; values and orderings as in §4. Each agent runs as a π-calculus process serving its inbox. |
| 2. Hearing | agents that communicate | At each level the court process sends each agent `propose L r` over its inbox; the reply, the arguments the agent puts forward, comes on a fresh channel `r` (`nu r\ …`). The court then sends every agent `decide L Heard r`, where `Heard` is everything put forward at that level, so each judge hears the others' arguments before it decides. Beliefs are not shared: each judge weighs what it hears against its own knowledge, desires and values. |
| 3. Legal order | principles I–III; O, P, OS1 | Three `system` blocks: `new_york` (basic norm, reception, occupancy, remedy, no remedy, no title), `english` (Keeble v. Hickeringill, a normative connection) and `livingston_law` (the norm Livingston proposes, with `precedence pursuit_rule > occupancy`). Each agent `obeys` its systems. |
| 4. Model $\mathcal{K}$ | $\langle (N, <), \{D, \emptyset, R^n_{a,g}, \nu\} \rangle$ | States are the norms, ordered by validity. D holds each agent's belief state at `facts` and after each level it decides. $R^n_{a,g}$ contains the decisions *a* of agent *g* that norm *n* allows (with every norm above it). ν is what the agents believe, and ∼ = ∅. $\mathrm{Poss}_a$ is `<g:a>`, $\mathrm{After}_a$ is `[g:a]`, and $\mathrm{Bel}_g^t$ is `@t p` with a nominal per world. |

### 2.1 From beliefs to arguments

The program does not copy the figures. Every agent works out from its own
knowledge which of the paper's arguments it can put forward (`makes`):

- **An AS1 argument** (Definition 6, a presumptive argument): the agent
  believes the circumstances R (satS), holds the desire, and the desire bears
  on a value it recognises.
- **An objection**: its pre-condition holds for the agent:
  - 1a: the agent does not believe a circumstance (not satS);
  - 2a, 4b, 6: it disbelieves F5;
  - 15: it lacks the desire;
  - 16: it does not recognise the value.

  An agent also does not object to its own argument.

Each argument records whom the paper's figure credits with it, and the
program checks that those agents are among the ones computed. The levels are
chained through beliefs. Deciding at a level is performing an action:
`encourageHunting` makes `encouraged` true, `findNoOwnership` makes
`ownership` false, and so on. The circumstances of a higher-level argument
are those beliefs: Arg3 needs `encouraged`, Arg6 `ownership`, Arg7
`not ownership`. An agent that decides to encourage hunting also adopts the
derived desire 10 of Table II.

### 2.2 Evaluation by an audience

At each level, each agent (`evaluate_level`) takes three steps:

1. **It filters what it entertains.**
   - It entertains an AS1 argument whose circumstances it can assume (satA),
     whoever put it forward.
   - It entertains an objection it could make itself.
   - It entertains an objection it heard from another judge, unless it
     *rejects* one of the objection's grounds:
     - a factual disagreement: the judge knows otherwise;
     - the denial of a desire or a value the judge holds. For example, B
       hears T's V1a, "public benefit is not a value", and dismisses it
       because B holds public benefit.

   This is the paper's rule: "the objection of A … can be ignored by L as it
   turned on a factual disagreement" (§4). The output lists, for each judge
   and level, the arguments it heard and dismissed.
2. **It computes defeat, as in Bench-Capon's VAFs.** X defeats Y unless the
   agent prefers Y's value to X's. A purely factual objection always defeats. An
   objection between two arguments for the same decision questions a reason, not
   the decision, so it does not defeat. This is how all of T, B and A
   "accept Arg5" at Level 2 although B states Arg4 against it with objection 10.
3. **It decides.** It takes the grounded extension, then the decision of the
   accepted argument with the best-ranked value. Only a value in the judge's
   own ordering is a reason for it to act.

   An argument the judge heard for a value it does not hold may still defeat
   other arguments, but the judge does not act on it. At Level 1, T hears
   and accepts A's Alt, which argues for public benefit. Alt defeats Arg1, so
   T still takes no side, as in the paper.

## 3. Results

Output: [expected/pierson_post.out](expected/pierson_post.out).

### 3.1 The three levels: every answer of the paper is reproduced

| Level | Agent | Accepted (in) | Decision | Paper |
|---|---|---|---|---|
| 1 | L | Arg1, Suff | encourageHunting | ok |
| 1 | T | V1a, Suff, Dem, Cons, Alt | none | ok |
| 1 | B | Arg2, Kill, Dem, Cons, Alt | discourageHunting | ok |
| 1 | A | Suff, Dem, Cons, Alt | discourageHunting | ok |
| 2 | L | Arg3, NotArg2 | findOwnership | ok |
| 2 | T | Arg5, NotArg1, V1b, NotArg2 | findNoOwnership | ok |
| 2 | B | Arg4, Arg5, NotArg1 | findNoOwnership | ok |
| 2 | A | Arg4, Arg5, NotArg1 | findNoOwnership | ok |
| 3 | L | Arg6, Arg10, NotMI | findPlaintiff | ok |
| 3 | T | Arg7, Arg10, NotArg3, V1c | findDefendant | ok |
| 3 | B | Arg7, NotArg3, NotMI | findDefendant | ok |
| 3 | A | Arg8, Arg9, Arg10, NotArg3 | findPlaintiff | ok |

All twelve decisions agree with the paper. So does the argument the paper
says each agent relies on: L Arg1, Arg3, Arg6; T Arg5, Arg7; B Arg2, Arg5,
Arg7; A Alt (objection 6, "¬EH promotes PB"), Arg5, Arg8.

**The resolution after deliberation.** A judge's decision at one level
changes its own knowledge:

- the `decide` handler performs the chosen action, whose effects change the
  judge's beliefs;
- it adopts the derived desire that the action realises;
- it returns the new knowledge `K2`, and the judge's process serves the next
  message with it.

So each judge's decision at one level is a premise of its next level.

The judges hear each other's arguments through the court:

- the court collects what every judge puts forward at a level;
- it hands the whole list to every judge with the `decide` message.

What a judge hears can enlarge its accepted set. At Level 3, every judge
except B accepts T's Arg10 (Keeble: finding for the defendant demotes
economic benefit). It never changes a decision. The judges keep their own
beliefs: a judge's knowledge changes only through its own decisions.

The program prints each judge's knowledge after the hearing:

| Judge | encouraged | discouraged | ownership | plaintiff | defendant | Finds for |
|---|---|---|---|---|---|---|
| L | + | − | + | + | − | the plaintiff, Post |
| T | ? | ? | − | − | + | the defendant, Pierson |
| B | − | + | − | − | + | the defendant, Pierson |
| A | − | + | − | + | − | the plaintiff, Post |

In the table, + means believed, − disbelieved and ? unknown. T took no side
at Level 1, so it has no belief about hunting being encouraged or
discouraged.

The four audiences divide 2–2. B and A are the paper's hypothetical judges,
added to explore other value orderings, so they are not members of the
court. The resolution is the opinion of the court, given by Tompkins:
**judgment for the defendant, Pierson**, because Post had no property in
the fox. Livingston dissents.

**The resolution of the court, from the record.** The program holds the
historical decision as fixed facts and prints it after the hearing:

- the citation: *Pierson v. Post*, 3 Cai. R. 175 (N.Y. Sup. Ct. 1805);
- the judgment: for the defendant, Pierson, reversing the judgment below
  for Post;
- the opinion of the court by Tompkins, and Livingston's dissent;
- the holding: pursuit alone gives no property in a wild animal, and
  possession needs mortal wounding, capture or certain control.

It then checks the computed rulings against the record. Tompkins's ruling,
Livingston's ruling and the judgment all agree (`ok`), and `run.sh` would
report a disagreement as `DIFFERS`.

**Who puts forward each argument.** For all 22 arguments of Figures 1–3, the
agents named in the paper are among those computed. Five times the computed
set is larger than the figure:

| Argument | Figure | Computed | Why |
|---|---|---|---|
| Suff (15) | L | L, T, A | T and A also lack the desire *less suffering* (§4: "T, L and A do not accept desires 8 and 9") |
| NotArg1 (1a) | A | T, B, A | none of the three concluded that hunting should be encouraged |
| NotArg2 (1a) | L | L, T | T took no side at Level 1 |
| Arg7 | T | T, B, A | all three found no ownership at Level 2; the paper says B "finds Arg7 acceptable" |
| NotMI (1a) | B | L, B | L does not know whether Pierson was malicious (F3 = 0 in Table III) |

The figures show who raised each point in the debate. The computation shows
who is entitled to raise it. The extra entries never change a decision.

### 3.2 The legal order

Every norm derives its validity from the basic norm `constitution` through
`reception`. `keeble` (English law) and `pursuit_rule` (Livingston's norm)
are normative connections into the New York system (principle III).

Each judge was evaluated under the order it obeys, with its beliefs after
Level 2 (before the last decision):

| Judge | O findPlaintiff | F findPlaintiff | O findDefendant | O ownership | F ownership | OS1 |
|---|---|---|---|---|---|---|
| L (with `livingston_law`) | yes | no | no | yes | no | ok |
| T | no | yes | yes | no | yes | ok |
| B | no | yes | yes | no | yes | ok |
| A | no | yes | yes | no | yes | ok |

- **T and B** decide as the law obliges them.
- **L** is obliged to find for Post only under the norm he proposes. There,
  `pursuit_rule` prevails over `occupancy` by precedence, so ownership is
  obligatory and not forbidden. This is the paper's observation that
  Livingston "needs to argue instrumentally" at Level 1 to change the law
  (§5, §6).
- **A's verdict is forbidden** by `no_remedy`: he finds for Post without
  ownership, on a value (public benefit) the law does not recognise. This is
  Tompkins' T7. Keeble does not save it, because the norm requires a
  productive activity and Post was hunting for sport (T5).

OS1 (Op ≡ ¬P¬p) holds for every judge.

### 3.3 The model $\mathcal{K}$ of the hearing

- **8 states:** the norms.
- **15 worlds:** each agent at `facts` and after each level it decided.
  Tompkins has no Level 1 world.
- **0 violated conditions:** `ihl_problems` finds none. The model is
  monotone: worlds, valuation and labelled access grow along ≤ (a norm lies
  below the norm it derives its validity from).

| Formula | State | Value |
|----------------------------------------------------------------------|----------------------|--------|
| \@L ⟨L:encourage⟩⟨L:findOwnership⟩⟨L:findPlaintiff⟩ plaintiff | reception | yes |
| the same | occupancy | **no** |
| the same | pursuit_rule | yes |
| \@L~1~ ⟨L:findOwnership⟩⊤ | occupancy | no |
| \@L~1~ [L:findOwnership]⊥ | occupancy | no |
| \@A ⟨A:discourage⟩⟨A:findNoOwnership⟩⟨A:findPlaintiff⟩ plaintiff | reception | yes |
| the same | no_remedy | **no** |
| the same | keeble | yes |
| \@T ⟨T:findNoOwnership⟩⟨T:findDefendant⟩ defendant | occupancy, no_title | yes |
| \@B ⟨B:discourage⟩⟨B:findNoOwnership⟩⟨B:findDefendant⟩ defendant | no_remedy | yes |
| \@tompkins\@level2 ¬ownership, \@livingston\@level2 ownership | – | yes |
| ⟨T:findNoOwnership⟩⊤ persistent along ≤ | – | yes |

Read with Cohen and Levesque's operators:

- Livingston's course of action is *possible* (Poss) under the received
  common law in general (`reception`).
- It is not possible under the norm of occupancy. It becomes possible again
  under the norm he proposes.
- Trollope's verdict is not possible under `no_remedy`.
- Tompkins' and Banks' courses are possible under every norm.

**After is intuitionistic.** [L:findOwnership]⊥ is false at `occupancy`.
`occupancy` itself does not allow the step, but [·] quantifies over all
later states, and the norms above `occupancy` allow it. A lower norm narrows
what is allowed, but the prohibition is not "necessary" in the model. This
is a property of the chapter's definition of $\mathcal{K}$ as an IHL model, and K's
model checker computes it faithfully.

## 4. Comparison with the Atkinson papers

| Paper | Comparison | Result |
|---|---|---|
| Atkinson & Bench-Capon 2005 (the problem) | the decision of each agent at each level, the argument each relies on, who puts forward each argument of Figures 1–3 | all agree (§3.1) |
| Atkinson, Bench-Capon & McBurney, *Attacks on a presumptive argument scheme* (the 17 objections and their pre-conditions) | [atkinson/pierson.edoxa](../../atkinson/pierson.edoxa) generates the frameworks from the same agents with that paper's objections (21 arguments at Level 1 instead of the figure's 8). `run.sh` compares the final decisions | same four decisions |
| Atkinson & Bench-Capon 2007 (AATS, scheme AS2) | does not treat *Pierson v. Post*; implemented in `atkinson/` (trains example) | – |

The two Edoxa programs build the frameworks differently: one from the paper's
figures, the other generated from the objection pre-conditions. They reach the
same verdicts.

## 5. Verification

```
$ case_study/pierson/run.sh
ok    pierson_post     output identical to expected/pierson_post.out
ok    paper            no comparison with the paper or expected answer reports DIFFERS
ok    atkinson         the four Level 3 decisions equal those of atkinson/pierson.edoxa
3 passed, 0 failed
```

The output contains 69 comparisons, and all of them are `ok`:

- 22 checks of who puts forward each argument;
- 12 decisions, and the argument relied on for each of the 12 rulings
  (11 named by the paper; T at Level 1 relies on none);
- 4 OS1 checks;
- 16 formulas of the model;
- 3 checks against the court record: Tompkins's ruling, Livingston's
  ruling and the judgment.

The compiler suite (`edoxac/tests/run.sh`, 35 passed) and the Atkinson programs
(`make -C atkinson test`, 3 passed) are unchanged.

## 6. Modelling choices to note

1. **Audiences.** The paper fixes only part of the orderings ("L ranks public
   benefit over humaneness and clear law"). The program uses L, A: PB > LL >
   EB; T: LL > EB; B: H > PB > LL > EB. A value an agent does not hold is
   ranked below all of its values.
2. **Arg9** ("do not find for defendant") counts as support for finding for
   the plaintiff, the only alternative at Level 3.
3. **Arg10** is an objection (10) on Arg8, about the facts of Keeble. It
   supports no decision in Pierson, because its circumstance (productive
   activity) is false here.
4. **Same-decision objections** (Arg4–Arg5, Arg6–Arg8) do not defeat. Without
   this rule B would reject Arg5 at Level 2. That contradicts the paper's
   text ("all except L … accept Arg5"), although B's decision would be the
   same.
5. **The norms** are a reconstruction of the authorities the opinions cite
   (T2, T4, T5, T7; L4, L5). The paper does not formalise them.

## 7. Files

| Path | Contents |
|---|---|
| [pierson_post.edoxa](pierson_post.edoxa) | the Edoxa program: agents, hearing, legal order, model $\mathcal{K}$ |
| [run.sh](run.sh) | build, run and the three checks (`--update` rewrites the expected output) |
| [expected/pierson_post.out](expected/pierson_post.out) | the expected output |
| [conference.edoxa](conference.edoxa) | a separate sketch: two judges confer directly and one changes its belief and intention (§9.3) |

The PDF is built from this file alone. Its YAML header holds the title, the
fonts and the line wrapping of the code blocks:

```
pandoc __pierson_post_case.md --pdf-engine=xelatex -o __pierson_post_case.pdf
```

## 8. The program step by step, with its actual output

This section describes only what [pierson_post.edoxa](pierson_post.edoxa) does
and what it prints. Every output excerpt below is copied verbatim from
`build/pierson_post.out`. It was produced by `sh run.sh` and is identical to
[expected/pierson_post.out](expected/pierson_post.out), 258 lines. The
numbers in parentheses are line numbers in `pierson_post.edoxa`.

### 8.1 What is typed into the program and what it computes

The program mixes three kinds of content. It is important to keep them apart.

**Typed in (data written by hand into the program, not computed):**

| Data | Lines | Source |
|---|---|---|
| The propositions `f1`–`f7` and the decision outcomes | 36–47 | the paper, Tables I–III |
| The law: system blocks `new_york`, `english`, `livingston_law` | 58–82 | a modelling choice; the comments cite the paper's passages T2, T4, T5, T7, L4 and L5 |
| Each judge's beliefs, values ordering (audience), desires, actions | 102–193 | the paper, Tables I–III and §4 |
| The 22 arguments: text, decision, value, desire, premises, grounds, and the agents the paper's figure credits (`Paper` field) | 244–301 | the paper, Figures 1–3 |
| **The objection graph** (who objects to whom, with the objection number) | 304–319 | the paper, Figures 1–3. The objections are *not* generated |
| The paper's decisions (`paper_decision`) and the argument each judge relies on (`paper_uses`) | 460–486 | the paper, §§4–5 |
| The court record: citation, judgment, holding, how Tompkins and Livingston ruled | 600–612 | the historical case |
| The phrase tables of the resolution in words: `decision_words`, `value_words`, `level_question`, `role_words`, and its sentence templates | 637–715 | written for this output |
| The 16 formulas of Part 4 and the answer expected for each | 846–879 | chosen by hand |
| Fixed sentences printed as they are: "(Banks and Trollope are the paper's hypothetical judges, other audiences)" (593) and "Opinion of the court: Tompkins, J.   Dissent: Livingston, J." (620) | — | text |

**Computed by the program:**

| What | Predicate (lines) |
|---|---|
| which arguments each judge can put forward, from its current beliefs, desires and values | `makes` (362–367) |
| which arguments each judge takes into account, and which heard ones it dismisses | `entertains`, `rejects`, `dismissed` (380–399) |
| which objections succeed as defeats for each judge's value ordering | `defeats` (419–424) |
| the in / out / undecided labelling (grounded semantics) | `grounded` (429–437) |
| each judge's decision at each level | `evaluate_level` (445–455) |
| the change of a judge's knowledge after a decision | `perform`, `adopt_derived` (126, 211–214) |
| each judge's beliefs after the hearing, and the 2–2 count | `show_final`, `resolution` (572–594) |
| the resolution in words: for each judge and level, the argument its decision rests on, and each rejected argument with the accepted arguments that defeat it | `deciding`, `explain_level`, `opinion_of`, `opinions` (673–715) |
| validity chains, normative connections, O / F / P, OS1 | library `kelsen` (732–737, 720–729) |
| the model $\mathcal{K}$ of the hearing, its well-formedness, and the truth of each formula | `hearing_model` (777–794), `ihl_problems`, `isat` (library `ihl`) |

**Comparisons (computed answer against typed-in answer):** each prints `ok`
or `DIFFERS`, using `ok` (493–494). `run.sh` fails if any line says
`DIFFERS`. What each `ok` means:

- `by … paper: … ok`: every agent the paper's figure credits is among
  the agents that computed `makes` for that argument (532). The computed
  list may be longer.
- `=> D  paper: P  ok`: the computed decision equals `paper_decision`
  (551).
- `relies on X: ok`: the argument `X` from `paper_uses` is in the judge's
  computed `in` set (549). When `paper_uses` has no entry (Tompkins at
  Level 1), the program prints `relies on -: ok` without checking anything.
- `OS1 ok`: "O ownership" and "not P not-ownership" give the same answer
  (723, 729).
- Part 4: the computed truth value of the formula equals the typed-in
  expected answer (799–800).
- Court record: the computed ruling equals the typed-in record (625, 627).

### 8.2 The order of execution (`main`, 810–881)

1. **The judges start as processes.** Four fresh channels are created
   (`nu il\ nu it\ nu ib\ nu ia\`), and `livingston_start il`, …
   start the four agents. Each agent is a process that waits for messages
   on its channel and keeps its knowledge between messages (814–816).
2. **Three levels, each run by `hearing_level` (555–563):**
   1. `ask_proposals` (512–514): the main program (the court) sends
      `propose L r` to each judge in turn, on a fresh reply channel `r`.
      The judge's handler (123) computes `arguments_made` from its
      *current* knowledge and sends back the list.
   2. `show_framework` (524–535) prints every argument of the level: its
      text, who computed it can make it (`by`), the typed-in `paper:`
      list, and the typed-in objections of the level.
   3. The court joins all the lists into `Heard` and prints it (559–560).
   4. `ask_rulings` (518–519) sends `decide L Heard r` to each judge.
      The handler (124–128) does the following:
      - computes `evaluate_level`;
      - if the decision is not `none`, performs it (`perform`), which
        changes its beliefs, and adopts the matching derived desire
        (`adopt_derived`);
      - sends back a ruling with its knowledge before (`K`) and after
        (`K2`).

      The judge's process keeps `K2` for the next level.
   5. `show_ruling` (541–551) prints, for each judge, what it dismissed,
      in, out and undecided, and the decision compared with the paper.
3. **Resolution (584–594, 615–628):** the judges' beliefs after Level 3,
   the count of rulings, then the typed-in court record compared with the
   computed rulings.
4. **The resolution in words (823, 637–715):** for each of the four judges,
   the program prints each level's question and decision. It then gives the
   accepted argument the decision rests on, which is the one whose value
   ranks best in the judge's ordering, by the rule of `evaluate_level`. Last,
   it lists each rejected argument for another decision, with the accepted
   arguments that defeat it (`defeats`). All the words are strings written in
   the program.
5. **Part 3 (825–834):** the three systems are merged into one order. The
   program prints each norm's validity chain and the connections, then one
   row per judge. A row is computed with the order that judge obeys
   (`order_of`, 195–199) and with the judge's beliefs *before its Level 3
   decision* (the `K` field of its Level 3 ruling).
6. **Part 4 (836–879):** the model is built from the rulings of all three
   levels. The program prints its states, worlds and the number of failed
   model conditions, then checks the 16 typed-in formulas.

### 8.3 The output, part by part

**Header and Level 1.** The judges here have only their initial (Table III)
beliefs.

```
Pierson v. Post: Atkinson & Bench-Capon (2005) in the multi-agent model of
Towards a Formal Language in Law

##### Parts 1-2. The four agents argue the case at three levels

=== Level 1: arguments about the world (Figure 1) ===
  Arg1     AS1  [publicBenefit] where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting
           by L        paper: L        ok
  Arg2     AS1  [humaneness] where fox hunting is cruel: discourage fox hunting, as reduced animal suffering
           by B        paper: B        ok
  V1a      16   [-] public benefit is not a value the law should promote
           by T        paper: T        ok
  Kill     1a   [-] foxes may not kill livestock
           by B        paper: B        ok
  Suff     15   [-] less suffering is not a desire we want to achieve
           by L,T,A    paper: L        ok
  Dem      4b   [publicBenefit] encouraging hunting demotes public benefit: hunters preserve foxes
           by A        paper: A        ok
  Cons     2a   [-] encouraging hunting will not reduce the foxes: hunters conserve them
           by A        paper: A        ok
  Alt      6    [publicBenefit] not encouraging hunting leaves foxes to more efficient pest control: fewer foxes, promoting public benefit
           by A        paper: A        ok
  objections: Arg1 -11a-> Arg2, Arg2 -11a-> Arg1, V1a -16-> Arg1, Kill -1a-> Arg1, Suff -15-> Arg2, Dem -4b-> Arg1, Cons -2a-> Arg1, Alt -6-> Arg1
  the court hands every agent the arguments put forward: Arg1, Suff, V1a, Arg2, Kill, Dem, Cons, Alt
  livingston, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: V1a, Kill, Dem, Cons, Alt
      in: Arg1, Suff   out: Arg2   undecided: -
      => encourageHunting  paper: encourageHunting  ok   relies on Arg1: ok
  tompkins, audience lessLitigation > economicBenefit
      heard and dismissed: Kill
      in: V1a, Suff, Dem, Cons, Alt   out: Arg1, Arg2   undecided: -
      => none              paper: none              ok   relies on -: ok
  banks, audience humaneness > publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: V1a, Suff
      in: Arg2, Kill, Dem, Cons, Alt   out: Arg1   undecided: -
      => discourageHunting paper: discourageHunting ok   relies on Arg2: ok
  trollope, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg1, V1a, Kill
      in: Suff, Dem, Cons, Alt   out: Arg2   undecided: -
      => discourageHunting paper: discourageHunting ok   relies on Alt: ok
```

How to read a ruling, taking Tompkins as the example:

- He dismissed one heard argument, `Kill`: it says "foxes may not kill
  livestock", but he believes `f4`, so `rejects` applies.
- He takes `Dem`, `Cons` and `Alt` into account. They are in, but they
  carry the value publicBenefit or none, and publicBenefit is not in his
  ordering. So no accepted argument gives him a reason to act, and he
  decides `none` (450–452).

**Level 2.** Now the judges' beliefs include their Level 1 decisions. For
example, Livingston believes `encouraged`, so he can make `Arg3`, whose
premise is `encouraged`.

```
=== Level 2: linking to legal concepts (Figure 2) ===
  Arg3     AS1  [publicBenefit] where there is pursuit and fox hunting is to be encouraged: find ownership established
           by L        paper: L        ok
  Arg4     AS1  [humaneness] where there is pursuit and fox hunting is to be discouraged: find no ownership
           by B        paper: B        ok
  Arg5     AS1  [lessLitigation] where there is no possession: find no ownership
           by L,T,B,A  paper: T,L,A,B  ok
  NotArg1  1a   [-] Arg1 does not hold: hunting is not to be encouraged
           by T,B,A    paper: A        ok
  V1b      16   [-] public benefit is not a value the law should promote
           by T        paper: T        ok
  NotArg2  1a   [-] Arg2 does not hold: hunting is not to be discouraged
           by L,T      paper: L        ok
  objections: Arg3 -11a-> Arg5, Arg3 -11a-> Arg4, Arg4 -11a-> Arg3, Arg4 -10-> Arg5, Arg5 -11a-> Arg3, Arg5 -10-> Arg4, NotArg1 -1a-> Arg3, V1b -16-> Arg3, NotArg2 -1a-> Arg4
  the court hands every agent the arguments put forward: Arg3, Arg5, NotArg2, NotArg1, V1b, Arg4
  livingston, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg4, NotArg1, V1b
      in: Arg3, NotArg2   out: Arg5   undecided: -
      => findOwnership     paper: findOwnership     ok   relies on Arg3: ok
  tompkins, audience lessLitigation > economicBenefit
      heard and dismissed: -
      in: Arg5, NotArg1, V1b, NotArg2   out: Arg3, Arg4   undecided: -
      => findNoOwnership   paper: findNoOwnership   ok   relies on Arg5: ok
  banks, audience humaneness > publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg3, V1b, NotArg2
      in: Arg4, Arg5, NotArg1   out: -   undecided: -
      => findNoOwnership   paper: findNoOwnership   ok   relies on Arg5: ok
  trollope, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg3, V1b, NotArg2
      in: Arg4, Arg5, NotArg1   out: -   undecided: -
      => findNoOwnership   paper: findNoOwnership   ok   relies on Arg5: ok
```

`NotArg2` is made by L and T. Its ground is `g_doubts (ptrue discouraged)`:
the judge does not believe `discouraged` (348). L disbelieves it, because
encouraging hunting at Level 1 set `discouraged` false (107). T has no
belief about it, because he decided `none` at Level 1. B and A believe it,
because they decided `discourageHunting`.

**Level 3.** The premises are now the Level 2 decisions: `ownership` true
for L, false for T, B and A.

```
=== Level 3: arguments in terms of legal concepts (Figure 3) ===
  Arg6     AS1  [lessLitigation] where there is ownership: find for plaintiff
           by L        paper: L        ok
  Arg7     AS1  [lessLitigation] where there is no ownership: find for defendant
           by T,B,A    paper: T        ok
  Arg8     AS1  [publicBenefit] where there is malicious interference by the defendant: find for plaintiff, condemning immoral behaviour
           by A        paper: A        ok
  Arg9     AS1  [publicBenefit] where there is malicious interference by the defendant: do not find for defendant, which would condone it
           by A        paper: A        ok
  Arg10    10   [economicBenefit] given the facts of Keeble (productive activity), finding for the defendant demotes economic benefit
           by T        paper: T        ok
  NotArg3  1a   [-] Arg3 does not hold: there is no ownership
           by T,B,A    paper: T,A,B    ok
  V1c      16   [-] public benefit is not a value the law should promote
           by T        paper: T        ok
  NotMI    1a   [-] there was no malicious interference
           by L,B      paper: B        ok
  objections: Arg6 -11a-> Arg8, Arg7 -11a-> Arg8, Arg7 -7b-> Arg6, Arg8 -11a-> Arg6, Arg8 -10-> Arg7, Arg9 -8-> Arg7, Arg10 -10-> Arg8, NotArg3 -1a-> Arg6, V1c -16-> Arg8, V1c -16-> Arg9, NotMI -1a-> Arg8, NotMI -1a-> Arg9
  the court hands every agent the arguments put forward: Arg6, NotMI, Arg7, Arg10, NotArg3, V1c, Arg8, Arg9
  livingston, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg7, NotArg3, V1c
      in: Arg6, Arg10, NotMI   out: Arg8, Arg9   undecided: -
      => findPlaintiff     paper: findPlaintiff     ok   relies on Arg6: ok
  tompkins, audience lessLitigation > economicBenefit
      heard and dismissed: Arg6, NotMI
      in: Arg7, Arg10, NotArg3, V1c   out: Arg8, Arg9   undecided: -
      => findDefendant     paper: findDefendant     ok   relies on Arg7: ok
  banks, audience humaneness > publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg6, Arg8, Arg9, Arg10, V1c
      in: Arg7, NotArg3, NotMI   out: -   undecided: -
      => findDefendant     paper: findDefendant     ok   relies on Arg7: ok
  trollope, audience publicBenefit > lessLitigation > economicBenefit
      heard and dismissed: Arg6, V1c, NotMI
      in: Arg8, Arg9, Arg10, NotArg3   out: Arg7   undecided: -
      => findPlaintiff     paper: findPlaintiff     ok   relies on Arg8: ok
```

**Resolution.** These certainties are read from each judge's knowledge
after its Level 3 decision. `?` means certainty 0: Tompkins never decided
the Level 1 question. The count is computed. The sentence in parentheses is
fixed text.

```
=== Resolution after deliberation ===
  each judge's knowledge after the hearing (+ believed, - disbelieved, ? unknown):
  livingston encouraged +, discouraged -, ownership +, plaintiff +, defendant -
             => finds for the plaintiff (Post)
  tompkins   encouraged ?, discouraged ?, ownership -, plaintiff -, defendant +
             => finds for the defendant (Pierson)
  banks      encouraged -, discouraged +, ownership -, plaintiff -, defendant +
             => finds for the defendant (Pierson)
  trollope   encouraged -, discouraged +, ownership -, plaintiff +, defendant -
             => finds for the plaintiff (Post)
  the four audiences divide 2-2: plaintiff livingston, trollope; defendant tompkins, banks
  (Banks and Trollope are the paper's hypothetical judges, other audiences)
```

**The court record.** The citation, the judgment, the opinion and dissent
line, and the holding are typed in. Only the three comparison lines compare
something computed (the rulings) with the typed-in record.

```
=== The resolution of the court (hard-coded from the record) ===
  Pierson v. Post, 3 Cai. R. 175 (N.Y. Sup. Ct. 1805)
  Judgment: for the defendant, Pierson; the judgment below, for Post, is reversed.
  Opinion of the court: Tompkins, J.   Dissent: Livingston, J.
  Holding: pursuit alone gives no property in a wild animal (ferae naturae); possession needs mortal wounding, capture, or control that deprives it of its natural liberty. Post never had the fox, so Pierson's taking it was no wrong.
  the record against the rulings computed in the hearing:
    tompkins   record: findDefendant  computed: findDefendant  ok
    livingston record: findPlaintiff  computed: findPlaintiff  ok
    judgment   record: findDefendant  computed: findDefendant  ok   (Tompkins gives the opinion of the court)
```

**The resolution in words.** Every word is a string written in the program:

- the argument texts (Part 2);
- the phrase tables `decision_words`, `value_words`, `level_question` and
  `role_words`;
- the sentence templates.

The computation chooses which strings appear: each judge's decisions, the
argument each decision rests on, and which accepted arguments defeat each
rejected one. The lead line comes from the typed-in court record. Arguments
for the same decision as the judge's are not listed as rejected; for
example, Livingston's Arg8 and Arg9 at Level 3. An objection between two such
arguments questions a reason, not the decision.

```
=== The resolution in words ===
  Judgment: for the defendant, Pierson. Opinion of the court: Tompkins, J. Dissent: Livingston, J.
  (from the court record written in this program)

  Tompkins, J., for the court. Values, best first: less litigation, economic benefit.
    Level 1. Should fox hunting be encouraged?
      Decision: no side is taken.
      Because: no accepted argument for a decision argues from a value in the judge's ordering.
      Rejected: "where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting" (Arg1; value: public benefit),
        defeated by "public benefit is not a value the law should promote" (V1a; value: no value)
        defeated by "encouraging hunting demotes public benefit: hunters preserve foxes" (Dem; value: public benefit)
        defeated by "encouraging hunting will not reduce the foxes: hunters conserve them" (Cons; value: no value)
        defeated by "not encouraging hunting leaves foxes to more efficient pest control: fewer foxes, promoting public benefit" (Alt; value: public benefit)
      Rejected: "where fox hunting is cruel: discourage fox hunting, as reduced animal suffering" (Arg2; value: humaneness),
        defeated by "less suffering is not a desire we want to achieve" (Suff; value: no value)
    Level 2. Did the pursuit give ownership?
      Decision: there is no ownership.
      Because: "where there is no possession: find no ownership" (Arg5; value: less litigation).
      Rejected: "where there is pursuit and fox hunting is to be encouraged: find ownership established" (Arg3; value: public benefit),
        defeated by "where there is no possession: find no ownership" (Arg5; value: less litigation)
        defeated by "Arg1 does not hold: hunting is not to be encouraged" (NotArg1; value: no value)
        defeated by "public benefit is not a value the law should promote" (V1b; value: no value)
    Level 3. For whom should the court find?
      Decision: judgment for the defendant, Pierson.
      Because: "where there is no ownership: find for defendant" (Arg7; value: less litigation).
      Rejected: "where there is malicious interference by the defendant: find for plaintiff, condemning immoral behaviour" (Arg8; value: public benefit),
        defeated by "where there is no ownership: find for defendant" (Arg7; value: less litigation)
        defeated by "given the facts of Keeble (productive activity), finding for the defendant demotes economic benefit" (Arg10; value: economic benefit)
        defeated by "public benefit is not a value the law should promote" (V1c; value: no value)
      Rejected: "where there is malicious interference by the defendant: do not find for defendant, which would condone it" (Arg9; value: public benefit),
        defeated by "public benefit is not a value the law should promote" (V1c; value: no value)

  Livingston, J., dissenting. Values, best first: public benefit, less litigation, economic benefit.
    Level 1. Should fox hunting be encouraged?
      Decision: fox hunting is to be encouraged.
      Because: "where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting" (Arg1; value: public benefit).
      Rejected: "where fox hunting is cruel: discourage fox hunting, as reduced animal suffering" (Arg2; value: humaneness),
        defeated by "where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting" (Arg1; value: public benefit)
        defeated by "less suffering is not a desire we want to achieve" (Suff; value: no value)
    Level 2. Did the pursuit give ownership?
      Decision: ownership is established.
      Because: "where there is pursuit and fox hunting is to be encouraged: find ownership established" (Arg3; value: public benefit).
      Rejected: "where there is no possession: find no ownership" (Arg5; value: less litigation),
        defeated by "where there is pursuit and fox hunting is to be encouraged: find ownership established" (Arg3; value: public benefit)
    Level 3. For whom should the court find?
      Decision: judgment for the plaintiff, Post.
      Because: "where there is ownership: find for plaintiff" (Arg6; value: less litigation).

  Tony Banks, a hypothetical judge of the paper. Values, best first: humaneness, public benefit, less litigation, economic benefit.
    Level 1. Should fox hunting be encouraged?
      Decision: fox hunting is to be discouraged.
      Because: "where fox hunting is cruel: discourage fox hunting, as reduced animal suffering" (Arg2; value: humaneness).
      Rejected: "where foxes kill livestock, encouraging hunting leads to fewer foxes, which protects farmers: encourage fox hunting" (Arg1; value: public benefit),
        defeated by "where fox hunting is cruel: discourage fox hunting, as reduced animal suffering" (Arg2; value: humaneness)
        defeated by "foxes may not kill livestock" (Kill; value: no value)
        defeated by "encouraging hunting demotes public benefit: hunters preserve foxes" (Dem; value: public benefit)
        defeated by "encouraging hunting will not reduce the foxes: hunters conserve them" (Cons; value: no value)
        defeated by "not encouraging hunting leaves foxes to more efficient pest control: fewer foxes, promoting public benefit" (Alt; value: public benefit)
    Level 2. Did the pursuit give ownership?
      Decision: there is no ownership.
      Because: "where there is pursuit and fox hunting is to be discouraged: find no ownership" (Arg4; value: humaneness).
    Level 3. For whom should the court find?
      Decision: judgment for the defendant, Pierson.
      Because: "where there is no ownership: find for defendant" (Arg7; value: less litigation).

  Anthony Trollope, a hypothetical judge of the paper. Values, best first: public benefit, less litigation, economic benefit.
    Level 1. Should fox hunting be encouraged?
      Decision: fox hunting is to be discouraged.
      Because: "not encouraging hunting leaves foxes to more efficient pest control: fewer foxes, promoting public benefit" (Alt; value: public benefit).
    Level 2. Did the pursuit give ownership?
      Decision: there is no ownership.
      Because: "where there is no possession: find no ownership" (Arg5; value: less litigation).
    Level 3. For whom should the court find?
      Decision: judgment for the plaintiff, Post.
      Because: "where there is malicious interference by the defendant: find for plaintiff, condemning immoral behaviour" (Arg8; value: public benefit).
      Rejected: "where there is no ownership: find for defendant" (Arg7; value: less litigation),
        defeated by "where there is malicious interference by the defendant: find for plaintiff, condemning immoral behaviour" (Arg8; value: public benefit)
        defeated by "where there is malicious interference by the defendant: do not find for defendant, which would condone it" (Arg9; value: public benefit)

  Note: every word of this section is a string written in pierson_post.edoxa: the texts of the
  arguments, the phrase tables decision_words, value_words, level_question and role_words,
  the names of the agents, arguments and values, and the sentence templates. The program
  chooses and combines them from the rulings it computed; it adds no other words.
```

**Part 3. The legal order.** The validity chains and the connections are
computed from the three system blocks. Each row uses the beliefs the judge
held after Level 2. Livingston obeys `livingston_law` as well, so
`pursuit_rule` makes "O ownership" yes for him. The others obey only
`new_york` and `english`, where `occupancy` forbids ownership because they
believe `f2`.

```
##### Part 3. The legal order (Kelsen) and each judge's deontic position before its last decision

  valid norms, with Livingston's norm:
    constitution > reception
    constitution > reception > occupancy
    constitution > reception > remedy
    constitution > reception > no_remedy
    constitution > reception > no_title
    constitution > reception > keeble
    constitution > reception > pursuit_rule
  normative connections (principle III): reception -> keeble, reception -> pursuit_rule
  each judge under the order it obeys, in its beliefs after level 2:
  livingston O findPlaintiff yes F findPlaintiff no  O findDefendant no  O ownership yes F ownership no  OS1 ok
  tompkins   O findPlaintiff no  F findPlaintiff yes O findDefendant yes O ownership no  F ownership yes OS1 ok
  banks      O findPlaintiff no  F findPlaintiff yes O findDefendant yes O ownership no  F ownership yes OS1 ok
  trollope   O findPlaintiff no  F findPlaintiff yes O findDefendant yes O ownership no  F ownership yes OS1 ok
```

**Part 4. The model.** The states are the norms. The worlds are each
judge's starting beliefs (`@facts`) and its beliefs after each level at
which it decided. There is no `tompkins@level1`, because he decided `none`
there. The yes/no column is computed by the model checker. The expected
answers, and therefore the `ok`s, are typed in (846–879).

```
##### Part 4. The model K = <(N, <), {D, emptyset, R^n_{a,g}, nu}> of the hearing

  states of knowledge (norms): constitution, reception, occupancy, remedy, no_remedy, no_title, keeble, pursuit_rule
  worlds D (15): livingston@facts, livingston@level1, livingston@level2, livingston@level3, tompkins@facts, tompkins@level2, tompkins@level3, banks@facts, banks@level1, banks@level2, banks@level3, trollope@facts, trollope@level1, trollope@level2, trollope@level3
  conditions of an IHL model not met: 0

  Poss and After along each judge's decisions:
  @L <L:encourage><L:findOwnership><L:findPlaintiff> plaintiff, at reception   yes ok
    the same at occupancy (no ownership without possession)                    no  ok
    the same at pursuit_rule (Livingston's norm)                               yes ok
  @L after level 1: <L:findOwnership> top at occupancy (Poss: not allowed)     no  ok
  @L after level 1: [L:findOwnership] bot at occupancy (After, intuitionistic) no  ok
  @A <A:discourage><A:findNoOwnership><A:findPlaintiff> plaintiff, at reception yes ok
    the same at no_remedy (no remedy without ownership, T7)                    no  ok
    the same at keeble (no productive activity: the precedent does not apply)  yes ok
  @T <T:findNoOwnership><T:findDefendant> defendant, at occupancy              yes ok
    the same at no_title                                                       yes ok
  @B <B:discourage><B:findNoOwnership><B:findDefendant> defendant, at no_remedy yes ok

  Beliefs at moments (Bel_g^t as @t p, with t naming g's state after a level):
  @tompkins@level2 not_ownership                                               yes ok
  @livingston@level2 ownership                                                 yes ok
  @trollope@level1 discouraged                                                 yes ok
  @tompkins@facts encouraged (T takes no side at level 1)                      no  ok
  persistent: <T:findNoOwnership> top                                          yes ok
=== End ===
```

### 8.4 What the program does not do

- It does not generate arguments or objections. They are typed in from the
  paper's figures. The program only decides, for each judge, which of them
  it can make, which it takes into account, and which defeat.
- Hearing another judge's argument never changes a judge's beliefs. Beliefs
  change only through the judge's own decisions (126).
- The resolution in words does not paraphrase or invent text: it prints only
  strings written in the program, chosen by the computed rulings.
- The court's resolution is not derived by the program. The historical
  record is typed in and only compared with the computed rulings.
- The legal order (Part 3) and the model (Part 4) do not influence the
  judges' decisions in Parts 1–2. They are computed afterwards from the
  rulings.

## 9. Communication between judges: real courts, the model, and what Edoxa can do

### 9.1 How judges on a court communicate

This subsection is general knowledge about court practice. It is not taken
from the Atkinson papers or from *LanguageInLaw.pdf*, and it has not been
checked against a source on the New York court of 1805.

In most courts with more than one judge, the judges communicate, mostly in
private:

1. **They hear the same case together.** All the judges read the same
   written briefs and hear the same oral argument from counsel. Everything
   the parties say reaches every judge at once.
2. **They deliberate in private.** After argument, the judges meet in a
   closed conference. In the US Supreme Court, for example, each justice
   states a view and a provisional vote, in order of seniority. The
   deliberations are confidential.
3. **They circulate drafts.** One judge writes the opinion of the court, and
   the draft is circulated to the others. They comment, ask for changes,
   join it, or write separately. Majority and dissent often answer each
   other's arguments directly.
4. **Minds can change.** Votes sometimes switch during deliberation and
   drafting, when colleagues' arguments persuade. The facts usually do not
   change: an appeal court normally takes them from the record of the lower
   court and argues about the law.
5. **They do not talk to the parties privately.** Contact with one side
   outside the presence of the other (*ex parte* communication) is
   prohibited.

The practice differs between systems:

- **Common-law appeal courts (US, UK).** Individual opinions, concurrences
  and dissents are published. Historically, English and early American
  courts often gave *seriatim* opinions, each judge speaking separately.
- **Civil-law collegial courts (France, Germany).** Deliberation is secret,
  and the court usually issues one collective judgment. Dissents are not
  published, with exceptions such as the German Federal Constitutional
  Court.
- **Trial courts.** A single judge usually decides, so there is no
  communication among judges. Juries deliberate among themselves.

In *Pierson v. Post*, the report has Tompkins delivering the opinion of the
court and Livingston dissenting. The dissent argues against the court's
reasoning, so the two opinions engage each other. How the judges conferred
in private in 1805 is not known from the report.

### 9.2 How the case study compares

| Real practice | In [pierson_post.edoxa](pierson_post.edoxa) |
|---|---|
| Shared hearing of counsel's arguments | Partly. The court process collects what every judge puts forward and hands the whole list (`Heard`) to every judge before it decides. |
| Private conference among judges | Not modelled. The judges talk only to the court process, never to each other. |
| Draft opinions; majority and dissent answering each other | Not modelled. The resolution in words (§8.3) prints the four opinions side by side, but they do not respond to each other. |
| Minds can change | Partly. A judge's accepted arguments can change with what it hears. Its beliefs change only through its own decisions (`perform`), never through what others say. |
| Facts are not argued anew | Matches. Beliefs about the facts come from Table III and are never changed by debate. |
| No *ex parte* contact | Matches trivially: the parties are not agents. |

**Communication in the IHL model (Part 4).** The judges do not communicate
inside the IHL model. `hearing_model` builds every state as
`mkstate N Worlds nil Edges nil Val`:

- each judge's worlds form a separate chain, from `judge@facts` through
  `judge@levelL`;
- the transitions are only that judge's own decisions,
  `iedge(from, judge, decision, to)`;
- the identification `∼` is empty, and so are the per-agent epistemic
  relations (`ieq`).

The model can therefore express a judge's own possible decisions (Poss,
After) and its beliefs at a moment. It cannot express what one judge
learned from another.

### 9.3 Can the current Edoxa model all of this?

Yes. The language and its libraries already have every part needed:

| Need | In Edoxa |
|---|---|
| Judges talk to each other directly | π-calculus channels. A channel is a value, so the court can send one judge another judge's inbox (name passing). |
| A private conference | `nu c\ …` creates a channel known only to the processes it is given to. Scope is confidentiality: the parties never receive the name. |
| Draft opinions answering each other | messages that carry rulings or argument lists; a judge's handler (`on(Msg, K, K1)`) answers with its own |
| Changing beliefs | `set_belief` on the belief list, then the agent's new knowledge `K1` returned by the handler; `perform` (effects of an action); KARO's `revise` step |
| Changing desires and intentions | `adopt` (a derived desire), `intend`, `drop`, `deliberate` (library `agents`); Bratman's reconsideration (library `bratman`) |
| Communication inside the IHL model | per-agent epistemic relations `ieq`; knowledge `iknow(agent, F)`; `comm_step(state, sender, receiver, p)` and `comm_ihl_model`, where a message moves to a higher state in which the receiver knows more, and the sender must know what it says. `ihl_problems` checks that knowledge only grows along ≤. |
| A shared world in which one agent's act affects the others | `joint_kelsen_model` (library `kelsen`) |

**A test.** [conference.edoxa](conference.edoxa) is a separate sketch, not part of
`pierson_post.edoxa`. It checks these features together:

- Two judges built from one template: Trollope believes there was malice;
  Livingston has no view (certainty 0) and intends to find for the
  defendant.
- The court sends Trollope Livingston's inbox channel. Trollope then sends
  its view to Livingston directly, on that channel.
- Livingston's handler applies a persuasion rule written in the program: a
  judge with no view adopts a colleague's view. It changes its belief with
  `set_belief`, then reconsiders its intention with `drop` and `intend`.
- The same exchange is then built as an IHL model with `comm_ihl_model`. Its
  `comm_step` from Trollope to Livingston is derived from the message that
  Livingston received (library `conversation`).

Its output (`../../edoxac/build/edoxac conference.edoxa --run`):

```
  livingston before: certainty of malice 0.0, intentions [intention "forDefendant" ["findDefendant"]]
  livingston after : certainty of malice 1.0, intentions [intention "forPlaintiff" ["findPlaintiff"]]
  heard: [heard "trollope" "livingston" "malice"]
  IHL model: 0 problems
  at before: K_livingston malice = no
  at message 1: K_livingston malice = yes
```

**What the modeller must still write.** Edoxa provides the means, not the
rules:

- **The persuasion rule.** When a judge should change its view, and by how
  much, must be written for the case. `conference.edoxa` uses the simplest one.
- **The protocol order.** Communication is synchronous. Two judges that send
  to each other at the same moment both wait, and the runtime stops with a
  deadlock error. The protocol has to fix who speaks when, as the court
  process does in `pierson_post.edoxa`.
- **What a message claims.** The library records the messages and derives the
  steps, but the program must say which messages are claims and who makes them
  (`reads`), and what each judge knows at the start (`Obs`).
- **The comparison with the paper.** If a conference lets judges change
  their beliefs, their decisions can differ from Atkinson & Bench-Capon's,
  which the present checks compare against.

### 9.4 How a judge reaches other worlds in the IHL model

This subsection explores the capabilities of the IHL model and of Edoxa. It
changes nothing in `pierson_post.edoxa`: the program, its output and its checks
stay as described in sections 3 and 8.

**In short: no judge ever enters another judge's world.** All judges share
one set of worlds at each state. What differs from judge to judge is which
relations it may follow between those worlds. The library `ihl.edoxa` has three
such relations and one global operator. Only one of them,
indistinguishability $\approx$, carries communication.

**The ways a formula moves between worlds.**

| Mechanism | In Edoxa (`../../edoxac/lib/ihl.edoxa`) | What it means | In `pierson_post.edoxa` |
|---|---|---|---|
| Action access $\prec$ (`[Ag:Act]`, `<Ag:Act>`) | `iedge(D, Ag, Act, E)`; followed by `acc_act` (line 109) and `ibox_act` (line 162) | Agent Ag, by doing Act, goes from world D to world E. Each edge carries its agent, so a judge follows only its own edges. | Each judge has only its own path, `tompkins@facts`, `tompkins@level1`, ... (`judge_path`, line 747). No edge joins one judge's worlds to another's. |
| Epistemic indistinguishability $\approx_{s,\mathit{Ag}}$ ($K_{\mathit{Ag}}$) | `ieq(Ag, D, E)`; used by `ep_links` and `ep_same` (lines 114--124) and `iknow` (line 168) | Ag cannot tell world D from world E. $K_{\mathit{Ag}}\,\varphi$ holds when $\varphi$ holds in every world Ag cannot tell from this one, in this state and every later state. | Empty. Every state is `mkstate N Worlds nil Edges nil Val` (line 792). Each judge tells every world apart, so its knowledge is what holds in its own world. |
| World identity $\sim_s$ | the third field of `mkstate` | Two world names denote the same world, for all agents. | Empty (`nil`). |
| Satisfaction operator `@` | `iat(Nom, F)` (line 154) | Evaluate F at the world named Nom, from anywhere. | `verify` (line 800) asks questions such as "@livingston@level3 ...". |

The `@` operator reaches any world from anywhere, but it belongs to the
observer (the program, or the court record), not to a judge: it carries no
agent label, so it is no judge's access to anything. The order $\le$ between
states is also shared by all judges. In this case study it is the order of
the norms, not a sequence of communication steps.

**How communication works: `comm_ihl_model`** (`ihl.edoxa`, lines 190--329). It
works on $\approx$, not on $\prec$:

1. Each agent has a set of observed propositions (`Obs`), for example
   `trollope: [malice]` and `livingston: []`.
2. $\approx$ is computed from that set (`build_ieqs`, line 220): D
   $\approx_{\mathit{Ag}}$ E holds exactly when D and E agree on every proposition Ag
   observes (`agree_on_props`, line 213).
3. A `comm_step(Next, Sender, Receiver, Prop)` makes a new, later state
   (`build_comm_states`, line 286). It can happen only in the worlds where the
   Sender knows Prop (`comm_known`); there the Receiver tells these worlds
   from the others, and $\approx$ is rebuilt. The Receiver's $\approx$ can only shrink, so
   its knowledge can only grow. `ihl_problems` checks that the model still
   satisfies the conditions of an IHL model.

In `conference.edoxa`:

| State | Livingston observes | Can Livingston tell `w_malice` from `w_innocent`? | $K_{\mathit{livingston}}$ malice |
|---|---|---|---|
| before | nothing | no (the two worlds are $\approx$) | no |
| message 1 | that Trollope knows malice | yes (Trollope knows malice only in `w_malice`) | yes |

Livingston does not enter Trollope's world. Both judges look at the same two
worlds throughout; the communication removes Livingston's uncertainty between
them.

**Limits of this mechanism.**

- **Knowledge, not belief.** A judge may send Prop only if it knows Prop:
  otherwise `comm_ihl_model` fails, or `comm_problems` reports the step. A
  judge with a false belief can still send it on a channel, and the model
  cannot then describe the conversation.
- **Only a proposition passes.** The Receiver learns to tell worlds apart by
  Prop. Its action edges $\prec$, decisions and values do not change. Those
  changes belong to the agent layer (`set_belief`, `drop`, `intend`), which
  `conference.edoxa` runs separately.
- **The start is written by hand.** The steps come from the π-calculus messages
  that the judges received, but the worlds, the valuation and what each judge
  observes at first do not come from the judges' beliefs.

**What a communicating hearing would need.** The judges of `pierson_post.edoxa`
could communicate inside its model by filling the empty `ieq` field (now
`nil`), for instance by building the states with `comm_ihl_model` from what
each judge observes after the hearing. Leaving the edges $\prec$ as they are
would keep the paper's decisions unchanged. The current Edoxa and its libraries
already provide every piece this needs. It is a possible scenario, not
implemented in the program.
