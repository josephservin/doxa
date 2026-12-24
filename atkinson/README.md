# Atkinson's practical reasoning in Edoxa

This project implements, as a Edoxa library and three Edoxa programs, the theory of
practical reasoning as presumptive argumentation of Katie Atkinson and
Trevor Bench-Capon:

- **Agents** ⟨W, A, D, V⟩, satisfaction (Definition 6), argument scheme
  **AS1** and its **objections** (critical questions CQ1–CQ16). Source:
  Atkinson, Bench-Capon & McBurney, *Attacks on a presumptive argument
  scheme in multi-agent systems*; Atkinson & Bench-Capon, *Legal case-based
  reasoning as practical reasoning* (AI and Law 13, 2005).
- **Value-based argumentation frameworks**, evaluated by an audience (an
  ordering of values). Source: Bench-Capon 2003, over Dung 1995.
- **Action-based alternating transition systems** with values, scheme
  **AS2** and critical questions CQ1–CQ17. Source: Atkinson & Bench-Capon,
  *Practical reasoning as presumptive argumentation using action based
  alternating transition systems* (Artificial Intelligence 171, 2007).

| File | Contents |
|---|---|
| `atkinson.edoxa` | the theory: AS1, objections, frameworks, evaluation, choice, explanation, AATS, AS2, CQs |
| `../edoxac/lib/agents.edoxa` | the agent model that agent blocks build, Definition 6, and the agent process |
| `diet.edoxa` | tutorial: two agents argue about dieting |
| `pierson.edoxa` | *Pierson v. Post* in three levels; the four judges are agent processes |
| `trains.edoxa` | the two trains and the social law SL1 (AATS) |
| `objections.edoxa` | a small test of the objections 2c, 3b, 11b and 11c |
| `expected/` | the expected output of each program |

## Build and run

```sh
cd ../edoxac && make && cd ../atkinson
make            # compiles build/diet, build/pierson, build/trains
make test       # runs them and compares with expected/
./build/pierson
```

## Defining an agent

An agent is written as an agent block. Its propositions have a type of
their own (here `fact`, the ontology of the example):

```prolog
kind fact ::= overweight | hungry.

agent ann : fact {
    believe overweight, not hungry.                              -- W
    action diet     pre overweight  post not overweight, hungry. -- A: pre, post
    action exercise pre overweight  post not overweight.
    desire slim  when not overweight.                            -- D
    desire sated when not hungry.
    slim  promotes health.                                       -- V
    sated promotes pleasure.
    prefer health > pleasure.                                    -- the audience
}
```

The items:

| Item | Meaning |
|---|---|
| `believe p, not q, r = 0.5` | beliefs ⟨p, certainty⟩: 1, −1, or a value in [−1, 1] |
| `unknown p, q` | no opinion (certainty 0) |
| `action a pre C post E` | conditions `p`, `not p`, `p >= 0.5`, `p =< -0.5`; effects `p`, `not p`, `p = 0.5` |
| `desire d when C` | a desire and the conditions that satisfy it |
| `derived d when C` | a desire held only once adopted (with `adopt`) |
| `d promotes v [by x]`, `d demotes v [by x]` | value links ⟨v, d, ±x⟩ |
| `prefer v1 > v2 > ...` | a chain of the audience's preferences |
| `on Msg K K1 :- G` | a message handler (for agents that receive messages) |

Shared knowledge is written once as a `template` and inherited with `uses`;
an agent's own items replace inherited items with the same name. In
`pierson.edoxa` the template `case` holds the facts of the case, the actions,
the desires of Tables I and II and the judges' message handlers; each judge
adds its own beliefs, action models and preferences:

```prolog
agent tompkins : fact uses case {
    believe foxesKill, malice.
    prefer lessLitigation > economicBenefit.
}
```

The block defines `tompkins(K)` (the knowledge base, a value of type
`agent fact`) and `tompkins_start(Inbox)`, which starts the judge as a
process serving `Inbox`.

## Using the theory

The logic of the theory is written as relations; what computes a value is
written as functions (declared with `func`), which can be used inside
expressions:

```prolog
solutions(X\ as1(Ann, "diet", X), Positions)     -- AS1 (Definition 6)
objection_to(Bob, ["diet", "exercise"], X, Y)          -- every objection Bob can make to X
holds("8", Bob, X, "", "peckish", "")             -- the pre-condition of one objection
F = post(X, "ann", F0)                            -- add an argument to a framework
E = evaluate(Agents, F, Ann)                      -- entertained, accepted, defeats, extensions
Action = choose(Agents, F, Ann)                   -- the action the audience chooses ("none")
explain(Agents, "level 1", F, Ann)                -- print the evaluation
print(describe(X)), print(value_of(X))            -- an argument in words, and its value
perform("findOwnership", K0, K)                   -- W := W^a   (module agents)
adopt("huntingEncouraged", K1, K2)                -- adopt a derived desire
```

For an AATS:

```prolog
as2(M, "E", "q5", X)                              -- AS2 arguments of agent E in state q5
critical_question(M, X, Q)                        -- CQ5-CQ7, CQ9-CQ11, CQ17
formulation_question(M, M2, X, Q)                 -- CQ1-CQ4, CQ12-CQ16 against another formulation M2
F = deliberate(M, "E", "q5")
A = choose_aats(M, "E", "q5", F)
next_state(M, "q5", ["stayE", "moveW"], Q2)
M1 = with_law([forbid("E", "moveE", ["q5", "q6"])], M)   -- a social law
```

## Results

| Program | Result | Paper |
|---|---|---|
| `pierson` | livingston and trollope find for the plaintiff (Post); tompkins and banks for the defendant (Pierson). The intermediate levels also match: hunting encouraged by livingston and discouraged by banks and trollope, tompkins deriving nothing; ownership found by livingston only. | Atkinson & Bench-Capon 2005, section 4 |
| `trains` | Without a social law, both trains wait in q5 forever. Under SL1 they share the tunnel and never collide. | Atkinson & Bench-Capon 2007, section 7 |
| `diet` | Ann (health > pleasure) diets; Bob (pleasure > health) prefers exercise. | — |

The three programs give the same results as the previous version of Edoxa: the
outputs agree line by line once the names are mapped (the judges L, T, B, A
are now named livingston, tompkins, banks, trollope, and names start with a
lower-case letter).
