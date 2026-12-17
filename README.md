# Doxa

Doxa is a logic programming language for agents, compiled to native code. It combines

- **the logic of λProlog:** typed clauses, abstractions `x\ t`, higher-order
  unification, `pi` and `=>`;
- **the processes of the π-calculus:** channels, sending `C ! V`, receiving `C ? X`,
  parallel composition `P | Q`, choice, and new channels `nu c\ P`;
- **agent blocks:** beliefs, actions, desires, values and preferences, as in
  Atkinson and Bench-Capon's theory of practical reasoning.

Its compiler, `doxac`, is written in C++ with LLVM.

## Three examples

**Logic.** Clauses may be assumed for the proof of one goal, with `=>`:

```prolog
module family.

kind person ::= ann | bob | cid | dee.

type parent  person -> person -> o.
parent ann bob.
parent bob cid.
parent bob dee.

type ancestor  person -> person -> o.
ancestor X Y :- parent X Y.
ancestor X Z :- parent X Y, ancestor Y Z.

type main  o.
main :-
    solutions (X\ ancestor ann X) L, print L, nl,
    (parent cid ann => ancestor cid dee), print "yes, if cid were a parent of ann", nl.
```

```
[bob, cid, dee]
yes, if cid were a parent of ann
```

**Processes.** A server receives each request together with the channel for its answer:

```prolog
module squares.

type server  channel (pair int (channel int)) -> o.
server Requests :-
    Requests ? pr N Reply,
    Square is N * N,
    Reply ! Square,
    server Requests.

type main  o.
main :-
    nu requests\ (
        spawn (server requests),
        nu reply\ (
            requests ! pr 12 reply,
            reply ? Answer,
            printf "12 squared is %d\n" [i Answer] )).
```

```
12 squared is 144
```

**Terms with bound variables.** Type inference for the λ-calculus takes two clauses:

```prolog
module lambda.

kind term ::= app term term | lam (term -> term).
kind ty ::= int_ty | arrow ty ty.

type of  term -> ty -> o.
of (app M N) B :- of M (arrow A B), of N A.
of (lam F) (arrow A B) :- pi x\ (of x A => of (F x) B).

type main  o.
main :- of (lam (f\ (lam (x\ (app f (app f x)))))) T, print T, nl.
```

The type of λf. λx. f (f x), where `_8` is a type variable:

```
arrow (arrow _8 _8) (arrow _8 _8)
```

For an agent with beliefs, desires and intentions, see
[doxac/examples/bdi.doxa](doxac/examples/bdi.doxa).

## Building

You need LLVM 21 or newer, with `llvm-config` and its `clang++` (tested with 23.1).
On macOS, `brew install llvm` provides both.

```sh
cd doxac
make              # builds build/doxac and the runtime
make test         # runs the tests
make install      # installs into ~/.local; PREFIX=<dir> for another place
```

Save one of the examples as `family.doxa`, then:

```sh
doxac family.doxa --run        # compile and run
doxac family.doxa -o family    # compile to an executable
```

`~/.local/bin` must be in your `PATH`; otherwise call `build/doxac`.
Doxa runs on macOS (arm64) and Linux (arm64 and x86-64).
[doxac/README.md](doxac/README.md) explains the build on systems without a recent
LLVM, and the structure of the compiler.

## Documentation

| Document | Contents |
|---|---|
| [Manual](dokumentation/doxalang.md) | the ideas of the language, with examples, and a chapter on each library |
| [Language reference](doxac/docs/reference.md) | every construct, option and limit |
| [Grammar](doxagrammar.md) | the complete syntax |
| [Technical report](docs/Doxa-Technical-Report.md) | formal basis, compiler, runtime, tests and timings |

All four are also there as PDF files, next to the Markdown.

## What is here

| Folder | Contents |
|---|---|
| [doxac](doxac) | the compiler, the runtime, the standard library, examples and tests |
| [atkinson](atkinson) | Atkinson's theory of practical reasoning in Doxa, with three cases |
| [case_study](case_study) | *Pierson v. Post*, with the judges as agents |
| [ag_calendar](ag_calendar) | a society of agents that schedules meetings, with a web page |
| [proofs](proofs) | proofs in Lean about models of the execution scheme |
| [benchmarks](benchmarks) | the same programs in Doxa, Mercury, SWI-Prolog and ELPI |
| [vscode-doxa](vscode-doxa) | an extension for VS Code: highlighting, errors, running programs |

The standard library covers lists, maps, arrays, JSON, dates, network connections
(also encrypted) and the supervision of processes. It also has modules for logics of
agents and norms: KARO, Bratman's intentions, Cohen and Levesque, Kelsen's norms, and
hybrid logic.

## Speed

Seconds on an Apple M2 Ultra under Linux, best of five runs:

| Program | Doxa | Mercury | SWI-Prolog | ELPI |
|---|---|---|---|---|
| Naive reverse | 4.8 | 1.7 | 9.0 | 43.9 |
| 11 queens, all solutions | 0.14 | 0.02 | 0.30 | 4.2 |
| Symbolic derivatives | 3.0 | 1.1 | 15.8 | 102.5 |
| Types of λ-terms | 0.13 | – | – | 0.60 |

The technical report (§5.5) has all the programs and the conditions;
`benchmarks/run.sh` repeats the measurements.

## Limits to know about

- Equations outside the higher-order pattern fragment wait until they can be solved.
  If one is still open where the result depends on it, the program stops with an error.
- There is no general occurs check: `X = 1 :: X` makes a cyclic term.
- The proofs concern models of the execution scheme, not the C++ code.

The [technical report](docs/Doxa-Technical-Report.md) (§10) lists the others.
