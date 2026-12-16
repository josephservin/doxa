---
title: "The Doxa language grammar"
date: "2026-12-13"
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
  - \makeatletter
  - \AtBeginDocument{\let\KOrigBackslash\textbackslash\DeclareRobustCommand{\textbackslash}[1]{\@ifnextchar\textbar{}{\KOrigBackslash}}}
  - \makeatother
---

Doxa is a logic programming language for agents, based on the π-calculus. Its
grammar unites two traditions:

- **λProlog** (Miller & Nadathur, *Programming with Higher-Order Logic*,
  ch. 2–4) for the logic: kinds and types, clauses, abstractions `x\ t`,
  `pi`, `sigma` and implication goals `=>`;
- **the π-calculus** (Milner; Miller & Nadathur ch. 11) for interaction:
  names (channels), output, input, restriction, parallel composition,
  guarded choice and replication.

The two meet in one idea: **a process is a goal**. A π-calculus process and a
logic goal belong to the same syntactic category, so they combine freely:

- a process definition is a predicate (a clause of a predicate);
- sequencing a prefix and its continuation, `x(y).P`, is conjunction,
  `X ? Y, P`;
- the inactive process `0` is the goal `true`;
- a guard can be a logical test, and a logical query can run inside a
  process.

Agents (§7) package a knowledge base (beliefs, actions, desires, values,
preferences, intentions) together with a process that serves messages.

Besides λProlog's notation (application by juxtaposition, `f a b`), Doxa
accepts the standard notation of Prolog and Mercury (`f(a, b)`), function
definitions by equations (`func`), DCG rules (`-->`) and kinds declared with
their constructors in BNF style (`kind t ::= c1 | c2`).

---

## 1. Lexical syntax

```
variable    ::= [A-Z_][A-Za-z0-9_]*                 X, Reply, _
constant    ::= [a-z][A-Za-z0-9_']*                 append, fox, ann
            |   symbol+                              + - * :: => :- = < !  ?
            |   '...'                                quoted constant
bound name  ::= a lower-case name bound by x\       (x\ p x)
integer     ::= [0-9]+
real        ::= [0-9]+ '.' [0-9]+ [ ('e'|'E') ['-'|'+'] [0-9]+ ]
string      ::= '"' { char | '\n' | '\t' | '\"' | '\\' } '"'
comment     ::= '--' ... end of line   |   '/*' ... '*/'
end         ::= '.' followed by layout or end of file
```

A line comment starts at two or more dashes that are not followed by another
symbol character (as in Haskell): `-- text` and a line of dashes are
comments; `-->` (a DCG rule) is not. A single `-` is subtraction or
negation; write `7 - -2` with a space. `%` appears only inside strings, as a
`printf` placeholder (`"%d"`); a `%` comment (Prolog, λProlog) is reported
as an error.

Reserved words:

```
module  accumulate  kind  type  func  typeabbrev  foreign  agent  template
pi  sigma  nu  not  forall  once  if  then  else  is  spawn  bang  tau  stop  on
```

Inside agent blocks only: `believe  unknown  action  desire  derived  intend  prefer`
(prefix) and `uses  receives  pre  post  when  promotes  demotes  by` (infix).
Inside the `when` formula of a desire: `some` and `check`.

---

## 2. Modules and declarations

```
program     ::= 'module' name '.' { item }
item        ::= 'accumulate' name { ',' name } '.'            import other modules
            |   'kind' name { ',' name } kindexpr '.'         a type constructor
            |   'kind' name { tyvar } [':' kindexpr] '::=' alt { '|' alt } '.'
                                                              a kind with its constructors
            |   'type' const { ',' const } typeexpr '.'       constructors, predicates, processes
            |   'func' const { ',' const } typeexpr '.'       functions defined by equations (§5)
            |   'typeabbrev' name { tyvar } typeexpr '.'      a type abbreviation
            |   'foreign' string const ['(' modes ')'] [det] ':' typeexpr '.'
                                                              a primitive of the runtime
            |   agentblock                                    §7
            |   clause                                        §5

kindexpr    ::= 'type' | 'type' '->' kindexpr
alt         ::= const { typeatom }                            a constructor and its argument types
```

A constant's declared type decides what it is:

| Declared type ends in | The constant is | Example |
|---|---|---|
| `o` | a predicate (or a process definition) | `type ancestor person -> person -> o.` |
| a kind | a constructor of that kind | `type node tree A -> A -> tree A -> tree A.` |
| (`func`) any type but `o` | a function, defined by equations | `func age person -> int.` |
| (`foreign`) any type | a runtime primitive | `foreign "k_int_add" + : int -> int -> int.` |

```
kind  tree      type -> type.
type  leaf      tree A.
type  node      tree A -> A -> tree A -> tree A.
kind  request   type.
type  square    int -> channel int -> request.          -- a message carrying a reply channel
type  server    channel request -> o.                   -- a process
```

A kind and its constructors can be declared together, in BNF style. The
parameters on the left give the kind (`tree A` has kind `type -> type`); an
annotation `: kindexpr` is optional and is checked against them:

```
kind person ::= ada | bob | dan.
kind tree A : type -> type ::= leaf | node (tree A) A (tree A).
kind shape ::= circle real | rect real real | group (list shape).
```

stands for

```
kind person  type.                  type ada, bob, dan  person.
kind tree    type -> type.          type leaf  tree A.
                                    type node  tree A -> A -> tree A -> tree A.
kind shape   type.                  type circle  real -> shape.
                                    type rect  real -> real -> shape.
                                    type group  list shape -> shape.
```

Further constructors can still be added to the kind later with `type`. Inside
this declaration `|` separates the alternatives; elsewhere it is parallel
composition.

---

## 3. Types

```
typeexpr    ::= tyvar
            |   name { typeatom }                       int, list A, channel request
            |   typeexpr '->' typeexpr                  function / predicate types (right associative)
            |   '(' typeexpr ')'
typeatom    ::= tyvar | name | '(' typeexpr ')'
tyvar       ::= variable
```

Builtin types:

| Type | Values |
|---|---|
| `o` | propositions: goals and processes |
| `int`, `real`, `string` | numbers and strings |
| `list A` | `nil`, `X :: L`, `[a, b, c]` |
| `pair A B` | `pr(X, Y)` |
| `channel A` | π-calculus names carrying values of type `A` |
| `A -> ... -> o` | predicates and abstractions over goals |
| `A -> ... -> B` | functions (abstractions over terms) |

A channel's type is its *sort*: only values of type `A` can travel on a
`channel A`. A channel can itself be sent on another channel, as in
`channel (channel int)`; this is name passing.

---

## 4. Terms

```
term        ::= term infixop term
            |   prefixop term
            |   head { arg }                            application by juxtaposition: f a b
            |   name '(' term { ',' term } ')'          standard notation: f(a, b) is f a b
            |   var '(' term { ',' term } ')'           F(a, b) is F a b
            |   var '\' term                            abstraction; the body extends as far right as possible
            |   '(' 'if' goal 'then' term 'else' term ')'    conditional term
head, arg   ::= constant | variable | number | string | list | '(' term ')' | var '\' term
            |   '{' goal '}'                            a goal in a DCG body
list        ::= '[' ']'
            |   '[' term { ',' term } [ '|' term ] ']'  [a, b | T]  =  a :: b :: T
```

Notes:

- `append (X :: L1) L2 (X :: L3)` applies `append` to three arguments.
- The standard notation of Prolog and Mercury is also accepted: when `(`
  follows a name or a variable *directly* (no space), the arguments are
  written in parentheses, separated by commas. `parent(ada, bob)` is
  `parent ada bob`. With a space, `f (a, b)` applies `f` to the one argument
  `(a, b)`. The two notations can be mixed.
- A call of a function (declared with `func` or `foreign`) inside a term is
  evaluated where it occurs: `print (square 3 + 1)`.
- `F X Y`, with `F` a variable, applies a predicate or function value.
- An abstraction is a *predicate* when its body is a goal (`x\ y\ y is x * 2`)
  and a *function* when its body is a term (`y\ node leaf y leaf`). Its type
  decides which.
- Arithmetic is evaluated by `is` and by comparisons:
  `+ - * / div mod ~ ^` (`^` concatenates strings).

---

## 5. Clauses, goals and processes

```
clause      ::= atom [ ':-' goal ] '.'                  predicate clause
            |   atom '=' term [ ':-' goal ] '.'         function clause (an equation)
            |   atom '-->' dcgbody '.'                  DCG rule
atom        ::= const { arg }  |  const '(' term { ',' term } ')'

dcgbody     ::= dcgbody ',' dcgbody  |  dcgbody ';' dcgbody
            |   '(' dcgbody '->' dcgbody ';' dcgbody ')'  |  'if' dcgbody 'then' dcgbody 'else' dcgbody
            |   'not' dcgbody
            |   list                                    terminals: [the, dog]; [] consumes nothing
            |   '{' goal '}'                            a goal, consuming nothing
            |   atom  |  var                            a non-terminal
```

**Function clauses.** A function is declared with `func` (its type does not
end in `o`; the last type is the result) and defined by equations:

```prolog
func fact  int -> int.
fact(N) = if (N =< 0) then 1 else N * fact(N - 1).

func oldest  list person -> person.
oldest(L) = P :- member(P, L), forall(member(Q, L), age(Q) =< age(P)).
```

The equation `f A1 ... An = R :- G` is the clause `f A1 ... An V :- G, V = R`
of a relation with one more argument: the result is computed after the body.
A call `f(X)` in a term is evaluated where it occurs (eagerly).

Two consequences:

- A function call in a clause *head* is evaluated before the body runs.
  When the result depends on variables the body binds, build it in the
  body: write `one(D, nu(F), A, R) :- one(..., Q), R = nu(abstract(gen(D), Q)).`
  rather than putting `nu(abstract(gen(D), Q))` in the head.
- Types are curried: `name -> proc -> (name -> proc)` is the same type as
  `name -> proc -> name -> proc`. A function that returns a function is
  declared and defined with all its arguments, and partial application gives
  the function value:

  ```prolog
  func abstract  name -> proc -> name -> proc.
  abstract(N, P, Y) = subst(P, N, Y).
  ...  F = abstract(N, P)  ...          -- F : name -> proc
  ```

**DCG rules.** `H --> B` is the clause `H S0 S :- B'`, where `B'` threads the
list from `S0` to `S` through `B`. A non-terminal is declared as a predicate
with two more arguments, and run with `phrase` (module `lists`):

```prolog
type sentence, noun_phrase, verb_phrase  list word -> list word -> o.
sentence --> noun_phrase, verb_phrase.
det --> [the] ; [a].
count(N) --> [W], { memb(W, [dog, cat]) }, count(M), { N is M + 1 }.

phrase(sentence, [the, dog, chases, a, cat])
```

Goals and processes are one category:

```
goal        ::= 'true'                                  success  —  the inactive process 0
            |   'fail'
            |   goal ',' goal  |  goal '&' goal          conjunction  —  sequencing: prefix, continuation
            |   goal ';' goal                            disjunction (backtracking)
            |   goal '|' goal                            parallel composition  P | Q
            |   goal '+' goal                            guarded choice  P + Q   (branches start with a guard)
            |   'not' goal                               negation as failure
            |   '(' goal '->' goal ';' goal ')'          if-then-else
            |   'if' goal 'then' goal 'else' goal
            |   'pi' var '\' goal                        ∀ generic: var is a new constant
            |   'sigma' var '\' goal                     ∃: var is a new logic variable
            |   'nu' var '\' goal                        restriction (νx)P: var is a new channel
            |   clauses '=>' goal                        hypothetical: assume the clauses while proving the goal
            |   'forall' arg arg                         every solution of the first satisfies the second
            |   'once' arg                               the first solution only
            |   term '=' term  |  term '\=' term         unification
            |   term 'is' term                           evaluation
            |   term ('<'|'>'|'=<'|'>=') term            comparison
            |   term '!' term                            output    x̄⟨v⟩
            |   term '?' term                            input     x(y)   (the term is a pattern)
            |   'tau'                                    silent step
            |   'spawn' arg                              start a process
            |   'bang' '(' term '?' term ',' goal ')'    replicated input  !x(y).P
            |   'stop'                                   end the current process
            |   atom                                     call a predicate, or run a process definition
            |   var { arg }                              call a predicate value
            |   '(' goal ')'

clauses     ::= dclause { ',' dclause }
dclause     ::= atom | atom ':-' goal | 'pi' var '\' dclause

guarded     ::= guard [ ',' goal ]
guard       ::= term '?' term  |  term '!' term  |  'tau'
```

In a choice `(G1) + (G2) + ...`, each branch is a `guarded` goal; write
branches with more than one goal in parentheses.

### Correspondence with the π-calculus

| π-calculus | Doxa |
|---|---|
| `0` | `true` |
| `x̄⟨y⟩.P` | `X ! Y, P` |
| `x(y).P` | `X ? Y, P` |
| `τ.P` | `tau, P` |
| `P \| Q` | `P \| Q` |
| `P + Q` | `(P) + (Q)` |
| `(νx) P` | `nu x\ P` |
| `[x = y] P` | `X = Y, P` |
| `!x(y).P` | `bang (X ? Y, P)` |
| `A(x̄)` (a process identifier) | `a X1 ... Xn` (a predicate whose clauses define the process) |

### Reduction

```
(X ! V, P) + M   |   (X ? Y, Q) + N    →    P  |  Q{V/Y}         communication (synchronous)
(tau, P) + M                           →    P
nu x\ P  |  Q    ≡    nu x\ (P | Q)          if x is not free in Q    (scope extrusion)
bang (X ? Y, P)  ≡  (X ? Y, (P | bang (X ? Y, P)))
```

Logical goals run as in λProlog: left to right, depth first, backtracking
on failure. Communication is a side effect and is not undone on
backtracking. A message must be a ground term. `spawn` starts an
independent process; `P | Q` runs both and waits for both.

---

## 6. Operator table

A lower number binds tighter. Application by juxtaposition binds tighter
than any operator.

`if C then G else H` is self-delimiting: it may stand anywhere a goal (or,
in parentheses, a term) may, also inside a conjunction (`a, if C then G else
H`); the `else` branch extends to the right as far as the context allows.
The agent keywords marked † are operators only inside agent blocks and their
headers, so the names stay free elsewhere.

| Priority | Type | Operators |
|---|---|---|
| 1200 | xfx | `:-` `-->` |
| 1195 | xfx | `::=` (kind declarations) |
| 1190 | xfx | `uses` † |
| 1180 | xfx | `receives` † |
| 1175 | xfx | `:` (agent header, `foreign`) |
| 1170 | xfy | `else`; `post` † (xfx) |
| 1160 | fx / xfx | `if`; `pre` †, `when` † |
| 1150 | xfy | `\|`, `then` (xfx) |
| 1100 | xfy | `;` |
| 1050 | xfy | `->` |
| 1000 | xfy | `,` `&` |
| 960 | xfy | `=>` |
| 900 | fy | `not` |
| 700 | xfx | `=` `\=` `<` `=<` `>=` `is` `!` `?` `promotes` † `demotes` †; `>` (xfy) |
| 650 | xfx | `by` † |
| 600 | xfy | `::` |
| 500 | yfx | `+` `-` `^` |
| 400 | yfx | `*` `/` `div` `mod` |
| 200 | fy | `~` `-` |

`+` is guarded choice when its operands are goals and addition when they are
arithmetic terms.

---

## 7. Agents

An agent is a knowledge base together with a process that serves messages
arriving on its inbox channel.

```
agentblock  ::= ('agent' | 'template') name ':' typeexpr
                    [ 'receives' typeexpr ]
                    [ 'uses' name { ',' name } ]
                '{' { agentitem '.' } '}'

agentitem   ::= 'believe' belief { ',' belief }
            |   'unknown' term { ',' term }
            |   'action' name [ 'pre' conds ] [ 'post' effects ]
            |   'desire' name [ 'when' formula ]
            |   'derived' name 'when' formula
            |   'intend' name [ 'by' list ]                   a commitment, with an optional plan
            |   name 'promotes' name [ 'by' real ]
            |   name 'demotes'  name [ 'by' real ]
            |   'prefer' name { '>' name }
            |   'on' term var var [ ':-' goal ]

belief      ::= term | 'not' term | 'unknown' term | term '=' real
conds       ::= cond { ',' cond }      cond ::= term | 'not' term | term '>=' real | term '=<' real
formula     ::= cond                                      a literal
            |   formula ',' formula  |  formula ';' formula  |  'not' formula  |  '(' formula ')'
            |   'some' var '\' formula                     some instance holds
            |   'check' term                               any test of the beliefs: list (belief P) -> o
effects     ::= eff { ',' eff }        eff  ::= term | 'not' term | term '=' real
```

The parts of a block:

| Part | Meaning |
|---|---|
| `name : T` | the agent's name and the type `T` of the propositions it reasons about (its ontology) |
| `receives M` | the type of the messages its inbox accepts |
| `uses t1, t2` | templates whose items it inherits (its own items replace items with the same name) |
| `believe` | beliefs ⟨p, certainty⟩, certainty in [−1, 1]: `p` is 1, `not p` is −1, `unknown p` is 0 |
| `action a pre C post E` | an action, its preconditions and its effects |
| `desire d when F` | a desire and the goal formula that satisfies it; `derived` desires are held only once adopted |
| `intend d [by [a1, ..., an]]` | the agent starts committed to the desire `d`, optionally with a plan |
| `d promotes v`, `d demotes v` | how satisfying `d` affects the value `v` |
| `prefer v1 > v2 > ...` | the agent's ordering of values (its audience) |
| `on Msg Self NewSelf :- G` | a message handler: on receiving `Msg`, run `G`, with `Self` the current knowledge and `NewSelf` the new one |

A block `agent a : T receives M { ... }` defines:

```
type a         agent T -> o.                  -- a K: the initial knowledge K
type a_handle  M -> agent T -> agent T -> o.  -- the handlers (on ...)
type a_start   channel M -> o.                -- a_start Inbox: start the agent process
a_start Inbox :- a K, serve_agent a_handle K Inbox.
```

`serve_agent` (module `agents`) spawns the process

```
loop K :- Inbox ? Msg, (if (a_handle Msg K K1) then loop K1 else loop K).
```

The knowledge `K` is a value of kind `agent T` (module `agents`):

```
agent(Name, Beliefs, Actions, Desires, Values, Preferences, Intentions)

belief(P, Certainty)                 action(Name, Pre, Post)     cond(P, Threshold)
effect(P, Certainty)                 desire(Name, Formula, active | derived)
vlink(Value, Desire, Degree)         intention(Desire, Plan)
```

Handlers may be written in either notation: `on (decide Reply) K K1 :- ...`
or `on(decide(Reply), K, K1) :- ...`.

### Desires and intentions

A desire's condition is a **goal formula** (kind `formula P` in module
`agents`): literals (`p`, `not p`, `p >= 0.5`), conjunction `,`,
disjunction `;`, negation `not`, existential `some X\ F` and arbitrary tests
`check G`. It is satisfied in three ways, as literals are: `true_in(W, F)`
(known to hold), `possible_in(W, F)` (can be assumed); negation is pushed to
the literals (`not p >= t` is `p =< -t`; De Morgan for `,` and `;`).

**Intentions** are the desires the agent is committed to: a stack of
`intention(Desire, Plan)` in the agent (Bratman; Rao & Georgeff). Module
`agents` provides the BDI cycle:

| Predicate | Meaning |
|---|---|
| `plan(K, F, Plan)` | means-end reasoning: a shortest sequence of actions (at most 6) whose preconditions are known when done, after which `F` is known |
| `options(K, Os)` | the active desires not achieved, not intended and reachable, best first by the rank of the values they promote |
| `deliberate(K, K1)` | an agent without intentions commits to its best option |
| `execute(K, K1, E)` | one step of the current intention: `acted(A)`, `succeeded(D)` (goal achieved, intention dropped), `failed(D)` (no plan reaches it, dropped), or `idle`; a plan that no longer works is replanned |
| `pursue(K, K1, Es)` | deliberate and execute until idle |
| `intend(D, Plan, K, K1)`, `drop(D, K, K1)`, `achieved(K, D)`, `intentions(K, Is)` | manage commitments |

The commitment is single-minded: an intention is kept until its goal is
achieved or no plan reaches it. Example: `doxac/examples/bdi.doxa`.

A template (`template t : T { ... }`) is a block that defines nothing by
itself; agents that use it inherit its items (including intentions), its
handlers and its `receives` type.

The kinds of the knowledge base and the relations over it are in the library
module `agents`, which a module with agent blocks accumulates implicitly:

| Relations | Meaning |
|---|---|
| `agent_name` `world` `actions` `desires` `values` `audience` `intentions` | the parts of an agent |
| `cert(W, P, C)` | the certainty of `p` (0 when there is no opinion) |
| `sat_s(W, Cs)`, `sat_a(W, Cs)` | a list of conditions is known / can be assumed (Atkinson, Def. 6) |
| `true_in(W, F)`, `possible_in(W, F)` | a goal formula is known / can be assumed |
| `after(W, A, Wa)` | the beliefs after the action `A` |
| `realises(W, A, Cs)`, `brings_about(W, A, F)` | the action makes the conditions / the formula hold |
| `perform(A, K, K1)`, `adopt(D, K, K1)` | believe an action's effects; adopt a derived desire |
| `plan` `options` `deliberate` `execute` `pursue` `intend` `drop` `achieved` | the BDI cycle (above) |

### Agents in a model of intuitionistic hybrid logic: communication

Besides the processes of §5, where agents exchange messages on channels,
the module `ihl` describes several agents in one model of intuitionistic
hybrid logic (Braüner & de Paiva; the chapter's model, p. 82), and
communication as a step from one state of knowledge to the next. These are
terms built by a program, not blocks:

```
kstate      ::= 'mkstate' name worlds same edges eqs val      -- a state shared by all agents
iedge       ::= 'iedge' world agent action world              -- Ag, by Act, goes from D to E
ieq         ::= 'ieq' agent world world                       -- Ag cannot tell D from E
ihf         ::= ... | 'ibox_act' agent action ihf | 'idia_act' agent action ihf    -- [Ag:Act], <Ag:Act>
                    | 'ibox_ag' agent ihf | 'idia_ag' agent ihf                    -- [Ag], <Ag>
                    | 'iknow' agent ihf | 'iep_dia' agent ihf                      -- K_Ag, its dual
comm_step   ::= 'comm_step' name agent agent prop             -- (Next, Sender, Receiver, Prop)
```

| Formula | Holds at the state s and the world d when |
|---|---|
| `ibox_act Ag Act F` | F holds at (t, e) for every t ≥ s and every edge `iedge d Ag Act e` at t |
| `idia_act Ag Act F` | F holds at (s, e) for some edge `iedge d Ag Act e` at s |
| `iknow Ag F` | F holds at (t, e) for every t ≥ s and every e that `Ag` cannot tell from d at t |
| `iep_dia Ag F` | F holds at (s, e) for some e that `Ag` cannot tell from d at s |

"Cannot tell from" is the `ieq` pairs of the agent together with the
identification of worlds, closed to an equivalence.

**No agent enters another agent's world.** All agents share the worlds of a
state. An agent follows only the edges labelled with its own name, and knows
only what holds in every world it cannot tell apart. `@a(F)` (`iat`) reaches
any world but carries no agent: it is the observer's question.

**Communication** is built by
`comm_ihl_model InitS Worlds Edges Val Obs Steps Noms M`:

- `Obs` gives each agent the propositions it observes at the start;
- at each state an agent cannot tell D from E exactly when they agree on
  every proposition it observes;
- each `comm_step Next Sender Receiver Prop` makes a later state in which
  `Prop` joins what `Receiver` observes.

What an agent cannot tell apart only shrinks, so what it knows only grows,
and `ihl_problems` checks the result is a model. The receiver does not gain
the sender's worlds, which both already share; it loses uncertainty between
them. The sender is not checked, only a proposition passes, and channel
messages are not turned into steps: a program that wants both layers (a
message on a channel and the step in the model) writes both. Changes of
belief and intention belong to the agent (`set_belief`, `drop`, `intend`;
inside an agent block `intend` is a keyword, so call the library predicate
through a wrapper defined outside the block).

Example: `case_study/conference.doxa`. Trollope, who believes malice, is given
Livingston's inbox (name passing) and argues with Livingston directly;
Livingston, with no view, adopts it and changes its intention. In the model,
after `comm_step "conference" "trollope" "livingston" "malice"`,
`iknow "livingston" (iprop "malice")` changes from false to true.

---

## 8. Example

This program is `doxac/tests/court.doxa`:

```prolog
module court.
accumulate lists.

kind fact ::= pursuit | possession | ownership | plaintiff | defendant.

kind command ::= decide (channel string)        -- decide the case, reply with the finding
               | ask fact (channel real)        -- how certain is the agent of a fact?
               | act (channel event).           -- one step of the agent's intentions

agent tompkins : fact receives command {
    believe pursuit, not possession.
    unknown ownership.
    action find_for_defendant post defendant, not plaintiff.
    action find_for_plaintiff pre ownership post plaintiff, not defendant.
    desire clear_law when not ownership, defendant.
    desire settled when plaintiff ; defendant.
    clear_law promotes less_litigation.
    prefer less_litigation.
    intend settled.

    on(decide(Reply), K, K1) :-
        perform("find_for_defendant", K, K1),
        Reply ! "find_for_defendant".
    on(ask(P, Reply), K, K) :- world(K, W), cert(W, P, C), Reply ! C.
    on(act(Reply), K, K1) :- deliberate(K, K0), execute(K0, K1, E), Reply ! E.
}

type main o.
main :-
    tompkins(K), print(K), nl,
    nu inbox\ nu reply\ nu r2\ nu r3\ (
        tompkins_start(inbox),
        inbox ! decide(reply), reply ? Decision, print(Decision), nl,
        inbox ! ask(defendant, r2), r2 ? C, print(C), nl,
        inbox ! act(r3), r3 ? E, print(E), nl
    ).
```

It prints the agent's knowledge base, then `find_for_defendant`, then `1.0`
(after the decision the agent believes `defendant`), then
`succeeded "settled"`: the agent's intention `settled` (plaintiff *or*
defendant) has been achieved. Larger programs: `atkinson/diet.doxa`,
`atkinson/pierson.doxa` (four judges as agent processes), `atkinson/trains.doxa`,
`doxac/examples/bdi.doxa` (desires, intentions, planning and replanning),
`doxac/examples/clauses.doxa` and `doxac/examples/fibonacci.doxa`.

---

## 9. What Doxa adds to λProlog and to the π-calculus

| | Added by Doxa |
|---|---|
| To λProlog | the process goals `!` `?` `nu` `\|` `+` `spawn` `bang` `tau` `stop`; typed channels; agent blocks with goal formulas and intentions (BDI); `not`, if-then-else, `forall`, `once`; functions by equations (`func`); the standard notation `f(a, b)`; DCG rules; kinds with constructors (`::=`); `foreign` primitives |
| To the π-calculus | typed values and pattern-matching input; logic variables and backtracking within a process; predicates as process definitions; agents |
| Not included | higher-order unification (abstractions are functions that can be applied but not matched); the cut (`!` is output; use `once` or if-then-else) |
