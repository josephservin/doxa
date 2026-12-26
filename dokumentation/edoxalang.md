---
title: "The Edoxa Language — Manual"
date: "2026-12-18"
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
  - \usepackage[Latin,Greek]{ucharclasses}
  - \newfontfamily\greekfont{DejaVu Serif}
  - \setTransitionTo{Greek}{\greekfont}
  - \setTransitionFrom{Greek}{\normalfont}
  - \setTransitionTo{GreekExtended}{\greekfont}
  - \setTransitionFrom{GreekExtended}{\normalfont}
  - \makeatother
---

Edoxa is a logic programming language for agents. It combines

- the logic of λProlog (Miller & Nadathur, *Programming with Higher-Order
  Logic*): kinds and types, clauses, abstractions `x\ t`, `pi`, `sigma`, `=>`;
- the processes of the π-calculus: channels, sending `C ! V`, receiving
  `C ? X`, parallel composition `P | Q`, choice `P + Q`, restriction
  `nu c\ P`;
- agent blocks, for agents in the style of Atkinson's theory of practical
  reasoning (beliefs, actions, desires, values, preferences).

Edoxa programs are compiled to native code by `edoxac`, a compiler built with LLVM.
The complete grammar is in [edoxagrammar.md](../edoxagrammar.md).

## The name *Edoxa*

- **Resolves the *Doxa* vs. *Episteme* tension:** Calling the language *Doxa* created a small ambiguity between the language itself and the fallible belief/neural component (doxastic, δόξα). *Edoxa* fuses *Episteme* + *Doxa*—a language built to unite formal proof and fallible belief.
- **Classical legal etymology:** In Ancient Greek, ἔδοξα (*edoxa*)—the aorist of δοκέω, alongside ἔδοξε in the classical Athenian legislative formula ἔδοξε τῇ βουλῇ καὶ τῷ δήμῳ ("it was resolved/enacted by the Council and the People")—is literally the verb of legislative enactment and judicial resolution.
- **Distinctiveness:** *Doxa* collides heavily in search with the Swiss watch brand and general philosophy; *Edoxa* is far more distinctive for papers, repositories, and citations.

## Contents

1. [Types and propositions: the meaning of `-> o`](#1-types-and-propositions-the-meaning-of---o)
2. [Processes and communication: the use of the π-calculus](#2-processes-and-communication-the-use-of-the-π-calculus)
3. [Abstractions: the meaning of `\`](#3-abstractions-the-meaning-of-)
4. [Modules: the meaning of `accumulate`](#4-modules-the-meaning-of-accumulate)
5. [Kinds and their constructors: the meaning of `|` in `::=`](#5-kinds-and-their-constructors-the-meaning-of--in-)
6. [BDI logic: the module `karo`](#6-bdi-logic-the-module-karo)
7. [Intentions as plans: the module `bratman`](#7-intentions-as-plans-the-module-bratman)
8. [Norms: the module `kelsen`](#8-norms-the-module-kelsen)
9. [Nominals and time: the module `hybrid`](#9-nominals-and-time-the-module-hybrid)
10. [Intention as persistent goal: the module `cl`](#10-intention-as-persistent-goal-the-module-cl)
11. [Intuitionistic hybrid logic: the module `ihl`](#11-intuitionistic-hybrid-logic-the-module-ihl)
12. [Processes in practice: the module `processes`](#12-processes-in-practice-the-module-processes)
13. [Programs that talk to each other: the modules `net` and `http`](#13-programs-that-talk-to-each-other-the-modules-net-and-http)
14. [Maps, arrays, JSON, dates and CSV](#14-maps-arrays-json-dates-and-csv)
15. [Finding errors: the debugger](#15-finding-errors-the-debugger)
16. [Doxastic logic and belief revision: the module `doxalogos`](#16-doxastic-logic-and-belief-revision-the-module-doxalogos)
17. [Metaprogramming: rules as data, checks and macros](#17-metaprogramming-rules-as-data-checks-and-macros)

Appendix

- [A. A suggested alternative syntax](#appendix-a-a-suggested-alternative-syntax)
- [B. Semantic similarity between concepts (Wu-Palmer)](#appendix-b-semantic-similarity-between-concepts-wu-palmer)
- [C. Edoxa compared with OCaml](#appendix-c-edoxa-compared-with-ocaml)
- [D. Multi-agent stack, ecosystem, and comparison with existing systems](#appendix-d-multi-agent-stack-ecosystem-and-comparison-with-existing-systems)

Ideas still under consideration are kept in [dizzyideas.md](dizzyideas.md).

---

## 1. Types and propositions: the meaning of `-> o`

### The type `o`

`o` is the type of **propositions**: statements that can be true or false.
The name comes from λProlog, which takes it from Church's simple theory of
types, where `o` is the type of truth values.

A type `A -> B -> o` reads: "give me an `A` and a `B`, and I give you a
proposition". That is exactly a **predicate**:

```prolog
type parent  person -> person -> o.
```

`parent` takes two persons; `parent(ada, bob)` is a proposition, which the
program's clauses make true or false:

```prolog
parent(ada, bob).                       -- a fact: this proposition is true
grandparent(G, C) :-                    -- a rule
    parent(G, P),
    parent(P, C).
```

### The last type decides what a name is

| Declaration | Result type | The name is |
|---|---|---|
| `type parent  person -> person -> o.` | `o` | a **predicate**, defined by clauses |
| `type main  o.` | `o` (no arguments) | a **proposition**: a predicate with zero arguments |
| `type node  tree A -> A -> tree A -> tree A.` | a kind (`tree A`) | a **constructor**: data |
| `func age  person -> int.` | `int` | a **function**, defined by equations |

So the same information can be given as a relation or as a function:

```prolog
type age  person -> int -> o.           -- the relation "person has age"
age(ada, 36).

func age  person -> int.                -- the function "the age of person"
age(ada) = 36.
```

The first is used as a goal (`age(ada, A)`), the second as a value
(`X is age(ada) + 1`).

### Reading the arrows

All arrows but the last separate the **arguments**; the type after the last
arrow is the **result**: `o` for predicates, a kind for constructors, a
value type for functions.

```prolog
type route  city -> city -> list city -> int -> o.
--           ^from   ^to     ^path        ^km    ^ a predicate
```

### Predicates as arguments

`o` can also appear inside a type, for a predicate passed as an argument:

```prolog
type count  (person -> o) -> int -> o.
count(P, N) :- solutions(X\ P(X), Xs), length(Xs, N).
```

The first argument, `(person -> o)`, is a predicate on persons, such as
`male` or `female`, so `count(male, N)` is well typed. The parentheses
matter: without them, `person -> o -> int -> o` would be a predicate of
three arguments.

---

## 2. Processes and communication: the use of the π-calculus

The π-calculus is how agents in Edoxa **act and interact**. The logic part of Edoxa
(λProlog) is how each agent *reasons*; the π-calculus part makes agents
independent processes that communicate over channels: agents as concurrent
processes interacting through dynamic, name-passing channels.

### What it provides

| Need | π-calculus construct | In Edoxa |
|---|---|---|
| **Autonomy**: each agent has its own state and control | a process | An agent block generates `a_start(Inbox)`, which spawns the agent as a process holding its own knowledge `K`. |
| **Interaction** | channels, `C ! V`, `C ? X` | Agents exchange messages synchronously over typed channels (`channel command`). A message of the wrong type is a compile-time error. |
| **Replies and changing topology** (mobility) | name passing, `nu` | A request carries a new reply channel: `nu r\ (Server ! get(r), r ? F)`. An agent can give another agent its address. |
| **Shared state without global variables** | a server process | A process owns the state and answers requests. |
| **Concurrency** | `P \| Q`, `spawn` | Several agents or tasks run side by side. |
| **Alternatives and timeouts** | `+`, `tau`, `after N` | Wait for whichever message comes first, take a default step, or give up after N milliseconds. |
| **Services** | `bang` | A server that handles every request on a channel. |

### The constructs

| π-calculus | Edoxa | Meaning |
|---|---|---|
| `x̄⟨v⟩.P` | `X ! V, P` | send `V` on `X`, then continue with `P` |
| `x(y).P` | `X ? Y, P` | receive a value on `X` into `Y`, then continue |
| `(νx) P` | `nu x\ P` | `x` is a new channel in `P` |
| `P \| Q` | `P \| Q` | run `P` and `Q` in parallel, and wait for both |
| `P + Q` | `(P) + (Q)` | guarded choice: the first branch whose guard can fire |
| `τ.P` | `tau, P` | a silent step |
| — | `after N, P` | wait N milliseconds, then continue with `P` |
| `!x(y).P` | `bang (X ? Y, P)` | replicated input: a server |
| — | `spawn G` | start `G` as an independent process |
| `0` | `true`, `stop` | the inactive process; `stop` ends the current process |

A process is a goal, so the constructs combine freely with logic: a guard
can be a logical test, and a logical query can run inside a process.

### Parallel composition

Parallel composition, `P | Q`, runs two processes at the same time, side by
side. It is one of the basic operations of the π-calculus: it is how
independent agents or tasks coexist and talk to each other.

In the π-calculus, `P | Q` is a system made of `P` and `Q`. Each runs on its
own, and they can communicate when one sends and the other receives on the
same channel:

```
x̄⟨v⟩.P  |  x(y).Q   →   P | Q{v/y}
```

The sender passes `v` over the channel `x`; the receiver gets it as `y`;
both continue.

In Edoxa, `P | Q` is a goal: it starts `P` and `Q` as two processes, and the goal
succeeds once both have finished. From `edoxac/tests/procs.edoxa`:

```prolog
producer(C, 0) :- C ! 0.
producer(C, N) :- N > 0, C ! N, M is N - 1, producer(C, M).

consumer(C, Acc) :- C ? X, (X = 0 -> printf("sum %d\n", [i(Acc)]) ; A is Acc + X, consumer(C, A)).

main :- nu c\ (producer(c, 5) | consumer(c, 0)).     -- prints "sum 15"
```

The producer sends 5, 4, 3, 2, 1, 0 on the channel `c`; the consumer adds
them up. Each send waits for the matching receive, so the two take turns.

**`|` cannot be replaced by "and".** With a comma,
`producer(c, 5), consumer(c, 0)` runs the producer first. Its first send,
`c ! 5`, waits for a receiver that can never start, because the consumer
only begins once the producer has finished. Edoxa stops with:

```
Edoxa runtime error: deadlock: every process is blocked
```

So `,` means "first this, then that", and `|` means "both at the same time".

| Construct | Meaning |
|---|---|
| `P \| Q` | run both and **wait for both** to finish |
| `spawn(P)` | start `P` and **continue at once**, without waiting (agents start this way: `a_start(Inbox)` spawns the agent's process) |
| `bang(C ? X, P)` | a server: for every message on `C`, run a copy of `P` |
| `nu c\ (P \| Q)` | a private channel `c` shared only by `P` and `Q` |

Each process has its own stack, and by default only one runs at a time; control
passes when a process waits for a message, finishes, or has computed for a few
milliseconds while another one is ready. `P | Q` is therefore
concurrency (interleaved, taking turns), and runs are deterministic and
repeatable. Two options of the compiled program change this:

- `--quantum 10000` interrupts a process after 10000 steps instead of 1,000,000
  (runs remain repeatable), and `--quantum 0` never does;
- `--workers 8` runs up to 8 processes at the same time, on several processor
  cores. The order of messages may then differ between runs.

### A shared state as a process

In `atkinson/pierson.edoxa`, a framework server holds the shared argumentation
framework. Judges post arguments to it and ask it for snapshots:

```prolog
framework_server(C, F) :-
    C ? R,
    ( R = post_req(X, By) -> framework_server(C, post(X, By, F))
    ; R = get(Reply) -> Reply ! F, framework_server(C, F) ).

func snapshot  channel fw_request -> list (entry fact).
snapshot(FW) = F :- nu r\ (FW ! get(r), r ? F).
```

The state `F` is never a global variable: it is the argument of the server's
recursive loop, and each request yields a new state.

### Where the examples use it

- **`atkinson/pierson.edoxa`**: each of the four judges is an agent process
  serving its inbox. The court coordinates them by broadcasting `propose`,
  `challenge` and `decide` messages and collecting the replies. The framework
  server above holds the shared framework. [Example 3](#example-3-a-message-to-a-judge-and-its-reply-pierson-v-post-level-1)
  follows one judge through a level, message by message.
- **`atkinson/trains.edoxa`**: each train is a process that receives the current
  state, reasons about it (AS2 arguments) and sends back its action. The
  environment process combines the two actions into the next state.
- **`edoxac/examples/bdi.edoxa`** and **`edoxac/tests/court.edoxa`**: the agent runs as a
  process. Messages ask it to take a step of its intentions, change its
  beliefs (someone closes a door) or report its status. In `bdi.edoxa`, a message
  that changes the robot's beliefs in the middle of a plan makes it replan.

### How it behaves

- **Synchronous communication.** A send waits until a receiver takes the
  message, as in the π-calculus. Channels with a buffer are the exception
  (chapter 12).
- **Deterministic runs.** Unless the program is started with `--workers`, only
  one process runs at a time, and control passes when it blocks. Runs are
  repeatable, except where they depend on the clock or the network.
- **Failures stay local.** A process that fails ends alone. Chapter 12 shows how
  another process learns of it.
- **Logic inside each process.** A process backtracks and searches as
  ordinary λProlog does. Communication is a side effect: it is not undone on
  backtracking.
- **Messages are values.** A message must be a ground term, with no unbound
  variables.

Without the π-calculus, Edoxa would be a logic language that can *describe*
agents; with it, Edoxa *runs* them as a system of communicating agents.

### λProlog and the π-calculus

λProlog itself has no process constructs. In chapter 11 of *Programming
with Higher-Order Logic*, Miller and Nadathur *encode* the π-calculus in
λProlog: processes are data (terms of a type `proc`) and their behaviour is
a relation defined by clauses, so λProlog reasons *about* processes without
running them (`edoxac/examples/miller.edoxa` reproduces this). In Edoxa the process
constructs are part of the language and *execute*.

Two names differ from their use elsewhere: `pi` is λProlog's universal
quantifier (`pi x\ G`), not the π-calculus (restriction in Edoxa is `nu`); and
`!` is output, not Prolog's cut (Edoxa has no cut: use `once` or if-then-else).

---

## 3. Abstractions: the meaning of `\`

### `X\ body` is λX. body

The backslash is λProlog's **abstraction** symbol, its ASCII form of λ
(Miller & Nadathur, *Programming with Higher-Order Logic*). `X\ body` is an
anonymous predicate or function whose parameter is `X`: the `\` binds the
variable on its left over the body on its right. The body extends as far to
the right as possible; put the abstraction in parentheses to end it earlier.

- When the body is a **goal**, the abstraction is a **predicate**:
  `X\ X > 1` is "is greater than 1".
- When the body is a **term**, it is a **function**: `X\ X + 1` is "add 1".

The type expected where the abstraction appears decides which.

### Predicates as arguments

Abstractions are mostly used as arguments of higher-order predicates:

```prolog
filter(X\ X > 1, [1, 2, 3], L)            -- L = [2, 3]
solutions(C\ parent(bob, C), Cs)          -- Cs = the children of bob
map(X\ Y\ Y is X * X, [1, 2, 3], Sq)      -- Sq = [1, 4, 9]
```

Several parameters are written as a chain: `X\ A\ B\ B is A + X` is a
predicate of three arguments, as `foldl` expects:

```prolog
sum(L, S) :- foldl(X\ A\ B\ B is A + X, L, 0, S).
```

### Functions as values

```prolog
Inc = (X\ X + 1),
print(Inc(41))                            -- 42
```

### Reading a larger example

In the library module `agents`, `options` collects the desires an agent
could pursue:

```prolog
findall(O\ sigma D\ sigma F\ sigma P\
    (member(desire(D, F, active), Ds), not(achieved(K, D)), not(intends(K, D)),
     plan(K, F, P), O = pr(pr(0 - worth(K, D), D), P)),
    Scored)
```

| Part | Meaning |
|---|---|
| `O\ ...` | a predicate of one argument `O`: "the `O` such that ..." |
| `sigma D\ ...` | there exists a `D` such that ... |
| `sigma F\ sigma P\` | there exist `F` and `P` |
| `( ... )` | the condition |

So the first argument of `findall` is the predicate "`O` is a pair (score,
desire) with its plan, for some active desire `D` with goal `F` and plan `P`
that is not achieved and not already intended". `findall(Pred, L)` calls
`Pred` with a new variable, collects every value `O` takes, and returns them
in `L`. The `sigma`s make `D`, `F` and `P` local to each solution, instead
of variables shared by the whole clause.

### The same `\` in other constructs

The binders of Edoxa's quantifiers and of restriction are abstractions too:

| Construct | Meaning |
|---|---|
| `pi x\ G` | for a new constant `x`, `G` holds (universal) |
| `sigma X\ G` | for some `X`, `G` holds (existential) |
| `nu c\ P` | `c` is a new channel in the process `P` (π-calculus restriction) |
| `some R\ at(R)` | in a desire's formula: some instance holds |

### Local variables

Functions can also be *matched*. In `(abs x\ (app (F x) k)) = (abs y\ (app (app
y y) k))` unification finds `F = x\ app x x` (higher-order patterns; see the
language reference, §5).

A variable that occurs only inside predicate abstractions is local to each
abstraction, as if introduced by `sigma`; a variable that also occurs
outside every abstraction is shared with the clause:

```prolog
filter(X\ (member(Y, [1, 2]), X > Y), [1, 2, 3], A),      -- A = [2, 3]
filter(X\ (member(Y, [2, 3]), X > Y), [1, 2, 3, 4], B),   -- B = [3, 4]: a different Y
Z = 10, filter(X\ X < Z, [5, 15], C)                      -- C = [5]: Z is the clause's Z
```

Writing `sigma Y\` explicitly makes a local variable visible to the reader;
the library does so in `options` above.

### When higher-order logic makes a difference

To calculate, repeat, read files or print, Edoxa is much like other languages. Giving a
predicate to `map` is no great difference either, since most languages can pass functions.
The difference shows in three situations. This program has one of each:

```prolog
module small_language.
accumulate lists.

kind ty  ::= num_t | arrow ty ty.
kind exp ::= lit int | add exp exp | app exp exp | lam (exp -> exp).

type eval  exp -> exp -> o.
eval (lit N) (lit N).
eval (lam B) (lam B).
eval (add A B) (lit N) :- eval A (lit I), eval B (lit J), N is I + J.
eval (app F A) V :- eval F (lam B), eval A W, eval (B W) V.

type type_of  exp -> ty -> o.
type_of (lit _) num_t.
type_of (add A B) num_t :- type_of A num_t, type_of B num_t.
type_of (app F A) T :- type_of F (arrow S T), type_of A S.
type_of (lam B) (arrow S T) :- pi x\ (type_of x S => type_of (B x) T).

main :-
    findall (P\ sigma A\ sigma B\ (append A B [1, 2], P = pr A B)) Ps, print Ps, nl,
    eval (app (lam (x\ add x x)) (lit 21)) V, print V, nl,
    type_of (lam (x\ lam (y\ add x (app y x)))) T, print T, nl.
```

It prints:

```
[pr [] [1, 2], pr [1] [2], pr [1, 2] []]
lit 42
arrow num_t (arrow (arrow num_t num_t) num_t)
```

**1. A relation is run backwards.** `append` joins two lists. Asked with the result known, it
finds each way to split it. This much is true of all logic programming, Prolog too.

**2. The data has variables of its own**, as formulas, programs, laws and contracts have ("for every
X ..."). In most languages one writes code that renames variables and puts values in their
place without mixing them up. Here the function `x + x` of the small language is
`lam (x\ add x x)`: its variable is a variable of Edoxa. In the last clause of `eval`, `B W` *is* the
substitution.

**3. Something is shown under an assumption.** The last clause of `type_of` reads: a function has the
type `arrow S T` if, for a new `x`, supposing that `x` has the type `S`, its body has the type `T`.
`pi x\` makes the new `x`, and `=>` adds the assumption, which is gone afterwards. The clause takes the place of
the table of variables that a type checker otherwise carries along.

As a rule of thumb: if the data are numbers, texts and lists, programs look like those of other languages. If the data
are rules, formulas or programs, the difference is large. Norms (chapter 8), the beliefs of agents
(chapters 6 and 16) and programs about programs (chapter 17) are of this kind.

---

## 4. Modules: the meaning of `accumulate`

```prolog
module bdi.
accumulate lists.
```

`accumulate lists.` makes the module `lists` (the file `edoxac/lib/lists.edoxa`) part
of the program: its predicates (`member`, `append`, `length`, `map`,
`filter`, `foldl`, `all`, `sum`, `phrase`, ...) can be used as if they were
defined in the current file. Without the line, a call such as
`member(X, L)` is reported as `undefined predicate member/2`.

How it works:

- **The name** comes from λProlog, where `accumulate m.` adds the
  declarations and clauses of module `m` to the current one. Edoxa also accepts
  `import` as a synonym.
- **Where the file is found:** `lists.edoxa` is searched for, in order, in the
  directory of the current file, in the directories given with `-I`, and in
  the standard library `edoxac/lib/`. The file must start with `module lists.`
- **What becomes visible:** all the module's kinds, constants, predicates
  and functions.
- **It is transitive:** accumulating a module also gives what *it*
  accumulates. The Atkinson programs write only `accumulate atkinson.`, and
  still see `lists` and `agents`, because `atkinson.edoxa` accumulates both.
- **Several at once:** `accumulate agents, lists.`

Modules a program gets without writing `accumulate`:

| Module | Accumulated |
|---|---|
| `builtin` | always: arithmetic, strings, `print`, `printf`, `solutions`, `findall`, channels, `spawn` |
| `agents` | automatically, in every module that contains an agent block (beliefs, desires, intentions, `deliberate`, `execute`, ...) |
| `lists` | only when written: `accumulate lists.` (or by accumulating a module that does) |
| `karo` | only when written: `accumulate karo.` (the KARO logic of agents, chapter 6; it accumulates `agents` and `lists`) |
| `bratman` | automatically in a module with `method` items in an agent block; otherwise `accumulate bratman.` (Bratman's theory of intention, chapter 7; it accumulates `agents` and `lists`) |
| `kelsen` | automatically in a module with a `system` block or norms in an agent block; otherwise `accumulate kelsen.` (norms and deontic operators, chapter 8; it accumulates `agents` and `lists`) |
| `hybrid` | automatically in a module with `moment` items; otherwise `accumulate hybrid.` (nominals, @ and time, chapter 9; it accumulates `karo`) |
| `cl` | only when written: `accumulate cl.` (Cohen and Levesque's intention, chapter 10; it accumulates `bratman`) |
| `ihl` | automatically in a module with a `model` block; otherwise `accumulate ihl.` (intuitionistic hybrid logic, chapter 11; it accumulates `lists`) |
| `conversation` | only when written: `accumulate conversation.` (a model of what agents know, from the messages they received; chapter 11; it accumulates `agents`, `ihl` and `lists`) |
| `meta` | only when written (the rules of a program as data; reference §14.8, `examples/metaprogramming.edoxa`) |
| `samples` | only when written (values of any kind for tests; reference §14.10) |
| `proofs`, `why` | only when written (why a goal holds or fails, and an agent that answers *why?*; reference §14.7) |
| `processes` | only when written: `accumulate processes.` (watching and cancelling processes, time limits, buffered channels; chapter 12) |
| `net` | only when written: `accumulate net.` (TCP connections; chapter 13) |
| `maps`, `arrays`, `json`, `dates` | only when written (chapter 14) |

The same mechanism works for one's own modules: if `family.edoxa` starts with
`module family.`, another file in the same directory can write
`accumulate family.` and use its predicates.

---

## 5. Kinds and their constructors: the meaning of `|` in `::=`

A **kind** is a type of data; its **constructors** are the ways to build a
value of it. A kind and its constructors are declared together in BNF
style, with `|` separating the alternatives. In `edoxac/examples/bdi.edoxa`:

```prolog
kind room ::= office | kitchen.
kind fact ::= at room | door_open | coffee_made | holding_coffee | served
            | dirty room | lights_on.
```

Read `|` as "or": a `fact` is either `at` a room, or `door_open`, or
`coffee_made`, or `holding_coffee`, or `served`, or `dirty` of a room, or
`lights_on`. A declaration may continue over several lines; the `.` ends it.

Each alternative is a constructor followed by the types of its arguments:

| Alternative | Constructor | Example value |
|---|---|---|
| `at room` | `at`, with one argument of type `room` | `at(kitchen)` |
| `door_open` | `door_open`, no arguments | `door_open` |
| `dirty room` | `dirty`, with one argument of type `room` | `dirty(kitchen)` |

The compiler expands the declaration into λProlog's two-step form, which
can also be written directly:

```prolog
kind fact  type.
type at  room -> fact.
type door_open, coffee_made, holding_coffee, served, lights_on  fact.
type dirty  room -> fact.
```

A kind can have parameters, and an optional annotation of its kind (checked
by the compiler):

```prolog
kind tree A ::= leaf | node (tree A) A (tree A).
kind tree A : type -> type ::= leaf | node (tree A) A (tree A).    -- the same
```

Every constant must be declared: a misspelled `door_opne` is a compile-time
error (`undefined symbol door_opne/0`), not a new value.

### The three uses of `|`

| Where | Meaning | Example |
|---|---|---|
| in a `kind ... ::=` declaration | separates alternatives | `kind room ::= office \| kitchen.` |
| in a goal | parallel composition (chapter 2) | `producer(c, 5) \| consumer(c, 0)` |
| inside a list | the rest of the list | `[H \| T]` |

The context always decides which one is meant, so they never clash.

### Your own structures and functions

`kind` declares a structure, `func` a function and `type ... -> o` a predicate:

```prolog
module shapes.

kind point ::= point real real.
kind shape ::= circle point real | rect point point.

func area  shape -> real.
area (circle _ R) = 3.14159 * R * R.
area (rect (point X1 Y1) (point X2 Y2)) = abs (X2 - X1) * abs (Y2 - Y1).

func move  point -> real -> real -> point.
move (point X Y) Dx Dy = point (X + Dx) (Y + Dy).

type big  shape -> o.
big S :- area S > 10.0.

main :-
    S = rect (point 0.0 0.0) (point 3.0 4.0),
    print (area S), nl,                              -- 12.0
    print (move (point 1.0 2.0) 0.5 0.5), nl,        -- point 1.5 2.5
    ( big S -> print "big" ; print "small" ), nl.    -- big
```

- A structure is a kind with one constructor. `point 1.0 2.0` makes a value, and
  the pattern `point X Y` reads its fields.
- A kind with several constructors, such as `shape`, is what C writes as a `union`
  with a tag. A function has an equation for each of them.
- A value never changes: `move` gives a new point.

### Structures and functions of C and C++

Code that exists in C or C++ is called through an `extern` block. With this file,
`vec.h`, beside the module:

```c
#include <math.h>
typedef struct { double x, y; } vec;
static inline vec vec_add(vec a, vec b) { vec r = {a.x + b.x, a.y + b.y}; return r; }
static inline double vec_len(vec a) { return sqrt(a.x * a.x + a.y * a.y); }
```

the module declares what it uses of it:

```prolog
module usevec.

extern c "vec.h" {
    kind vec = "vec".
    func vec      real -> real -> vec  = "vec{$1, $2}".    -- makes the structure
    func vec_x    vec -> real          = "$1.x".           -- reads a field
    func vec_add  vec -> vec -> vec.                       -- the same name as in C
    func vec_len  vec -> real.
}

main :-
    V = vec_add (vec 1.0 2.0) (vec 2.0 2.0),
    print (vec_x V), nl,                             -- 3.0
    print (vec_len V), nl.                           -- 5.0
```

The text after `=` is C code, in which `$1`, `$2`, ... stand for the arguments.
`edoxac usevec.edoxa` needs no options. If the functions are in a file of their own,
the block names it: `extern c "vec.h" source "vec.c" { ... }`; a library is
`link "name"`. For classes of C++, write `extern cpp`.

Which of the two to use:

| | A kind of Edoxa | A structure of C |
|---|---|---|
| Its fields are read by | patterns | functions that you declare |
| `print` and `=` | go by its contents | it is equal only to itself |
| Good for | the data and rules of the program | existing libraries, long computations with numbers |

The reference (§4, *C and C++: extern blocks*) has the rest: pointers that are freed by
themselves, callbacks, exceptions, and C code that works with lists and other
terms.

---

## 6. BDI logic: the module `karo`

The module `karo` ([edoxac/lib/karo.edoxa](../edoxac/lib/karo.edoxa)) implements the KARO
logic of rational agents, as presented by Meyer, Broersen & Herzig, "BDI
Logics" (2012), section 3. KARO is a dynamic logic: besides belief, desire
and the effects of actions, it has operators for what an agent is **able**
to do, what it has the **opportunity** to do, what it **can** achieve, its
**goals**, its **intentions** and its **commitments**. Actions, including
the mental actions *commit*, *uncommit* and *revise*, transform the agent's
mental state.

In Edoxa the mental state is the agent term that an agent block defines,
`agent(Name, W, A, D, V, Prefs, I)` (module `agents`). `karo` adds two
relations over it:

| Relation | Meaning |
|---|---|
| `karo(K, F)` | the KARO formula `F` holds in the mental state `K` |
| `karo_step(K, X, K1)` | doing the action `X` in `K` can result in `K1` (the relation R_X) |

A program uses them with `accumulate karo.`

### Actions

| KARO | In Edoxa | Meaning |
|---|---|---|
| a | `do("a")` | an atomic action of the agent; it can be done when its preconditions are known; the agent then believes its effects |
| — | `skip` | do nothing |
| φ? | `test(F)` | continue only if the formula `F` holds |
| $\alpha_1$ ; $\alpha_2$ | `seq(X, Y)` | `X`, then `Y` |
| $\alpha_1$ + $\alpha_2$ | `alt(X, Y)` | `X` or `Y` (each is a possible result) |
| α\* | `star(X)` | `X` zero or more times, never returning to a mental state already visited |
| revise φ | `revise(p, C)` | set the certainty of `p` to `C` (an observation, a message) |
| commit α | `commit(Plan)` | put the plan on the agenda; possible only if it is intended for one of the agent's goals |
| uncommit α | `uncommit(Plan)` | take a committed plan off the agenda |

`plan_act(Plan)` turns a plan, a list of action names such as
`["open_door", "brew"]`, into the action `seq(do("open_door"), do("brew"))`.

### Formulas

| KARO | In Edoxa | Holds when |
|---|---|---|
| φ (objective) | `obj(F)` | the goal formula `F` (kind `formula`, chapter 1) holds in the agent's beliefs |
| ⊤, ¬, ∧, ∨, → | `ktrue`, `knot`, `kand`, `kor`, `kimp` | as usual; `knot` is negation as failure |
| B φ, K φ | `bel(F)`, `know(F)` | `F` holds (see *Departures* below) |
| D φ | `des(F)` | `F` is the goal formula of an active desire |
| [α] φ | `box(X, F)` | `F` holds after every way of doing `X` |
| ⟨α⟩ φ | `dia(X, F)` | `F` holds after some way of doing `X` |
| A α | `able(X)` | ability: the agent has the atomic actions of `X` (for `alt`, those of one branch) |
| O α | `opp(X)` | opportunity: `X` can be done now |
| P(α, φ) | `pposs(X, F)` | practical possibility: able, opportunity, and ⟨α⟩ φ |
| Can(α, φ) | `can(X, F)` | the agent knows it has the practical possibility |
| ♦ φ | `realis(F)` | some plan reaches `F` (`plan`, at most 6 actions) |
| G φ | `goal(F)` | not yet believed, desired and realisable |
| I(α, φ) | `pint(X, F)` | possible intention: Can(α, φ) and the agent knows G φ |
| Com(α) | `com(Plan)` | the plan, or a prefix of it, is on the agenda |

Ability and opportunity are different. A robot that has the action `brew`
is **able** to brew, but has the **opportunity** only in the kitchen. The
ability to uncommit is restricted: an agent is able to uncommit a plan only
if it no longer intends the plan for any of its goals. This is how KARO
makes commitments persist without referring to an infinite future.

### An example

[edoxac/tests/karo_test.edoxa](../edoxac/tests/karo_test.edoxa) checks a coffee robot:

```prolog
module karo_test.
accumulate karo.

kind fact ::= at_office | at_kitchen | door_open | coffee | served.

agent robot : fact {
    believe at_office, not at_kitchen, not door_open, not coffee, not served.
    action open_door  post door_open.
    action to_kitchen pre door_open  post at_kitchen, not at_office.
    action to_office  pre door_open  post at_office, not at_kitchen.
    action brew       pre at_kitchen  post coffee.
    action serve      pre coffee, at_office  post served, not coffee.
    desire coffee_served when served.
    desire teleport      when at_office, at_kitchen.   -- no plan reaches it
    coffee_served promotes service.
    prefer service.
}
```

With `Pl = ["open_door", "to_kitchen", "brew", "to_office", "serve"]` and
`A = plan_act(Pl)`, some of its checks and their results:

| Query | Result |
|---|---|
| `karo(K, able(do("brew")))` | yes |
| `karo(K, opp(do("brew")))` (not in the kitchen) | no |
| `karo(K, goal(lit(served, 1.0)))` | yes |
| `karo(K, goal(all_of([lit(at_office, 1.0), lit(at_kitchen, 1.0)])))` | no |
| `karo(K, pint(A, lit(served, 1.0)))` | yes |
| `karo(K, dia(commit(Pl), com(Pl)))` | yes |
| `karo(K, opp(commit(["open_door"])))` (intended for no goal) | no |

After `karo_step(K, commit(Pl), K1)`, the robot cannot simply give up:
`able(uncommit(Pl))` is false in `K1`. After it opens the door, goes to the
kitchen and is carried out of it again (`revise(at_kitchen, -1.0)`), the
rest of the plan can no longer be done, and uncommitting becomes possible:

```prolog
karo(K2, com(["brew", "to_office", "serve"]))                        -- yes
karo(K2, can(plan_act(["brew", "to_office", "serve"]), ktrue))       -- no
karo(K2, can(uncommit(["brew", "to_office", "serve"]),
             knot(com(["brew", "to_office", "serve"]))))             -- yes
karo(K2, goal(lit(served, 1.0)))                                     -- yes: another plan reaches it
```

The test checks instances of the properties of Prop. 3.7 in the paper:
deterministic actions (⟨α⟩φ → [α]φ, 3.7.2), O(α;β) ↔ ⟨α⟩Oβ (3.7.7),
I(α, φ) → K⟨α⟩φ (3.7.9), I(α, φ) → ⟨commit α⟩Com(α) (3.7.10),
I(α, φ) → ¬A uncommit α (3.7.11), Com(α) → ⟨uncommit α⟩¬Com(α) (3.7.12),
Com(α) ∧ ¬Can(α, ⊤) → Can(uncommit α, ¬Com(α)) (3.7.13) and
Com($\alpha_1$;$\alpha_2$) → Com($\alpha_1$) ∧ K[$\alpha_1$]Com($\alpha_2$) (3.7.15). It runs with the other tests:
`make test` in `edoxac/`.

### KARO and the module `agents`

Several KARO notions were already in `agents`; `karo` gives them their
logical names:

| KARO | `agents` |
|---|---|
| ♦ φ (realisable) | `plan(K, F, Plan)` |
| G φ (goal) | `options`: active desires that are not achieved and have a plan |
| Com(α) (agenda) | `intentions`: `intention(Desire, Plan)` |
| commit, uncommit | `intend`, `drop` (in `karo` they are guarded) |
| revise | `set_belief` |

`execute` drops an intention when its goal is achieved or no plan reaches
it. In both cases I(α, φ) is false, which is exactly when KARO allows
uncommit. Doing the first action of a committed plan leaves the rest on the
agenda, as Prop. 3.7.15 requires.

The `intend` item of an agent block is not guarded: it declares the agent's
initial agenda (in `bdi.edoxa` the robot starts committed to an impossible
goal). Only the action `commit` checks the intention.

### Departures from the paper

- **Knowledge is read as belief.** An agent term holds the agent's beliefs
  but no actual world, so `know(F)` is the same as `bel(F)`, and Kφ → φ
  holds only in the agent's own view.
- **"Not yet φ" is "not believed φ"** (¬Bφ, the epistemic reading of Herzig
  and Longin), not the objective ¬φ.
- **Desire is syntactic.** `des(F)` holds when `F` is the goal formula of an
  active desire; D is not closed under implication.
- **The agenda holds plans,** sequences of atomic actions, closed under
  prefixes; not arbitrary action expressions.
- **Opportunity of an atomic action** means its preconditions are known
  (`sat_s`). Atkinson's argument scheme AS1 uses the weaker *assumable*
  (`sat_a`); the two are kept separate.
- **α\*** never revisits a mental state. The state space of an agent is
  finite, so it terminates.
- **Abilities are fixed:** an agent's abilities are the actions declared in
  its block.

---

## 7. Intentions as plans: the module `bratman`

The module `bratman` ([edoxac/lib/bratman.edoxa](../edoxac/lib/bratman.edoxa)) implements
Bratman's theory of intention (*Intention, Plans, and Practical Reason*,
1987), following the summary in Meyer, Broersen & Herzig, "BDI Logics"
(2012), section 2. Bratman's theory is semi-formal: it names the properties
of intentions without giving a logic. The module turns these properties into
a working reasoning cycle:

| Bratman | In `bratman` |
|---|---|
| An intention is a **high-level, partial plan** | an intention is a tree of tasks; abstract tasks start **open** |
| It **triggers further planning**: the plan is refined into a more precise one | each step refines the first open task by a **method** |
| Intentions are a **filter of admissibility**: "it should be possible to do all that I intend in a world in which my beliefs are true" | an option is adopted, and a method chosen, only if all intentions can still be carried out from the agent's beliefs (`consistent`) |
| Intentions have **inertia** and resist reconsideration | a better option does not displace an intention; a chosen method is kept |
| An intention is abandoned only when it is **achieved**, **believed impossible**, or the **end it serves is abandoned** | `reached`; `abandoned`; when the means of a task are given up, the means below it go with them |
| Intending φ and expecting ψ from it is not intending ψ (the **dentist**) | `intends_that` covers the goals of intentions, not their expected effects (`expects`) |

### The mind of an agent

```prolog
mind(K, Methods, Intentions)
```

- `K` is the agent term of an agent block (module `agents`): beliefs,
  actions, desires, values and preferences.
- `Methods` is a list of `method(Task, Name, Conditions, Steps)`: the
  abstract task `Task` can be done by `Steps` when the `Conditions` are
  known. A step is another abstract task or an action of the agent.
- `Intentions` is a list of `bint(Desire, Tree)`. The first one is the
  current intention. The root of the tree is the desire itself. A desire
  without methods is refined by a plan (`plan`, module `agents`).

Methods are written in the agent block:

```prolog
method journey by_train            steps buy_train_ticket, rail.
method rail early pre train_running steps metro_to_station, train_7am.
```

`method Task Name [pre Conditions] steps S1, S2, ...` says that the
abstract task `Task` can be done by the steps, when the conditions are known.
An agent with methods also gets `name_methods(Ms)` and `name_mind(M)`, where
`M = mind(K, Ms, [])` is its mind with no intention yet
([edoxac/tests/methods_test.edoxa](../edoxac/tests/methods_test.edoxa)). A list of
`method(...)` values can still be passed directly, as `bratman_test.edoxa` does.

A tree holds what is left to do:

| Task | Meaning | Shown as |
|---|---|---|
| `prim(A)` | an action still to do | `A` |
| `open(N)` | an abstract task not yet refined | `N?` |
| `node(N, M, Ts)` | the task `N`, refined by the method `M`, with the subtasks `Ts` left | `N{M: ...}` |

### The reasoning cycle

`bratman_step(M, M1, E)` does one step and reports it as the event `E`:

1. **No intention:** adopt the best admissible option (`adopted(D)`):
   an active desire that is not achieved, not intended, and admissible,
   ranked by the values it promotes (`worth`). If there is none, the event
   is `waiting`.
2. **The current intention is achieved:** drop it (`reached(D)`).
3. **The intentions can no longer all be carried out:** give up the means of
   the **deepest** refined task whose reconsideration makes them consistent
   again (`reconsidered(D, Task)`). The higher-level choices are kept. If no
   reconsideration helps, the intention is believed impossible
   (`abandoned(D)`).
4. **The first thing left to do is an open task:** refine it by the first
   method whose conditions are known and that keeps all intentions
   consistent (`refined(Task, Method)`).
5. **The first thing left to do is an action:** do it (`did(A)`). The agent
   believes its effects.

`bratman_run(N, M, M1, Es)` repeats the step at most `N` times, until the
agent is waiting.

Other relations:

| Relation | Holds when |
|---|---|
| `admissible(M, D)` | an intention for the desire `D` would be consistent with the current intentions and beliefs |
| `consistent(M, Bs)` | the intentions `Bs` can be carried out one after the other, and then all their goals hold |
| `bratman_options(M, Ds)` | `Ds` are the admissible options, best first |
| `intended(M, D)` | there is an intention for the desire `D` |
| `intends_that(M, F)` | `F` is the goal of an intention |
| `intends_means(M, N)` | the task or action `N` is part of an intention |
| `means_of(M, N, Method)` | the task `N` is refined by `Method` |
| `expects(M, P)` | the agent believes `P` will hold once its intentions are carried out |
| `show_task(T)` | the tree `T` as text (a function) |

### An example: going to Paris

[edoxac/tests/bratman_test.edoxa](../edoxac/tests/bratman_test.edoxa) is the example of the
paper: "in autumn I desire to go to Paris next spring ... during the next
months I am going to refine my high-level plan". The traveller has the
actions `book_hotel`, `buy_train_ticket`, `metro_to_station`,
`taxi_to_station`, `train_7am` (which makes it tired), `train_9am`,
`buy_plane_ticket`, `taxi_to_airport`, `flight` and `go_spain`, the desire
`paris when in_paris, hotel`, and these methods:

```prolog
methods = [
    method("paris",   "trip",     [], ["book_hotel", "journey"]),
    method("journey", "by_train", [], ["buy_train_ticket", "rail"]),
    method("journey", "by_plane", [], ["buy_plane_ticket", "taxi_to_airport", "flight"]),
    method("rail",    "early",    [cond(train_running, 1.0)], ["metro_to_station", "train_7am"]),
    method("rail",    "late",     [cond(train_running, 1.0)], ["taxi_to_station", "train_9am"])
].
```

The program prints each step with the intention that results:

```
adopt the intention paris                      paris?
refine paris by trip                           paris{trip: book_hotel, journey?}
do book_hotel                                  paris{trip: journey?}
refine journey by by_train                     paris{trip: journey{by_train: buy_train_ticket, rail?}}
do buy_train_ticket                            paris{trip: journey{by_train: rail?}}
refine rail by early                           paris{trip: journey{by_train: rail{early: metro_to_station, train_7am}}}
do metro_to_station                            paris{trip: journey{by_train: rail{early: train_7am}}}
```

The high-level plan `paris?` becomes more precise step by step: first a
trip, then by train, then the early train.

**The filter of admissibility and inertia.** After the second step, the
traveller's wife wishes to spend the spring holidays in Spain (the derived
desire `spain` is adopted). Spain promotes a value the traveller ranks
higher (family > culture), and on its own it could be done, but it is not
admissible: after the trip to Paris the traveller is no longer at home, and
`go_spain` needs that. Paris stays intended.

```
spain is worth more than paris (family > culture)          1 > 0
spain would be admissible without other intentions         yes
spain is admissible given paris (filter of admissibility)  no
paris is still intended (inertia)                          yes
```

**Side effects are not intended.** With the early train chosen, the
traveller expects to be tired, but does not intend it:

```
intends to be in Paris with a hotel                        yes
expects to be tired (the 7am train)                        yes
intends to be tired                                        no
```

**Reconsidering the means, keeping the end.** A train strike
(`train_running` becomes −1) makes the plan impossible. Reconsidering `rail`
alone does not help, because both of its methods need trains. The deepest
task that helps is `journey`. Its means are given up, and with them `rail`,
which was instrumental to them. The hotel stays booked and Paris stays
intended:

```
reconsider the means of journey (keep paris)   paris{trip: journey?}
refine journey by by_plane                     paris{trip: journey{by_plane: buy_plane_ticket, taxi_to_airport, flight}}
do buy_plane_ticket                            paris{trip: journey{by_plane: taxi_to_airport, flight}}
do taxi_to_airport                             paris{trip: journey{by_plane: flight}}
do flight                                      paris{trip: }
achieved paris: drop the intention             -
```

**Abandoning an intention believed impossible.** If the flights are
cancelled as well, no reconsideration helps, and the intention is abandoned:

```
abandon paris: believed impossible             -
```

The test runs with the other tests: `make test` in `edoxac/`.

### `bratman`, `agents` and `karo`

`agents` already has intentions (`intend`, `execute`), but they are flat
plans found by search, and its options are not filtered by the other
intentions. `bratman` adds hierarchical, partial plans, the filter of
admissibility, and reconsideration that keeps the higher-level choices. It
uses `agents` for beliefs, actions, desires, `worth`, `plan` and `perform`.

`karo` (chapter 6) and `bratman` are independent. `karo` is a logic: it
answers whether a formula holds. `bratman` is a reasoning cycle: it decides
what the agent does next. Both can be accumulated in the same program.

### Departures from Bratman

- **Admissibility is strict.** An option inconsistent with the current
  intentions is inadmissible. Bratman notes that "not every option that is
  incompatible with what the agent already intends and believes is
  inadmissible": it depends on whether the new intention could force the
  beliefs to change. That subtlety is not modelled.
- **Consistency is checked in order.** The intentions are carried out one
  after the other, in the order they are held; the new option comes last.
  Other orders, or interleavings, are not tried.
- **Options are considered only when the agent has no intention.** An agent
  with an intention keeps working on it; `admissible` can still be asked
  at any time.
- **Lookahead is bounded.** Refinement is explored to a depth of 6, and a
  desire without methods uses `plan`, which looks for at most 6 actions.

---

## 8. Norms: the module `kelsen`

The module `kelsen` ([edoxac/lib/kelsen.edoxa](../edoxac/lib/kelsen.edoxa)) implements the
Kelsenian normative systems and the deontic operators of *Towards a Formal
Language in Law* (Vidal-López et al. 2023, pp. 80–84). The chapter takes
three principles from Braga, Haeusler & Santos (2017):

| Principle | In `kelsen` |
|---|---|
| (I) individuals are norms | a norm is a value `norm(Id, System, Addressees, Modality, Target, Condition)` |
| (II) norms are ordered by a reflexive and transitive precedence | `precedes`: the reflexive and transitive closure of the given pairs `pr(Higher, Lower)` |
| (III) there are normative connections between norms of different systems | `connections`: the links of validity whose two norms belong to different systems |

It adds the deontic operators of the system OS: O (obligation) and P
(permission), and F (prohibition) = O¬. The chapter quotes one of its laws,
(OS1); they are all listed under "The laws of O and P" below.

### A legal order

```prolog
lorder(Norms, Precedence, Links, BasicNorms)
```

- A **norm** has an identifier, the **system** it belongs to, its
  **addressees** (`[]` for everyone), a **modality** (`obliged`,
  `permitted` or `forbidden`), a **target**, and a **condition** (a goal
  formula, kind `formula`). The target is an action, `to_do("interfere")`
  (*ought-to-do*), or a state of affairs, `to_be(lit(ownership, -1.0))`
  (*ought-to-be*).
- **Precedence** pairs `pr(Higher, Lower)` rank the norms.
- **Links** `pr(Authorising, Authorised)` say from which norm a norm derives
  its validity: Kelsen's hierarchy of norms.
- **Basic norms** `pr(Id, System)` are the presupposed norms (*Grundnormen*)
  at the top of a hierarchy.

### What a legal order decides

| Relation | Holds when |
|---|---|
| `valid(O, N)`, `validity_chain(O, N, C)` | a chain of links `C` leads from a basic norm to `N` |
| `connections(O, Cs)` | `Cs` are the links between norms of different systems |
| `precedes(O, A, B)`, `strictly_precedes(O, A, B)` | `A` ranks at least as high as `B` (strictly higher) |
| `applicable(O, Ag, W, X)` | the norm `X` is valid, addressed to the agent `Ag`, and its condition holds in the beliefs `W` |
| `prevailing(O, Ag, W, X)` | `X` applies, and no opposed applicable norm that strictly precedes it leaves nothing of it (*lex superior*) |
| `antinomy(O, Ag, W, I, J)` | the prevailing norms `I` and `J` are opposed: precedence does not resolve the conflict |
| `conflicting(O, Ag, W, Ids)` | the prevailing norms `Ids` (one, two or more) cannot all be complied with, though they could if any one were left out |
| `coherent(O, Ag, W)` | all the prevailing norms about states can be complied with |
| `is_obliged`, `is_forbidden`, `is_permitted` `(O, Ag, W, T)` | the deontic status of the target `T` for `Ag` |
| `violations(O, Ag, W, Ids)` | the prevailing norms whose forbidden state holds |
| `complies(O, K, A)` | the agent `K` may do its action `A`: it is not forbidden, and it does not bring about a forbidden state |
| `fulfils(O, K, A)` | the action `A` brings about a state `K` is obliged to bring about |
| `lawful_actions(O, K, As)` | the actions of `K` that comply |

Two norms are **opposed** when one forbids what the other obliges or
permits, or when they cannot both be complied with, as when one obliges a
state and the other its opposite. An obligation to be is treated as the
prohibition of its opposite (Oφ = F¬φ).

### The laws of O and P

The system OS is the first deontic logic, von Wright's "old system" of 1951. The chapter
cites it from Mascardi, Martelli & Sterling (2003, §5.1):

| Law | In words |
|---|---|
| (OS0) the tautologies of propositional logic | |
| (OS1) Op ≡ ¬P¬p | obliged means not permitted to do otherwise |
| (OS2) Pp ∨ P¬p | of a state and its opposite, at least one is permitted |
| (OS3) P(p ∨ q) ≡ Pp ∨ Pq | an alternative is permitted when one of its members is |
| (OS4) from p ≡ q infer Pp ≡ Pq | the status depends on the meaning, not on the wording |

In `kelsen`, each prevailing norm about states forbids some state. **A state is
forbidden when every way for it to be the case is a forbidden state**; it is
permitted when it is not forbidden, and obligatory when its opposite is
forbidden. So, if `p, q` is forbidden, so is `q, p`; if `r ; p` is
forbidden, so are `r` and `p`.

- **OS1 and OS4** then hold in every legal order.
- **OS2 and OS3** hold when the prevailing norms can all be complied with
  (`coherent`). A legal order can be incoherent; the library then says so
  instead of hiding it. `conflicting` names the norms. Three norms can be in
  conflict though no two are: O p, O q and O ¬(p ∧ q).
- **A conflict stays where it is.** In ordinary logic everything follows from a
  contradiction; two contradictory norms on ownership would make murder
  obligatory. Here something is forbidden only by norms that can be complied with
  together, so a conflict has no effect on what it is not about. The price is that, in
  a conflict, p and q may each be forbidden while `p ; q` is not.
- **O(p ∨ ¬p)** is not a law of OS: von Wright did not accept that something is obligatory
  even where there are no norms. Here it fails when no prohibition of a state
  prevails, and holds otherwise, as the laws then require. It is the only
  difference from the standard system KD.

**Exceptions.** A permission that strictly precedes a prohibition takes away
from it only what it permits:

```prolog
system game_law : fact {
    basic crown.
    norm no_hunting forbids hunting under crown.
    norm licensed permits (licence, hunting) under crown.
    precedence licensed > no_hunting.
}
```

Hunting without a licence is still forbidden, and so `licence ; not hunting`
is obligatory. Whoever relies on an exception must know that it holds: an agent
that does not know whether it has a licence may not hunt (`complies`), and if it
does, `violations` reports `no_hunting`.

### Norms about actions

After `does` stands the name of an action, or a formula of names in
parentheses, with `;` (or), `,` (and) and `not`:

```prolog
system lease : fact {
    basic contract.
    norm rent    obliges tenant does (pay ; leave) when rented under contract.
    norm quiet_hours forbids anyone does (play_drums, open_window) under contract.
    norm no_pets obliges anyone does (not keep_dog) under contract.
    norm notice  obliges tenant does (not leave ; warn) under contract.   -- to leave, warn
}
```

The laws are the same as for states. `to_act(F)` asks for the status of a formula,
whose literals are `lit("pay", 1.0)`, done, and `lit("pay", -1.0)`, not done;
`to_do("pay")` is short for the first. So, for the tenant:

- it is obliged to `pay ; leave`, but not to `pay`: it may choose;
- the duty not to keep a dog and the prohibition to keep one are the same thing;
- it may play the drums, and may open the window, but not both;
- from `rent` and `notice` together: if it does not pay, it must warn.

Two questions about what an agent does:

| Question | Predicate |
|---|---|
| May it do this next? | `complies(O, K, A)`: not if the action is forbidden whatever else the agent does |
| Has it kept the norms, now that its time is over? | `breaches(O, Ag, W, Done, Ids)`: `Done` are all the actions it did; `Ids` the norms it broke, by doing something or by leaving it undone |

```
tenant did [], and broke                    [rent]
tenant did [pay], and broke                 []
tenant did [leave], and broke               [notice]
```

An obligation does not make the other actions unlawful: whoever must pay may warn
first. `fulfils` says which actions would fulfil one.

### A course of conduct

What an agent has done in a period is `conduct(K, Done)`: the agent as it was when
the period began, and the names of its actions since, in order. `did(A, C, C1)`
adds an action; `done_in(Events, Done)` takes them from the events of `pursue`;
`now_agent(C, K1)` is the agent with what it believes now. The norms that apply
are those of the beginning of the period, so a tenant who leaves stays bound by
the norms for tenants for the rest of the period.

| Question | Predicate |
|---|---|
| May it do this, after what it has done? | `complies_after(O, C, A)`, `lawful_after(O, C, As)` |
| Which norms has it broken for good, whatever it does next? | `broken(O, Ag, W, Done, Ids)` |
| Which would it break if its time ended now, but can still keep? | `outstanding(O, Ag, W, Done, Ids)` |

```
after [play_drums]:
    lawful next          [leave, pay, play_drums, warn]
    broken for good      []
    still to do          [rent, silence]
after [play_drums, pay]:
    still to do          []
```

After the drums, the window may no longer be opened (`quiet_hours` forbids both).
`silence` forbids the drums, but a higher norm `fee` permits them with payment:
the tenant can still keep `silence` by paying. A norm about actions is about the
whole period, not about their order: "not (a, b)" forbids doing both, whichever
comes first. A norm that the past already breaks does not stand against what
comes next: one who has broken `quiet_hours` may still pay.

### Sanctions

For Kelsen a legal norm attaches a sanction to a delict: if someone breaks a norm,
an organ ought to apply a sanction. `upon` names the delicts:

```prolog
system lease : fact {
    ...
    norm eviction obliges court does evict upon rent under contract.
    norm fine     obliges court does fine upon notice, quiet_hours under contract.
    norm review   obliges judge does review upon eviction under contract.
}
```

Until someone breaks `rent`, `eviction` obliges to nothing and stands against
nothing. `sanctions(O, Cs, O1, Ds)` takes the conducts `Cs` of all the agents, and
gives the order `O1` with the sanctions in force and the list `Ds` of
`due(Sanction, Offender, Delict)`. A court that does not evict commits a delict in
its turn, and `review` is due:

```
due   [eviction for tenant (rent), fine for tenant (quiet_hours), review for court (eviction)]
```

The delicts of an agent (`delicts(O, C, Ids)`) are the norms about actions it has
broken in its period and the norms about states its beliefs now show it has
infringed. A sanction must be valid, like any norm; and a higher norm may spare the
offender: with `mercy permits court does (not evict)` above `eviction`, a court
that does not evict commits no delict.

### What to keep in mind

These are known properties of OS, not of the library:

- From O p follows O(p ∨ q) (Ross's paradox): who must post a letter
  must "post it or burn it".
- P(p ∨ q) does not give a free choice: it says that one of them is permitted,
  not that both are.
- P p says that p is permitted in some way. With the norms above, hunting is
  permitted, since it is with a licence.

The chapter's relations $R^n_{a,g}$, the transitions a norm allows the agents
`g`, are the actions that `complies` accepts.

### Writing norms: system blocks

A normative system is written as a block of its own. The norms of
*Pierson v. Post*, from [edoxac/tests/norms_test.edoxa](../edoxac/tests/norms_test.edoxa):

```prolog
system new_york : fact {
    basic constitution.
    norm reception permits [court, livingston] does decide under constitution.
    norm no_interference forbids pierson does interfere when malice under reception.
    norm free_hunting permits anyone does hunt under reception.
}

system roman : fact {
    norm occupancy obliges not ownership when not possession under reception.
}

system custom : fact {
    norm hunters_custom obliges ownership when pursuit under reception.
    precedence hunters_custom > occupancy.
}
```

| Item | Meaning |
|---|---|
| `basic N` | `N` is a basic norm of the system |
| `norm N obliges\|permits\|forbids T [when C] [upon D] [under A]` | the norm `N`; `T` is a formula (ought-to-be) or `Who does Action` (ought-to-do, with `Who` a name, a list of names or `anyone`); `C` is a goal formula; with `upon`, `N` is a sanction for a breach of the norm `D` (or of one of several); `A` is the norm `N` derives its validity from, in this system or another (a normative connection) |
| `precedence N1 > N2 > ...` | `N1` ranks above `N2`, and so on |

A system block `s` defines `s(O)`, its legal order. The compiler checks that
every norm named after `under`, after `upon` or in `precedence` is declared somewhere in
the module.

An agent block can declare which systems the agent is subject to, and norms
of its own:

```prolog
agent court : fact uses judge { obeys new_york, roman. }
agent livingston : fact uses judge { obeys new_york, roman, custom. }

agent pierson : fact {
    ...
    basic conscience.
    norm self_help permits pierson does interfere under conscience.
    precedence no_interference > self_help.
    obeys new_york.
}
```

Such an agent gets `name_order(O)`: its own norms (a system named after the
agent) and those of the systems it obeys, combined with
`merge_orders(Os, O)`. The court and Livingston see the same facts, but
because they obey different systems they reach different lawful verdicts:
`[find_for_defendant]` for the court, `[find_for_plaintiff]` for
Livingston. Pierson's own permission to interfere is overridden by the law
of New York, so his only lawful action is `hunt`.

### Contradictions as errors of compilation

A system of norms is written once and then changed by many hands. `never` makes the compiler look
for contradictions each time:

```prolog
type situation  list (belief circumstance) -> o.
situation [belief open_day 1.0].
situation [belief open_day 1.0, belief holiday 1.0].

never "the norms %s and %s are opposed, and neither precedes the other, in %s" [I, J, W] :-
    town O, situation W, antinomy O "ann" W I J.
```

If one norm obliges everyone to open the shop on open days, and another forbids it on holidays, the
program does not compile:

```
error: the norms rest and trade are opposed, and neither precedes the other, in [belief open_day 1.0, belief holiday 1.0]
```

With `precedence rest > trade.` in the system it does. Each solution of a `never` is an error; its
counterpart `check "text" :- goal.` is an error if the goal has no solution. Both are for any goal
that only computes, not only for norms: `examples/compile_checks.edoxa` checks facts and rules too.
The compiler tries the situations that it is given, so list those that matter. Reference: §14.9.

With macros a module can define blocks of its own, such as one for contracts: see chapter 17.

### The model $\mathcal{K}$ = ⟨(N, <), {D, $R^n_{a,g}$, ν}⟩

| Part of $\mathcal{K}$ | In `kelsen` |
|---|---|
| N, the norms | `norms_of(O, Ns)` |
| <, precedence | `precedes`, `strictly_precedes` |
| D, the domain | the agents' belief states |
| $R^n_{a,g}$ = ∪ $\prec_i$, with $\prec_i$ ⊆ D × a × D | `norm_relation(O, N, Ks, Ts)`: the transitions `trans(Agent, W, Action, W1)` of the agents `Ks` (the group g), by the actions they have the opportunity to do (a), that the norm `N` allows (`allows`) |
| ν, the valuation | `true_in`, the agents' beliefs |

For example, $R^{\mathit{occupancy}}$ for {court, livingston} contains only
`find_for_defendant` for each of them, because occupancy alone forbids
ownership. $R^{\mathit{self\_help}}$ for {pierson} contains both of Pierson's actions.

### $\mathcal{K}$ as a model of intuitionistic hybrid logic

The chapter defines a Kelsenian normative system *as an IHL model* (p. 82).
Its tuple and the IHL model of chapter 11 have the same components, position
by position:

| IHL model ⟨(S, ≤), {$W_s$, $\sim_s$, $\prec_s$, $\nu_s$}⟩ | Kelsen's $\mathcal{K}$ = ⟨(N, <), {D, ∅, $R^n_{a,g}$, ν}⟩ | In Edoxa |
|---|---|---|
| the states of knowledge S, ordered by ≤ | the norms N, ordered by < | one state per norm and per basic norm; a norm is **below** the norm it derives its validity from |
| the worlds $W_s$ | D, the same at every norm | the agents' belief states: now (`"court:now"`), and after each action they have the opportunity to do (`"court:find_for_defendant"`) |
| the identification $\sim_s$ | ∅ | **no worlds are identified** |
| the accessibility $\prec_s$ | $R^n_{a,g}$ = ∪ $\prec_i$ | the transitions the norm n allows the agents |
| the valuation $\nu_s$ | ν | what the agents believe: certainty 1 in p makes `p` true, certainty −1 makes `not_p` true |

The names of the agents are nominals for their present worlds: `@court(F)`
is `iat("court", F)`.

`kelsen_model(O, Ks, F, M)` builds the model of the legal order `O` for the
agents `Ks`. Every system block `s` also defines `s_model(Ks, F, M)`, and
every agent `a` with norms or `obeys` defines `a_model(F, M)`, for its own
legal order. The model is an ordinary `ihl_model`, so all of chapter 11
applies to it: `isat`, `forces`, `ihl_valid`, `persistent`, `ihl_problems`.

**Three frames.** The argument `F` says which transitions belong to the state of a norm:

- `cumulative`: those it allows **together with every norm its validity
  derives from**. A higher norm sets the frame, and the lower norms narrow
  it, so the higher norms allow at least as much. The model then grows
  along ≤ by construction, as an IHL model must. A norm that derives from
  several norms is bound by all of them (`grounds`).
- `separate`: those each norm allows **on its own**. Growth along ≤ is then
  a legal check: `ihl_problems` reports a lower norm that permits what a
  higher norm forbids.
- `resolved`: as `cumulative`, **after the conflicts have been settled by
  precedence**. A norm that does not prevail stands against nothing, and what
  an exception permits is no longer forbidden. The states are the valid norms.

`cumulative` and `separate` answer "what does this norm say?", whatever other norms precede it.
`resolved` answers "what is the law?", and agrees with `complies`: an action is
lawful just when its transition is at every state of the model
(`lawful_transition(M, D, E)`). With the licence of "The laws of O and P",
where Ann has a licence and Bob has none:

| State | `cumulative` | `resolved` |
|---|---|---|
| `crown` | Ann and Bob may hunt | Ann and Bob may hunt |
| `no_hunting` | neither may hunt | **Ann may hunt**, Bob may not |
| `licensed` | Ann and Bob may hunt | Ann and Bob may hunt |

So `@ann(◊ hunting)` is valid in the `resolved` model, and `@bob(◊ hunting)` is not.
Without a precedence the two frames allow the same transitions.

**What the formulas say.** At the state of a norm n:

- ◊φ: some transition that n allows leads to φ, so φ can be lawfully brought
  about under n;
- □φ: every transition allowed under n, **and under every higher norm**,
  leads to φ (the intuitionistic □ also looks at the later states);
- a formula that is `persistent` holds at the higher norms as soon as it
  holds at a lower one. For example, ◊φ is persistent: what a lower norm
  permits, a higher one permits too.

From [edoxac/tests/kmodel_test.edoxa](../edoxac/tests/kmodel_test.edoxa):

```
court_model(cumulative, M1)
  states (norms): constitution, reception, no_interference, free_hunting, occupancy
  worlds D: court:find_for_defendant, court:find_for_plaintiff, court:now
  problems with the model: 0
  occupancy: dia ownership                                   no
  occupancy: dia not_ownership                               yes
  reception: dia ownership                                   yes
  occupancy: box not_ownership (also at higher norms)        no
  valid: @court (dia not_ownership)                          yes
  persistent: dia ownership                                  yes
livingston_model(cumulative, M2)
  hunters_custom: dia ownership                              yes
  hunters_custom: dia not_ownership                          no
```

Under occupancy the court cannot lawfully bring about ownership; under the
higher norm `reception`, which does not decide the question, it can. For
Livingston, under the custom, it is the other way round.

**An invalid norm.** A village custom, declared under `no_interference`,
that permits Pierson to interfere:

```prolog
system village : fact {
    norm village_custom permits pierson does interfere under no_interference.
}
```

In the `separate` frame, the model breaks the growth condition, and
`ihl_problems` says where:

```
the access pierson:now -> pierson:interfere at village_custom is lost at no_interference
```

In Kelsen's terms, the custom permits what the norm it claims to derive its
validity from forbids. In the `cumulative` frame the same transition is
simply not allowed at `village_custom`, and the model has no problems.

### An example: *Pierson v. Post*

[edoxac/tests/kelsen_test.edoxa](../edoxac/tests/kelsen_test.edoxa) sets two norms against
each other:

```prolog
norm("occupancy", "roman", [], obliged, to_be(lit(ownership, -1.0)), lit(possession, -1.0)),
norm("hunters_custom", "custom", [], obliged, to_be(lit(ownership, 1.0)), lit(pursuit, 1.0)),
```

Occupancy, from Roman law, says that without possession there is no
ownership. The custom of hunters says that pursuit gives ownership. The
court believes `pursuit, not possession` and can `find_for_plaintiff`
(ownership) or `find_for_defendant` (no ownership). The basic norm is the
constitution of New York, and the norm `reception` (the courts apply the
common law) derives from it. The result depends on the legal order:

| Legal order | Result |
|---|---|
| **A.** Occupancy derives from `reception`; the custom derives from nothing | the custom is not valid; O ¬ownership, F ownership, ¬P ownership (OS1); lawful: `[find_for_defendant]` |
| **B.** The custom is recognised too, with no precedence | antinomy `hunters_custom / occupancy`; axiom D (O p → P p) fails; lawful: `[]` |
| **C.** Occupancy precedes the custom (Tompkins) | no antinomy; lawful: `[find_for_defendant]` |
| **D.** The custom precedes occupancy (Livingston) | O ownership; lawful: `[find_for_plaintiff]` |

The test also shows:
- the chain of validity `[constitution, reception, occupancy]`;
- the normative connections (from `reception` in the system `new_york` to
  norms of `roman` and `common_law`);
- addressees (interfering is forbidden to `pierson`, not to `post`);
- transitive and reflexive precedence;
- `violations`: after `find_for_plaintiff`, order D has no violation, and
  order A is violated by `occupancy`.

### Departures from the chapter

- **The model tuple.** The chapter does not say what ∅ is. Read against
  the IHL model it is defined as, it stands where ∼ stands: no worlds are
  identified (see "$\mathcal{K}$ as a model of intuitionistic hybrid logic"). The
  domain D is the agents' belief states, now and after one action; longer
  courses of action are not part of it.
- **The order.** The chapter calls < precedence. The model orders the norms
  by validity (`under`), which is Kelsen's hierarchy. The conflict ranking
  (`precedence a > b`) decides conflicts between norms that apply, and is
  not part of the order of the model.
- **Actions are unlabelled in the model.** $\prec_i$ ⊆ D × a × D carries the action
  a, but IHL's ≺ is a plain relation. The action is recorded in the name of
  the world it leads to (`"court:find_for_defendant"`).
- **The laws of O and P.** The chapter quotes only OS1; the others come from the
  paper it cites.
- **States and actions are judged apart.** A norm that obliges to an action and one
  that forbids a state which the action brings about are not reported as a conflict;
  `complies` then says that the action is not lawful.
- **True or false.** For the laws, a proposition is true or false, so a norm about
  `p >= 0.5` is a norm about p. The certainties matter for `applicable`,
  `complies` and `violations`, which look at what an agent believes.
- **Checks.** The content of a `check` or `some` in a norm is not known to the
  logic, and nothing is derived from it; `complies` and `violations` evaluate it.
- **Precedence in the model $\mathcal{K}$.** The chapter does not say how precedence bears on
  $R^n_{a,g}$. The frame `resolved` is our reading; *Pierson v. Post* uses
  `cumulative`, since it asks what a single norm, such as occupancy, says.
- **Obligations to act.** The record of past actions is kept by the program, as a
  `conduct`; the agent does not keep one itself. `complies` and the model
  $\mathcal{K}$ look at the next action alone; `complies_after` at the next one after
  a conduct. Norms about actions are about the whole period, not the order of the
  actions: "warn before leaving" cannot be written. `violations` is about states.
- **Sanctions.** A sanction says what the organ must do, not to whom: the action
  `evict` is the same whoever is evicted. `due` says who incurred it. The time
  in which the organ must act is the organ's own period.
- **Conflicts** are resolved only by precedence (*lex superior*). *Lex
  posterior* and *lex specialis* can be expressed as precedence pairs.

---

## 9. Nominals and time: the module `hybrid`

The module `hybrid` ([edoxac/lib/hybrid.edoxa](../edoxac/lib/hybrid.edoxa)) adds the
nominals and the satisfaction operator @ of hybrid logic, and time, to the
mental states of an agent (*Towards a Formal Language in Law*, pp. 80–81 and
84). A **nominal** is a proposition true at exactly one world, and **@a φ**
says that φ is true at the world `a` names. Read as moments, nominals give
"at five o'clock the robot is holding the cup", and the belief of agent g
at time t, **$\mathrm{Bel}_g^t$ φ**, as in AGENT-0.

A **timeline** is a list of named mental states, earliest first:

```prolog
[moment("four", K4), moment("five", K5), moment("six", K6)]
```

Its worlds are the moments, and later moments are accessible from earlier
ones. `run_timeline(K, Names, Acts, H)` builds one by doing KARO actions
(chapter 6), and `timeline(Names, States, H)` names given states.

| Formula | Holds at a moment when |
|---|---|
| `here(F)` | the KARO formula `F` holds in that moment's mental state |
| `nom(A)` | the moment is the one named `A` |
| `htrue`, `hnot`, `hand`, `hor`, `himp` | as usual |
| `sat(A, F)` | @A(F): `F` holds at the moment named `A` |
| `future(F)`, `henceforth(F)` | `F` holds at some / every later moment (◊ and □) |
| `past(F)`, `sofar(F)` | `F` holds at some / every earlier moment |

| Relation | Meaning |
|---|---|
| `hsat(H, I, F)` | `F` holds at the `I`-th moment of `H` |
| `at_moment(H, A, F)` | @A(F), asked from anywhere |
| `bel_at(Hs, G, T, F)` | Bel_G^T F: in the timeline of agent `G` (`history(G, H)` in `Hs`), at moment `T`, `G` believes `F` |
| `well_named(H)` | every moment has its own name, so nominals name one moment only |

[edoxac/tests/hybrid_test.edoxa](../edoxac/tests/hybrid_test.edoxa) is the chapter's
example. A robot picks up the cup at four and puts it down at five; a
watcher looks away and keeps its first beliefs:

```
@five holding                                                  yes
@six holding                                                   no
at four: future holding                                        yes
@four future (six and not holding)                             yes
Bel_robot^five holding                                         yes
Bel_watcher^five holding                                       no
a timeline four, four is well named                            no
```

KARO formulas work at any moment: `@five O put_down` is yes, and `@four O
put_down` is no, because the robot has the cup only at five.

### Moments in agent blocks

A timeline can also be declared in the agent block, with a `moment` item
for each nominal ([edoxac/tests/moments_test.edoxa](../edoxac/tests/moments_test.edoxa)):

```prolog
agent robot : fact {
    believe cup_on_table, not holding_cup.
    ...
    moment four.
    moment five : holding_cup, not cup_on_table.
    moment six  : cup_on_table, not holding_cup.
}
```

`moment Name : beliefs` names a moment, in the order written. Its beliefs
are those of the moment before (the first starts from the block's
beliefs), changed by its own. The agent gets `name_timeline(H)`, a timeline
for `hsat`, `at_moment` and `bel_at`. A name used twice is a compile-time
error, because a nominal names one moment only.

### The symbol @

Nominals can be written with `@`, as in hybrid logic
([edoxac/tests/nominals_test.edoxa](../edoxac/tests/nominals_test.edoxa)):

| Written | Stands for | Meaning |
|---|---|---|
| `@five` | `nom("five")` | the nominal: true at the moment `five` only |
| `@five(F)` | `sat("five", F)` | `F` holds at the moment `five` |
| `@five : holding_cup` (in an agent block) | `moment five : holding_cup` | declares the moment |

```prolog
agent robot : fact {
    ...
    @four.
    @five : holding_cup, not cup_on_table.
    @six  : cup_on_table, not holding_cup.
}

hsat(H, 1, @five(here(holding)))                         -- yes: the same as at_moment(H, "five", ...)
hsat(H, 1, @four(future(@six)))                          -- yes
hsat(H, 1, @four(future(hand(@five, here(holding)))))    -- yes
```

The formula after a nominal is always in parentheses, `@five(F)`. Writing
`@five F` is a syntax error.

**Departures.** Nominals are primitive, as in Braüner & de Paiva. The
chapter's operator Q, which turns a proposition into a nominal, is part of
the model blocks of chapter 11. Time is linear and discrete: the moments of
a timeline.

---

## 10. Intention as persistent goal: the module `cl`

The module `cl` ([edoxac/lib/cl.edoxa](../edoxac/lib/cl.edoxa)) implements Cohen and
Levesque's logic of intention, which the chapter adopts (pp. 82–83) and
Meyer, Broersen & Herzig (2012, §2.1) present. Cohen and Levesque reduce
intention to belief, realistic preference, time and action:

| Operator | Definition |
|---|---|
| AGoal φ, achievement goal | Pref F φ ∧ Bel ¬φ |
| PGoal φ, persistent goal | AGoal φ ∧ (AGoal φ) U (Bel φ ∨ Bel G¬φ) |
| Intend φ | PGoal φ ∧ Bel F ∃α Happ α φ |

Their time is linear: a run is one history. In `cl`, a **run** is a finite
list of points `tp(Mind, Happening)`. Each point holds a mind (module
`bratman`, chapter 7) and what happened next: a step of the agent,
`by(Event)`, or a change in its environment, `env(Text)`.
`cl_record(N, M, Ps, M1)` and `cl_record_all(M, Ps)` record the agent's own
steps. A run with outside changes is put together with `append`.

| Formula | Holds at a point when |
|---|---|
| `cbel(F)` | Bel F: `F` holds in the agent's beliefs |
| `ctrue`, `cnot`, `cand`, `cor`, `cimp` | as usual |
| `cnext(F)`, `cev(F)`, `calways(F)` | X, F, G over the rest of the run (F and G include the present) |
| `cuntil(F, G)` | F U G, the **weak** until: it also holds if `F` holds to the end of the run |
| `chapp(A, F)` | Happ A F: the agent does `A` next, and then `F` |
| `cpref_ev(F)` | Pref F φ: `F` holds at some point of the future the agent **expects**, which is its own steps from its beliefs, with no outside change. The present is included, so Bel φ → Pref F φ (realism) |
| `cout_of_reach(F)` | Bel G¬φ: `F` is not believed, and no plan reaches it |
| `cachievable(F)` | Bel F ∃α Happ α φ: some plan of the agent's own actions reaches `F` |
| `cagoal(F)`, `cpgoal(F)`, `cintend(F)` | as defined above |

`clsat(T, I, F)` holds when `F` holds at the `I`-th point of the run `T`.

### An example: three runs to Paris

[edoxac/tests/cl_test.edoxa](../edoxac/tests/cl_test.edoxa) records three runs of the Paris
traveller of chapter 7:

| Run | At the start | Why |
|---|---|---|
| 1. A train strike after seven steps; the traveller flies | Intend paris: **yes** | the goal persists until it is believed achieved |
| 2. The flights are cancelled as well | Intend paris: **yes**; at the end, Bel G¬paris | the goal persists until it is out of reach |
| 3. The traveller loses interest after three steps | AGoal paris: yes; PGoal and Intend paris: **no** | the goal is dropped while it is neither achieved nor out of reach |

The same first steps lead to different verdicts. For Cohen and Levesque,
whether the agent *intends* something depends on the actual future of the
run, not only on its present state.

The test also checks:
- G (Intend paris → Bel ¬paris), a theorem of Cohen and Levesque;
- Happ book_hotel (Bel hotel), at the point where the hotel is booked.

**The side effect.** In run 1 the traveller first chooses the 7am train,
which makes it tired. Cohen and Levesque's realistic preference makes the
expected side effect an achievement goal (AGoal tired: yes), and here it
persists until the strike puts it out of reach, so **Intend tired: yes**.
The module `bratman` *expects* tiredness but does **not** intend it. This is
the difference Bratman insisted on: intention cannot be reduced to belief
and desire (Meyer et al., §2). Cohen and Levesque reject the general
principle that an agent intends what it believes its intention leads to.
But in a run where the side effect persists, their definitions still count
it as intended.

### Departures from Cohen and Levesque

- **Runs are finite.** F, G and U range over the rest of the run, and U is
  the weak until. Cohen and Levesque use infinite linear time.
- **Preference is the expected future.** Pref is read as the future the
  agent expects from its own steps (module `bratman`), not as a set of
  chosen worlds.
- **Bel G¬φ is "no plan reaches it"**, with the plan bounded to 6 actions.
- **One agent per run.** Bel and Pref are those of the agent whose minds
  the run holds.

---

## 11. Intuitionistic hybrid logic: the module `ihl`

The module `ihl` ([edoxac/lib/ihl.edoxa](../edoxac/lib/ihl.edoxa)) is a model checker for
intuitionistic hybrid logic (IHL) on finite models. These are the models the
chapter uses for normative systems (p. 82), from Braüner & de Paiva (2006):

```
K = ((S, ≤), {W_s, ∼_s, ≺_s, ν_s} for s ∈ S)
```

**S** are **states of knowledge**, preordered by ≤. At each state s:
- $W_s$ are the possible worlds known;
- $\sim_s$ identifies worlds;
- $\prec_s$ is the accessibility relation;
- $\nu_s$ is the valuation.

Everything grows along ≤. An assignment gives each nominal a world. The
module does not depend on `agents`: a model is plain data.

```prolog
ihl(Order, States, Assignment)
  Order        pr(S, T): S ≤ T  (closed reflexively and transitively)
  States       kstate(S, Worlds, Same, Access, Valuation)
                 Same pr(D, E): D ∼ E  (closed to an equivalence)
                 Access pr(D, E): D ≺ E;   Valuation pr(Prop, World)
  Assignment   pr(Nominal, World)
```

Formulas are `iprop(P)`, `inom(A)`, `itop`, `ibot`, `iand`, `ior`, `iimp`,
`ineg`, `ibox`, `idia`, `iat(A, F)` (@A(F)) and `isingle(P)` (Q p). At a
state s and a world d:

| Formula | Holds when |
|---|---|
| p | d ∈ $\nu_s$(p) |
| a | d $\sim_s$ g(a) |
| A → B | at every t ≥ s, if A holds at (t, d) then B does |
| ¬A | A → ⊥ |
| □A | at every t ≥ s and every e with d ≺_t e, A holds at (t, e) |
| ◊A | for some e with d $\prec_s$ e, A holds at (s, e) |
| @a A | A holds at (s, g(a)) |
| Q p | p denotes a single world (one ∼-class) at s and at every t ≥ s |

| Relation | Meaning |
|---|---|
| `isat(M, S, D, A)` | `A` holds at the state `S` and the world `D` |
| `forces(M, S, A)` | `A` holds at every world of `S` |
| `ihl_valid(M, A)` | `A` holds everywhere in `M` |
| `persistent(M, A)` | what holds at a state still holds at every later one |
| `ihl_problems(M, Ps)` | the conditions of a model that `M` breaks (none for a model): growth along ≤, ∼ a congruence for ≺ and ν, nominals naming known worlds |

### An example: what the court knows

In [edoxac/tests/ihl_test.edoxa](../edoxac/tests/ihl_test.edoxa):
- the states of knowledge are the stages of a trial, `s0` before the
  evidence and `s1` after it;
- the worlds are accounts of what happened;
- the nominal `actual` names the account that is true.

At `s1` a third account `c` turns out to be the same as `b` (b ∼ c), and
possession is established in the actual account.

```
s0, a: possession or not possession                            no
s1, a: possession or not possession                            yes
s0, a: not not possession -> possession                        no
valid: possession -> not not possession                        yes
s0: @actual possession                                         no
s1: @actual possession                                         yes
s1, c is account_b  (b ~ c)                                    yes
```

Excluded middle fails before the evidence: possession is not yet
established, and not yet ruled out, because it may be established later.
Double-negation elimination fails, while its converse is valid. Both are
the signature of intuitionistic logic. A structure in which `s1` forgets
the account `b` is not a model, and `ihl_problems` says why:

```
W_s0 is not included in W_s1 (b)
pursuit at b holds at s0 but not at s1
the access a -> b at s0 is lost at s1
```

### Model blocks

A model can be written as a block. The model grows monotonically **by
construction**: a state that `extends` another has its worlds, and
everything declared at it. The trial above, as a block
([edoxac/tests/model_test.edoxa](../edoxac/tests/model_test.edoxa)):

```prolog
model trial {
    state s0 knows a, b.
    state s1 extends s0 knows c.
    a sees a, a sees b in s0.
    a sees c in s1.
    same b, c in s1.
    holds pursuit at a, b in s0.
    holds pursuit at c in s1.
    holds possession at a in s1.
    nominal actual = a, account_b = b.

    formula lem        : possession or not possession.
    formula dne        : not not possession implies possession.
    formula at_actual  : @actual(possession).
    formula q_possession : single possession.
    formula q_actual   : single possession implies @actual(possession).
}
```

| Item | Meaning |
|---|---|
| `state S [extends S1, ...] [knows W1, ...]` | a state of knowledge above `S1, ...` (S1 ≤ S), with the worlds `W1, ...` as well as those of `S1, ...` |
| `W1 sees W2, ... in S` | accessibility ≺_S |
| `same W1, W2, ... in S` | identification ∼_S |
| `holds P at W1, ... in S` | the valuation ν_S |
| `nominal A = W, ...` | the assignment of nominals to worlds |
| `formula Name : F` | a named formula |

Formulas use `and`, `or`, `implies`, `not`, `box` (□), `dia` (◊), `@a(F)`,
`top`, `bot` and `single p` (Q). A name is a nominal if it is declared with
`nominal`, and a proposition otherwise. A nominal can also be written `@a`,
which makes it visibly a nominal: `@actual`, `dia not @actual`,
`@actual(not possession)`.

The block `trial` defines `trial(M)`, the model, and `trial_formula(Name,
F)`, its formulas. The compiler checks that:
- every world named at a state is a world of that state;
- every nominal names a world of every state;
- every state extended is declared before;
- every `@a` names a declared nominal.

`ihl_problems` then only has the congruence conditions on ∼ left to check.

A Kelsenian normative system can also be turned into an IHL model, with
`kelsen_model` and the generated `s_model` and `a_model`. Chapter 8 ("$\mathcal{K}$ as a
model of intuitionistic hybrid logic") explains how.

**The operator Q.** The chapter defines Q by Qp = □◊p ∧ ∀q (□(p → q) ∨
□(p → ¬q)): "Q says that p denotes a singleton set" (p. 81). The quantifier
∀q ranges over propositions, so `single p` is evaluated by that meaning: p
holds at exactly one world, up to ∼, at the state and at every later one. In
the trial, `single possession` is false at s0 (possession is not yet
established anywhere) and true at s1, while `single pursuit` is false (it
holds at a and at b ∼ c). `single possession implies @actual(possession)`
is valid: once possession denotes a single world, that world is the actual
one.

**Departures.** The clauses above follow Braüner & de Paiva's birelational
semantics, as the chapter summarises it. The chapter does not give the
clauses for → and □ itself, so they should be checked against that paper.
Q is evaluated by its intended meaning, not by its second-order formula.
Models are finite. The chapter's topos semantics, of which these models are
the finite case, is not implemented.

### Agents and communication: `mkstate` and `comm_ihl_model`

A state can also be written `mkstate(S, Worlds, Same, Edges, Eqs, Val)`.
It adds two things for several agents over the same worlds:

```prolog
mkstate(S, Worlds, Same, Edges, Eqs, Val)
  Edges   iedge(D, Ag, Act, E): the agent Ag, by the action Act, goes from D to E
  Eqs     ieq(Ag, D, E):        the agent Ag cannot tell D from E
```

| Formula | Holds at (s, d) when |
|---|---|
| `ibox_act(Ag, Act, A)` ([Ag:Act] A) | at every t ≥ s and every e with an edge d -(Ag:Act)-> e at t, A holds at (t, e) |
| `idia_act(Ag, Act, A)` (⟨Ag:Act⟩ A) | for some edge d -(Ag:Act)-> e at s, A holds at (s, e) |
| `ibox_ag`, `idia_ag` ([Ag], ⟨Ag⟩) | the same, over every action of Ag |
| `iknow(Ag, A)` ($K_{\mathit{Ag}}$ A) | at every t ≥ s and every e that Ag cannot tell from d at t, A holds at (t, e) |
| `iep_dia(Ag, A)` | for some e that Ag cannot tell from d at s, A holds at (s, e) |

"Cannot tell from" is `ieq` for that agent, together with ∼, closed to an
equivalence (`ep_same`).

**No agent enters another agent's world.** All agents share the worlds of a
state. What differs is which relations each may follow: an agent follows
only the edges labelled with its own name, and knows only what holds in
every world it cannot tell apart. The operator @ (`iat`) reaches any world
from anywhere, but it carries no agent: it is the observer's question, not
an agent's access.

**Communication.** `comm_ihl_model` builds a model in which agents tell one
another propositions:

```prolog
comm_ihl_model(InitState, Worlds, Edges, Val, Obs, Steps, Noms, M)
  Obs     pr(Ag, Props): the propositions Ag observes at the start
  Steps   comm_step(Next, Sender, Receiver, Prop): Sender tells Receiver Prop,
          and Next is the state after it
```

1. At each state, the agent Ag cannot tell D from E exactly when D and E
   agree on every proposition Ag observes (`build_ieqs`).
2. An agent says only what it knows. So a `comm_step` can happen only in the
   worlds where the Sender knows `Prop`, and the Receiver, hearing it, learns
   that the actual world is one of them. The step makes a new state above
   the last one, in which the Receiver tells these worlds from the others;
   the pairs it cannot tell apart are the same or fewer.
3. So what an agent knows only grows along ≤, and `ihl_problems` checks that
   the result is a model.

Communication therefore does not give the Receiver the Sender's worlds: both
had the worlds all along. It removes the Receiver's uncertainty between
them, and never by more than the Sender knew.

**Who may say what.** If the Sender knows `Prop` in no world, the conversation
is impossible and `comm_ihl_model` fails. `comm_problems` says why, and also
checks a conversation against one world, the actual one:

```prolog
comm_problems("w2", Worlds, Val, Obs, Steps, Ps)
-- Ps = ["told: ann tells bob rain, which it does not know at w2"]
```

An agent can pass on what it has been told: after the step in which Eve tells
Bob that it rains, Bob knows it and may tell Ann.

**From the messages to the model.** The steps need not be written by hand.
The module `conversation` records what agents hear on their channels:

```prolog
accumulate lists, ihl, conversation.

type reads  msg -> string -> string -> o.          -- what a message claims, and who claims it
reads(argue(From, P, C, _), From, Prop) :- claim(P, C, Prop).

    recorder(Rec), trollope(T), livingston(L),
    serve_recorded(Rec, reads, trollope_handle, T, It),      -- instead of trollope_start(It)
    serve_recorded(Rec, reads, livingston_handle, L, Il),
    ...                                                      -- the conversation
    recorded(Rec, Hs), comm_steps(Hs, Steps)
```

- `claim` turns a proposition and its certainty into a name: `"malice"`, or
  `"not_malice"` for a negative certainty. A certainty of 0 claims nothing, and
  the message is not recorded.
- The receiver notes a message when it gets it, before it acts on it. So the record
  holds only messages that arrived, and a message comes after those that led to it.
- The message must say who sends it, since a channel does not.

**Departures and limits.**
- The checks are about knowledge, not belief: they compare what was said with
  `Obs` and `Val`. An agent whose belief is false can still send it;
  `comm_problems` then reports the step. For fallible belief, honest mistakes,
  and belief revision on conflicting testimony, see Chapter 16 (`doxalogos`).
- `Obs`, what each agent knows at the start, is written by hand.
- Only a proposition passes. Edges, decisions and values do not change;
  changing an agent's beliefs and intentions belongs to the agent layer
  (`set_belief`, `drop`, `intend`).

Example 5 at the end of this manual shows both layers on one exchange
between two judges.

---

## 12. Processes in practice: the module `processes`

`spawn P` starts a process and forgets it. The module `processes` is for
programs that need to know how a process ended, to stop it, or to limit its
time. The tables of all its predicates are in the language reference, §8.1 and
§8.2.

### Watching a process

`start P Pid` is `spawn P` with a handle. `await Pid O` waits for the process
and gives its outcome: `finished`, `failed Why` or `cancelled`.

```prolog
module watching.
accumulate processes.

type work  int -> channel int -> o.
work N Out :- X is 100 div N, Out ! X.

type report  outcome -> o.
report finished   :- print "finished\n".
report (failed W) :- printf "failed: %s\n" [s W].
report cancelled  :- print "cancelled\n".

main :-
    buffered 1 Out,
    start (work 4 Out) P, await P O, report O, Out ? X, print X, nl,
    start (work 0 Out) Q, await Q O2, report O2,
    start (nu c\ c ? _) R, cancel R, await R O3, report O3.
```

It prints:

```
finished
25
failed: integer division by zero
cancelled
```

The error in the second process did not stop the program: it ended that
process, and `main` learned why. It does not matter whether the process ends
before or after `await`.

The result comes back on a channel, not in a variable. A new process gets a
copy of its goal and cannot bind the variables of the clause that starts it:
`start (X is 6 * 7) P, await P _, print X` is an error. A variable that occurs
only inside the goal is local to it, and is fine. The channel `Out` has room for one message, so that the
process can leave its result there and end before anybody reads it.

### A failure that nobody watches

A failure is not silently lost. If nobody can learn of it any more, the program
reports it on the standard error output and ends with exit status 1:

```
Edoxa runtime error in process 2: the process failed
```

For `spawn P` that is at once, since there is no handle. For `start P Pid` it is
when the handle is no longer in use, or at the latest when the program ends. To
start a process whose failure is expected, use `start` and `await` it.

### Time limits

`after N` waits N milliseconds. As a branch of a choice it is a timeout, and
`within` puts a time limit on a whole goal:

```prolog
module limits.
accumulate processes.

main :-
    nu c\ ( (c ? X, print X, nl) + (after 50, print "no message\n") ),
    (within 50 (nu d\ d ? _) -> print "done\n" ; print "too slow\n"),
    nu r\ (within 1000 (Y is 6 * 7, r ! Y) | (r ? Z, print Z, nl)),
    supervise 2 (print "try\n", fail) O, print O, nl.
```

It prints:

```
no message
too slow
42
try
try
try
failed "the process failed"
```

`supervise 2 G O` runs `G` again when it fails, up to two more times, and gives
the last outcome.

Two things to know about `within`:

- Like `start`, it cannot bind variables. The example sends the result on `r`.
- It also stops a goal that computes without end, a few milliseconds late at
  most, unless the program was started with `--quantum 0`.

### Streams

A buffered channel lets a producer run ahead of its consumer, and closing it
tells the consumer that there is no more:

```prolog
module stream.
accumulate processes.

type produce  int -> channel int -> o.
produce N C :- (N = 0 -> close C ; C ! N, M is N - 1, produce M C).

main :-
    buffered 10 C,
    spawn (produce 3 C),
    each C (X\ (print X, nl)),
    print "closed\n".
```

It prints 3, 2, 1 and `closed`. `each C P` calls `P` for every message. A loop
of one's own can do the same, because `C ? X` fails once `C` is closed and
empty.

### Parts of a parallel composition

`P | Q` succeeds when both parts have succeeded. When one part fails, the whole
goal fails at once and the other part is cancelled, so a part that waits for a
message which will never come does not block the program.

---

## 13. Programs that talk to each other: the modules `net` and `http`

Channels connect the processes of one program. The module `net` connects
programs, over TCP, and sends Edoxa terms between them. This program is server
and client in one:

```prolog
module squares.
accumulate net.

kind request ::= square int | quit.
kind reply   ::= result int.

type answer  socket -> o.
answer S :-
    (receive_term S (square N) -> M is N * N, send_term S (result M), answer S
     ; close_socket S).

main :-
    listen "127.0.0.1" 0 L, spawn (serve_socket L answer),
    connect "127.0.0.1" (port_of L) S,
    send_term S (square 12), receive_term S (result N), print N, nl,
    send_term S quit, close_socket S, close_listener L.
```

It prints 144.

- `listen "127.0.0.1" 0 L` accepts connections from the same machine, on a free
  port, and `port_of L` is its number. A real server would give a fixed port.
- `serve_socket L answer` runs `answer S` as a process for every connection `S`.
  The process must close `S`.
- The kinds `request` and `reply` are the protocol. `receive_term` checks that
  what arrives is a term of the expected type, and fails if it is not, so a
  program at the other end cannot hand over ill-typed data.
- A `receive_term` that fails may also mean that the connection has ended.
  `io_error E` tells why.

Two programs that share a protocol put its kinds in a module that both
accumulate.

Channels cannot be sent over the network, so name passing (chapter 2) works only
inside one program. Between programs, send a name or a number, and let the
receiver look up what it stands for. For programs that are not written in Edoxa,
use `send_text`, `receive_line` and `receive_text`, perhaps with the module
`json`.

`connect` and `listen` neither encrypt nor authenticate. Listen on `"127.0.0.1"`
unless other machines have to connect, and then use encrypted connections:
`connect_tls Host Port S` and `listen_tls Host Port Cert Key L`, where `Cert` and
`Key` are the files of the server's certificate and key. Everything else stays the
same. `connect_tls` fails unless the server proves that it is `Host`. See the
reference, §14.4.

### Web services: the module `http`

The module `http` is a client of HTTP/1.1, over `http://` and `https://`. This
program asks the U.S. Geological Survey for the earthquake of Puebla, 19 September
2017:

```prolog
module quake.
accumulate lists, http, json.

main :-
    Url = "https://earthquake.usgs.gov/fdsnws/event/1/query?eventid=us2000ar20&format=geojson",
    (http_get_ok Url B ->
        string_to_json B J, at_json ["properties", "title"] J (jstr T), print T, nl
    ; io_error E, print E, nl),
    (http_get_within 3000 "https://earthquake.usgs.gov/nothing-here" R ->
        status_of R S, print S, nl
    ; io_error E2, print E2, nl).
```

It prints:

```
M 7.1 - 1 km S of Matzaco, Mexico
404
```

- `http_get_ok` fails unless the status is 2xx. `http_get` and `http_request`
  give every response, as `response Status Headers Body`; a 404 is an answer, not
  a failure.
- `http_get_within Ms` gives up after `Ms` milliseconds and closes the connection.
  Like every network operation, a request makes only its own process wait.
- A request that cannot be made (no such host, a refused connection, a
  certificate that does not prove the host) fails, and `io_error` says why.
- `http_request "POST" Url [pr "Content-Type" "application/json"] Body R` sends a
  body. Redirections are followed, up to 5.

See the reference, §14.5.

---

## 14. Maps, arrays, JSON, dates and CSV

### Maps and arrays

A list is searched from its beginning. A map finds the value of a key, and an
array an element by its position, in a few steps however large they are:

```prolog
module stock.
accumulate lists, maps, arrays.

type add  int -> int -> int -> o.
add N X Y :- Y is X + N.

main :-
    list_to_map [pr "pears" 2, pr "apples" 5] M,
    update_map "pears" (add 3) 0 M M1, put_map "figs" 1 M1 M2,
    (get_map "pears" M2 N -> print N, nl ; print "none\n"),
    map_to_list M2 L, print L, nl,
    print (map_size M), nl,                      -- M is as it was
    list_to_array ["a", "b", "c"] A, set_array 1 "x" A B, push_array "d" B C,
    array_to_list C Cs, print Cs, nl,
    (get_array 9 C _ -> true ; print "no element 9\n").
```

It prints:

```
5
[pr "apples" 5, pr "figs" 1, pr "pears" 5]
2
["a", "x", "c", "d"]
no element 9
```

Nothing is changed in place. `put_map` and `set_array` make a new map or array,
which shares most of its structure with the old one, and the old one can still be
used: `M` still has two entries at the end. This fits a language that backtracks,
and a process can send a map to another without either affecting the other.

`get_map` and `get_array` fail when there is nothing to find, so a default is
written `(get_map K M V -> ... ; ...)`. Use them in this way rather than testing
first.

### JSON and dates

```prolog
module order.
accumulate json, dates.

main :-
    (string_to_json "{\"buyer\": {\"name\": \"Ann\"}, \"items\": [1, 2.5]}" J ->
        at_json ["buyer", "name"] J (jstr Name), print Name, nl,
        json_to_string J T, print T, nl
     ; io_error E, print E, nl),
    (string_to_json "[1, 2" _ -> true ; io_error E2, print E2, nl),
    string_to_date "2026-12-16" D, add_days 30 D Due, weekday Due W,
    date_to_string Due S, printf "due %s, weekday %d\n" [s S, i W],
    (string_to_date "2026-02-30" _ -> true ; print "no such date\n").
```

It prints:

```
Ann
{"buyer":{"name":"Ann"},"items":[1,2.5]}
JSON, line 1: expected , or ]
due 2027-01-15, weekday 5
no such date
```

A JSON text becomes a term of the kind `json`, whose constructors (`jstr`,
`jint`, `jobj`, ...) can be matched like any others. `at_json` follows member
names to a value inside objects.

A value of a kind of your own needs no code to become JSON and to come back. `to_json` and
`from_json` go by its type:

```prolog
module orders.
accumulate json.

kind payment ::= cash | card string int.
kind order   ::= order string (list (pair string int)) payment.

type read_order  string -> order -> o.
read_order T O :- string_to_json T J, from_json J O.

main :-
    to_json (order "Ann" [pr "tea" 2, pr "cups" 6] (card "visa" 1234)) J, json_to_string J T, print T, nl,
    (read_order T (order Name _ _) -> print Name, nl ; true),
    (read_order "{\"order\": [\"Bob\", {\"tea\": \"two\"}, \"cash\"]}" _ -> true ; io_error E, print E, nl).
```

It prints:

```
{"order":["Ann",{"tea":2,"cups":6},{"card":["visa",1234]}]}
Ann
JSON, at ["order"][1]["tea"]: expected an integer, found the string "two"
```

The kind of `O` in `read_order` says what the text must hold, so a wrong text fails, and
`io_error` tells where. The reference has the table of forms (§14.3). To look at a large value,
print `term_to_text X`, which puts it on several indented lines.

A date is `date Y M D`. `string_to_date` and `date_to_days` fail for a day that
does not exist. Weekdays are numbered from Monday, 1, to Sunday, 7. A time is a
number of milliseconds since 1970 in UTC: `now T` gives it, and
`time_to_local T D` turns it into a date and a time of day in the local time zone.

### CSV, encodings and long texts

Much public data comes as CSV. The module `csv` reads it, with the quotes, the
doubled quotes and the line ends of RFC 4180:

```prolog
module towns.
accumulate lists, csv.

main :-
    Text = "town;people\nCuernavaca;366321\n\"Jojutla; centro\";57121\n",
    csv_rows_with ";" "utf8" Text Rows, csv_records Rows Recs,
    forall (member R Recs) (csv_field "town" R T, csv_field "people" R P, print (T ^ ": " ^ P), nl),
    print (rows_to_csv [["town", "note"], ["Jojutla", "said \"centro\""]]),
    (csv_rows "a,\"b\n" _ -> true ; io_error E, print E, nl).
```

It prints:

```
Cuernavaca: 366321
Jojutla; centro: 57121
town,note
Jojutla,"said ""centro"""
csv: line 1: a quoted field is not closed
```

`csv_records` pairs the names of the first row with the fields of every other
row. Files from government offices are often in Latin-1 or Windows-1252:
`read_csv_with ";" "latin1" "file.csv" Rows` converts them to UTF-8, as
`to_utf8 "latin1" T` does for any text.

A string knows its length, so `byte_at S I B`, `substring` and
`string_index_from Sub S From I` take the same time at the start of a text of
megabytes as at its end. A parser of one's own can walk through a text a byte at
a time: 2.3 MB in about 6 ms. `string_to_codes` and `codes_to_string` convert
between a string and its Unicode code points. See the reference, §14.0 and §14.6.

---

## 15. Finding errors: the debugger

Compile with `-g` and start the program in the debugger:

```sh
edoxac/build/edoxac -g edoxac/tests/debugger/trip.edoxa -o trip
edoxac/debug/edoxa-lldb trip
```

The program looks for a path, then lets two processes compute a divisor, which
turns out to be 0. `run` goes on until the error:

```
Edoxa error: integer division by zero
in halve/2 at trip.edoxa:26
(lldb) edoxa where
> #0   halve/2 at trip.edoxa:26
  #1   main/0 at trip.edoxa:38
(lldb) edoxa vars
X : int = 0
Y : int = _1
```

`halve` has received 0. `Y` is still unbound, which is why it has the name of a
variable. To see where the 0 comes from, start again, stop in the process and go
through its goals:

```
(lldb) b worker/3
(lldb) run
(lldb) edoxa processes
  main waits to send 10, in main/0 at trip.edoxa:35
* process 2 runs, in worker/3 at trip.edoxa:19
(lldb) edoxa next
worker/3 at trip.edoxa:20
-> 20       In ? X,
(lldb) edoxa next
worker/3 at trip.edoxa:21
-> 21       Y is X + N,
```

`edoxa step` enters predicates and follows the program from process to process;
`edoxa next` stays in the clause. The program backtracks as usual, and a
predicate that fails simply leads to the next clause that is tried, which makes
`edoxa step` a way to watch the search. All commands are in the language
reference, §13.6.

To see the whole search at once, let the program trace it. This works with every
program compiled with `-g`, without the debugger:

```
$ ./trip --trace=road
     1 call road "a" _11
     1 exit road "a" "b"
     2 call road "b" _13
     2 exit road "b" "c"
     3 call road "c" _15
     3 fail road "c" _15
     2 redo road "b" "c"
     2 exit road "b" "d"
["a", "b", "d"]
Edoxa runtime error: integer division by zero
```

From `b` the program first goes to `c`. No road leaves `c`, so `road` fails there,
the program returns to its choice at `b` (`redo`), and takes the road to `d`.
`--trace` alone reports all predicates of the program. See reference, §13.7.

---

## 16. Doxastic logic and belief revision: the module `doxalogos`

`ihl` (Chapter 11) models *knowledge*: `ieq` is an equivalence relation, so
$K_g \varphi \to \varphi$ always holds and `comm_ihl_model` refuses any message
the sender does not know to be true. `karo` (Chapter 6) evaluates `bel` and
`know` identically against a flat belief list, with no actual world to
distinguish them.

The module `doxalogos` adds **multi-agent doxastic-epistemic plausibility
models** (after Baltag & Smets and van Benthem). It separates veridical
knowledge ($K_g \varphi$) from fallible, revisable belief ($B_g \varphi$),
supports nested beliefs ($B_a B_b \varphi$) and conditional beliefs
($B_g^{\psi}\varphi$), and checks FIPA-ACL `inform` sincerity on the
`comm_step` lists produced by `conversation`.

**Division of labor with formal argumentation.** `doxalogos` complements—and
never replaces—formal argumentation (`atkinson`, `objections`) or Kelsenian
norms (`kelsen`). Formal argumentation governs the *public dialectical layer*
(which reasons justify a ruling, which arguments defeat which, and how
audiences rank values). `doxalogos` governs the *internal mental-state and
communication layer* (what parties, witnesses, and judges privately believe,
whether an assertion is truthful, honestly mistaken, or insincere, and how
their beliefs update upon hearing testimony or argument).

### Plausibility models

A model pairs the epistemic indistinguishability `ieq` of `ihl` with a
per-agent plausibility preorder `plaus`:

```prolog
accumulate lists, ihl, agents, doxalogos.

dmodel(Worlds, Val, EpEqs, Plaus)
  Worlds  list string: the possible worlds
  Val     list (pair string string): pr(Prop, World)
  EpEqs   list ieq:   ieq(Ag, W1, W2) — Ag cannot tell W1 from W2 (≈_Ag)
  Plaus   list plaus: plaus(Ag, W1, W2) — W1 is at least as plausible as W2 (≤_Ag)
```

`from_ihl_state(M, S, Plaus, DM)` projects any state `S` of an `ihl_model`
directly into a `dmodel` by attaching `Plaus`.

Within each epistemic cell $[w]_{\approx_g}$, the reflexive–transitive closure
`more_plaus` orders worlds from most plausible to least plausible;
`best_worlds` selects the minimal (most plausible) worlds of a cell.

### Formulas, satisfaction, and validation

Formulas of kind `df` combine `dprop`, `dtop`, `dbot`, `dnot`, `dand`, `dor`,
`dimp` with four modal operators:

| Formula | Notation | Holds at world `w` when |
|---|---|---|
| `dknow(Ag, A)` | $K_{\mathit{Ag}} A$ | `A` holds at every world in `Ag`'s epistemic cell $[w]_{\approx}$ |
| `dbel(Ag, A)` | $B_{\mathit{Ag}} A$ | `[w]_≈` has a non-empty set of most-plausible worlds and `A` holds at all of them |
| `dcbel(Ag, Cond, A)` | $B_{\mathit{Ag}}^{\mathit{Cond}} A$ | `A` holds at the most-plausible `Cond`-worlds in $[w]_{\approx}$ |
| `dsafe(Ag, A)` | $\Box_{\mathit{Ag}}^{\le} A$ | `A` holds at every world in $[w]_{\approx}$ at least as plausible as `w` |

`dsat(M, W, F)` checks satisfaction at a world `W`, and `dvalid(M, F)` checks
validity across all worlds of `M`.

`dox_problems(M, Ps)` checks the structural laws of a plausibility model: every
world named in `Plaus` exists in `Worlds`, `≤_Ag` is locally connected on each
epistemic cell, and every cell has at least one most-plausible world. When
`Ps = []`, `dbel` satisfies the full **KD45** axioms (**K**, **D**, **4**,
**5**) together with $K_g \varphi \to B_g \varphi$, while allowing false
beliefs ($B_g \varphi \land \neg\varphi$) whenever the actual world is not
among the most plausible.

### Dynamic belief revision

Unlike monotonic world elimination, plausibility upgrades revise beliefs even
when new information contradicts what an agent previously believed:

| Predicate | Operator | Effect on `Ag`'s plausibility order |
|---|---|---|
| `conservative_upgrade(M, Ag, Phi, M1)` | $\uparrow_{\mathit{Ag}} \varphi$ | Only the most-plausible `Phi`-worlds in each cell jump strictly to the top (fallible testimony / persuasion) |
| `radical_upgrade(M, Ag, Phi, M1)` | $\Uparrow_{\mathit{Ag}} \varphi$ | Every `Phi`-world becomes strictly more plausible than every `¬Phi`-world, keeping order within each group |
| `public_announce(M, Phi, M1)` | $!\varphi$ | Eliminates all `¬Phi`-worlds (hard veridical update; turns `Phi` into knowledge) |

### FIPA `inform` sincerity and `conversation` replay

`doxalogos` consumes the same `list comm_step` produced by `conversation`
(`comm_steps`). At an actual world `D`, `dox_speech_status(M, D, Sender, Prop, St)`
classifies an assertion into four mutually exclusive categories:

| `speech_status` | Condition at actual world `D` | Allowed by FIPA `inform`? |
|---|---|---|
| `truthful` | $B_{\mathrm{Sender}} P \land P$ | yes |
| `mistaken` | $B_{\mathrm{Sender}} P \land \neg P$ | yes (honest mistake) |
| `insincere` | $B_{\mathrm{Sender}} \neg P$ | no (lie / bad faith) |
| `ungrounded` | $\neg B_{\mathrm{Sender}} P \land \neg B_{\mathrm{Sender}} \neg P$ | no (bluff) |

- `dox_comm_run(M, D, Mode, Steps, MOut, Notes)` replays `Steps`, recording
  each `speech_note(Lbl, Sender, Receiver, Prop, Status)` and upgrading the
  receiver with `Mode` (`conservative` or `radical`).
- `dox_comm_problems(M, D, Mode, Steps, Ps)` reports every `insincere` or
  `ungrounded` step while permitting honest mistakes (`mistaken`).

### From `agents` to plausibility

To seed an agent's initial doxastic state from an `agent` block's graded
beliefs `<p, certainty>` without corrupting veridical `Obs`, `plaus_from_agent`
scores each world by summing `+C` for every proposition matching the world and
`-C` otherwise, then orders worlds by `score(W1) >= score(W2)`:

```prolog
plaus_from_agent(JudgeAgent, Worlds, Val, AgPs),
AgM = dmodel(Worlds, Val, Eqs, AgPs),
dox_problems(AgM, []).
```

### An example: fallible belief, revision, and sincerity

From `edoxac/tests/doxalogos_test.edoxa`, over three worlds (`w_cap`, `w_pur`,
`w_esc`) where `w_cap` is the actual world:

```prolog
-- Judge initially ranks w_pur < w_cap < w_esc (false belief: ~captured).
-- Witness ranks w_cap < w_pur (true belief: captured; knows pursued).
-- Bob ranks w_esc < w_pur < w_cap (honestly mistaken: believes escaped).
-- Eve ranks w_pur < w_esc < w_cap (believes ~captured; will lie).

dsat(M, "w_cap", dbel("judge", dnot(dprop("captured")))),            -- yes (false belief)
dsat(M, "w_cap", dbel("judge", dbel("witness", dprop("captured")))), -- yes (nested belief)
dsat(M, "w_cap", dcbel("judge", dprop("captured"), dprop("pursued"))), -- yes (conditional)

-- After conservative upgrade on hearing Witness, Judge revises without gaining K:
conservative_upgrade(M, "judge", dprop("captured"), M1),
dsat(M1, "w_cap", dbel("judge", dprop("captured"))),                 -- yes
dsat(M1, "w_cap", dnot(dknow("judge", dprop("captured")))),          -- yes

-- FIPA sincerity check allows Bob's honest mistake and flags only Eve's lie:
Steps = [ comm_step("m1", "witness", "judge", "captured"),
          comm_step("m2", "bob",     "judge", "escaped"),
          comm_step("m3", "eve",     "judge", "captured") ],
dox_comm_problems(M, "w_cap", conservative, Steps, Ps).
-- Ps = ["m3: eve tells judge captured (insincere: believes the contrary)"]
```

---

## 17. Metaprogramming: rules as data, checks and macros

A metaprogram works on programs. In Edoxa there are three ways, for three moments:

| When | What | With |
|---|---|---|
| before the program is compiled | a piece of program stands for another | `macro` |
| while it is compiled | the compiler runs goals and reports what they find | `check`, `never` |
| while it runs | a program reads, changes and runs its own rules | the module `meta` |

### Rules as data: the module `meta`

There is no new syntax here: a rule becomes a value, and is used as any value is. The rule

```prolog
adult X :- age X A, A >= 18.
```

is this term:

```prolog
rule "adult" [X] (both [atom "age" [X, A], atom ">=" [A, num 18]]) "adults.edoxa:7" []
--   name    arguments  body                                       place            because
```

Values in a rule are wrapped, so that those of all types fit in one list:

| In the program | As data |
|---|---|
| `18`, `1.5`, `"ann"` | `num 18`, `dec 1.5`, `txt "ann"` |
| `circle 1.5` (a constructor) | `app "circle" [dec 1.5]` |
| a variable `X` | a variable `X` |

Bodies are made of these:

| In the program | As data |
|---|---|
| `p X Y` | `atom "p" [X, Y]` |
| `G1, G2` | `both [G1, G2]` |
| `G1 ; G2` | `either [G1, G2]` |
| `not G` | `neg G` |
| `if A then B else C` | `cond A B C` |
| `X = Y` | `same X Y` |
| a fact, with no body | `both []` |

This program lowers an age limit in its own rules, and asks who would be an adult then:

```prolog
module adults.
accumulate lists, meta.
type age    string -> int -> o.
age "ann" 30.
age "bob" 17.
type adult  string -> o.
adult X :- age X A, A >= 18.

type lower  clause -> clause -> o.
lower R S :-
    if R = rule "adult" Xs (both [G, atom ">=" [A, num 18]]) Place Why
    then S = rule "adult" Xs (both [G, atom ">=" [A, num 16]]) Place Why
    else S = R.

main :-
    rules_of (adult _) Rs, print_rules Rs,
    theory_of (adult _) All, map lower All New,
    findall (N\ prove New (atom "adult" [txt N])) Ns, print Ns, nl,
    derive New (atom "adult" [txt "bob"]) D, print_derivation D.
```

It prints:

```
adult A :- age A B, B >= 18.
["ann", "bob"]
adult "bob"                               adults.edoxa:7
  age "bob" 17                            adults.edoxa:5
```

- `rules_of (adult _) Rs` gives the clauses of `adult`, and `theory_of (adult _) All` also those of all that it calls. The
  predicate is written out; `_` is enough for its arguments, since only the name matters.
- A rule is changed by matching it with a pattern. The program itself does not change: `New` is another list of rules.
- `prove Rs G` gives the solutions of `G` by the rules `Rs`, and `derive Rs G D` also how each was proved.

`examples/metaprogramming.edoxa` goes further, with a small interpreter. Reference: §14.8.

### Goals that the compiler runs: `check` and `never`

```prolog
check "text" :- goal.              -- an error of compilation if the goal has no solution
never "text %s" [X] :- goal.       -- an error for each solution; %s shows X
```

For example, for the program above:

```prolog
check "nobody is adult below 18" :- not (adult X, age X A, A < 18).
```

They need no `accumulate`. The goal may only compute: it cannot print, or read files or the clock. Chapter 8 uses `never` to find
norms that contradict each other. Reference: §14.9.

### Values of any type

| Goal | Module | |
|---|---|---|
| `T = to_tm X`, `from_tm T X` | `meta` | a value as data, in the form above, and back |
| `to_json X J`, `from_json J X` | `json` | the same for JSON (chapter 14) |
| `samples N Xs` | `samples` | `N` values of the type of `Xs`, the smallest first, for tests |
| `random_samples Seed N Xs` | `samples` | larger and odder ones; the same `Seed` gives the same values |
| `counterexample P X` | `samples` | a value for which `P` fails |

With a check, a property of a program is tried on many values each time it is compiled:

```prolog
module shapes.
accumulate lists, json, samples.
kind shape ::= circle real | box int int | group (list shape).

type survives  shape -> o.
survives X :- to_json X J, from_json J X.

never "%s is lost in JSON" [X] :- samples 300 Xs, member X Xs, not (survives X).

main :- samples 4 Xs, forall (member X Xs) (survives X, print X, nl).
```

```
circle 0.0
group []
circle 0.5
circle (-0.5)
```

### Macros: what a piece of program stands for

A macro says: where this is written, read that. It is replaced before names and types are looked at.

**A macro for a term** is written with `=`. After `macro` come its name and what follows it, the *pattern*; after `=` comes what it
stands for, the *body*:

```prolog
macro all_of [] = true.
macro all_of [G | Gs] = (G, all_of Gs).
macro table K V = (list (pair K V)).
```

It can be used wherever a goal, a term, a type or a whole clause can: `all_of [p X, q X]` is `p X, q X, true`, and
`type ages  table string int -> o.` declares a predicate of a list of pairs.

**A macro for declarations** has a block, and its use is an item of its own, as a `type` or a clause is:

```prolog
macro enum Name Cs {
    kind Name ::= Cs.
    func Name ## "_text"  Name -> string.
    Name ## "_text" X = term_to_string X.
}
enum light (green | amber | red).
```

The last line makes

```prolog
kind light ::= green | amber | red.
func light_text  light -> string.
light_text X = term_to_string X.
```

**Patterns.** Several macros can have one name. The first whose pattern fits is used, as with clauses.

| In a pattern | Fits |
|---|---|
| `X` | anything |
| `X` a second time | the same thing again |
| `_` | anything, which is not used |
| `owes`, `10`, `"a"` | this word, number or text |
| `[]`, `[X \| Xs]` | the empty list; a first element and the rest |

**Repetition** is recursion over a list, as in `all_of`.

**Names and texts.** In a body, `Name ## "_duties"` is one name made of two parts, and `#Name` is the name as a text. With `sale`
for `Name` they are `sale_duties` and `"sale"`.

**Operators.** If a pattern starts with a variable or a bracket, the word after it is an operator:

```prolog
macro A unless C = (if C then true else A).
macro (pr A B) as X = (A = X, B = X).
```

Then `print X unless X > 5` is a goal. Such an operator binds looser than `=` and `not` and tighter than the comma, and does not
chain. For another priority write `infix`, `infixl` (chains to the left) or `infixr` (to the right) and a number. The lower the
number, the tighter it binds: `*` has 400, `+` 500, `=` 700, `not` 900 and the comma 1000.

```prolog
macro infixl 500 A plus B = A + B.          -- 1 plus 2 plus 3  is  (1 plus 2) plus 3
macro infixr 960 A so B = (if A then B else true).
macro A ~> B = pr A B.                      -- of symbols, too
```

The word is then an operator in the rest of the module, and in the modules that accumulate it. The operators of the language,
such as `+`, and the words of the blocks, such as `within` and `when`, cannot be declared again.

**Blocks.** A block is a list, and the last argument: `set vowel string { "a". "e". }` is `set vowel string ["a", "e"].`
With words in the patterns this gives a notation of one's own:

```prolog
module orders.
accumulate lists.

macro A unless C = (if C then true else A).

kind duty ::= duty string string int.        -- who, what, within how many days

macro contract Name Parts {
    type Name ## "_duties"  list duty -> o.
    Name ## "_duties" (duties Parts).
}
macro duties [] = [].
macro duties [Who owes What within Days | Ps] = [duty #Who #What Days | duties Ps].

contract sale {
    seller owes delivery within 10.
    buyer owes payment within 30.
}

main :-
    sale_duties Ds,
    forall (member (duty Who What Days) Ds)
        (printf "%s: %s, %d days\n" [s Who, s What, i Days] unless Days > 20).
```

```
seller: delivery, 10 days
```

`examples/contracts.edoxa` has a longer version, in which a contract with only one party does not compile.

**Rules to remember**

- A macro is known from its definition on, and in the modules that accumulate its module.
- An argument of several words is put in parentheses: `all_of [p X]`, but `twice (f X)`.
- A variable that is only in the body never clashes with those of the program.
- A phrase starts with a name or a variable: `left 3 steps` can be fitted, `3 steps left` cannot.
- A macro only rewrites. `N + 1` in a body is computed when the program runs.
- A predicate is simpler for the reader. A macro is for what a predicate cannot do, such as making declarations.

`edoxac file.edoxa --check --expand` prints what the macros for declarations make, and an error in it names the macro. Reference:
§14.11.

## Appendix A. A suggested alternative syntax

> **Status:** a proposal for discussion. It is **not implemented**; Edoxa uses
> the notation described in the chapters above.

This appendix describes an alternative notation for Edoxa's connectives, in
which `.` means "and", `|` means "or" and `;` ends a clause, and compares its
readability with the current notation.

### The symbols

| Meaning | Current Edoxa | Alternative |
|---|---|---|
| and | `,` | `.` |
| or | `;` | `\|` |
| end of a clause | `.` | `;` |
| parallel composition | `\|` | a new symbol, e.g. `\|\|` |
| separator of arguments, list elements, agent items | `,` | `,` (unchanged: `f(a, b)`, `[a, b]`, `believe p, q`) |

### Side by side

```prolog
-- current
grandparent(G, C) :- parent(G, P), parent(P, C).
relative(X, Y) :- ancestor(X, Y) ; ancestor(Y, X).
abs(X, Y) :- ( X < 0 -> Y is 0 - X ; Y = X ).
det --> [the] ; [a].
consumer(C) :- C ? X, print(X), consumer(C).
main :- nu c\ (producer(c, 5) | consumer(c)).

-- alternative
grandparent(G, C) :- parent(G, P) . parent(P, C);
relative(X, Y) :- ancestor(X, Y) | ancestor(Y, X);
abs(X, Y) :- ( X < 0 -> Y is 0 - X | Y = X );
det --> [the] | [a];
consumer(C) :- C ? X . print(X) . consumer(C);
main :- nu c\ (producer(c, 5) || consumer(c));
```

### What would get better

- **`|` for "or" is widely understood.** It means "or" in BNF, in regular
  expressions and in C's `||`, and Edoxa already uses it for alternatives in
  `kind t ::= a | b`. Kinds, DCG alternatives and disjunction would share one
  symbol for one idea.
- **`.` for "and" reads like the π-calculus.** `C ? X . print(X) . consumer(C)`
  is almost literally the prefix notation `c(x).print(x).consumer(c)`. This
  fits Edoxa's central idea that a process is a goal and that "and" is
  sequencing.
- **`;` gives clause ends a distinct mark**, separate from punctuation inside
  clauses.
- **Each symbol would have one job.** Commas would only separate items
  (arguments, list elements, agent items).

### What would get worse

- **Familiarity.** Readers who know Prolog, λProlog or Mercury read `.` as
  "end" and `;` as "or". Code from the books Edoxa builds on (Miller & Nadathur;
  the Mercury and Prolog literature) would need translating, and mixing the
  two habits invites mistakes.
- **Parallel composition loses `|`.** `||` works, and it suggests "side by
  side", but the π-calculus's own symbol would then mean "or".
- **Dots in the middle of long bodies** look like sentence ends at first
  glance, especially with one goal per line:

  ```prolog
  pursue_n(N, K, K1, Es) :-
      deliberate(K, K0) .
      execute(K0, K2, E) .
      ( E = idle -> K1 = K2 . Es = [] | pursue_n(N - 1, K2, K1, Es1) . Es = [E | Es1] );
  ```

  One gets used to it, as to `;` in C, but it reads differently from the rest
  of the logic-programming family.
- **`|` in lists.** `[H | T]` keeps its meaning inside brackets, so readers
  see `|` mean "or" outside brackets and "the rest of the list" inside them.

### Technical feasibility

There is no real obstacle:

- with `;` as the clause terminator, `.` is free to mean "and", and no
  layout (indentation) rule is needed to tell the two apart;
- real numbers stay distinct: a real needs a digit right after the dot
  (`1.5`), while "and" is written `a . b` or `a.b` between goals;
- `-->`, `::=`, the abstraction `\` and `--` comments are unaffected.

The cost is in conversion: the lexer and the reader, the grammar document,
this manual, the library, the examples and tests, and the VS Code extension.

### Assessment

| Part | Readability |
|---|---|
| `.` for "and" | better for process and agent code; unusual for logic code |
| `\|` for "or" | better: consistent with BNF and with Edoxa's own kind declarations |
| `;` as the end of a clause | neutral |
| `\|\|` for parallel composition | acceptable, but departs from the π-calculus |

Overall, the alternative is consistent and slightly more readable for
**process and agent code**, and less familiar to readers with a **Prolog
background**, who include the sources Edoxa builds on. Which notation suits Edoxa
better depends on who its readers are.


---

## Appendix B. Semantic similarity between concepts (Wu-Palmer)

> **Status:** a suggestion for further analysis. It is **not implemented**,
> and no change to the compiler, the library or the examples will be made
> before the analysis of **knowledge graph embeddings** and **quiver
> representations** (see the end of this appendix) is done.

At present, Edoxa agents compare concepts only by unification: two desires, values
or factors are the same if and only if their names are identical. This
appendix sketches how a graded measure of similarity, Wu-Palmer similarity,
could be used in Edoxa, and what remains to be decided.

### The measure

Wu & Palmer (1994) measure the similarity of two concepts in a taxonomy (an
*is-a* hierarchy) by the depth of their **least common subsumer** (LCS), the
most specific concept that is an ancestor of both:

$$
\mathrm{sim}_{WUP}(c_1, c_2) = \frac{2 \cdot \mathrm{depth}(\mathrm{LCS}(c_1, c_2))}{\mathrm{depth}(c_1) + \mathrm{depth}(c_2)}
$$

where `depth` counts the nodes from the root (the root has depth 1).

- The value lies in (0, 1]; a concept compared with itself scores 1.
- It never reaches 0, since every pair shares at least the root.
- Pairs that meet deep in the hierarchy score higher than pairs that meet
  near the root.
- It uses only the structure of the taxonomy (no corpus statistics, unlike
  the measures of Resnik or Lin), and it is symmetric.

Example, with a small taxonomy of values:

```
value                      depth 1
└── wellbeing              depth 2
    ├── safety             depth 3
    │   └── security       depth 4
    └── health             depth 3
```

| Pair | LCS | Similarity |
|---|---|---|
| `safety`, `security` | `safety` (3) | 2·3 / (3+4) ≈ 0.86 |
| `security`, `health` | `wellbeing` (2) | 2·2 / (4+3) ≈ 0.57 |
| `safety`, `health` | `wellbeing` (2) | 2·2 / (3+3) ≈ 0.67 |

### A sketch in Edoxa

The measure fits Edoxa as an ordinary library module over an `isa` relation.
No change to the compiler would be needed; `int_to_real` from the built-ins
does the conversion.

```prolog
module taxonomy.
accumulate lists.

type isa     string -> string -> o.          -- isa(Child, Parent)
type depth   string -> int -> o.             -- the root has depth 1
type lcs     string -> string -> string -> o.
type wup     string -> string -> real -> o.

wup(C1, C2, S) :-
    lcs(C1, C2, L), depth(L, DL), depth(C1, D1), depth(C2, D2),
    S is 2.0 * int_to_real(DL) / int_to_real(D1 + D2).
```

`lcs` would collect the ancestors of both concepts and keep the shared
ancestor of greatest depth.

### Where it could be used

**In Atkinson's theory** ([atkinson.edoxa](../atkinson/atkinson.edoxa)):

| Place | Now | With similarity |
|---|---|---|
| AS1: matching desires and values (`desire`, `vlink`) | exact names | two agents with different vocabularies (`safety` and `security`) are treated as agreeing when the similarity is at least a threshold θ |
| Objections with an alternative desire *e* or value *w* (2f, 2g, 3c–3f, 4c, 4d) | the alternative is given by hand | the most similar desires or values, other than the target's, are proposed as candidate alternatives |
| Audiences in value-based argumentation frameworks | strict orderings of values | values that are close to each other could share a rank |
| Critical questions of AS2 | yes or no | the similarity could serve as a degree of confidence, or be cut back to yes/no by θ |
| Case-based reasoning (Atkinson & Bench-Capon 2005) | [pierson.edoxa](../atkinson/pierson.edoxa) reasons about a single case | with several precedents, they could be ranked by the similarity of their factors to the current case |

**In the process layer (π-calculus).** When an agent receives over a channel
a name it does not know, it could look for the closest concept in its own
taxonomy instead of failing:

```prolog
C ? Concept, not(known(Concept)),
best_match(Concept, Mine, S), S >= 0.8, ...
```

This would give agents a simple form of **ontology alignment** at the moment
they communicate: the mobile names of the π-calculus would get a semantic
fallback.

### Open decisions

1. **Source of the taxonomy:** hand-written `isa` facts for each example, or
   an external resource (e.g. WordNet) loaded at run time.
2. **The threshold θ:** global, per agent (a parameter of ⟨W, A, D, V⟩), or
   per audience.
3. **Library or language feature:** a plain library relation (no compiler
   change), or a built-in *soft unification* `X ~= Y` that succeeds when the
   similarity of `X` and `Y` is at least θ.
4. **First showcase:** which example should show it first.

### Analysis needed before going further

Wu-Palmer works only on a **tree or partial order** with a single relation
(*is-a*). Two more general frameworks should be analysed first, because they
may replace it or contain it as a special case:

- **Knowledge graph embeddings** (e.g. TransE, RESCAL, DistMult, ComplEx,
  RotatE): entities and relations of a multi-relational graph are mapped to
  vectors, matrices or rotations, and similarity becomes a geometric
  quantity. Questions: can the beliefs, desires and values of an agent be
  embedded this way, and does a vector similarity serve the uses above
  better than a taxonomic one? How would learned (numeric) embeddings sit
  with Edoxa's logical, proof-based semantics?
- **Quiver representations:** a knowledge graph is a quiver (a directed
  multigraph); a representation assigns a vector space to each vertex and a
  linear map to each arrow. Several embedding models can be read as
  representations of a quiver, and an *is-a* taxonomy is a particular
  quiver. Questions: does this give a common formal ground for the taxonomy,
  the embeddings and Edoxa's kinds and types; and can the communication structure
  of a system of agents (processes as vertices, channels as arrows) be
  studied with the same tools?

The outcome of that analysis decides whether Wu-Palmer is implemented as
described here, generalised, or replaced.

---

## Complete Examples

### Example 1: Autonomous Legal Agent (*Pierson v. Post* BDI Reasoning)

This program models a judge agent (`tompkins`) reasoning about the *Pierson v. Post* fox-hunting case using the BDI cycle. It demonstrates beliefs with certainty, actions with pre- and post-conditions, desires and values, intentions, and message-driven `execute` steps.

```prolog
module court.
accumulate lists.

kind fact ::= pursuit | possession | ownership | plaintiff | defendant.

kind command ::= decide (channel string)
               | ask fact (channel real)
               | act (channel event).

agent tompkins : fact receives command {
    believe pursuit, not possession.
    unknown ownership.

    action find_for_defendant post defendant, not plaintiff.
    action find_for_plaintiff pre ownership post plaintiff, not defendant.

    desire clear_law when not ownership, defendant.
    desire settled when plaintiff ; defendant.

    clear_law promotes less_litigation by 1.0.
    prefer less_litigation.

    intend settled.

    on(decide(Reply), K, K1) :-
        perform("find_for_defendant", K, K1),
        Reply ! "find_for_defendant".

    on(ask(P, Reply), K, K) :-
        world(K, W),
        cert(W, P, C),
        Reply ! C.

    on(act(Reply), K, K1) :-
        deliberate(K, K0),
        execute(K0, K1, E),
        Reply ! E.
}

type main o.
main :-
    tompkins(K),
    print("Initial agent state: "), print(K), nl,
    nu inbox\ nu r1\ nu r2\ nu r3\ (
        tompkins_start(inbox),
        inbox ! decide(r1),
        r1 ? Decision,
        printf("Decision rendered: %s\n", [s(Decision)]),
        inbox ! ask(defendant, r2),
        r2 ? Cert,
        printf("Certainty of defendant: %.1f\n", [r(Cert)]),
        inbox ! act(r3),
        r3 ? Event,
        print("BDI Execution Event: "), print(Event), nl
    ).
```

The program prints:
1. The agent's initial knowledge base.
2. `"find_for_defendant"` — the decision rendered.
3. `1.0` — the agent's certainty that `defendant` holds after the action.
4. `succeeded "settled"` — the agent's committed intention `settled` (plaintiff *or* defendant) has been achieved; `execute` returns `succeeded`.

The full version of this example is `edoxac/tests/court.edoxa`.

---

### Example 2: Concurrent Producer-Consumer with π-Calculus Name Passing

This program shows how π-calculus name passing works in Edoxa. The `worker` process receives `work` messages carrying a task integer and a fresh **reply channel** allocated by the caller. The caller allocates a fresh channel per request with `nu`, sends it inside the message, and then receives the result on that same channel — a classic mobile name pattern.

```prolog
module pipeline.
accumulate lists.

kind message ::= work int (channel int) | done.

type worker  channel message -> o.
worker In :-
    In ? Msg,
    (if (Msg = work Task Reply) then
        (Reply ! (Task * Task), worker In)
    else true).

type main o.
main :-
    nu job_ch\ (
        spawn (worker job_ch),
        nu res1\ nu res2\ (
            job_ch ! work 7 res1,
            res1 ? Ans1,
            printf("7^2 = %d\n", [i(Ans1)]),
            job_ch ! work 12 res2,
            res2 ? Ans2,
            printf("12^2 = %d\n", [i(Ans2)]),
            job_ch ! done
        )
    ).
```

Output:
```
7^2 = 49
12^2 = 144
```

---

### Example 3: A message to a judge and its reply (*Pierson v. Post*, Level 1)

This example follows one agent of [atkinson/pierson.edoxa](../atkinson/pierson.edoxa),
the judge `livingston`, through Level 1 of the hearing: *should fox hunting be
encouraged?* It shows what a message carries, how the agent reasons over it
with Atkinson's theory ([atkinson/atkinson.edoxa](../atkinson/atkinson.edoxa)), and
what it replies. A logical deduction at the end shows why the agent decides as
it does. The output quoted is the output of `make test` in `atkinson/`.

#### The agent

```prolog
agent livingston : fact uses case, public_minded {
    believe foxesKill.
    action encourageHunting pre foxesKill post hunting, fewerFoxes, farmersProtected.
    prefer publicBenefit > lessLitigation > economicBenefit.
}
```

From the templates `case` and `public_minded` it also gets the facts of the
case, the desires (e.g. `lessThreat when fewerFoxes, farmersProtected`) and the
value links (e.g. `lessThreat promotes publicBenefit`). Together they form
Atkinson's agent ⟨W, A, D, V⟩ with an audience (an ordering of values).

At every level the court sends each judge three messages. Each carries the
reply channel `Court` and the channel `FW` of the framework server: channel
names are passed as data (π-calculus mobility).

#### Message 1: `propose`

```prolog
iL ! propose(["encourageHunting", "discourageHunting"], fw, replies)
```

```prolog
on(propose(Actions, FW, Court), K, K) :-
    solutions(X\ sigma A\ (member(A, Actions), as1(K, A, X)), Ps),
    agent_name(K, N), post_all(FW, N, Ps),
    Court ! done(K).
```

`as1` looks for an action whose preconditions can be assumed (`sat_a`), whose
result brings about the goal of a desire (`brings_about`), and whose desire
promotes a value. For livingston only `encourageHunting` qualifies. It posts

```
A1  AS1 by livingston [publicBenefit] in circumstances {foxesKill} perform encourageHunting,
    resulting in {hunting, fewerFoxes, farmersProtected}, which realises lessThreat,
    which promotes publicBenefit
```

and replies `done(K)` with its knowledge unchanged.

*Theory used:* the argument scheme **AS1** (Atkinson, Bench-Capon & McBurney)
and the satisfaction of Definition 6 (`sat_s`, `sat_a`).

#### Message 2: `challenge`

```prolog
iL ! challenge(fw, replies)
```

The agent asks the server for a snapshot of the framework (`snapshot` sends
`get(r)` on a fresh channel `r`), then tries every objection type on every posted
argument: `objection_to(K, Debated, X, Y)` calls `holds(T, K, ...)`. It posts the
objections that hold in its own beliefs and replies `done(K)`. Among them:

| Posted objection | Type | Critical question |
|---|---|---|
| A4 "humaneness is not a legitimate value" (on banks) | 16 | is the value legitimate? |
| A8 "discourageHunting will not have the consequences {…fewerFoxes…}" (on trollope) | 2b | does the action have the stated consequences? |
| A11 "the result of discourageHunting will not realise lessThreat" | 3a | will the action bring about the goal? |
| A12 "alternative action encourageHunting realises the same goal lessThreat" | 6 | is there an alternative action? |

*Theory used:* the **objections to AS1 and their pre-conditions in terms of
beliefs and desires** (`objection_type`, `holds`).

#### Message 3: `decide`

```prolog
iL ! decide([L, T, B, A],
            [pr("encourageHunting",  "huntingEncouraged"),
             pr("discourageHunting", "huntingDiscouraged")],
            fw, replies)
```

This message also carries whole agent states (values of kind `agent fact`).

```prolog
on(decide(Agents, Choices, FW, Court), K, K2) :-
    Choice = choose(Agents, snapshot(FW), K),
    perform(Choice, K, K1),
    (memb(pr(Choice, D), Choices), not(D = "") -> adopt(D, K1, K2) ; K2 = K1),
    Court ! decided(K2, Choice).
```

1. `evaluate`: livingston is the audience of the framework. It entertains an
   objection only if it could make it itself (`entertains`); an objection succeeds
   unless the value of the argument objected to is preferred (`defeats`); the grounded
   and preferred extensions give the accepted arguments.
2. Result:
   ```
   IN   A1  AS1 by livingston  [publicBenefit] ... perform encourageHunting ...
   OUT  A2  AS1 by banks       [humaneness]    ... perform discourageHunting ...  <- A1,A4,A7,A12
   OUT  A3  AS1 by trollope    [publicBenefit] ... perform discourageHunting ...  <- A1,A8,A11,A12
   => choose encourageHunting
   ```
3. `choose` picks the action with the best accepted argument for it.
4. `perform` adds the effects of the action to the agent's beliefs; `adopt`
   activates the derived desire `huntingEncouraged`.

The reply is

```prolog
replies ! decided(K2, "encourageHunting")
```

where `K2` is the agent's new state: its loop continues with it, and the
conclusion becomes a premise at Level 2.

*Theory used:* **value-based argumentation frameworks** (Bench-Capon 2003)
evaluated for an audience, and **legal case-based reasoning as practical
reasoning** (Atkinson & Bench-Capon 2005, Table II).

The four judges receive the same messages and see the same framework; they
decide differently only because their beliefs and value orderings differ:

| Judge | Values | Level 1 reply |
|---|---|---|
| livingston | publicBenefit > lessLitigation > … | `decided(_, "encourageHunting")` |
| tompkins | lessLitigation > economicBenefit | `decided(_, "none")` |
| banks | humaneness > publicBenefit > … | `decided(_, "discourageHunting")` |
| trollope | publicBenefit > …, believes hunters preserve foxes | `decided(_, "discourageHunting")` |

#### Why livingston decides so: a deduction

Two claims explain the result:

- **(a)** Trollope's argument A3 is OUT for livingston. Its defeaters are A1,
  A8 (2b), A11 (3a) and A12 (6); A8 alone, or A11 alone, suffices.
- **(b)** The other judges' objections to A1 (A14, A15, A16, …) are not
  entertained by livingston: `holds(T, livingston, …)` finitely fails for
  them. It is the same relation livingston used to post its own objections.

`not` is negation as failure. All the goals below are ground when called, so
a finite failure proves the negation under the closed-world reading (Clark's
completion).

**Premises** (livingston's knowledge after merging the templates; certainty
c ∈ [−1, 1]):

| | |
|---|---|
| P1 | c(foxesKill) = 1, c(fewerFoxes) = −1, c(farmersProtected) = −1, c(hunting) = 0, c(foxesPreserved) = 0 |
| P2 | encourageHunting_L: pre {foxesKill ≥ 1}, post {hunting := 1, fewerFoxes := 1, farmersProtected := 1} (its own action replaces the template's) |
| P3 | discourageHunting_L: pre {}, post {hunting := −1} (from the template) |
| P4 | lessThreat ≡ fewerFoxes ∧ farmersProtected |
| P5 | lessThreat promotes publicBenefit; pestsPreserved demotes publicBenefit; no link to humaneness |
| P6 | audience: publicBenefit > lessLitigation > economicBenefit |

**Rules** (as in `agents.edoxa` and `atkinson.edoxa`):

- known(W, p ≥ t) ⇔ c_W(p) ≥ t; assumable(W, p ≥ t) ⇔ c_W(p) ≥ 0 (t > 0)
- sat_a(W, Cs) ⇔ every C ∈ Cs is assumable; sat_s likewise with known
- true_in and possible_in: conjunctions componentwise, literals by known and
  assumable respectively
- W^a: W with the effects p := x of the action a
- brings_about(W, a, F) ⇔ true_in(W^a, F) ∧ ¬true_in(W, F)
- 2b: holds(2b, K, pos(A, …, Post)) ⇐ ¬sat_a(W_K^A, Post)
- 3a: holds(3a, K, pos(A, D, …)) ⇐ ¬possible_in(W_K^A, goal(D))
- 6: holds(6, K, pos(A, D, …), B) ⇐ B ≠ A ∧ sat_a(W_K, pre(B)) ∧ brings_about(W_K, B, goal(D))
- 3d: holds(3d, …, E) ⇐ realises_instead(K, A, D, E), which requires ¬possible_in(W_K^A, goal(D))
- entertains: the audience K includes objection(T, X, …) ⇔ K ⊢ holds(T, K, X, …)

**The two worlds livingston computes** (from P1–P3):

- W_d = W_L^discourageHunting: hunting = −1, fewerFoxes = −1, farmersProtected = −1
- W_e = W_L^encourageHunting: hunting = 1, fewerFoxes = 1, farmersProtected = 1, foxesPreserved = 0

**The arguments:**

- A3 = pos(discourageHunting, lessThreat, publicBenefit, {}, {hunting = −1, fewerFoxes = 1, farmersProtected = 1}), trollope's claim
- A1 = pos(encourageHunting, lessThreat, publicBenefit, {foxesKill}, {hunting = 1, fewerFoxes = 1, farmersProtected = 1})

**1. Livingston entertains A8, A11 and A12.**

*A8 (2b on A3).* holds(2b, L, A3) requires ¬sat_a(W_d, {hunting ≤ −1,
fewerFoxes ≥ 1, farmersProtected ≥ 1}). sat_a needs c_{W_d}(fewerFoxes) ≥ 0,
but c_{W_d}(fewerFoxes) = −1 (P1, P3). So sat_a fails and ¬sat_a succeeds. ∎
In livingston's model, discouraging hunting does not reduce the foxes; in
trollope's it does.

*A11 (3a on A3).* It requires ¬possible_in(W_d, fewerFoxes ∧
farmersProtected). The conjunction needs c_{W_d}(fewerFoxes) ≥ 0, which is
false (−1). So ¬possible_in succeeds. ∎

*A12 (6 on A3, B = encourageHunting).*
1. encourageHunting ≠ discourageHunting. ✓
2. sat_a(W_L, {foxesKill ≥ 1}): 1 ≥ 0. ✓
3. true_in(W_e, lessThreat): 1 ≥ 1 and 1 ≥ 1. ✓
4. ¬true_in(W_L, lessThreat): −1 ≥ 1 is false. ✓
5. By 3 and 4 brings_about holds, so holds(6) holds. ∎

**2. Each of them defeats A3.**

| | Edge to A3 | Succeeds for the audience |
|---|---|---|
| A8 | type 2b has stance *con*, so it is `objects_to_target`; its target is A3 | value_of(A8) = "" (factual): the exception "both values set and A3's preferred" cannot apply. **Defeats** |
| A11 | the same (type 3a) | factual. **Defeats** |
| A12 | type 6 has stance pro(encourageHunting), so it is not a target objection, but `conflicts` holds: pro(enc) against pro(disc), `incompatible` since hunting := +1 and −1, 1·(−1) < 0 | value_of(A12) = value_of(A3) = publicBenefit; prefers(P6, publicBenefit, publicBenefit) fails (the order is strict). **Defeats** |

**3. A3 is OUT.** In the grounded labelling an argument is IN when all its
defeaters are OUT, and OUT when some defeater is IN. Nothing defeats A8: no
objection targets it, and `conflicts` and `objects_to_action` only apply to an
argument with a *pro* stance, while A8's stance is *con*. So A8 is IN in round
1 (A11 likewise), and in round 2 A3 has an IN defeater: it is OUT. ∎

**4. Livingston drops A14, A15 and A16.**

*A14 (2b on A1).* It requires ¬sat_a(W_e, {hunting ≥ 1, fewerFoxes ≥ 1,
farmersProtected ≥ 1}). In W_e all three are 1 ≥ 0, so sat_a succeeds and
¬sat_a fails. 2b has no other clause, so holds fails: A14 is not entertained. ∎
Banks and tompkins can make the objection: their encourageHunting has only
post {hunting}, so in their W_e fewerFoxes stays −1.

*A15 (3a on A1).* It requires ¬possible_in(W_e, lessThreat), but possible_in
succeeds (1 ≥ 0 twice). holds fails. ∎

*A16 (3d on A1, E = pestsPreserved).* realises_instead contains the same
subgoal ¬possible_in(W_e, lessThreat), which fails as in A15. (Also
brings_about(W_L, enc_L, foxesPreserved) fails: c_{W_e}(foxesPreserved) = 0 < 1.) ∎
Trollope makes the objection: its encourageHunting has post {hunting, foxesPreserved}.

The remaining objections to A1 fail as well:

| Objection on A1 | Subgoal that fails for livingston |
|---|---|
| A10 (1a) | ¬sat_s(W_L, {foxesKill ≥ 1}): 1 ≥ 1 |
| A13 (16) | ¬prom(L, publicBenefit, lessThreat): P5 has the link |
| A18 (3f), A20 (9) | prom(L, humaneness, moreSuffering, P < 0): no humaneness link (P5) |
| A19 (6, B = disc) | brings_about(W_L, disc_L, lessThreat): c_{W_d}(fewerFoxes) = −1 |
| A21 (8, E = pestsPreserved) | brings_about(W_L, enc_L, foxesPreserved): c_{W_e}(foxesPreserved) = 0 |

**Corollary: A1 is IN.** Since every objection to A1 is dropped, its only
defeaters are A2 and A3 (by `conflicts`). A4 (16 on A2) is entertained, as
¬prom(L, humaneness, lessSuffering) succeeds; it is factual and undefeated,
so it is IN in round 1 and A2 is OUT in round 2. A3 is OUT in round 2 (step
3). In round 3 both defeaters of A1 are OUT, so A1 is IN and livingston
chooses `encourageHunting`, as the program prints.

**Machine check.** Every step was checked by querying livingston's `holds/6`,
`edge/3` and `defeats/3` directly, with the judges of `pierson.edoxa`:

```
A8   holds(2b, livingston, A3): PROVABLE
A11  holds(3a, livingston, A3): PROVABLE
A12  holds(6,  livingston, A3, b=encourageHunting): PROVABLE
A14  holds(2b, livingston, A1): fails (not entertained)
A15  holds(3a, livingston, A1): fails (not entertained)
A16  holds(3d, livingston, A1, e=pestsPreserved): fails (not entertained)
A10, A13, A18, A19, A20, A21:   fails (not entertained)
edge(A8,A3): yes   edge(A12,A3): yes
defeats(A8,A3): yes   defeats(A12,A3): yes
```

### Example 4: The resolution in words (*Pierson v. Post*, all three levels)

[case_study/pierson_post.edoxa](../case_study/pierson_post.edoxa) solves the case
with four judges, as agent blocks, over three levels:

- Livingston and Tompkins, who sat on the court;
- Banks and Trollope, the hypothetical judges of Atkinson & Bench-Capon.

After the hearing, the program prints each judge's opinion in words to
standard output. This example shows how those words are made. Every word is
a string written in the program. The computed rulings only choose which
strings appear and in what order.

#### The words: phrase tables

The decision names, value names, level questions and judges' roles are
turned into words by functions defined by equations. The first one:

```prolog
func decision_words  string -> string.
decision_words "encourageHunting"  = "fox hunting is to be encouraged".
decision_words "discourageHunting" = "fox hunting is to be discouraged".
decision_words "findOwnership"     = "ownership is established".
decision_words "findNoOwnership"   = "there is no ownership".
decision_words "findPlaintiff"     = "judgment for the plaintiff, Post".
decision_words "findDefendant"     = "judgment for the defendant, Pierson".
decision_words "none"              = "no side is taken".
```

`value_words`, `level_question` and `role_words` are written the same way.
The texts of the arguments are the strings of the `argument` facts (Part 2
of the program), and `arg_words` puts an argument's text, name and value
together.

#### The choice: what the rulings decide

For each level, a judge's ruling carries:

- its decision `D`;
- the arguments it accepts (`In`) and rejects (`Out`);
- its knowledge `K`.

The argument the decision rests on is chosen by the same rule
`evaluate_level` used to decide: the accepted argument for `D` whose value
ranks best in the judge's ordering.

```prolog
-- The deciding argument: the accepted argument for the decision whose value
-- ranks best in the judge's ordering (the rule of evaluate_level)
type deciding  agent fact -> list string -> string -> string -> o.
deciding K In D Id :-
    findall (P\ sigma N\ sigma R\ (member N In, decision_of N = D,
                                   R = vrank K (value_of_arg N), R < 99, P = pr R N)) Ps,
    sort Ps (pr _ Id :: _).
```

Then `explain_level` prints the level:

- the question and the decision;
- the deciding argument;
- each rejected argument for another decision, with the accepted arguments
  that defeat it, found with `defeats`.

```prolog
-- One level of a judge's opinion: the decision, the argument it rests on,
-- and each rejected argument for another decision with what defeated it
type explain_level  int -> ruling -> o.
explain_level L (ruling _ In Out _ D K _) :-
    printf "    %s\n      Decision: %s.\n" [s (level_question L), s (decision_words D)],
    ( D = "none" ->
        print "      Because: no accepted argument for a decision argues from a value in the judge's ordering.\n"
    ; deciding K In D Id,
      printf "      Because: %s.\n" [s (arg_words Id)] ),
    forall (member Y Out, not (decision_of Y = ""), not (decision_of Y = D)) (
        printf "      Rejected: %s,\n" [s (arg_words Y)],
        findall (X\ (member X In, objects_to X Y _, defeats K X Y)) Xs0, remove_dups Xs0 Xs,
        forall (member X Xs) (printf "        defeated by %s\n" [s (arg_words X)])).
```

`opinion_of` prints a judge's role and its values, best first, then the
three levels. `opinions` prints the judgment, from the court record written
in the program, then the four opinions and a closing note.

#### The output

The opinion of the court, as the program prints it (from
[case_study/expected/pierson_post.out](../case_study/expected/pierson_post.out)):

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
```

Livingston, Banks and Trollope follow in the same form. The section ends
with the program's note:

```
  Note: every word of this section is a string written in pierson_post.edoxa: the texts of the
  arguments, the phrase tables decision_words, value_words, level_question and role_words,
  the names of the agents, arguments and values, and the sentence templates. The program
  chooses and combines them from the rulings it computed; it adds no other words.
```

#### What it does not do

- **It does not write prose.** It cannot rephrase, summarise or connect
  sentences beyond its templates.
- **Arguments for the judge's own decision are not listed as rejected.** An
  objection between two such arguments questions a reason, not the decision.
  Livingston's Arg8 and Arg9 at Level 3 are an example.
- **"No side is taken" has one meaning only.** It is printed when no
  accepted argument for a decision argues from a value in the judge's
  ordering. Tompkins at Level 1 is the example: Tompkins accepts Alt, but its
  value, public benefit, is not in his ordering.

### Example 5: Two judges confer (*Pierson v. Post*, exploratory)

This example explores a scenario that the case study does not implement. In
`pierson_post.edoxa` the judges hear each other's arguments in the hearing, but
their beliefs never change, and in its IHL model the field of `ieq` is empty
(`mkstate N Worlds nil Edges nil Val`): no judge communicates knowledge to
another. The separate program
[case_study/conference.edoxa](../case_study/conference.edoxa) shows that the
present Edoxa can do it, in both layers. `pierson_post.edoxa` is unchanged.

#### The agents and the persuasion rule

```prolog
kind msg ::= confer (channel msg) (channel string)   -- talk to this colleague, then say done
           | argue string fact real (channel string)  -- who, and its view on a fact
           | report (channel (agent fact)).

template judge : fact receives msg {
    ...
    on(confer(Peer, Done), K, K) :-
        agent_name K Me, world K W, cert W malice C,
        nu ack\ (Peer ! argue Me malice C ack, ack ? _), Done ! "done".
    on(argue(_, P, C, Ack), K, K2) :-
        world K W, cert W P C0,
        ( C0 = 0.0, not (C = 0.0) ->
            set_belief W P C W1, with_world K W1 K1,
            ( C > 0.0 -> drop "forDefendant" K1 K1b, commit_to "forPlaintiff" ["findPlaintiff"] K1b K2
            ; K2 = K1 )
        ; K2 = K ),
        Ack ! "heard".
    ...
}

agent trollope : fact uses judge { believe malice. }
agent livingston : fact uses judge {
    unknown malice.
    intend forDefendant by [findDefendant].
}
```

- `confer(Peer, Done)` carries a channel: the inbox of a colleague. This is
  name passing. The judge who receives it then talks to that colleague
  directly.
- `argue` is the persuasion rule, the simplest one: a judge with no view
  (certainty 0) adopts a colleague's view, drops its intention to find for
  the defendant and commits to finding for the plaintiff.
- `commit_to` is a one-line wrapper of the library's `intend`, defined
  outside the block, because `intend` is a keyword inside an agent block.

#### The conference and the model

```prolog
nu rec\ nu it\ nu il\ (
    recorder rec, trollope T, livingston L,
    serve_recorded rec reads trollope_handle T it,
    serve_recorded rec reads livingston_handle L il,
    nu r\ (il ! report r, r ? L0), show "livingston before" L0,
    nu d\ (it ! confer il d, d ? _),
    nu r\ (il ! report r, r ? L1), show "livingston after " L1,
    recorded rec Hs),
comm_steps Hs Steps, printf "  heard: %s\n" [s (term_to_string Hs)],
Worlds = ["w_malice", "w_innocent"],
Val = [pr "malice" "w_malice", pr "not_malice" "w_innocent"],
Obs = [pr "trollope" ["malice"], pr "livingston" []],
comm_problems "w_malice" Worlds Val Obs Steps [],      -- trollope knew what it said
comm_ihl_model "before" Worlds [] Val Obs Steps [pr "actual" "w_malice"] M,
```

#### The output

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

#### What it does not do

- **What the judges know at the start is written by hand.** The steps of the
  model come from the messages, but `Worlds`, `Val` and `Obs` do not come
  from the judges' beliefs.
- **The order is fixed by hand.** Messages are synchronous: two judges that
  send to each other at the same moment both wait, and the runtime reports
  a deadlock.
- **The persuasion rule is the modeller's.** Edoxa provides the means (channels,
  `set_belief`, `drop`, `intend`, `comm_step`), not when a judge should be
  persuaded.
- **The paper's results are not kept automatically.** If judges change
  their beliefs in conference, their decisions may differ from Atkinson &
  Bench-Capon's.

---

## Appendix C. Edoxa compared with OCaml

Edoxa and OCaml look alike in their types and differ in how programs run.
OCaml is a functional language: a program computes values, and may use
mutable state and effects. Edoxa is a logic language: a program states
relations, and running it means proving a goal. Its logic comes from
λProlog, its analysis of modes and determinism resembles Mercury, and its
processes come from the π-calculus.

### What they share

- **Types in ML notation.** `type producer channel int -> int -> o.` uses
  curried, right-associative arrows, as in OCaml. Type constructors take
  parameters: `kind tree A : type -> type` corresponds to OCaml's `'a tree`.
- **Algebraic data.** A kind with constructors,
  `kind fact ::= p | q | r.`, does the work of an OCaml variant type,
  `type fact = P | Q | R`.
- **Abstractions.** `X\ body` is Edoxa's `fun x -> body`, and predicates are
  passed as arguments, like functions in OCaml.
- **Compilation to native code.** `edoxac` compiles through LLVM; OCaml has
  its own native back end.
- **Modules.** Edoxa has `module`, `accumulate` and `import` (§4), which are much
  simpler than OCaml's modules: there are no signatures and no functors.

### Where they differ

| | **OCaml** | **Edoxa** |
|---|---|---|
| Paradigm | functions, evaluated to values | relations, proved by clauses, unification and backtracking |
| Truth | `bool` is an ordinary value | `o` is the type of propositions; a name whose type ends in `-> o` is a predicate (§1) |
| Abstractions | closures, which cannot be inspected | λ-terms are data: unification looks inside them (higher-order abstract syntax) |
| Logical connectives | none | `pi`, `sigma`, `=>` (a local assumption) |
| Modes and determinism | not applicable | inferred by the compiler; written by hand only in `extern` blocks (`det`, `semidet`, …) |
| Concurrency | a library: `Event` (synchronous channels in the style of Concurrent ML), domains, effects, Eio | part of the language: `C ! V`, `C ? X`, `P \| Q`, `(P) + (Q)`, `nu`, `bang`, `after N`, `spawn` (§2) |
| Channels | typed | typed: a message of the wrong type is a compile-time error |
| Scheduling | domains run in parallel, in an order that may change between runs | processes take turns and runs are repeatable; `--workers N` uses several cores, and the order of messages may then differ |
| Libraries for agents | none | Atkinson's agents, `karo`, `bratman`, `cl`, `kelsen`, `hybrid`, `ihl`, `doxalogos` |
| Maturity | decades of use; opam, GADTs, mutable state, exceptions | a research language with one compiler and its own runtime |

### The same program in both

The producer and consumer of §2 (`edoxac/tests/procs.edoxa`):

```prolog
producer(C, 0) :- C ! 0.
producer(C, N) :- N > 0, C ! N, M is N - 1, producer(C, M).

consumer(C, Acc) :- C ? X, (X = 0 -> printf("sum %d\n", [i(Acc)]) ; A is Acc + X, consumer(C, A)).

main :- nu c\ (producer(c, 5) | consumer(c, 0)).     -- prints "sum 15"
```

In OCaml, with the `Event` module of the `threads` library:

```ocaml
let rec producer c n =
  Event.sync (Event.send c n);
  if n > 0 then producer c (n - 1)

let rec consumer c acc =
  match Event.sync (Event.receive c) with
  | 0 -> Printf.printf "sum %d\n" acc
  | x -> consumer c (acc + x)

let () =                                              (* prints "sum 15" *)
  let c = Event.new_channel () in
  let t = Thread.create (producer c) 5 in
  consumer c 0;
  Thread.join t
```

The model of communication is the same: typed channels, and a send waits
for its receive. The difference is where it lives. In OCaml it is a library
added to a functional language, and the program creates and joins threads
itself. In Edoxa a process is a goal, so `nu`, `|`, `!` and `?` combine
freely with logic: a guard can be a logical test, and a query can run
inside a process.

### When to choose which

OCaml suits general-purpose programs that need speed, tools and libraries.
Edoxa suits programs about agents: what they believe and intend, what they
are obliged to do, and what they tell each other. There it provides
inference, agents as processes and their messages in one typed language,
instead of a logic engine joined to a library for concurrency.

---

## Appendix D. Multi-agent stack, ecosystem, and comparison with existing systems

This appendix documents the multi-agent, compiler, ecosystem, and tooling
extensions added to Edoxa and compares them directly with existing languages
and frameworks.

### D.1. Overview of added modules and tooling

| Layer | Module / Tool | Capabilities |
|---|---|---|
| Reactive BDI | `edoxac/lib/bdi_cycle.edoxa` | Annotated beliefs (`bel_entry`), AgentSpeak-style events (`+bel`, `-bel`, `+!goal`, `-!goal`), context-guarded plans, round-robin intention stacks, automatic failure recovery |
| Shared environments | `edoxac/lib/artifacts.edoxa` | Concurrent π-calculus artifact servers, observable properties, `focus`/`unfocus` signal broadcasting (via buffered subscriber channels), workspace registry |
| Organizations | `edoxac/lib/moise.edoxa` | Moise Structural (`role_spec`, transitive `role_sub`, compatibility/cardinality), Functional (`goal_tree`: leaf/seq/par/choice, missions, schemes), and Normative bridge (`moise_to_kelsen` → `kelsen.lorder`) |
| FIPA interop | `edoxac/lib/fipa.edoxa` | Declared `ont_map` translations, `ont_total`/`ont_injective`/`ont_strongly_translatable` checks, `translate_msg` on receipt, `acl_to_heard` bridge to `conversation`, FIPA-ACL `inform`/`request`/`agree`/`refuse` preconditions |
| ASP bridge | `edoxac/lib/asp.edoxa` | Optional `clingo` integration (`asp_solve`, `asp_solve_one`) returning answer sets as `list (list string)` |
| Networking & web | `edoxac/lib/http_server.edoxa` | Pure-Edoxa concurrent HTTP/1.1 server on `net.serve_socket` (one π-calculus process per request) |
| Data & text | `edoxac/lib/regex.edoxa`, `crypto.edoxa`, `zlib.edoxa`, `sqlite.edoxa` | ECMAScript regex (`std::regex`), SHA-256 / HMAC-SHA256 / hex / CSPRNG / constant-time equality, zlib compression (`extern` block), SQLite 3 with prepared statements, bound parameters, and multi-row queries (`extern` block) |
| C FFI & CPU tuning | `edoxac/src/main.cpp`, `edoxac/runtime/edoxart.h` | `-L`, `-l`, `--link` (with `-x c` and automatic `-I` for `edoxart.h`), `edoxa_string_value`, `extern` blocks that call C and C++ without a wrapper, `-march=native`, `-mcpu=<cpu>` |
| Determinism & modes | `edoxac/src/check/infer.cpp`, `codegen.cpp` | `mode` checks for `det`, `semidet`, `multi`, and `nondet`; sound least-fixpoint `ALO` with exhaustive DU constructor coverage; compound `sameInput`, nested body test expansion, negated guard exclusion; non-last clause tail-call fix |
| Package manager | `edoxac/tools/edoxa_cli.edoxa` | Self-hosted `edoxa`: SemVer 2.0.0 prereleases, lazy git tag checkouts, non-destructive `add`/`remove`, actionable conflict errors, `[assumes]`/`paradox` checking on composition, sparse HTTP registry (`$EDOXA_REGISTRY`), `fmt`, `lint`, `doc`, and interactive `repl` |
| Debugging & IDE | `edoxac/runtime/tools.cpp`, `vscode-edoxa/` | `--trace-loc`, `--debug-json` (dedicated pipe FDs), file:line breakpoints (`b file.edoxa:15`), zero-dependency DAP adapter (`dap.js`), baseline LSP server (`lsp.js`) |

### D.2. Comparison with Jason and JaCaMo + Moise

JaCaMo combines three separate technologies: **Jason** (AgentSpeak on the JVM),
**CArtAgO** (Java artifact environments), and **Moise** (XML organizational
specifications).

| Dimension | Jason / JaCaMo + Moise | Edoxa |
|---|---|---|
| Languages & stack | AgentSpeak + Java + XML (3 DSLs on JVM) | Single statically typed language compiled via LLVM |
| Reactive BDI | Mature event-driven plan library with annotations | `bdi_cycle.edoxa` provides the same event/context/intention/`-!goal` loop, alongside `agents.edoxa`, `karo`, `bratman`, and `cl` |
| Shared artifacts | CArtAgO workspaces, observable properties, Java operations | `artifacts.edoxa` models every artifact and workspace directly as a typed π-calculus server process |
| Organization & norms | Moise SS/FS/NS in XML | `moise.edoxa` checks SS/FS and compiles NS straight into `kelsen.lorder`, inheriting precedence preorders, conflict resolution, deadlines, sanctions, and weighted costs |
| Startup & runtime | JVM startup and heap overhead | Native ARM64/x86-64 binary (`-O2`, optional `-march=native`) |
| Determinism & replay | Thread-scheduled JVM execution | Deterministic single-worker scheduling, `--trace-loc`, DAP, and Lean-verified runtime core |

**When to choose which:** JaCaMo remains richer for teams with existing Java
codebases or decades of AgentSpeak teaching material. Edoxa wins when you want
formal semantics, static types, native speed, unified normative/epistemic logic,
and deterministic replay in a single toolchain.

### D.3. Comparison with logic programming and ASP systems

| System | Strengths | Edoxa's position |
|---|---|---|
| **Mercury** | Industrial-strength determinism (`cc_multi`, uniqueness, strong mode system) | Edoxa adopts `mode` declarations (`det`/`semidet`/`multi`/`nondet`) with exhaustive DU coverage and compound/guard exclusion, while keeping mode inference as the default and adding π-calculus concurrency + agent logics |
| **SWI-Prolog** | Huge ecosystem, mature interactive REPL, dynamic metaprogramming | Edoxa trades dynamic untyped flexibility for static Hindley–Milner kinds/types, LLVM native codegen, and built-in multi-agent/modal libraries (`edoxa repl` provides a lightweight `?-` loop) |
| **Elpi** | Clean embedded λProlog engine for proof assistants | Edoxa compiles standalone native binaries with concurrency, networking, C FFI, and agent libraries |
| **clingo (ASP)** | State-of-the-art combinatorial search and optimization | Edoxa treats ASP as a complement: `asp.edoxa` delegates heavy combinatorial search to `clingo` while keeping explanation, norms, and agency in Edoxa |

### D.4. Comparison with actor, systems, and LLM agent frameworks

| Tradition / System | Strengths | Edoxa's position |
|---|---|---|
| **Erlang / Elixir / Akka** | Battle-tested distributed fault-tolerant actors, hot code upgrades | Edoxa shares lightweight channel-based concurrency and supervision primitives (`processes`), but adds logical inference, unification, backtracking, and deontic/epistemic reasoning inside each agent |
| **Rust / Cargo** | Systems performance, borrow checker, crates.io ecosystem | Edoxa's self-hosted `edoxa` manager mirrors Cargo (`edoxa.toml`, `edoxa.lock`, SHA-256 checksums, SemVer 2.0.0, sparse HTTP registry, `fmt`/`lint`/`doc`) and extends it with `[assumes]`/`paradox` composition checks |
| **LangGraph / CrewAI / AutoGen** | Rapid Python orchestration of LLM calls and tool APIs | Edoxa serves as a verifiable **neuro-symbolic backbone**: LLMs handle perception and language, while Edoxa enforces typed contracts, formal norms (`kelsen`), belief consistency (`doxalogos`), and auditable deterministic proofs |
