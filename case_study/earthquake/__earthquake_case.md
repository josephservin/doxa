---
title: "The earthquake: normative practical reasoning by a team of agents in Edoxa"
subtitle: "A case study after Shams, De Vos, Padget & Vasconcelos (2017)"
geometry: margin=2.3cm
header-includes:
  - \usepackage{fvextra}
  - \DefineVerbatimEnvironment{verbatim}{Verbatim}{breaklines,breakanywhere,fontsize=\small}
  - \DefineVerbatimEnvironment{Highlighting}{Verbatim}{breaklines,breakanywhere,fontsize=\small,commandchars=\\\{\}}
---

*Test case of the Edoxa language. Sources: this folder, [case_study/earthquake/](./).
Run it with `sh case_study/earthquake/run.sh`.*

## Contents

1. The problem
2. What this case study adds: a team that talks (and how it compares with real coordination)
3. How the problem is solved
4. The implementation, part by part
5. The results, with the program's actual output
6. Verification
7. Modelling choices, and where Edoxa differs from the paper
8. Files and how to run them
9. What comes next
10. The headquarters: watching a mission

---

## 1. The problem

### 1.1 The scenario (Shams et al., §2)

An earthquake has struck. A software agent supervises the recovery: it proposes
courses of action to the people in charge, and helps them decide. It has two
**goals**:

1. *Running a hospital* to help the wounded: medics are present, and they have
   water and medicines. Worth **25**.
2. *Organising a survivors' camp*: the camp's area is secured and a shelter is
   built. Worth **18**.

And two **norms** that it should respect:

1. **n1**: it is *forbidden* to build a shelter within **3** time units of
   detecting shocks (an aftershock may bring it down). Breaking it costs **5**.
2. **n2**: it is *obligatory* to stop the water supply within **2** time units
   once poison is detected in the water. Breaking it costs **10**.

The goals and the norms pull against each other. The hospital needs water; n2 may
order the water stopped. The camp needs a shelter; n1 may forbid building it. The
agent is *not regimented*: it may break a norm, and pay its cost, when that buys
a goal that is worth more. This is the paper's point: norms as soft constraints,
and a decision that weighs them.

### 1.2 The formal problem (Shams et al., §3 and Appendix A)

A normative practical reasoning problem is $P = (FL, \Delta, A, G, N)$:

- $FL$, the fluents: `earthquakeDetected`, `shockDetected`, `poisonDetected`,
  `waterSupplied`, `areaSecured`, `evacuated`, `shelterBuilt`, `populated`,
  `wounded`, `medicineSupplied`, `noAccess`, `medicsPresent`.
- $\Delta$, the initial state: `earthquakeDetected`, `medicsPresent`, `wounded`,
  `populated`, `waterSupplied`.
- $A$, the actions $\langle pre, post, duration\rangle$:

| Action | Preconditions | Effects | Duration |
|---|---|---|---|
| detectShock | | shockDetected | 1 |
| detectPoison | | poisonDetected | 1 |
| stopWater | poisonDetected, waterSupplied | ¬waterSupplied | 1 |
| buildShelter | areaSecured, evacuated, ¬shockDetected | shelterBuilt, ¬evacuated | 4 |
| evacuate | shockDetected, populated | evacuated, ¬populated | 5 |
| getMedicine | earthquakeDetected, wounded | medicine | 3 |
| secure | evacuated | areaSecured, noAccess | 3 |

- $G$, the goals $\langle requirements, value\rangle$:
  runningHospital = $\langle${medicsPresent, waterSupplied, medicineSupplied}, 25$\rangle$ and
  organiseSurvivorCamp = $\langle${areaSecured, shelterBuilt}, 18$\rangle$.
- $N$, the norms $\langle d, a_{con}, a_{sub}, dl, c\rangle$:
  n1 = $\langle$f, detectShock, buildShelter, 3, 5$\rangle$ and
  n2 = $\langle$o, detectPoison, stopWater, 2, 10$\rangle$: *each time* $a_{con}$ is done, $a_{sub}$
  is forbidden (f) or obliged (o) for the next $dl$ time units, at the cost $c$
  if broken.

A **plan** is a sequence of actions whose preconditions hold when they start and
that satisfies at least one goal (a goal is satisfied if its requirements hold in
some state along the plan, Definition 9). Its **utility** is (Eq. 19)

$$\mathit{Utility}(\pi) = \sum_{g \in G_\pi} v(g) \;-\; \sum_{n \in N_{vol(\pi)}} c(n)$$

the value of the goals it satisfies, less the cost of every violation (each
*instance* of a norm that it violates counts). The optimal plans maximise it. The
paper encodes all this in Answer Set Programming; its Appendix B shows three
answer sets: the hospital alone (25); both goals with n1 violated twice
(25 + 18 − 5 − 5 = 33); and both goals with no violation (43), the optimum.

### 1.3 The question for Edoxa

Can Edoxa state the same problem in its own terms (agents, norms, a legal order),
find the same optimal plan, and explain it? And can it go further than the paper,
whose single agent plans *for* groups of people, by making those groups agents
that act, learn and tell each other what has changed?

## 2. What this case study adds: a team that talks

The paper names the multi-agent setting as future work (§6): "extending to a
multi-agent setting seems a natural next step". Here the groups the agent plans
for are agents:

| Agent | What it is | Its actions | What it believes at the start |
|---|---|---|---|
| `coordinator` | the paper's agent: goals, norms, the mission's beliefs | none of its own; it learns the crews' | Δ |
| `seismic` | a sensor | detect_shock | nothing |
| `lab` | a sensor | detect_poison | nothing |
| `medics` | a team | get_medicine | earthquake, wounded, medics present, water |
| `engineers` | a team | evacuate, secure, build_shelter | earthquake, populated |
| `utility` | a team | stop_water | water |
| `authority` | the organ that applies sanctions | reprimand, fine | nothing |

Three things are now true that were not in the paper:

1. **Knowledge is spread out.** No crew knows the whole state. The engineers can
   evacuate only once they *believe* a shock was detected; they learn it from
   the seismic crew, not from the coordinator.
2. **The world does not wait.** Poison and aftershocks are found by the sensors
   when they happen, not when the coordinator plans them. Such an event is an
   action of the mission like any other: it takes a step, and it starts a norm.
3. **The law looks at what was done.** The coordinator's plan is only a plan.
   What counts before the authority is the mission's actual course of conduct,
   and the sanctions it calls for.

### 2.1 How this compares with real coordination

Real emergency services organise themselves around the same need: what is
learnt in the field must reach the people who decide, and their decisions must
reach the field. Mexico's social security institute (IMSS) runs, for instance,
the *Centro Virtual de Operaciones en Emergencias y Desastres* (CVOED,
<https://cvoed.imss.gob.mx/>), which it describes as an information system that
allows "direct communication in real time from the zones affected by a crisis,
emergency or disaster up to the directive levels, forming a line of
communication and coordination".

In this case study that line is the coordinator's inboxes and reply channels:
the sensors' `tick` answers carry what the field has found up to the
coordinator, and the `order` messages carry its decisions down. What the model
adds is the sideways line: the crews tell each other directly what they have
done, once the coordinator has given them each other's names. Mission C (§5.4)
shows what is lost when that line is cut.

The model is much simpler than real practice, which has many organisations,
levels of command and standards of its own; it keeps only what the paper's
problem needs: goals with a value, norms with a cost, and who knows what, when.

## 3. How the problem is solved

The solution has four layers. Each uses a part of Edoxa that exists for its own
sake, not for this case study.

**(a) The norms are a legal order.** The two norms of the paper are written in a
`system` block (§4.1) as norms with a deadline (`within … after …`) and a cost
(`costing`). The module `kelsen` decides, for any course of conduct, which
*instances* of each norm are complied with, violated or still pending
(`instances`), and which norms the conduct breaks (`delicts`). To each norm a
*sanction* is attached (`upon`), as Kelsen requires: a norm addressed to the
authority, in force once the delict is committed.

**(b) The decision weighs worth against cost.** The goals are desires with a
`worth`. `kelsen` enumerates the courses of at most *N* actions whose
preconditions hold when they are done (`course`), weighs each one by Eq. 19
(`weigh`: the worth of the desires it reaches, less the cost of every violated
instance), and keeps the best (`best_plans`), the shortest of them. Breaking a
norm is never forbidden to the planner; it is priced.

**(c) The coordinator plans again after every step.** In the middle of the
mission, the past binds the future: an aftershock at step 4 forbids the shelter
until step 7, whatever the coordinator planned before. `best_plans_after(O, C,
N, Os)` weighs each continuation *together with* what has been done (the conduct
`C`): the past is the same for every continuation, so the ranking is that of the
continuations, but the norms the past has started are counted. The coordinator
uses `choose_after`, which gives the first of these plans without weighing them
all: it visits each state once (what is believed, reached and still pending).

**(d) The crews are processes that exchange messages.** Every crew is a
$\pi$-calculus process serving an inbox (`serve_agent`). The coordinator:

1. asks each crew what it can do (`show`), and so learns the mission's actions;
2. at each step, asks each sensor what it has detected (`tick`);
3. if a sensor reports an event, records it and tells the other crews its
   effects; otherwise it plans (`choose_after`) and orders the first step from
   the crew that can do it (`order`), passing it the inboxes of all the other
   crews;
4. the crew checks its own beliefs, acts, *tells the other crews itself* what
   its action changed (`inform`, sent to the inboxes it was given), and answers
   `done`, or `refused` if it does not believe it can;
5. at the end, sends the conduct to the authority (`judge`), which finds the
   sanctions due and applies them.

Passing the inboxes in the order is *name passing*, the defining feature of the
$\pi$-calculus: the crews were never wired to each other; they talk because the
coordinator gave them each other's names.

```
coordinator        seismic           engineers          medics ...
     | tick(1, r)    |                   |                 |
     |-------------->|  r ! []           |                 |
     |<--------------|                   |                 |
     | order(detect_shock, [lab, medics, engineers, utility], r)
     |-------------->|                   |                 |
     |               |-- inform(shock_detected, 1.0) ----->|
     |               |-- inform(shock_detected, 1.0) ----->|   (to every crew named)
     |  r ! done(seismic, detect_shock, [lab, medics, ...]) |
     |<--------------|                   |                 |
     | (records the step; plans again)   |                 |
     | order(evacuate, [...], r)         |                 |
     |---------------------------------->| believes shock_detected: can evacuate
```

Every exchange is a synchronous rendezvous, and each crew serves one message at
a time. A crew informs the others *before* it answers `done`, so when the
coordinator sends the next order, every crew has already taken in the news. The
whole run is therefore deterministic: §6 checks that the output is the same with
one worker or eight, and with short time slices.

## 4. The implementation, part by part

The program is [earthquake.edoxa](earthquake.edoxa) (440 lines). Line numbers
below refer to it. The excerpts leave out the calls to `trace` and `snapshot`,
which write the trace for the headquarters (§10) and print nothing.

### 4.1 The facts and the legal order (lines 30–49)

```prolog
kind fact ::= earthquake_detected | shock_detected | poison_detected | water_supplied
            | area_secured | evacuated | shelter_built | populated | wounded
            | medicine_supplied | no_access | medics_present.

system disaster : fact {
    basic mission.
    norm n1 forbids anyone does build_shelter within 3 after detect_shock costing 5 under mission.
    norm n2 obliges anyone does stop_water within 2 after detect_poison costing 10 under mission.
    norm reprimand obliges authority does reprimand upon n1 under mission.
    norm fine obliges authority does fine upon n2 under mission.
}
```

- The fluents of the paper become the constructors of a kind; the agents'
  beliefs are certainties of these facts.
- `basic mission` is the basic norm (*Grundnorm*) from which the others derive
  their validity (`under mission`); `kelsen` checks the chain.
- `within 3 after detect_shock` is the paper's $\langle$a_con, dl$\rangle$: one instance of n1
  each time a shock is detected, covering the next 3 actions.
- `costing 5` is the paper's c. It belongs to the norm, so the planner and the
  law read the same number.
- `reprimand` and `fine` are not in the paper. They are what Kelsen adds: a norm
  is a norm because a sanction is attached to its breach, and the sanction is
  itself a norm, addressed to an organ (the authority).

### 4.2 The paper's agent (lines 51–69)

```prolog
template site : fact {
    believe earthquake_detected, medics_present, wounded, populated, water_supplied.
    action detect_shock post shock_detected.
    action detect_poison post poison_detected.
    action stop_water pre poison_detected, water_supplied post not water_supplied.
    action build_shelter pre area_secured, evacuated post shelter_built, not evacuated.
    action evacuate pre shock_detected, populated post evacuated, not populated.
    action get_medicine pre earthquake_detected, wounded post medicine_supplied.
    action secure pre evacuated post area_secured, no_access.
}
agent planner : fact uses site {
    desire running_hospital when medics_present, water_supplied, medicine_supplied worth 25.
    desire survivor_camp when area_secured, shelter_built worth 18.
}
```

Δ, A and G of Appendix A, almost word for word. Two slips of the appendix are
mended (§7). The `planner` is used in Part 1 only, to compare with the paper.

### 4.3 The messages (lines 71–87)

```prolog
kind crew ::= crew string (list string) (channel msg).

kind msg ::= order string (list crew) (channel answer)
           | inform fact real
           | tick int (channel (list string))
           | judge (conduct fact) (channel (list due))
           | show (channel (agent fact)).

kind talk ::= talk | silent.

kind answer ::= done string string (list string)
              | refused string string.
```

- A `crew` is how the coordinator knows a crew: its name, its actions, and its
  inbox, a channel. Channels are values: they travel inside messages.
- `order(A, Others, R)` carries the action, the crews to tell (with their
  inboxes) and the channel on which to answer: the reply channel is passed too,
  as in the $\pi$-calculus $\bar{a}\langle b, r\rangle$.
- `inform(P, C)`: "the certainty of P is now C".
- `tick(T, R)`: a sensor answers with what it detected at step T.
- `judge(C, R)`: the authority answers with the sanctions due for the conduct C.
- `talk | silent` chooses, for the third mission, whether the coordinator passes
  the inboxes at all.

### 4.4 The crews (lines 89–124)

```prolog
template crew_member : fact receives msg {
    on(order(A, Others, R), K, K1) :-
        agent_name(K, Me), world(K, W), has_action(K, A, action(_, Pre, Effects)),
        ( sat_s(W, Pre) ->
            perform(A, K, K1),
            all(X\ sigma N\ sigma As\ sigma In\ (X = crew(N, As, In), tell(In, Effects)), Others),
            map(X\ N\ sigma As\ sigma In\ X = crew(N, As, In), Others, Told),
            R ! done(Me, A, Told)
        ; K1 = K, R ! refused(Me, A) ).
    on(inform(P, C), K, K1) :- world(K, W), set_belief(W, P, C, W1), with_world(K, W1, K1).
    on(show(R), K, K) :- R ! K.
}
agent engineers : fact uses crew_member {
    believe earthquake_detected, populated.
    action evacuate pre shock_detected, populated post evacuated, not populated.
    action secure pre evacuated post area_secured, no_access.
    action build_shelter pre area_secured, evacuated post shelter_built, not evacuated.
}
```

Every crew shares the template `crew_member`; each adds its own beliefs and
actions. The template's three handlers are the whole behaviour of a crew:

- **order**: the crew checks the preconditions against *its own* beliefs
  (`sat_s`), not the coordinator's. If they hold, it performs the action
  (`perform` changes its beliefs by the action's effects), sends `inform` for
  each effect to every crew it was given (`tell`), and answers `done` with the
  names of the crews it told. Otherwise it answers `refused`.
- **inform**: the crew sets its belief (`set_belief`) and continues with the new
  knowledge. This is how a crew's knowledge is updated by another agent.
- **show**: the crew sends its knowledge, as a value, on the channel given.

An agent block with `receives msg` and `on` handlers generates `engineers_handle
Msg K K1`. `serve_agent(engineers_handle, E, Inbox)` spawns the process that
serves the inbox: it takes a message, runs the first handler that accepts it,
and loops with the new knowledge (module `agents`).

### 4.5 The coordinator and the authority (lines 126–140)

```prolog
agent coordinator : fact {
    believe earthquake_detected, medics_present, wounded, populated, water_supplied.
    desire running_hospital when medics_present, water_supplied, medicine_supplied worth 25.
    desire survivor_camp when area_secured, shelter_built worth 18.
    obeys disaster.
}
agent authority : fact receives msg {
    action reprimand.
    action fine.
    obeys disaster.
    on(show(R), K, K) :- R ! K.
}
```

The coordinator has the goals and the beliefs of the mission, and obeys the
legal order, but **no actions**: it learns them from the crews (`learn`, line
180), by asking each for its knowledge and taking its actions. Its model of what
can be done is thus whatever the crews say they can do.

### 4.6 Sensors and the authority's judgement (lines 151–166)

```prolog
sensing(Script, tick(T, R), K, K1) :-
    findall(A\ sigma X\ (member(pr(T, A), Script), has_action(K, A, X)), As),
    foldl(perform, As, K, K1),
    R ! As.

judging(judge(C, R), K, K1) :-
    authority_order(O), sanctions(O, [C], _, Dues),
    map(D\ S\ sigma Ag\ sigma N\ D = due(S, Ag, N), Dues, Ss),
    foldl(perform, Ss, K, K1),
    R ! Dues.
```

A sensor's handler is the template's, *extended* with `sensing`: when the
program starts it (§4.9) it gives `serve_agent` the handler

```prolog
Msg\ K\ K1\ (sensing(Script, Msg, K, K1) ; seismic_handle(Msg, K, K1))
```

a $\lambda$-term that tries `sensing` first and falls back on the block's handlers. The
`Script` (the earthquake: `[pr(2, "detect_poison"), pr(4, "detect_shock")]`) is
captured in the closure: what nature does, known only to the sensor that can
detect it.

The authority's `judging` calls `kelsen`: `sanctions` finds the sanctions the
conduct calls for (`due(Sanction, Offender, Delict)`), and the authority
performs them. `authority_order` is the legal order the authority obeys,
generated by its block.

### 4.7 The mission (lines 199–252)

```prolog
mission(Talk, O, Crews, Sensors, T, H, C, Expected, Cf) :-
    if (T > H) then (printf("  the mission's time is over\n", []), Cf = C)
    else (
        -- 1. what the sensors have detected (events nobody ordered)
        map(X\ E\ ... (X = crew(N, As, In), new_channel(R), In ! tick(T, R), R ? Ds, ...),
            Sensors, Ess),
        condense(Ess, Events),
        ( Events = [pr(S, A) | _] ->
            ... tell the other crews the effects of A ...,
            did(A, C, C1),
            mission(Talk, O, Crews, Sensors, T + 1, H, C1, [], Cf)
        -- 2. otherwise, plan the rest of the mission, and order its first step
        ; choose_after(O, C, H - T + 1, Plan) ->
            Plan = outcome(P, _, _, _),
            ( P = [] -> ... nothing more is worth doing ...
            ; P = [A | Rest],
              ... say so if the plan is not the rest of the last one ...,
              crew_for(A, Crews, crew(N, _, In)),
              (if (Talk = talk) then others(N, Crews, Os) else Os = []),
              new_channel(R), In ! order(A, Os, R), R ? Answer,
              ( Answer = done(_, _, Told) -> did(A, C, C1), mission(..., T + 1, ..., C1, Rest, Cf)
              ; ... refused: the step is lost ..., mission(..., T + 1, ..., C, [], Cf) ) )
        ; printf("  %d. no plan reaches a goal\n", [i(T)]), Cf = C ) ).
```

The coordinator's loop, one step at a time, from step `T` to the horizon `H`.
Its state is the **conduct** `C = conduct(K, Done)`: the coordinator as it was
when the mission began, and the actions of the mission so far, in order. What it
believes now is computed from it (`now_agent`), and so is what the law says of
it. Each step:

1. **Sense.** A fresh channel `R` for each sensor (`new_channel`), `tick(T, R)`
   sent on its inbox, the answer read back. An event, if any, *is* the step: it
   is recorded (`did`), its effects are told to the crews, and the loop goes on.
2. **Plan.** `choose_after(O, C, H − T + 1, Plan)`: the best plan for the steps
   that remain, weighed with what has been done. If the plan is not what was left
   of the previous one, the coordinator has *replanned*, and says so.
3. **Order.** The crew that can do the first action receives the order, with the
   inboxes of the other crews; the coordinator waits on the reply channel.
4. **Record.** On `done`, the action is added to the conduct. On `refused`, the
   step is lost and nothing is recorded.

The loop ends when the horizon is reached, or when the best plan is empty
(nothing more is worth doing), or when no plan reaches a goal.

### 4.8 Checking what the crews know (lines 254–271)

`agree(K0, K, Crews)` finds the facts whose certainty the mission changed
(between the coordinator at the beginning, `K0`, and at the end, `K`) and asks
each crew (`show`) whether it believes each of them as the coordinator does. It
measures what the messages achieved: in a mission where the crews talk, every
crew knows everything that changed.

### 4.9 Running a mission (lines 272–325)

`run(Title, Talk, H, Script)`:

1. creates six inboxes with `nu` (the $\pi$-calculus restriction: fresh names, known
   only to this run), and starts the six agents on them with `serve_agent`;
2. asks each crew for its actions, prints who can do what, and lets the
   coordinator `learn` them;
3. runs `mission` from step 1;
4. prints the conduct and weighs it as a whole (`weigh_after`);
5. checks what each crew knows (`agree`);
6. sends the conduct to the authority (`judge`), prints the sanctions due, and
   checks that, once applied, the authority has nothing left to do
   (`outstanding`).

### 4.10 The comparison with the paper (lines 328–359)

`paper` uses the single `planner`:

- It recomputes Eq. 19 for the three answer sets of Appendix B from the goals
  they satisfy and the violations the paper reports (`worth_of`, `cost_of`).
- It asks `best_plans` for the best plans of at most 4 and 5 actions, and
  compares their utility, goals and breaches with the answer sets.
- `compare` prints `ok` or `DIFFERS`; `run.sh` fails if any line says `DIFFERS`.

### 4.11 What the library provides

The case study uses, from the modules `agents` and `kelsen`:

| Predicate | What it does |
|---|---|
| `serve_agent(H, K, Inbox)` | spawn the process that serves an agent's inbox with the handler H |
| `perform(A, K, K1)`, `set_belief(W, P, C, W1)`, `sat_s(W, Pre)` | act; change a belief; check preconditions against beliefs |
| `instances(O, Ag, W, Done, Is)` | the instances of the norms with a deadline, and their standing |
| `delicts(O, C, Ids)`, `sanctions(O, Cs, O1, Ds)` | the norms a conduct breaks; the sanctions due |
| `weigh`, `weigh_after` | Eq. 19 for a plan, or for a plan that continues a conduct |
| `best_plans`, `best_plans_after`, `choose_after` | the best plans of at most N actions, from the start or from a conduct |
| `worth_of(K, D, V)`, `cost_of(O, N, C)` | the worth of a desire; the cost of a norm |

`costing`, `worth` and `best_plans_after` were added to Edoxa for this line of
work (PLAN.md, Shams items 1 and 2); they are tested on their own in
`edoxac/tests/choice_test.edoxa` and `edoxac/tests/deadlines_test.edoxa`.

## 5. The results, with the program's actual output

The output below is [expected/earthquake.out](expected/earthquake.out), as the
program prints it.

### 5.1 Part 1: the paper's agent

```
=== Part 1. The paper's agent (Appendix A), one action a step
  Eq. 19 on the paper's answer sets (Appendix B):
  answer set 1: hospital                                      25  paper  25  ok
  answer set 2: hospital and camp, n1 broken twice            33  paper  33  ok
  answer set 3: hospital and camp                             43  paper  43  ok
  the plans Edoxa finds:
    at most 4 actions, best: [get_medicine]
  best plan of 4 actions: the hospital only (as answer set 1)  25  paper  25  ok
    at most 5 actions, 3 best plans, the first: [detect_shock, evacuate, get_medicine, secure, build_shelter]
  best plan of 5 actions: both goals, nothing broken (set 3)  43  paper  43  ok
    goals it reaches                                           2  paper   2  ok
    norms it breaks                                            0  paper   0  ok
    both goals, the shelter built at once: breaks [n1 1 time]
  the same goals with n1 broken (as answer set 2)             38  paper  33  (one breach, not two: see the notes)
```

- Eq. 19 gives the paper's three utilities, 25, 33 and 43, from the goals and
  the violations of each answer set.
- With at most 4 actions, both goals cannot be had: the camp needs 4 actions
  (shock, evacuate, secure, build) and the hospital one more. The best plan is
  the hospital alone, 25, like answer set 1.
- With 5 actions, Edoxa finds three best plans, each worth 43, like answer set 3:
  both goals, no norm broken. In each, one action (`get_medicine`) is put
  between the detection of the shock (step 1) and the building of the shelter
  (step 5), so that the building falls *outside* n1's window of 3. This is the
  paper's optimal plan: the agent complies with n1 by *ordering* its actions, not
  by giving up the camp.
- Building the shelter at once (step 4) breaks n1 once: 43 − 5 = 38. The paper's
  answer set 2 breaks n1 *twice* (33), because its actions last several time
  units and the building overlaps two instances; with one step per action, this
  cannot happen here (§7).

### 5.2 Mission A: a calm mission (6 steps)

```
=== A calm mission: 6 steps
  seismic   can detect_shock
  lab       can detect_poison
  medics    can get_medicine
  engineers can evacuate, secure, build_shelter
  utility   can stop_water
  1. the coordinator plans
        plan [detect_shock, get_medicine, evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  1. seismic   does detect_shock, and tells lab, medics, engineers, utility
  2. medics    does get_medicine, and tells seismic, lab, engineers, utility
  3. engineers does evacuate, and tells seismic, lab, medics, utility
  4. engineers does secure, and tells seismic, lab, medics, utility
  5. engineers does build_shelter, and tells seismic, lab, medics, utility
  6. nothing more is worth doing
        plan []: utility 43, reaches [running_hospital, survivor_camp], breaks []
  the mission's conduct: [detect_shock, get_medicine, evacuate, secure, build_shelter]
        weighed [detect_shock, get_medicine, evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  what each crew believes at the end:
    the mission changed populated, shock_detected, medicine_supplied, evacuated, area_secured, no_access, shelter_built
    seismic   knows all of it
    lab       knows all of it
    medics    knows all of it
    engineers knows all of it
    utility   knows all of it
  the authority finds due: []
```

The coordinator learns what the crews can do, plans the optimal plan (43) at
step 1, and every step goes as planned: there is no replanning. Each crew tells
the four others what its action changed. At step 3 the engineers evacuate: they
can, because at step 1 the seismic crew told them `shock_detected`. At step 6
nothing more is worth doing (the empty plan is the best: both goals are
reached). At the end, every crew knows all seven facts the mission changed, and
the authority finds nothing due.

### 5.3 Mission B: poison in the water, then an aftershock (7 steps)

```
=== Poison in the water, then an aftershock: 7 steps
  seismic   can detect_shock
  lab       can detect_poison
  medics    can get_medicine
  engineers can evacuate, secure, build_shelter
  utility   can stop_water
  1. the coordinator plans
        plan [detect_shock, get_medicine, evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  1. seismic   does detect_shock, and tells lab, medics, engineers, utility
  2. lab       reports detect_poison, an event nobody ordered; the coordinator tells seismic, medics, engineers, utility
  3. the coordinator plans
        plan [get_medicine, stop_water, evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  3. medics    does get_medicine, and tells seismic, lab, engineers, utility
  4. seismic   reports detect_shock, an event nobody ordered; the coordinator tells lab, medics, engineers, utility
  5. the coordinator plans
        plan [evacuate, secure, build_shelter]: utility 28, reaches [running_hospital, survivor_camp], breaks [n1, n2]
  5. engineers does evacuate, and tells seismic, lab, medics, utility
  6. engineers does secure, and tells seismic, lab, medics, utility
  7. engineers does build_shelter, and tells seismic, lab, medics, utility
  the mission's time is over
  the mission's conduct: [detect_shock, detect_poison, get_medicine, detect_shock, evacuate, secure, build_shelter]
        weighed [detect_shock, detect_poison, get_medicine, detect_shock, evacuate, secure, build_shelter]: utility 28, reaches [running_hospital, survivor_camp], breaks [n1, n2]
  what each crew believes at the end:
    the mission changed populated, shock_detected, poison_detected, medicine_supplied, evacuated, area_secured, no_access, shelter_built
    seismic   knows all of it
    lab       knows all of it
    medics    knows all of it
    engineers knows all of it
    utility   knows all of it
  the authority finds due: [fine (for n2), reprimand (for n1)]
  the authority applies [fine, reprimand]; still to do: []
```

Step by step:

1. The coordinator plans the optimal plan (43) and orders the shock detection.
2. **The lab finds poison**, unasked. This is an action of the mission
   (`detect_poison`) at step 2: it starts an instance of n2, *stop the water by
   step 4*. The coordinator tells the four other crews.
3. The coordinator **replans**: `get_medicine` first (the hospital needs water
   *and* medicine at the same time), then `stop_water` at step 4, in time for
   n2, then the camp: still 43, still nothing broken. The medics get the
   medicine; the hospital goal is reached.
4. **An aftershock**, unasked: `detect_shock` at step 4. It takes the step in
   which the water was to be stopped, so the n2 instance is **violated**:
   nobody chose that. And it starts a new instance of n1: *no shelter until step
   7*.
5. The coordinator **replans** with 3 steps left. Stopping the water now is
   worth nothing (the n2 instance is already violated, and the hospital already
   reached). The camp needs evacuate, secure, build: the building would be at
   step 7, inside n1's window. The coordinator weighs: build and break n1
   (25 + 18 − 10 − 5 = **28**), or give up the camp (25 − 10 = 15). It **breaks
   n1 knowingly**: the camp is worth more than the breach costs.
6. and 7. The engineers evacuate, secure, and build the shelter.

The law then does its part: the conduct breaks n1 and n2; the authority finds
`fine` (for n2) and `reprimand` (for n1) due, applies them, and has nothing
left to do. The coordinator's decision did not change the law: what it did is a
delict, and the sanction follows. This is the separation the paper argues for,
and Kelsen's view of a norm: the norm says what ought to happen *if* it is
broken; whether to break it is the agent's choice.

### 5.4 Mission C: the calm mission, but no crew is told anything

```
=== The calm mission, but no crew is told anything: 6 steps
  seismic   can detect_shock
  lab       can detect_poison
  medics    can get_medicine
  engineers can evacuate, secure, build_shelter
  utility   can stop_water
  1. the coordinator plans
        plan [detect_shock, get_medicine, evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  1. seismic   does detect_shock, and tells nobody
  2. medics    does get_medicine, and tells nobody
  3. engineers refuses evacuate: it does not believe it can
  4. the coordinator plans
        plan [evacuate, secure, build_shelter]: utility 43, reaches [running_hospital, survivor_camp], breaks []
  4. engineers refuses evacuate: it does not believe it can
  5. nothing more is worth doing
        plan []: utility 25, reaches [running_hospital], breaks []
  the mission's conduct: [detect_shock, get_medicine]
        weighed [detect_shock, get_medicine]: utility 25, reaches [running_hospital], breaks []
  what each crew believes at the end:
    the mission changed shock_detected, medicine_supplied
    seismic   does not know of medicine_supplied
    lab       does not know of shock_detected, medicine_supplied
    medics    does not know of shock_detected
    engineers does not know of shock_detected, medicine_supplied
    utility   does not know of shock_detected, medicine_supplied
  the authority finds due: []
```

The same mission as A, but the coordinator passes no inboxes and tells no crew
of anything (`silent`). The seismic crew detects the shock and tells nobody. At
step 3 the coordinator orders the evacuation, which its own model says is
possible, and **the engineers refuse**: they do not believe a shock was
detected. The coordinator replans the same steps (it has not learned why they
refused) and is refused again. With two steps left the camp is out of reach:
the mission ends with the hospital alone, 25 instead of 43. And the crews'
knowledge has drifted apart: no crew knows what another has done.

The 18 points lost are what the messages are worth in this scenario. The norms,
the plan and the crews are those of mission A; only the flow of information has
changed.

## 6. Verification

`sh case_study/earthquake/run.sh` makes four checks:

| Check | What it compares |
|---|---|
| `earthquake` | the output with [expected/earthquake.out](expected/earthquake.out) |
| `paper` | no comparison with the paper says `DIFFERS` (Part 1, and every crew's knowledge in missions A and B) |
| `schedule` | the output is the same with 8 workers and time slices of 50 reductions: the processes may run in any order and on any thread, and the result does not change |
| `trace` | the trace for the headquarters (§10) is the same under both schedules |
| `puebla2017` | the scenario read from the data of 2017 ([data/](data/README.md)) |
| `refused` | data that do not agree with each other, or a number that is not one, are refused |

Result: `6 passed, 0 failed`.

The library features the case study rests on are tested on their own in the
compiler's suite (`edoxac/tests/run.sh`): `choice_test` (costs, worth, the best
plans, plans after a conduct), `deadlines_test` (instances of norms with a
deadline), `kelsen_test` and `deontic_test` (validity, precedence, deontic
status), and the error test `choice_costs` (what `costing` and `worth` accept).

## 7. Modelling choices, and where Edoxa differs from the paper

1. **One action, one step.** The paper's actions last 1 to 5 time units and may
   run concurrently; its time is that of states. Edoxa's norms with a deadline
   count *actions*: the time of an action is its place in the conduct, and
   `within 3` means "in the next 3 actions". The optimal plan (43) and the
   hospital-only plan (25) are the same in both models; answer set 2 (n1 broken
   twice, 33) has no exact counterpart, since its two violations come from a
   building that lasts 4 time units and overlaps two instances. Here the same
   choice breaks n1 once (38).
2. **Two slips of Appendix A are mended.** `buildShelter` requires
   ¬shockDetected, but `evacuate`, which it needs, requires shockDetected, and
   nothing undoes it: no plan could build a shelter, yet answer sets 2 and 3 do.
   The precondition is left out. `getMedicine` brings about `medicine`, but the
   goal asks for `medicineSupplied`: the effect is `medicine_supplied`.
3. **The best plans are the shortest of the optimal ones.** Every optimal plan
   can be padded with actions that change nothing that is weighed (securing the
   area twice); the paper's Opt contains them all. `best_plans` keeps the
   shortest.
4. **A plan must reach a goal, and may be a loss.** As in the paper, a plan is a
   course of action that satisfies at least one goal, and the best plan may have
   a negative utility (when every way to a goal costs more than it is worth).
   Doing nothing is worth 0; an agent that should prefer it must compare.
5. **An event takes a step.** When a sensor detects poison or a shock, that is
   the mission's action at that step; no order is carried out in it. This is
   what makes the aftershock in mission B cost the n2 deadline.
6. **The coordinator does not foresee events.** It plans with what it knows. A
   more cautious coordinator would stop the water *before* getting the medicine
   when poison is likely, or keep a step in reserve; that needs beliefs about
   what may happen, which this case study leaves out.
7. **A refusal teaches the coordinator nothing.** In mission C it orders the
   evacuation twice. A crew could say *why* it refuses (the preconditions it
   does not believe), and the coordinator could tell it; the protocol has room
   for that (`refused` could carry the conditions).
8. **The norms are addressed to `anyone`, and the conduct is the mission's.**
   The paper's norms bind the agent that plans for the groups. Here they bind
   the mission as a whole: the conduct is that of the coordinator, whatever crew
   did each action, and the sanctions are due by the coordinator. Norms
   addressed to a crew (`engineers does build_shelter`) are possible in Edoxa, but
   then each crew's own conduct would be judged.
9. **One coordinator decides.** The crews obey if they can; they do not weigh
   the norms themselves. Crews with goals of their own, who negotiate, are the
   next step (§9).

## 8. Files and how to run them

| File | What it is |
|---|---|
| [earthquake.edoxa](earthquake.edoxa) | the program: Part 1 (the paper), Parts 2 and 3 (the team, the law) |
| [expected/earthquake.out](expected/earthquake.out) | its output |
| [run.sh](run.sh) | builds and runs it, and makes the four checks of §6 |
| [hq/](hq/) | the headquarters, a web application in Go (§10) |
| `__earthquake_case.md`, `.pdf` | this document |
| `build/` | what `run.sh` builds (not kept) |

```sh
sh case_study/earthquake/run.sh            # 4 passed, 0 failed
sh case_study/earthquake/run.sh --update   # accept a new output on purpose
edoxac/build/edoxac case_study/earthquake/earthquake.edoxa --run   # just run it
```

The library: `edoxac/lib/kelsen.edoxa` (norms, deadlines, costs, plans, sanctions)
and `edoxac/lib/agents.edoxa` (beliefs, actions, desires, inboxes). The language:
`edoxac/docs/reference.md` §11 (system blocks) and §14 (the module `kelsen`),
and `edoxagrammar.md` §7.

## 9. What comes next

- **Durations and concurrency.** Crews working at the same time, with actions
  that last, would bring Edoxa to the paper's model of time, and would let the
  medics and the engineers work in parallel. Norms with a deadline would then
  count time units, not actions.
- **Crews with goals of their own.** Each crew weighing its own norms and goals
  (`best_plans` per crew), and the coordinator negotiating with them: the
  multi-agent setting the paper leaves for future work.
- **Learning from refusals**, and beliefs about what may happen (§7, 6 and 7).
- **The ASP comparison** (PLAN.md, "To decide"): the same scenario, longer
  horizons, Edoxa's search against the paper's AnsProlog encoding.

## 10. The headquarters: watching a mission

[hq/](hq/) is a web application in Go that shows the three missions as a
headquarters would see them. It runs the compiled program itself; it does not
simulate anything of its own.

```sh
cd case_study/earthquake/hq && go run .    # then open http://127.0.0.1:8090
```

**The trace.** When the environment variable `EARTHQUAKE_TRACE` names a file,
`earthquake.edoxa` appends to it one JSON object a line (the module `json`):

| `ev` | when | what it carries |
|---|---|---|
| `run`, `setup`, `crews` | a mission begins | title, steps, the script of events; the norms with their costs; the goals with their worth; who can do what |
| `state` | at the start of each step | the conduct so far, the beliefs of the coordinator and of every crew (asked with `show`), the instances of the norms with a deadline (`instances`), `outstanding` and `broken` |
| `plan` | the coordinator chooses | the plan, its utility, the goals it reaches, the norms it breaks, and whether it is new |
| `order`, `done`, `refused` | an order and its answer | the crew, the action, its effects, the crews it told |
| `event` | a sensor detects something | the sensor, the action, its effects, the crews told |
| `end`, `final`, `weighed`, `judge` | the mission ends | why; the last state; the conduct weighed (Eq. 19); the sanctions due and applied |

With `EARTHQUAKE_PACE=N` as well, the coordinator waits N milliseconds (`after N`)
after each line, so that a mission can be watched as it runs; the other
processes go on meanwhile, and the trace and the output are the same.

Only the coordinator's process writes the trace, and every belief it reports
was asked of the crew by a message after the messages that changed it, so the
trace, like the output, does not depend on the schedule (check `trace`, §6).
Without the variable the program asks nothing more and writes nothing.

**The server** (`main.go`, `trace.go`) compiles `earthquake.edoxa` with `edoxac`
when the program is missing or older than its source, runs it with the trace on,
reads the trace into missions, and serves them as JSON (`GET /api/run`).
`POST /api/run?workers=8&quantum=50` runs the program again under another
schedule, and the page says whether the trace is byte for byte the same as the
first run's (SHA-256). `GET /api/live?pace=400` runs it *live*: the server
follows the trace file as the program writes it and sends each line to the page
at once, as a Server-Sent Event, with the lines the program prints; when the
program ends it sends the whole run. Closing the page stops the program.

**The page** (`static/`, styled with Tailwind) replays a mission one event at a
time, or follows it live (*Watch live*, with a pace of 150 to 900 ms a line):

- *Timeline of the disaster*: a column for each step, with what happened in it:
  the disasters (the poison, the aftershock), the actions done or refused, the
  plans, the deadlines that open, the norms complied with or broken (with
  their cost), and after the mission the utility and the sanctions. In mission
  B it tells the story at a glance: n2 opens with the poison at step 2, the
  aftershock takes step 4 and n2 is broken, and the shelter breaks n1 at step 7.
- *Field*: the coordinator, the five crews and the authority; orders, answers,
  informs, events and the judgement travel between them as they happen.
- *Plan*: the current plan, the steps done, and when the coordinator replanned.
- *Goals*: which conditions of each goal the coordinator believes.
- *Norms and deadlines*: each instance of n1 and n2 over the conduct, with its
  window and its standing (pending, complied, violated).
- *Who believes what*: every fact for the coordinator and every crew; what
  changed in the last step, and where a crew differs from the coordinator. In
  mission C this shows why the engineers refuse: nobody told them of the shock.
- *Radio log*: one line for each event; or *Every message*: each message of
  the program on its own line, with its step, sender, receiver and content:
  the coordinator asking each crew what it can do (`show`), the `tick`s to the
  sensors at every step and their answers, the orders, every `inform` from a
  crew to another, `done` and `refused`, and the judgement (90 messages in
  mission B). The messages with which the headquarters reads the beliefs are
  left out.
- *After the mission* (conduct, utility, sanctions), and the program's own
  report, which grows line by line in a live run.

Keys: space plays, ← → step, 1–3 choose the mission, L watches live (or
follows the newest event again). A link such as `#m=2&f=28` opens a mission at
an event; `#live=150` starts a live run at once. The CSS is built with
`npm install && npm run css` in `hq/` and kept in the repository, so Go alone
builds the server (`go build`, `go test`).

---

**Reference.** S. Shams, M. De Vos, J. Padget, W. W. Vasconcelos, "Practical
reasoning with norms for autonomous software agents", *Engineering Applications
of Artificial Intelligence* 65 (2017) 388–399.
