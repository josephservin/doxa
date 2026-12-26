---
title: "The Edoxa Language Reference"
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

Edoxa is a statically typed logic programming language for agents. It has three
layers:

- **λProlog logic** (Miller & Nadathur, *Programming with Higher-Order
  Logic*): kinds, types, clauses, abstractions `X\ t`, `pi`, `sigma`, `=>`;
- **π-calculus processes**, which are goals: `C ! V`, `C ? X`, `P | Q`,
  `(P) + (Q)`, `nu c\ P`, `bang`, `spawn`;
- **blocks**, which describe agents, legal orders and logical models:
  `agent`, `template`, `system`, `model`.

`edoxac` compiles a Edoxa program through LLVM to a native executable.

This reference describes the language that `edoxac` accepts. The complete EBNF
and the full operator table are in [../../edoxagrammar.md](../../edoxagrammar.md).
The manual, [../../dokumentation/edoxalang.md](../../dokumentation/edoxalang.md),
explains the concepts and the libraries with longer examples.

## Contents

1. [Programs and the compiler](#1-programs-and-the-compiler)
2. [Lexical structure](#2-lexical-structure)
3. [Modules](#3-modules)
4. [Kinds and types](#4-kinds-and-types)
5. [Terms](#5-terms)
6. [Clauses, functions and grammars](#6-clauses-functions-and-grammars)
7. [Goals](#7-goals)
8. [Processes](#8-processes)
9. [Operators](#9-operators)
10. [Agent and template blocks](#10-agent-and-template-blocks)
11. [System blocks](#11-system-blocks)
12. [Model blocks](#12-model-blocks)
13. [Execution](#13-execution)
14. [Standard library](#14-standard-library)
15. [Diagnostics](#15-diagnostics)

---

## 1. Programs and the compiler

A program is a main module and the modules it accumulates. The main module
defines `main`, a proposition:

```prolog
module hello.
type main o.
main :- print "Hello, world!\n".
```

```sh
edoxac/build/edoxac hello.edoxa --run
```

```
edoxac [options] main.edoxa [-- program arguments]
  -o <file>      name of the executable (default: the main module's name)
  -I <dir>       search <dir> for accumulated modules
  --check        stop after semantic analysis
  --expand       print what the macros for declarations make (§14.11)
  --no-checks    do not run the checks of the program (check, never: §14.9)
  --check-seconds <n>  stop the checks after <n> seconds (default: 10)
  --dump         print the inferred procedures (modes and determinism)
  --emit-llvm    write LLVM IR to <out>.ll and stop
  -c             write an object file <out>.o and stop
  -O0 | -O2      optimization level (default -O2)
  -g             for the debugger, the tracer and the profiler (§13.6–13.8); implies -O0
  --run          compile, link and run
```

Every compiled program accepts these options. Its other arguments, and those
after `--`, are given by `program_args`:

| Option | Effect |
|---|---|
| `--seed N` | choose at random among the enabled branches of a choice |
| `--quantum N` | preempt a process after N steps; default 1000000, 0: never (§13.3) |
| `--workers N` | run up to N processes in parallel (§13.3) |
| `--heap-mb N` | limit the heap |
| `--stack-mb N` | the stack of a process (default 64; `main` has at least 1024). Only the part that is used takes memory |
| `--gc-stats` | report the collections at the end, on standard error: how many (and how many minor), the live data, and the time they took |
| `--gc-full` | mark the whole heap at every collection, without the young generation (to compare) |
| `--trace`, `--trace=p,q/2`, `--trace-all` | report calls, exits, redos and failures (§13.7); the program must be compiled with `-g` |
| `--debug`, `--debug=FILE` | stop at those events and read commands, from the terminal or the file (§13.7); compiled with `-g` |
| `--profile` | at the end, report where the time went and how often each predicate was called (§13.8); the program must be compiled with `-g` |
| `--report-blocked` | at the end, report the processes that are still blocked, and whether they wait to send or to receive |

`edoxac` searches for an accumulated module `m` as `m.edoxa` in:

1. the directory of the main file;
2. the directories given with `-I`;
3. the standard library: `edoxac/lib`, or `share/edoxa/lib` of an installed `edoxac`
   (`make install`, see `edoxac/README.md`).

The program ends when `main` has succeeded and no other process can continue;
processes that still wait for a message then are dropped. The exit status is:

- 0 if `main` succeeded;
- 1 if `main` failed or made an error, on a deadlock, or if another process
  failed and nobody could learn of it (§8.2);
- `N` after `halt N`.

## 2. Lexical structure

| Token | Form | Examples |
|---|---|---|
| name | `[a-z][A-Za-z0-9_']*`, or any text in single quotes | `member`, `step'`, `'Hello world'` |
| variable | `[A-Z_][A-Za-z0-9_]*`; `_` alone is anonymous | `X`, `Reply`, `_` |
| symbol | a sequence of `+ * / \ ^ < > = ~ : . ? @ # & $ ! -` | `:-`, `-->`, `=<`, `::` |
| integer | digits, optionally grouped with `_` | `42`, `1_000_000` |
| real | digits `.` digits, optional exponent | `0.5`, `1.2e-4` |
| string | `"…"` with `\n \t \r \0 \" \\`, `\xHH` (any byte) and `""` | `"%s wins\n"`, `"\xEF\xBB\xBF"` |
| nominal | `@` immediately followed by a name | `@now`, `@a(F)` |

Comments:

- `--` followed by a space or by a character that is not a symbol starts a
  comment that runs to the end of the line. `-->` is not a comment.
- `/* … */` is a block comment.
- `%` comments are rejected.

A period ends a clause or declaration only when layout, a comment or the end
of the file follows it. Elsewhere `.` is part of a symbol, as in `1.5`.

**Adjacency.**

- `f(a, b)` (no space before `(`) is standard notation and the same term as
  `f a b`.
- `f (a, b)` (with a space) applies `f` to one argument, the parenthesized
  term.

**Reserved words.**

- Everywhere:
  - `module accumulate import kind type func typeabbrev foreign extern`
  - `pi sigma nu not forall once if then else is true fail`
  - `spawn bang tau stop`
  - `some check`
- Only inside the corresponding blocks (context-sensitive):
  - agent and template blocks: `believe unknown action pre post desire when worth derived intend by promotes demotes prefer receives uses on method steps moment obeys`;
  - system blocks, and norm items in agent blocks: `system norm obliges permits forbids does within after upon costing under basic precedence anyone`;
  - model blocks: `model state extends knows sees same holds at in nominal formula and or implies box dia single top bot`.

## 3. Modules

```prolog
module court.
accumulate lists, kelsen.
```

- Every file starts with `module name.`, and the name matches the file name.
- `accumulate m1, m2.` makes the declarations of `m1` and `m2` visible,
  transitively, as in λProlog. `import` is a synonym.
- Every module sees `builtin` without accumulating it.
- A module that contains blocks accumulates the libraries they need
  automatically:
  - agent blocks: `agents`;
  - methods: `bratman`;
  - moments: `hybrid`;
  - norms, and system blocks: `kelsen`;
  - model blocks: `ihl`.

There is one global namespace for kinds. A predicate, function or constructor
name may be overloaded by type; the type checker selects the one reading
that type-checks (§15).

## 4. Kinds and types

### Declarations

| Form | Declares | Example |
|---|---|---|
| `kind k type.` | a type | `kind person type.` |
| `kind k type -> type.` | a type constructor | `kind tree type -> type.` |
| `kind k ::= c1 \| c2 T.` | a type and its constructors | `kind shape ::= circle real \| rect real real.` |
| `kind k A : type -> type ::= …` | a polymorphic data type | `kind tree A : type -> type ::= leaf \| node (tree A) A (tree A).` |
| `type c T1 -> … -> k.` | a constructor of kind `k` | `type node tree A -> A -> tree A -> tree A.` |
| `type p T1 -> … -> o.` | a predicate (or process) | `type append list A -> list A -> list A -> o.` |
| `func f T1 -> … -> T.` | a function, defined by equations | `func square int -> int.` |
| `typeabbrev a T.` | an abbreviation | `typeabbrev name string.` |
| `extern c "header.h" link "lib" { … }` | C or C++ code, called without a wrapper (below) | `extern c "math.h" link "m" { func hypot real -> real -> real. }` |
| `extern runtime { … }` | functions of Edoxa's own runtime (below) | `extern runtime { func size string -> int = "edoxa_str_length". }` |
| `mode p (modes) det.` | a promise, checked by the compiler (§13.2) | `mode lookup (in, out) semidet.` |

Several names may share one declaration: `type parent, child person -> person -> o.`

Types are curried, and `->` associates to the right. The last type decides
what a name is:

- `o`: a predicate;
- a kind: a constructor;
- any other type, declared with `func`: a function.

Type variables are variables (`A`, `T`). Every predicate, function and
constructor is polymorphic in its type variables.

**Modes and determinism are never declared for Edoxa code.** The compiler infers
them (§13.2). Only the declarations of `extern` blocks state them, because the compiler
cannot see the C code. The modes are `in` and `out`. The determinism is one
of:

- `det`, `semidet`, `multi`, `nondet`;
- `cc_multi`, `cc_nondet`;
- `erroneous`, `failure`.

### C and C++: extern blocks

An `extern` block names a header and says which types its functions have in Edoxa.
Nothing has to be written in C, and `edoxac` needs no options for it. (Chapter 5 of
the manual, `dokumentation/edoxalang.md`, has a first example, with its header.)

```prolog
extern c "sqlite3.h" link "sqlite3" {
    kind db   = "sqlite3 *".
    kind stmt = "sqlite3_stmt *".
    type open (in, out)         string -> db -> o          = "SQLITE_OK == sqlite3_open".
    type prepare (in, in, out)  db -> string -> stmt -> o  = "SQLITE_OK == sqlite3_prepare_v2($1, $2, -1, $3, nullptr)".
    type row                    stmt -> o                  = "SQLITE_ROW == sqlite3_step".
    func sqlite3_column_int     stmt -> int -> int.
    func text                   stmt -> int -> string      = "sqlite3_column_text".
}
```

After `extern` comes `c` or `cpp`, one or more headers, and optionally
`link "library"` (a name for `-l`, or a path that contains `/`) and
`source "file.c"`, a file to compile with the program. Paths are relative to
the module. The items are:

- `kind k = "T *".` A pointer of C, as a kind of its own: a `db` where a `stmt` is
  expected is a type error. With `free "f"` after it, Edoxa frees the pointer.
- `kind k = "T".` A structure or another C type, passed by value.
- `func f T1 -> … -> T.` A function with a result.
- `type p T1 -> … -> o.` A predicate. The C code must give `bool` or nothing. A
  status is compared (`"SQLITE_OK == f"`), a result that does not matter is ignored
  (`"(void)f"`). `(in, out)` marks results that C returns through a pointer.
  A predicate is `semidet`, unless `det` is written before its type.

The text after `=` is the C or C++ code. Without it, the C name is the name in
Edoxa. The code is applied to the arguments, or, if it contains `$1`, `$2`, …, is an
expression in which they stand for them. So a method is `"$1->add($2)"`, a
constructor `"new demo::Counter"`, a destructor `"delete"`, a field
`"$1->width"`, and a constant `"M_PI"`.

| Edoxa | C and C++ |
|---|---|
| `int` | any integer or enum type; a value that does not fit is an error, never cut |
| `real` | `float`, `double` |
| `string` | `const char *`, `std::string`; `$1.data()` and `$1.size()` in an expression; as a result also `std::optional<std::string>` |
| a kind with a C type | that pointer, or a copy of that structure |
| `A -> B -> o`, `A -> B -> T` | a pointer to a function |
| any other: a list, a kind of Edoxa, a variable `A` | `edoxaTerm *` (below) |

- `NULL`, as a string or a pointer, is failure, and so is an empty `std::optional`.
- Numbers go to C and back as machine numbers, with no term made for them: a call
  takes about a nanosecond more than the C function. (With `-g`, and through a
  variable, as in `map f L`, it takes terms.) A string is not copied when the
  code only passes it to functions of C or asks for its `size()` and `data()`,
  unless it is a piece of another string.
- An exception of C++ is an error of the program, with its message.
- A string passed to C is valid only during the call: C code that keeps it must
  copy it.
- A pointer whose kind has no `free` is only a number to Edoxa: it is not freed, and
  using it after C has freed it is as bad as in C.

The C++ compiler that links the program checks every declaration against the
header, and reports a mistake at its line in the `.edoxa` file; `edoxac --check`
does not run it. It must accept C++20. `-I` also adds folders for headers.

**Pointers that are freed.** The collector calls `f` when no term refers to the
pointer any more, and the program does at its end, unless it ends with an error
(or with `halt`, when it has several workers):

```prolog
extern c "sqlite3.h" link "sqlite3" {
    kind db   = "sqlite3 *" free "sqlite3_close".
    kind stmt = "sqlite3_stmt *" free "sqlite3_finalize".
    type prepare (in, in, out)  db -> string -> stmt -> o  = "SQLITE_OK == sqlite3_prepare_v2($1, $2, -1, $3, nullptr)".
    type close                  db -> o                    = "SQLITE_OK == sqlite3_close".
}
```

- What a call gives stays below its arguments: a `stmt` keeps the `db` that it was
  made from, and is freed before it.
- To free earlier, declare a predicate that calls the same function, as `close`
  does. If the C code frees an argument in another way, its mode is `free`:
  `type drop (free) db -> o = "…"`. Using the pointer afterwards is an error.
- When it is freed otherwise is not fixed: close by hand what others wait for,
  such as a file that is read again.
- A pointer that belongs to C, though its kind has `free`, is given as
  `"edoxa_extern::lent(p)"`. What C passes to a callback is lent too.

**Structures by value.** `kind point = "struct point".` The code makes them and
reads their fields. They must be plain data; for a class, use a pointer. A value
is equal only to itself, since C leaves anything between the fields: compare the
fields.

```prolog
    func point      real -> real -> point   = "point{$1, $2}".
    func px         point -> real           = "$1.x".
    func point_add  point -> point -> point.
```

**A variable number of arguments.** `...` in the code stands for the arguments after
the last one named, as C passes them: an `int` as a `long long` (`%lld`), a `real` as a
`double`, a `string` as a `const char *`. Declare the name once for each list of
types that is needed.

```prolog
    type c_print  string -> int -> real -> o  = "(void)printf($1, ...)".
```

**Callbacks.** An argument may be a predicate or a function of Edoxa:

```prolog
    type each      int -> (int -> o) -> o.                 -- void (*)(int)
    func integral  (real -> real) -> real -> real -> real. -- double (*)(double)
    func visit     (int -> string -> int -> o) -> int  = "visit($1, nullptr)".
                                         -- int (*)(void *, int, const char *)
    type exec      db -> string -> (string -> o) -> o
        = "SQLITE_OK == sqlite3_exec($1, $2, [](void *, int, char **v, char **) -> int { $3(v[0]); return 0; }, nullptr, nullptr)".
```

- Where C expects `bool`, a predicate succeeds or fails; where it expects
  another result, the predicate has it as one argument more, the last.
- A `void *` that C hands on is left out.
- Where the arguments differ, a C++ lambda without captures can call `$3` itself.
- C may call it only until the function that was given it returns, and from the
  same thread. If it fails where C needs a result, that is an error.
- It is not interrupted for other processes. With several workers, it must not
  wait for a channel if the C code holds a lock meanwhile.
- A callback that ends its process (an error, `stop`) leaves the C function in
  the middle.

**Terms.** A value without a C type goes to C as an `edoxaTerm *`, and comes back as
one; an argument in mode `out` is an `edoxaTerm **`. `edoxart.h` declares what can be
done with them:

```c
/* longest.h */
#include <edoxart.h>
static inline edoxaTerm *pair_up(edoxaTerm *a, edoxaTerm *b) { … }
```

```prolog
extern c "longest.h" {
    func pair_up  A -> A -> list A.
}
```

**The runtime.** `extern runtime` names functions that are linked into every
program. It is how `builtin` declares `+`, `print` and `solutions`:

```prolog
extern runtime {
    func +                        int -> int -> int     = "edoxa_int_add".
    type string_to_int (in, out)  string -> int -> o    = "edoxa_str_to_int".
    type print det                A -> o                = "edoxa_io_print".
}
```

The text is the name of a function `int32_t f(edoxaTerm **args)`, which gets every
argument as a term, unifies its results with the last ones and returns 1 for
success. There is no header, so nothing checks these declarations, and no C++
compiler runs. Any determinism can be stated. A program normally has no use
for this form: with `extern c`, the declaration is checked and numbers are
faster.

**The older form.** `foreign "edoxa_int_add" + : int -> int -> int.` declares the same as
an item of `extern runtime`; the modes and the determinism stand before the `:`,
and the default is `det`. It still works, with a warning, and will be removed.

### Built-in types

| Type | Values |
|---|---|
| `o` | propositions: goals and processes |
| `int` | 64-bit integers |
| `real` | IEEE-754 doubles |
| `string` | UTF-8 strings |
| `char` | code points |
| `list A` | `nil`, `X :: Xs`, `[a, b \| T]` |
| `pair A B` | `pr(X, Y)` |
| `channel A` | π-calculus channels that carry values of type `A` |
| `poly` | `i(Int)`, `r(Real)`, `s(String)`: arguments for `printf` and `format` |

A `channel A` carries only values of type `A`. A channel can carry channels
(`channel (channel int)`); passing a channel is how the topology of a
process network changes (name passing).

The libraries add the types that blocks use:

- `agent P`, `formula P`, `belief P` and `event` (module `agents`);
- `lorder P` (module `kelsen`);
- `ihl_model`, `kstate`, `ihf` (module `ihl`);
- `mind P` (module `bratman`);
- `moment P` and `history P` (module `hybrid`).

## 5. Terms

| Form | Meaning |
|---|---|
| `f a b`, `f(a, b)` | application by juxtaposition; both notations are the same term |
| `X\ t` | the abstraction λX. t; its scope extends as far right as possible |
| `t1 op t2`, `op t` | operator application (§9) |
| `[a, b, c]`, `[H \| T]`, `X :: Xs` | lists |
| `(if G then T else E)` | conditional term: the value of `T` if the goal `G` succeeds, else of `E` |
| `{G}` | a goal used as a term |
| `@a` | the nominal `a`: `nom("a")` in a term, the declared nominal in a model block |
| `@a(F)` | the satisfaction operator: `F` holds at `a`; written `sat("a", F)`, and `iat("a", F)` in a model block |

Functions declared with `func`, and arithmetic, are evaluated eagerly where
they occur in a term: `X is square(3) + 1`, `p(f(X))`.

An abstraction whose body has type `o` is an anonymous predicate:

```prolog
filter (X\ X > 2) [1, 2, 3, 4] L      -- L = [3, 4]
map (X\ Y\ Y is X * X) [1, 2, 3] L    -- L = [1, 4, 9]
```

A variable in head position is a higher-order call: `P X Y` calls the
predicate bound to `P`. The compiler lifts abstractions to predicates, and
their closures capture the abstraction's free variables (§13.3).

An abstraction whose body is a term is a function, and unification looks
inside it. Two functions are equal when they agree on a new constant, so
bound names do not matter. An unbound function can be found by matching:

```prolog
(abs x\ (app (F x) k)) = (abs y\ (app (app y y) k))   -- F = x\ app x x
simp (all x\ (imp (P x) Q)) (imp (some P) Q).         -- x is not free in Q
typeof (abs R) (arr A B) :- pi x\ (typeof x A => typeof (R x) B).
```

This is Miller's *higher-order pattern* unification:

- In an equation, an unbound function may be applied only to distinct
  constants that `pi` (or the abstraction being matched) introduced after
  it. The solution is then unique. Any other equation with an unbound
  function in head position is *delayed*: it succeeds for now, and is tried
  again when one of its variables is bound (see below).
- A variable cannot be bound to a term that contains a constant of a `pi`
  inside the variable's scope: `sigma Y\ pi x\ (x = Y)` fails, and
  `pi x\ sigma Y\ (x = Y)` succeeds.
- Abstractions that are predicates cannot be inspected. Comparing two
  different ones is an error.
- A free variable of a function abstraction belongs to the clause. One that
  occurs only inside predicate abstractions is local to each of them.
- A function that only builds a term prints as `x1\ app x1 k`; one that
  computes prints as `<<closure>>`.

**Delayed equations.** An equation such as `F a = g a` has several solutions, so
it waits until something else decides it:

```prolog
F a = g a, F = (x\ g x)      -- succeeds
F a = g a, F = (x\ b)        -- fails, at the second equation
pi x\ (F X = f x a, X = x)   -- X is now a constant of pi: F = x1\ f x1 a
```

Backtracking forgets a delayed equation. It is an error, not a wrong answer, if
an equation is still open where its result matters:

| Where | Why |
|---|---|
| at the end of `main`, or of a process | the equation may have no solution |
| at the end of the condition of `if` or `->` with an alternative, or of `not` | the condition would count as true |
| in a solution of `findall` or `solutions` | the solution would lose the equation |
| where a clause is chosen by an argument that depends on the equation | the other clauses would not be tried |

`once G` keeps open equations: they are decided later. An equation between two
applications of unbound functions, `F a = G b`, always has a solution, so the
first two rows do not apply to it.

The formula after a nominal is always in parentheses: `@five(here(holding))`.
`@a F` is an error ("write @a(F)"). `@(X, Y)` is the ordinary name `@` in
standard notation.

## 6. Clauses, functions and grammars

```prolog
append nil L L.
append (X :: L1) L2 (X :: L3) :- append L1 L2 L3.

func square int -> int.
square(X) = X * X.

func sign int -> int.
sign(X) = 1  :- X > 0.
sign(X) = 0  :- X = 0.
sign(X) = -1 :- X < 0.

type greeting, name list string -> list string -> o.
greeting --> ["hello"], name.
name --> ["world"].
name --> ["k"].
```

- **Clauses** are `Head.` or `Head :- Goal.` They are hereditary Harrop
  formulas: a body may contain `pi`, `sigma` and `=>`.
- **Equations** `f(Args) = R :- G.` define a `func`. They stand for the
  clause `f(Args, Result) :- G, Result = R.` The first equation that applies
  gives the value. If none applies, the call fails.
- **Grammar rules** `H --> B.` thread two list arguments through the body,
  as DCGs in Prolog do:
  - `[t1, t2]` is a terminal;
  - `{G}` is a goal that consumes nothing;
  - `,`, `;`, `not` and `if-then-else` keep their usual meaning;
  - `phrase(nt, List)` (module `lists`) runs a grammar.

## 7. Goals

| Goal | Meaning |
|---|---|
| `true`, `fail` | success; failure |
| `G1, G2` (also `G1 & G2`) | conjunction, left to right |
| `G1 ; G2` | disjunction (backtracking) |
| `(C -> T ; E)`, `if C then T else E` | if-then-else: commits to the first solution of `C` |
| `not G` | negation as failure |
| `once G` | the first solution of `G` |
| `forall C A` | for every solution of `C`, `A` succeeds |
| `pi x\ G` | universal goal: proves `G` for a fresh constant `x` |
| `sigma X\ G` | existential goal: `X` is a fresh logic variable |
| `D => G` | hypothetical goal: proves `G` with the clauses `D` added |
| `T1 = T2`, `T1 \= T2`, `T1 == T2` | unification, its failure, syntactic identity |
| `X is E` | evaluates the arithmetic expression `E` |
| `<`, `>`, `=<`, `>=` | arithmetic comparison |
| `p a b`, `P a b` | a call; a higher-order call |

In `D => G`, `D` is a clause or a comma-separated list of clauses, and each
may be quantified by `pi`. The clauses are visible only while `G` is
proved:

```prolog
pi x\ (parent bob x => ancestor ada x)
```

The assumed clauses are tried before those of the program, the newest first. They
are indexed, so a goal finds its clauses fast even among thousands, if the argument
that tells them apart is bound in the goal and in the clauses.

The goals `=` and `not` are not values. To pass them to a higher-order
predicate, wrap them in a predicate:

```prolog
eq X X.
fails G :- not G.
```

## 8. Processes

A process is a goal. A π-calculus process is a goal of type `o`, so the
following hold:

- a process definition is a clause;
- process sequencing is conjunction;
- the inactive process 0 is `true`.

| π-calculus | Edoxa | Meaning |
|---|---|---|
| x̄⟨v⟩.P | `X ! V, P` | send `V` on `X` (synchronous), then continue with `P` |
| x(y).P | `X ? Y, P` | receive on `X`, unify with `Y`, then continue with `P` |
| τ.P | `tau, P` | a silent step |
| P \| Q | `P \| Q` | parallel composition; it succeeds when both branches have succeeded |
| P + Q | `(X ? A, P) + (Y ! B, Q)` | guarded choice: commits to the first branch whose guard can fire |
| (νx)P | `nu x\ P` | a fresh private channel `x` |
| !x(y).P | `bang (X ? Y, P)` | a replicated receiver |
| — | `spawn P` | runs `P` as an independent process |
| — | `stop` | ends the current process |

Every branch of a choice starts with a guard:

- `X ? Y`;
- `X ! V`;
- `tau`;
- `after N`, which can fire once N milliseconds have passed.

`after N` is also a goal of its own: it waits N milliseconds, while the other
processes go on. In a choice it is a timeout:

```prolog
(c ? X, print X, nl) + (after 50, print "no message\n")
```

`new_channel(C)` creates a channel outside a `nu`.

A message must be ground. The goal of `spawn` may contain no unbound variable
that also occurs outside it: the new process gets a copy of the goal, and cannot
bind variables of the process that starts it. Sending the result on a channel is
the way to get it back.

```prolog
type server channel (pair int (channel int)) -> o.
server C :- C ? pr(N, Reply), M is N * N, Reply ! M, server C.

type main o.
main :- nu c\ (spawn (server c),
               nu r\ (c ! pr(7, r), r ? X, printf "%d\n" [i(X)])).
```

**Communication and backtracking.** Logic goals backtrack. Communication
does not:

- a `!` or `?` that has taken place, a `spawn` and a `nu` are committed;
- a later failure does not undo them.

A process can still backtrack between its communications.

### 8.1 Buffered and closed channels

The module `processes` adds two operations on channels:

| Goal | Meaning |
|---|---|
| `buffered N C` | `C` is a new channel that holds up to `N` messages nobody has received yet; a sender waits only when it is full |
| `close C` | no more messages will be sent on `C` |

Messages that are already in the buffer can still be received after `close`.
Once the channel is closed and empty, `C ? X` fails, so a loop can end. Sending
on a closed channel is an error. A `+` in which every branch receives on such
a channel fails as well.

### 8.2 Watching, cancelling and failing processes

| Goal (module `processes`) | Meaning |
|---|---|
| `start P Pid` | as `spawn P`, with a handle `Pid : process` |
| `await Pid O` | wait until the process has ended; `O` is its outcome |
| `watch Pid C` | the outcome will be sent on the channel `C`, for use in a choice |
| `cancel Pid` | end the process, and the processes that it has started |
| `within Ms G` | `G`, unless it takes more than `Ms` milliseconds: then everything it has started is cancelled, and the goal fails |
| `supervise N G O` | run `G`; when it fails, run it again, up to `N` more times; `O` is the last outcome |
| `each C P` | `P X` for every `X` received on `C`, until `C` is closed |

An outcome is `finished`, `failed Why` or `cancelled`. A process may be
watched several times, also when it has already ended.

**Failure.** A process that fails, or makes an error, ends alone; the others go
on. What happens next depends on who can learn of it:

| The process | Its failure |
|---|---|
| started by `start`, and awaited or watched | is given to whoever watches it, and is not reported |
| started by `start`, not watched | is reported when `Pid` is no longer in use, at the latest when the program ends |
| started by `spawn` | is reported at once |
| a branch of `P \| Q` | makes `P \| Q` fail at once; the other branches are cancelled. An error in a branch is an error of the process that runs `P \| Q` |

A report is a line on the standard error output, and it makes the exit status
of the program 1:

```
Edoxa runtime error in process 2: the process failed
```

**Limits.**

- `within` and `supervise` run `G` as a process of its own, so, as with `spawn`,
  `G` cannot bind variables of the clause around it.
- Cancelling takes effect when the process next communicates, waits or makes a
  step, also while it only computes. With one worker the other process must first
  get its turn, which takes a few milliseconds (§13.3).

## 9. Operators

Lower priority numbers bind more tightly (ISO Prolog convention). The
general operators are:

| Priority | Type | Operators |
|---|---|---|
| 1200 | xfx | `:-` `-->` |
| 1195 | xfx | `::=` |
| 1175 | xfx | `:` |
| 1170 | xfy | `else` |
| 1160 | fx | `if` |
| 1150 | xfy / xfx | `\|` / `then` |
| 1100 | xfy | `;` |
| 1050 | xfy | `->` |
| 1000 | xfy | `,` `&` |
| 960 | xfy | `=>` |
| 900 | fy | `not` |
| 700 | xfx | `=` `\=` `==` `<` `=<` `>=` `is` `!` `?` |
| 700 | xfy | `>` |
| 600 | xfy | `::` |
| 500 | yfx | `+` `-` `^` |
| 400 | yfx | `*` `/` `div` `mod` |
| 200 | fy | `~` `-` (prefix) |

`\` (abstraction) extends as far right as possible. `+` between goals is
choice, and between numbers it is addition. `^` is string concatenation.

Blocks add their own operators: `receives`, `uses`, `pre`, `post`, `when`,
`promotes`, `demotes`, `by`, `steps`, `obliges`, `does`, `upon`, `under`, `sees`,
`and`, `or`, `implies`, `box`, `dia` and others. These operators exist only
inside the blocks, so they do not reserve names in the rest of the program.
Their priorities are in [edoxagrammar.md §6](../../edoxagrammar.md).

## 10. Agent and template blocks

An agent is written as a block that holds its mental state and the handlers
of its messages:

```prolog
agent Name : PropType [receives MsgType] [uses T1, T2] {
    item.  item.  ...
}
template Name : PropType [receives MsgType] [uses ...] { item. ... }
```

- `PropType` is the agent's ontology: the type of the propositions it has
  beliefs about.
- `MsgType` is the type of the messages its inbox receives.
- A template has the same items as an agent, but it is not an agent itself.
- `uses T1, T2` copies the items of the templates into the agent:
  - a template must come before its use;
  - an item of the agent replaces a template item with the same name;
  - the agent takes the template's message type, unless it declares its own.

### Items

| Item | Meaning |
|---|---|
| `believe p, not q, r = 0.8` | beliefs with a certainty in [-1, 1]: `p` is 1.0, `not q` is -1.0 |
| `unknown p, q` | certainty 0.0 |
| `action a pre c1, not c2 post e1, not e2, e3 = 0.5` | an action: preconditions and effects (certainties after the action) |
| `desire d [when F] [worth n]` | an active desire, satisfied when the formula `F` holds; reaching it is worth `n` > 0 to the agent (0 if not said), which `best_plans` weighs against the cost of the norms a plan breaks (§14) |
| `derived d when F [worth n]` | a desire held only after `adopt(d, K, K1)` |
| `d promotes v [by w]`, `d demotes v [by w]` | satisfying `d` promotes or demotes the value `v` (default weight 1.0) |
| `prefer v1 > v2 > v3` | the agent as an audience: a strict order on values; several `prefer` items add chains |
| `intend d [by [a1, a2]]` | an initial intention, optionally with a plan |
| `method task m [pre C] steps s1, s2` | a way to do an abstract task (module `bratman`) |
| `moment t : b1, not b2` or `@t : b1, not b2` | a named moment; its beliefs are the previous moment's, changed by `b1, not b2` (module `hybrid`) |
| `obeys s1, s2` | the system blocks the agent is subject to |
| `norm …`, `basic …`, `precedence …` | norms of the agent's own (§11) |
| `on(Msg, K, K1) :- Goal` | a handler: on a message matching `Msg`, the knowledge `K` becomes `K1` |

Conditions (`pre`, and literals in formulas):

- `p` holds when its certainty is above 0;
- `not p` holds when its certainty is below 0;
- `p >= 0.7` and `p =< -0.5` set thresholds.

Formulas (`when`) combine conditions with:

- `,` (and), `;` (or), `not`;
- `some x\ F`;
- `check G`, which calls an arbitrary Edoxa goal.

### What a block generates

`agent a : T receives M { … }` generates:

```prolog
type a         agent T -> o.                 -- a K: the initial knowledge
type a_handle  M -> agent T -> agent T -> o. -- the on handlers
type a_start   channel M -> o.               -- the agent as a process
a_start Inbox :- a K, serve_agent a_handle K Inbox.
```

Some items generate more predicates:

| Items | Generated predicates |
|---|---|
| methods | `a_methods Ms` and `a_mind M` (module `bratman`) |
| moments | `a_timeline Ms` (module `hybrid`) |
| norms, or `obeys` | `a_order O` (module `kelsen`): the agent's own norms merged with those of the systems it obeys |
| norms, or `obeys` | `a_model F M`: the agent's legal order as a model of intuitionistic hybrid logic (frame `F`: `cumulative`, `separate` or `resolved`) |

The knowledge `K` is the term `agent(Name, W, A, D, V, Prefs, I)`:

- `W`: the beliefs;
- `A`: the actions;
- `D`: the desires, `desire(Name, Goal, Status, Worth)`;
- `V`: the value links;
- `Prefs`: the preference chains;
- `I`: the intentions.

The process `a_start Inbox` serves the inbox. It receives a message, runs
the first handler that matches it, and continues with the new knowledge. If
no handler succeeds, it continues with the old knowledge.

```prolog
template judge : fact receives command {
    believe not productive.
    action findOwnership post ownership.
    desire clearLaw when (ownership, plaintiff) ; (not ownership, defendant).
    clearLaw promotes lessLitigation.
    on(decide(L, Reply), K, K2) :- evaluate_level(K, L, _, _, _, D),
                                   perform(D, K, K2), Reply ! D.
}
agent tompkins : fact uses judge {
    believe f1, f2, f3.
    prefer lessLitigation > economicBenefit.
    obeys new_york, english.
}
```

## 11. System blocks

A system block is a Kelsenian legal order: a set of norms with a validity
hierarchy and a precedence.

```prolog
system new_york : fact {
    basic constitution.
    norm reception permits anyone does findDefendant under constitution.
    norm occupancy forbids ownership when f2 under reception.
    norm remedy obliges anyone does findPlaintiff when ownership under reception.
}
system livingston_law : fact {
    norm pursuit_rule obliges ownership when f1, encouraged under reception.
    precedence pursuit_rule > occupancy.
}
```

| Item | Meaning |
|---|---|
| `basic n` | a basic norm (*Grundnorm*): presupposed, not derived |
| `norm n M T [when C] [upon d1, …] [costing c] [under n1, …]` | the norm `n`, with modality `M` ∈ {`obliges`, `permits`, `forbids`}, applies to the target `T` when the formula `C` holds; with `upon`, only once one of the norms `d1`, … has been broken (a sanction; target `upon(["d1", …], T)`); breaking it costs `c` ≥ 0 (0 if not said; a permission cannot be broken); it derives its validity from `n1`, … |
| `precedence n1 > n2 > …` | `n1` ranks above `n2`; precedence is closed reflexively and transitively |

The target of a norm is either:

- a formula (*ought to be*), addressed to everyone; or
- `who does a` (*ought to do*), where `who` is a name, a list `[a, b]` or
  `anyone`; or
- `who does a within n after c` (*ought to do*, with a deadline): each time `who`
  does `c`, `a` is obliged (or forbidden) in its next `n` actions. Without
  `after`, the time starts with the period; without `within`, it lasts to its
  end. Only `obliges` and `forbids` take a deadline, and `a` and `c` are names of
  actions (target `timed("c", "a", n)`, with `""` and 0 for what is left out).

A norm is the term `norm(Id, System, Addressees, Modality, Target, Condition, Cost)`.

`under` may name a norm of another system. This creates a normative
connection between systems: `keeble` in `english` is valid `under
reception` in `new_york`.

A system block `s : T` generates:

- `s O`: the order, of type `lorder T`;
- `s_model Ks F M`: the order as an IHL model for the agents `Ks`.

The module `kelsen` decides validity, precedence and the deontic operators
(§14). An agent's norm items form its own system, named after the agent,
which is merged with the systems the agent `obeys`.

## 12. Model blocks

A model block declares a finite model of intuitionistic hybrid logic (Braüner
& de Paiva) and formulas to check in it:

```prolog
model court {
    state s0 knows w1, w2.
    state s1 extends s0 knows w3.
    w1 sees w2 in s0.
    same w2, w3 in s1.
    holds possession at w2 in s0.
    nominal actual = w1.
    formula f1 : @actual(dia possession).
    formula f2 : box (possession implies not bot).
}
```

| Item | Meaning |
|---|---|
| `state s [extends s1, …] [knows w1, …]` | a state of knowledge above `s1` (s1 ≤ s), with the worlds `w1`, … in addition to those of `s1` |
| `w1 sees w2 in s` | accessibility $\prec_s$ |
| `same w1, w2 in s` | identification $\sim_s$ |
| `holds p at w1, w2 in s` | valuation $\nu_s$ |
| `nominal a = w` | the nominal `a` names `w`; `w` must be a world of every state |
| `formula name : F` | a named formula |

Each item declared at a state also holds at every state that extends it,
so the model is monotone by construction.

The formulas are built from:

- propositions, `top`, `bot`;
- `and`, `or`, `implies`, `not`;
- `box`, `dia`;
- `@a`, `@a(F)`;
- `single p`, the operator Q: p is true at exactly one world.

`model m` generates:

- `m M`, the model, of type `ihl_model`;
- `m_formula Name F`, the declared formulas.

Check them with `isat`, `ihl_valid` and `ihl_problems` of the module `ihl`.

## 13. Execution

### 13.1 Proof search

Goals run left to right. Clauses are tried in order, and failure
backtracks to the most recent choice point, as in λProlog:

- `pi x\ G` introduces a fresh constant;
- `D => G` adds `D` to the program while `G` runs;
- if-then-else, `not` and `once` cut away the remaining choices of their
  condition.

Arithmetic needs ground arguments. An unbound argument is an
*instantiation error* at run time.

### 13.2 Modes and determinism

The compiler infers, for each predicate:

- **Procedures.** A predicate is compiled once per call pattern: the set of
  its arguments that are ground at the call. Procedures are created on
  demand, starting from `main`. Closures, and predicates that `=>` can
  extend, use the generic procedure, in which no argument is assumed ground.
- **Groundness.** Which arguments are ground on success. This is a greatest
  fixpoint, so a recursive predicate such as `append` is found to bind its result.
  The results of `findall` count as ground only if the goal binds its solutions
  completely.
- **At most one solution.** A procedure has at most one solution when two
  conditions hold:
  - its clauses are mutually exclusive: on a ground input, where they have
    different constants or constructors, also below the top (`norm(_, to_do(A))`
    and `norm(_, to_act(F))`, or `[1 | _]` and `[2 | _]`), or by the result of a
    call (below);
  - each clause body has at most one solution.

  Two clauses are also mutually exclusive when each calls the same procedure,
  which has at most one solution, on the same ground inputs, into a new
  variable, and then tests that variable against different constructors:

  ```prolog
  val(M, S, P, D) :- kst(M, S, K), K = kstate(_, _, _, _, V), memb(pr(P, D), V).
  val(M, S, P, D) :- kst(M, S, K), K = mkstate(_, _, _, _, _, V), memb(pr(P, D), V).
  ```

  The result must be tested after the call. Written as
  `kst(M, S, kstate(_, _, _, _, V))`, the pattern goes into the call, and a
  callee that commits to its first solution (with `once`) may find a different
  result for each pattern; such clauses are not taken as exclusive.
  `examples/determinism.edoxa` shows both rules, and what goes wrong with the
  pattern inside the call.

  **Calls through closures.** `map`, `filter`, `foldl` and other predicates
  that call a closure are compiled once for each mode, and stay `nondet`: their
  callers may pass closures with several solutions. But a call that passes a
  closure with at most one solution, in the pattern in which it is called,
  has at most one solution too:

  ```prolog
  twice(L, M) :- map(double, L, M).                    -- semidet
  flip(both(Fs)) = both(Gs) :- map(F\ G\ G = flip(F), Fs, Gs).
  picks(L, M) :- map(pick, L, M).                      -- nondet: pick is
  ```

  Such a call commits to its first solution, as `once` would, and leaves no
  choice point; this loses nothing. A predicate that passes a closure
  parameter of its own on (`apply_all(P, L, M) :- map(P, L, M).`) has the same
  property, for its callers. The closure must be written at the call (a
  predicate's name or a lambda), not held in a variable.

**Mode declarations.** Modes and determinism are inferred, and nothing needs
to be declared. A predicate may still state, for a mode, how many solutions it
has; the compiler checks the promise against what it infers:

```prolog
type lookup  string -> int -> o.
mode lookup (in, out) semidet.        -- given the first argument: at most one
mode lookup (out, out) nondet.        -- given nothing: a search
```

- A mode gives `in` or `out` for each argument (for a function, the result is
  the last argument). `in` means ground at the call.
- The determinism is `semidet` (at most one solution) or `nondet` (any
  number). `det` and `multi` also say that a call succeeds, which is not
  inferred; they are refused.
- `semidet` must be inferred `semidet`. `nondet` allows either, since a
  procedure with at most one solution keeps that promise too.
- Each declared mode is compiled and checked, even if no call uses it: a
  declaration is part of the module's interface.
- A predicate without a declaration is inferred as before; declarations
  change no compiled code.
- `mode` begins a declaration only when a name and `(` follow, so `mode(X)`
  can still be a clause.

A broken promise is an error at the declaration, with the reason that
`--dump` gives:

```
lk.edoxa:6: error: lookup/2 is declared semidet, but in mode (in, out) it is nondet:
  because the clauses at lines 7 and 9 can both match: no input argument has different constants or constructors in them
  hint: the clauses are told apart when argument 2 is input
```

  This is a greatest fixpoint. Such procedures are compiled as direct calls
  that leave no choice point. The analysis is conservative, so it never
  loses a solution.

`edoxac --dump` prints the inferred procedures. With `--check` it
writes no executable. Under each `nondet` procedure it says why it may have
several solutions, giving one cause:

- two clauses can both match: no input argument has different constants or
  constructors in them (it names their lines);
- a goal of a clause body may have several solutions: a call of a `nondet`
  procedure (it names the procedure and its mode, where the cause can be
  looked up in turn), a call of a predicate value, or a disjunction `;`;
- `=>` may add clauses to the predicate.

A recursive call is named only when nothing else is the cause. For example:

```
why.pick/2(in, out) is nondet
  because the call member(X, L) at line 16 may have several solutions (lists.member/2(out, in) is nondet)
  called in this mode by pick([1, 2], D) at line 35, in why.main/0 (and 1 more call)
```

The last line names the call that brought this mode in, from another
predicate. When clauses overlap, a hint says which input arguments would
tell them apart: the fewest, up to three, with every choice of that size.
It looks at the clause heads only, so in that mode the bodies may still have
several solutions:

```
why.code/2(out, in) is nondet
  because the clauses at lines 11 and 13 can both match: no input argument has different constants or constructors in them
  hint: the clauses are told apart when argument 1 is input
  called in this mode by code(C, 1) at line 34, in why.main/0
```

If the hint says that no mode tells apart the heads of two clauses, they
agree on every argument. Then either the predicate is a search, or one clause
is redundant, or a test in a body keeps them apart, such as
`not(X = position(_, _, _, _, _))`. The analysis does not look at such tests,
so the predicate stays `nondet`.

**Lists and other terms.** A clause head such as `p (X :: L)` takes a bound
argument apart without building a term. A predicate on lists or trees is fastest,
and needs no stack for its last call, when:

- it has at most one solution (see above), which needs an argument that is bound
  at the call and has another constructor in each clause, or an if-then-else;
- the recursive call is the last goal, as in
  `app (X :: L) M (X :: N) :- app L M N`.

**No occurs check.** As in most Prolog systems, `X = (1 :: X)` is not rejected. It
makes a cyclic term, and printing or comparing that does not end.

**Numbers.** Values of type `int` and `real` are kept as machine numbers where
the compiler knows that they are bound, which makes arithmetic and counting
loops many times faster. This changes no result: integers have 64 bits and wrap
around when they overflow, and an unbound variable in an expression is an
instantiation error. A predicate gains most when:

- its numbers are arguments of their own, not inside a list or another term;
- it has at most one solution (see above);
- its conditions do not call predicates that may have several solutions.

### 13.3 Processes and scheduling

- **Processes.** Each process is a coroutine with its own stack and trail,
  not a thread of the operating system, so a program can have many thousands.
  This applies to `main`, to each `spawn`, and to each branch of `P | Q`.
- **Scheduling.** By default exactly one process runs at a time. Control
  passes when the running process blocks or ends, or when it has made 1,000,000
  steps (allocations and calls; a few milliseconds) and another one is ready. So a
  process that never communicates cannot starve the others. Waiting processes are
  resumed in FIFO order.
  - `--quantum N` sets the number of steps, and the enabled branches of a choice
    then take turns. With `--quantum 0` a process runs until it blocks or ends.
  - With `--workers N`, up to N processes run in parallel on separate cores.
    Spawned processes do, and so do the branches of `P | Q` when all the
    variables they share are ground. Branches that share an unbound variable
    never run at the same time.
- **Determinism.** Execution is deterministic with one worker, whatever the
  quantum, unless it depends on the clock or the network. With a seed, the runtime picks at random among the enabled
  branches of a choice. With several workers the order of communications can
  vary from run to run.
- **Rendezvous.** Communication is synchronous. A sender and a receiver
  meet, the message is unified with the receiver's pattern, and both
  continue. A channel with a buffer (§8.1) lets the sender go on at once
  while there is room.
- **Waiting.** A process that waits for a time (`after`) or for the network
  (§14.4) does not hold up the others.
- **Deadlock.** If `main` has not ended and every process is blocked, the
  program stops with
  `Edoxa runtime error: deadlock: every process is blocked`. A process that
  waits for a time or for the network is not blocked.

### 13.4 Memory

Terms that can no longer be reached are reclaimed by a garbage collector. A
procedure with at most one solution (§13.2) makes its last call without using
stack, so a server such as `server C :- C ? X, ..., server C` can run
indefinitely in constant memory.

A loop that leaves choice points keeps its data, because it may backtrack to
them. Calls to unknown predicates count as such: write `once (map P L M)` in a
long-running loop when only the first solution is needed.

A collection stops every process. With `--workers N`, the workers share its
work. With 8 workers or more, collections are rarer, so a program uses more
memory: in one test with 16 workers, 248 MB instead of 76 MB. `--heap-mb`
limits this.

### 13.5 Agents

An agent runs as a process that receives messages on its inbox (§10). The
library `agents` provides the BDI cycle:

```prolog
execute(K, K1, E)      -- one step of the current intention:
                       -- E = acted(A) | succeeded(D) | failed(D) | idle
deliberate(K, K1)      -- with no intention: commit to the best option
pursue(K, K1, Events)  -- deliberate and execute until idle (at most 50 steps)
```

### 13.6 The debugger

`edoxac -g` adds source lines, predicates and variables to the executable (on
macOS, to `<out>.dSYM` next to it). There are two debuggers. `--debug` (§13.7),
built into the runtime, stops at the calls, exits, redos and failures of
predicates and needs nothing else. LLDB, with the commands of
`edoxac/debug/edoxa_lldb.py`, works at the level of machine code too, and is the
one for a crash in the runtime:

```sh
edoxac/build/edoxac -g prog.edoxa -o prog
edoxac/debug/edoxa-lldb prog            # program arguments may follow
```

After `make install`, the two commands are `edoxac` and `edoxa-lldb`.

In VS Code, with the extension in `vscode-edoxa/`, *Edoxa: Debug File* compiles the
file with `-g` and runs it under LLDB through `lldb-dap`: breakpoints are set in
the gutter of `.edoxa` files, the call stack shows Edoxa lines and the variables
Edoxa values, and the commands below work in the Debug Console.

| Command | Effect |
|---|---|
| `b path/3`, `b prog.edoxa:12` | a breakpoint on every clause of a predicate; on a line |
| `run`, `continue`, `kill`, `quit` | as in LLDB |
| `edoxa step` | go on to the next goal, of whatever clause or process. With `-a`, goals of the library count too |
| `edoxa next` | go on to the next goal of this clause, or of the clause that called it |
| `edoxa finish` | go on until this clause is done |
| `edoxa where` | the clauses being proved, from the innermost outwards |
| `edoxa vars` | the variables of the clause, with their types |
| `p X` | one variable |
| `edoxa processes` | every process, what it waits for, and where |

A run-time error stops the program at the goal that made it.

Use these commands instead of `next`, `finish` and `bt` of LLDB, which follow
the C stack: in compiled Edoxa the rest of a clause runs inside the predicate it
has called. Note also:

- A step is a line. Goals on one line are passed together, unless they call a
  predicate of the program.
- After a failure the program returns to an earlier choice. `next` and `finish`
  stop there if its clause is still being proved.
- A last call leaves no trace (§13.4), so `edoxa where` does not show the clause
  that made it.
- `<<process 1>>` is the number of a handle; `edoxa processes` shows the numbers
  that error messages use.
- With `--workers`, several processes move during one step. Debug with one
  worker if the error allows it.
- On macOS, LLDB needs the permission to run programs: `sudo DevToolsSecurity
  -enable`, if it asks.

### 13.7 The tracer

A program compiled with `-g` can report what its predicates do. This needs no
debugger:

```sh
edoxac/build/edoxac -g prog.edoxa -o prog
./prog --trace
```

| Option | Predicates that are reported |
|---|---|
| `--trace` | those of the program, without the library |
| `--trace=path,halve/2` | only these, of the program or of the library; may be combined with `--trace` |
| `--trace-all` | all, including built-in ones |

Every line has the number of a call, an event, and the call with the values its
arguments have at that moment. Indentation shows which call made it:

```
     4 call     path "b" "d" _10
     5 call       road "b" _13
     5 exit       road "b" "c"
     6 call       path "c" "d" _12
     7 call         road "c" _15
     7 fail         road "c" _15
     6 fail       path "c" "d" _12
     5 redo       road "b" "c"
     5 exit       road "b" "d"
```

| Event | Meaning |
|---|---|
| `call` | the predicate is called |
| `exit` | it has succeeded |
| `redo` | something later has failed, and it is asked for another solution |
| `fail` | it has no (more) solutions |

- The trace goes to standard error, and the output of the program to standard
  output: `./prog --trace 2> trace.txt` separates them.
- Processes other than `main` are named at the beginning of the line.
- A call without `exit` or `fail` was not finished: a solution was enough (as in
  the condition of `->`), or the process ended, or an error occurred. The last
  `call` before a run-time error is usually the one that made it.
- A predicate that is inferred to have at most one solution has no `redo`.
- A last call ends together with its caller, so a predicate that calls itself for
  ever never reports `exit`. The tracer remembers these calls, and the memory of
  such a program grows while it is traced.
- The goals `=`, `!`, `?`, `->` and lambda abstractions are not reported, and
  lines are cut after 500 characters.
- A trace is long and slow. Name the predicates that matter, with `--trace=…`.

#### Stopping at the events: `--debug`

`--debug` stops at the events of the tracer and asks what to do. It is built into
the runtime and needs no other program, but works at the level of Edoxa:
predicates, their arguments and processes. A crash in the runtime or in the
machine code is a matter for LLDB (§13.6).

```
$ ./prog --debug
     1 call main   (ports.edoxa:26)
debug> b likes/2
breakpoint at likes/2
debug> c
     8 call     likes "bob" "red"   (ports.edoxa:15)
debug> bt
     8 call     likes "bob" "red"   (ports.edoxa:15)
     6        favourite "bob" "red"   (ports.edoxa:28)
     1      main   (ports.edoxa:26)
debug> n
     8 fail     likes "bob" "red"   (ports.edoxa:15)
```

At the end of a line is the place of the call in the source: the file and the
line where the goal is written. A process starts at the place where it was
started (`|`, `spawn`). Where no goal made the call (`main`, or a call from the
runtime), it is the place where the predicate is declared.

| Command | Meaning |
|---|---|
| `s`, `step`, or an empty line | stop at the next event |
| `n`, `next` | stop at the end of this call (`exit` or `fail`), skipping what it calls |
| `o`, `out` | stop at the end of the call that made this one |
| `c`, `continue` | run to the next breakpoint |
| `b NAME`, `break NAME` | stop at every event of a predicate, `NAME` or `NAME/ARITY`, also of the library |
| `b`, `break` | list the breakpoints |
| `d NAME`, `delete NAME`; `d` | remove a breakpoint; all of them |
| `bt`, `where` | the open calls, this one first, with their arguments as they are now |
| `a`, `args` | the arguments of this call, one a line and not cut (`=`: the result of a function) |
| `p`, `print` | this call again, not cut |
| `q`, `quit` | end the program, with exit status 1 |
| `h`, `help` | the list of commands |

- The program must be compiled with `-g`. The commands are read from the
  terminal, so the program keeps its standard input; `--debug=FILE` reads them
  from a file instead, and the program runs on without stopping after the last.
- A breakpoint stops also inside `next` and `out`.
- Under `--debug` all processes run on one worker, whatever `--workers` says:
  while the program waits for a command, nothing else of it runs.
- `--trace` may be added: then every event is reported, and the debugger stops
  where its commands say.

### 13.8 The profiler

`--profile` tells where a program compiled with `-g` spends its time:

```sh
edoxac/build/edoxac -g prog.edoxa -o prog
./prog --profile
```

At the end it writes a table to standard error, after the program's output:

```
profile: 33.08 s, 25026 samples, about one a millisecond (0.0% outside the predicates)
  self%  total%        calls  predicate
   19.7    19.7     66065541  member/2  (library)
   10.9    16.4      9712067  sat/2  (library)
    7.7     7.7     24012198  append/3  (library)
    7.3    18.8     10687308  chain_from/4  (library)
    5.0    36.1      2736268  applicable/4  (library)
```

| Column | Meaning |
|---|---|
| `self%` | of the samples, those taken while the predicate itself was running |
| `total%` | those taken while it was running or waiting for a call it made, however deep |
| `calls` | how often it was called; exact, not sampled |

- Every millisecond, each worker that runs a process notes the predicate it is
  in and the open calls below it. A sample that falls in a lambda abstraction or
  in the runtime counts for the predicate that is open. One "outside the
  predicates" was taken before `main`, or in a process that is not running a
  predicate.
- The rows are sorted by `self%`, and the first 40 are shown.
- A last call replaces its caller, as in the tracer: the time of `app` in
  `nrev([X | L], R) :- nrev(L, R1), app(R1, [X], R)` does not count in the total
  of `nrev`.
- With `--workers N`, the samples of all workers are added together.
- The numbers are those of the `-g` program, which keeps terms readable for the
  debugger and runs about three times slower than an optimized one. Following
  the calls makes it another third slower. The proportions usually stay about
  the same in the optimized program, but this is not guaranteed.
- `--profile` can be combined with `--trace`, which reports the same lines as
  without it.

## 14. Standard library

The modules are in `edoxac/lib`, written in Edoxa. `builtin`, `processes`, `maps`,
`arrays`, `json`, `dates`, `net`, `http` and `csv` rest on primitives of the
runtime (`extern runtime`, §4); `sqlite` and `zlib` call their C libraries.

| Module | Contents |
|----------|------------------------------------------------------------|
| `builtin` | the types of §4; arithmetic (`+ - * / div mod abs min max sqrt`, conversions); comparisons; strings (`^`, `size`, `int_to_string`, `term_to_string`, `term_to_text` (the same on several indented lines, if one of 80 characters is too short), `format`, `join`, `pad_left`, `pad_right`, `string_to_int`, `split`, `lines_of`, `trim`, `substring`, `string_index`, `string_index_from`, `byte_at`, `copy_string`, `string_to_codes`, `codes_to_string`, `to_utf8`: §14.0); output (`print`, `write`, `nl`, `printf`, `flush`, `error`); input and files (§14.0); `garbage_collect`; `solutions` (sorted, unique) and `findall`; `new_channel`, `spawn`, `stop`, `replicate` |
| `lists` | `member`, `memb` (first match), `append`, `length`, `rev`, `nth`, `last`, `select`, `delete`, `map`, `filter`, `exclude`, `foldl`, `all`, `some`, `condense`, `remove_dups`, `sum`, `phrase` |
| `processes` | handles, outcomes, time limits, buffered channels: `start`, `await`, `watch`, `cancel`, `within`, `supervise`, `buffered`, `close`, `each` (§8.1, §8.2) |
| `maps`, `arrays` | persistent maps and arrays (§14.2) |
| `json`, `dates` | JSON texts, values of any kind as JSON, the clock and the calendar (§14.3) |
| `net` | TCP connections, and terms sent between programs (§14.4) |
| `http` | an HTTP/1.1 client for `http://` and `https://` (§14.5) |
| `csv` | CSV texts and files, in UTF-8, Latin-1 or Windows-1252 (§14.6) |
| `proofs` | the proof of a goal, or why it fails, as a term, to print or search (§14.7) |
| `why` | an agent that answers *why?* with a proof, cut at what the receiver knows (§14.7) |
| `samples` | values of any kind, for tests (§14.10) |
| `meta` | the rules of a program as data: read, compare and change them, and prove goals with them (§14.8) |
| `agents` | Atkinson's agents ⟨W, A, D, V⟩ with an audience. Parts: `agent_name`, `world`, `actions`, `desires`, `values`, `audience`, `intentions`. Satisfaction: `cert`, `known`, `assumable`, `sat_s`, `sat_a`, `true_in`, `possible_in`. Change: `after`, `perform`, `adopt`. BDI cycle: `plan`, `options`, `deliberate`, `execute`, `pursue`, `intend`, `drop`, `achieved`. Process: `serve_agent` |
| `karo` | the KARO logic: B, K, D, [α], ⟨α⟩, ability, opportunity, Can, goals, commit, uncommit (`karo_step`) |
| `bratman` | intentions as partial plans: `bratman_step`, `bratman_run`, `admissible`, `intends_that`, `expects` |
| `cl` | Cohen and Levesque's Happ, AGoal, PGoal and Intend over finite runs: `clsat`, `cl_record` |
| `hybrid` | nominals and @ over timelines: `hsat`, `at_moment`, `bel_at` ($\mathrm{Bel}_g^t$), `well_named`, `run_timeline` |
| `kelsen` | legal orders: `norm`, `valid`, `validity_chain`, `connections`, `precedes`, `prevailing`, `antinomy`, `conflicting`, `coherent`, `is_obliged`, `is_permitted`, `is_forbidden` (the system OS), `complies`, `lawful_actions`, `allowed_in`, `merge_orders`, `norm_relation` ($R^n_{a,g}$), `kelsen_model`, `joint_kelsen_model` |
| `schedules` | plans whose actions take time, under norms with a deadline: `choose_schedule`, `choose_fading`, `choose_teams`, `choose_again`, `choose_or_break`, `weigh_slots`, `weigh_fading`, `weigh_teams`, `instances_at` (after Shams et al., 2017) |
| `ihl` | intuitionistic hybrid logic on finite models: `isat`, `forces`, `ihl_valid`, `persistent`, `ihl_problems`. Multi-agent models: `mkstate`, labelled transitions `iedge`, epistemic relations `ieq`, and the formulas `ibox_act`/`idia_act` ([g:a], ⟨g:a⟩), `ibox_ag`/`idia_ag`, `iknow`, `iep_dia`. Communication as refinement: `comm_step`, `comm_ihl_model`, `comm_problems` |
| `conversation` | the steps of a model from the messages that agents received: `recorder`, `serve_recorded`, `recorded`, `claim`, `comm_steps` (§14.1) |

The manual has a chapter on each library:

- [edoxalang.md](../../dokumentation/edoxalang.md) §6–11: the agent libraries;
- the same, §12–14: processes, the network and HTTP, and data (JSON, dates, CSV);
- [../../atkinson](../../atkinson): argument scheme AS1, the objections to it,
  value-based argumentation frameworks, and AATS with argument scheme AS2.

### 14.0 Strings, input, files and the environment

A string is a sequence of bytes, as a rule UTF-8; positions count bytes from 0.
Any byte may be in it, a zero byte too: a file read with `read_file`, a body
fetched over HTTP and text received on a socket keep all their bytes, and `write`
shows the bytes that are not printable as `\xHH`, which reads back as the same
string. Only a name that the system takes (a file, a variable of the
environment, a host, a certificate) cannot hold a zero byte: the operation fails,
and `io_error` says why. A string knows its length, so `size`, `^`, `substring`,
`string_index_from` and `byte_at` take a time that does not depend on the length
of the string: a program can walk through a text of megabytes a byte at a time.
`substring`, `split`, `lines_of`, `trim` and the fields that `csv_rows` and
`csv_table` give share the bytes of the string they come from instead of copying
them, so a slice keeps that whole string alive. To keep a small piece of a large
text and let the rest go, copy it with `copy_string`.

| Goal or function | Meaning |
|---|---|
| `size S` | the number of bytes |
| `substring S From N` | `N` bytes from `From`; fewer at the end, `""` past it |
| `string_index Sub S I` | `I` is the first position of `Sub` in `S`; fails if there is none |
| `string_index_from Sub S From I` | the same, from `From` on |
| `byte_at S I B` | the byte at `I` (0 to 255); fails outside the string |
| `copy_string S` | a copy of `S` with bytes of its own, not shared with the string it was cut from |
| `string_to_codes S` | the Unicode code points; a byte that is not UTF-8 becomes U+FFFD |
| `codes_to_string Cs` | the string of the code points; an error for one that is not a character |
| `to_utf8 Enc S` | `S`, read in the encoding `Enc` (`"utf8"`, which drops a byte order mark, `"latin1"` or `"cp1252"`; another is an error), as UTF-8 |

```prolog
-- count the commas, a byte at a time
commas S I N C R :- (I >= N -> R = C
    ; byte_at S I B, I1 is I + 1, (B = 44 -> C1 is C + 1 ; C1 = C), commas S I1 N C1 R).
```


| Goal | Meaning |
|---|---|
| `read_line L` | the next line of the standard input, without its end; fails at the end of the input |
| `read_file Name Text` | the contents of a file, every byte |
| `write_file Name Text`, `append_file Name Text` | replace a file; add to it |
| `file_exists Name` | succeeds if there is such a file |
| `io_error Msg` | why the last of these operations failed |
| `program_args As` | the arguments of the program |
| `getenv Name V` | an environment variable; fails if it is not set |
| `halt Status` | end the whole program |

An operation that cannot be done fails, so a program can react:

```prolog
main :- (read_file "facts.txt" T -> forall (member L (lines_of T)) (print L, nl)
        ; io_error E, print E, nl).
```

### 14.1 Multi-agent IHL models and communication

Multi-agent models are data of the module `ihl`; there is no block syntax
for them.

```prolog
kind iedge     ::= iedge string string string string.     -- iedge(D, Ag, Act, E)
kind ieq       ::= ieq string string string.              -- ieq(Ag, D, E)
kind comm_step ::= comm_step string string string string. -- comm_step(Next, Sender, Receiver, Prop)
kstate ::= ... | mkstate string (list string) (list (pair string string))
                         (list iedge) (list ieq) (list (pair string string)).
               -- mkstate(S, Worlds, Same, Edges, Eqs, Val)
```

| Constructor | Meaning |
|---|---|
| `iedge(D, Ag, Act, E)` | at the state, the agent `Ag`, by the action `Act`, goes from world `D` to world `E` |
| `ieq(Ag, D, E)` | at the state, `Ag` cannot tell `D` from `E` ($D \approx_{s,\mathit{Ag}} E$) |

$\approx_{s,\mathit{Ag}}$ is the `ieq` pairs of `Ag` together with $\sim_s$,
closed to an equivalence (`ep_same`). The global access $\prec_s$ is the
union of all edges, whatever the agent and action.

| Formula | Holds at state s, world d, when |
|---|---|
| `ibox_act(Ag, Act, F)`, [Ag:Act] F | for every t ≥ s and every edge `iedge(d, Ag, Act, e)` at t, F holds at (t, e) |
| `idia_act(Ag, Act, F)`, ⟨Ag:Act⟩ F | for some edge `iedge(d, Ag, Act, e)` at s, F holds at (s, e) |
| `ibox_ag(Ag, F)`, `idia_ag(Ag, F)` | the same, over every action of `Ag` |
| `iknow(Ag, F)`, $K_{\mathit{Ag}}$ F | for every t ≥ s and every e with $d \approx_{t,\mathit{Ag}} e$, F holds at (t, e) |
| `iep_dia(Ag, F)` | for some e with $d \approx_{s,\mathit{Ag}} e$, F holds at (s, e) |

All agents share the worlds of a state. An agent follows only the edges
labelled with its name and knows only what holds in every world it cannot
tell apart; no relation takes an agent to worlds that are not in the
state. `iat(Nom, F)` (@) evaluates F at the world named `Nom` from any
world; it carries no agent.

**Communication.**

```prolog
comm_ihl_model(InitS, Worlds, Edges, Val, Obs, Steps, Noms, M)
  Obs    list (pair string (list string)): the propositions each agent observes at InitS
  Steps  list comm_step, in order
```

`comm_ihl_model` builds the model M:

- the state `InitS`, and one state `Next` for each step, each above the
  previous one; all have the worlds `Worlds`, the edges `Edges`, the
  valuation `Val` and no `Same` pairs;
- at each state, `ieq(Ag, D, E)` for D ≠ E exactly when D and E agree on
  every proposition Ag observes there (`build_ieqs`);
- an agent that speaks or hears but is not in `Obs` observes nothing;
- an agent says only what it knows. So `comm_step(Next, Sender, Receiver, Prop)`
  can happen just in the worlds where $K_{\mathit{Sender}}$ `Prop` holds before the
  step, and at `Next` the receiver tells these worlds from the others. When
  the sender can tell at every world whether `Prop` holds, they are the
  worlds where `Prop` holds. The receiver never learns more than the sender
  knew;
- if the sender knows `Prop` in no world, there is no model:
  `comm_ihl_model` fails.

So $\approx_{\mathit{Receiver}}$ can only shrink along ≤, and $K_{\mathit{Ag}}$
F, once true, stays true. `ihl_problems` checks that edges grow along ≤
(covariant) and that indistinguishability only shrinks (contravariant).

```prolog
comm_problems(D, Worlds, Val, Obs, Steps, Ps)
```

`Ps` are the steps, in words, whose sender does not know what it says when
`D` is the actual world. It also explains why `comm_ihl_model` has failed.
With `Ps = []`, the whole conversation can have taken place in `D`.

**From messages to steps.** The module `conversation` builds the steps from
the messages that agents received on their channels:

| Predicate | Meaning |
|---|---|
| `recorder(Rec)` | start a recorder that listens on the channel `Rec` |
| `serve_recorded(Rec, Reads, H, K, Inbox)` | as `serve_agent(H, K, Inbox)`, and note the claims among the messages. For an agent block `a`, `H` is `a_handle` and `K` comes from `a(K)` |
| `Reads(Msg, Sender, Prop)` | written by the program: the claim that `Msg` makes, and who makes it. If it fails, `Msg` is not a claim and is not noted |
| `claim(P, C, Prop)` | the name of the claim that P has certainty C: `"p"` if C > 0, `"not_p"` if C < 0; fails if C = 0 |
| `recorded(Rec, Hs)` | what has been heard so far, the oldest first: `heard(Sender, Receiver, Prop)` |
| `comm_steps(Hs, Steps)` | the steps; the state after the n-th message is `"message n"` |

The receiver notes a message when it gets it, before its handler runs. So a message
that nobody received is not in the record, and a message comes after those that
led to it, also with several workers. Messages that do not depend on each
other may be recorded in either order.

Notes:

- The sender is the one that the message names: `Reads` takes it from the
  message, so a message type needs a field for it.
- A step passes a proposition only; edges and valuation are unchanged.
  Beliefs and intentions of agents change in the module `agents`
  (`set_belief`, `drop`, `intend`).
- `comm_problems` compares what was said with `Obs` and `Val`, not with the
  beliefs of the agents: an agent may believe, and say, what is false.
- Inside an agent block `intend` is a keyword; call the library predicate
  through a wrapper defined outside the block.

Example ([case_study/pierson/conference.edoxa](../../case_study/pierson/conference.edoxa)):

```prolog
comm_ihl_model "before" ["w_malice", "w_innocent"] []
    [pr "malice" "w_malice", pr "not_malice" "w_innocent"]
    [pr "trollope" ["malice"], pr "livingston" []]
    [comm_step "message 1" "trollope" "livingston" "malice"]
    [pr "actual" "w_malice"] M
```

`iknow "livingston" (iprop "malice")` fails at `before` (Livingston cannot
tell the two worlds apart) and holds at `message 1`; `ihl_problems M []`. The
program does not write the step: it comes from the message that Livingston received.

**Deontic status (module `kelsen`).** For a legal order `O`, an agent `Ag`
and its beliefs `W`:

| Predicate | Holds when |
|---|---|
| `is_forbidden(O, Ag, W, to_be(F))` | F entails the disjunction of the states that some prevailing norms forbid, where these norms can all be complied with. (In a coherent order: of all the forbidden states, if there are any) |
| `is_permitted(O, Ag, W, T)` | `T` is not forbidden (OS1) |
| `is_obliged(O, Ag, W, to_be(F))` | the negation of F is forbidden |
| the same for `to_act(F)`, `to_do(A)` | F is a formula of actions (`formula string`); `to_do("a")` is `to_act(lit("a", 1.0))` |
| `coherent(O, Ag, W)` | neither the forbidden states nor the forbidden conduct cover all cases; then, and only then, Pp ∨ P¬p (OS2) |
| `conflicting(O, Ag, W, Ids)` | a least set of prevailing norms, about states or about actions, whose prohibitions cover all cases |
| `breaches(O, Ag, W, Done, Ids)` | `Ids` are the norms about actions not complied with, when the actions `Done` (names) are all that Ag did |
| `broken(O, Ag, W, Done, Ids)` | the actions `Done` already break the norms `Ids`, whatever Ag does next |
| `outstanding(O, Ag, W, Done, Ids)` | in `breaches`, not in `broken`: what Ag must still do |
| `instances(O, Ag, W, Done, Is)` | the instances of the norms with a deadline after the actions `Done`: `instance(Norm, Modality, Action, From, Until, Standing)`, one each time the action that starts the norm is done. `From` is its time (the place of that action in `Done`; 0 for the beginning), `Until` is `due_at(T)` or `to_the_end`, `Standing` is `complied`, `violated` or `pending` (Shams et al., 2017, Definitions 11–14). `breaches`, `broken`, `outstanding`, `complies_after` and `lawful_after` take them into account: at its deadline, a pending obligation stands against every other action. An instance already violated stands against nothing more |
| `complies_after(O, C, A)`, `lawful_after(O, C, As)` | after the conduct `C = conduct(K, Done)`, the agent may do `A`; the actions it may do |
| `now_agent(C, K1)`, `did(A, C, C1)`, `done_in(Events, Done)` | the agent after its conduct; one more action recorded; the actions in the events of `pursue` |
| `delicts(O, C, Ids)` | the norms the agent of `C` has broken: `breaches` in its period, and `violations` in what it believes now |
| `sanctions(O, Cs, O1, Ds)` | `O1` is `O` with the sanctions that the conducts `Cs` call for in force; `Ds` are `due(Sanction, Offender, Delict)`. A sanction not applied is a delict in its turn |
| `weigh(O, K, Plan, Out)` | `Out = outcome(Plan, Reached, Broken, Utility)`: the active desires whose goal holds before or after one of the actions, the norms the plan breaks (`delicts`, with the period ending with the plan) paired with how many times (each broken instance of a norm with a deadline counts), and the worth of what it reaches less the cost of what it breaks (Shams et al., 2017, Eq. 19) |
| `plans(O, K, N, Os)`, `best_plans(O, K, N, Os)` | the plans of at most `N` actions (whose preconditions hold when they are done) that reach a desire, weighed; those with the greatest utility, the shortest of them. A norm is not a barrier: the agent may break it when what it gains is worth more |
| `weigh_after(O, C, Plan, Out)`, `plans_after(O, C, N, Os)`, `best_plans_after(O, C, N, Os)`, `choose_after(O, C, N, Out)` | the same for a plan that continues the conduct `C = conduct(K, Done)`: what to do next in the middle of the period. The plan is weighed with what is already done (`Done` and `Plan` together): the past is the same for every continuation, and the norms it has started still bind. Once a desire is reached, the empty plan (to do nothing more) is one of the plans |
| `choose(O, K, N, Out)` | the first of `best_plans`. `choose` and `choose_after` do not weigh every plan: they visit each state once (what is believed, reached and still pending), so a larger `N` costs little once all the states have been seen. The time grows with the number of states, which is exponential in the number of independent goals. Beliefs, conditions and effects must be ground |
| `choose_schedule(O, K, Durations, H, Out)` | module `schedules`: the same for actions that take time, one at a time. `Durations` is a list of `pr Action Time` (1 if an action is not there), and `Out = schedule(Slots, Reached, Broken, Utility)` with `Slots` a list of `slot(Start, End, Action)`: the best schedule that ends by the time `H`, of these one that ends first. An action needs its conditions when it starts, and has its effects when it ends. Norms with a deadline count units of time: from the end of the action after `after`, the action they are about has to start (or not to start) before the time of `within` is over (Shams et al., 2017, Definitions 2–14). With every action lasting 1 they mean what they mean for `choose`. The agent may wait, which it does only for a prohibition to end. `within` and the durations are in the same unit; a coarser unit makes waiting faster to plan |
| `choose_fading(O, K, Durations, Fades, H, Out)`, `weigh_fading(O, K, Fades, Slots, Out)` | module `schedules`: the same as `choose_schedule` and `weigh_slots`, with desires whose worth falls with time. `Fades` is a list of `fades(Desire, Points)`, with `Points` pairs `pr Time Percent` in order of time: what is left of the worth when the desire is first reached, in straight lines between the points, constant before the first and after the last, rounded down. The percentages may not rise (an error); a desire that is not there keeps its worth |
| `choose_teams(O, K, Teams, Durations, Fades, H, Out)`, `weigh_teams(O, K, Teams, Fades, Jobs, Out)` | module `schedules`: the same as `choose_fading` and `weigh_fading`, for several teams at once. `Teams` is a list of `team(Name, Actions)`, and `Out = joint(Jobs, Reached, Broken, Utility)` with `Jobs` a list of `job(Team, Start, End, Action)`. The beliefs, the desires and the norms are those of the agent `K`, whose own actions are not used; the teams share the beliefs. Each team does one thing at a time. The actions of two teams may overlap unless a condition or an effect of one contradicts one of the other (Definition 6 of Shams et al.; `in_conflict(A, B)`). A norm speaks of the name of an action, whichever team does it. The best plan may start an action later than it could, so that a deadline counted from its end is still open when another team is free. No team waits when starting sooner would do as well. The time to plan grows fast with the teams and with a finer unit |
| `choose_again(O, K, Teams, Durations, Fades, H, History, Out)`, `weigh_history(O, K, Teams, Fades, News, Jobs, Out)` | module `schedules`: to plan again in the middle of the period. `History = history(Now, Jobs, News)`: `Jobs` are those started by the time `Now`, with the times they really took; one under way has the end now expected, and is finished (to break it off: `choose_or_break`). `News` is a list of `news(Time, Name, Effects)`: what happened by itself, and what it changed; a norm can oblige to something `after` it, by its name. What can change (a road is open, a hospital works) has to be a fact, and a condition of the actions. `Out` has the past jobs too and weighs the whole period; deadlines that run go on running. `Durations` are those of the jobs to come. A history that cannot be is an error |
| `choose_or_break(O, K, Teams, Durations, Fades, H, History, Breaks, Out)` | module `schedules`: as `choose_again`, when what is under way may be broken off now. `Breaks` is a list of `break_off(Team, End, Action)`: the team may leave what it does, is then free at `End` (now or later: it may have to come back), and what it did counts as the job `Action`, usually an action without effects whose condition never holds. An obligation to do what was broken off is then not met. An action that a norm forbids is not broken off, since the history would no longer show that it was begun. If going on is as good, it goes on |
| `weigh_slots(O, K, Slots, Out)`, `instances_at(O, Ag, W, Slots, Is)` | module `schedules`: a given schedule, weighed; the instances of the norms with a deadline in it |
| `cost_of(O, N, C)`, `worth_of(K, D, V)` | what breaking the norm `N` costs; what reaching the desire `D` is worth to `K` |
| `entails(Fs, Gs)` | when all the formulas `Fs` are true, so is one of `Gs` |
| `satisfiable(Fs)`, `equivalent(F, G)` | the formulas can all be true; are true in the same cases |

Entailment is that of propositional logic: a literal `lit(P, T)` is P if T > 0
and not P otherwise, whatever the size of T; the content of a `check` is unknown.
The variables of a norm stand for all their instances. A permission E that strictly precedes the
prohibition of G, where E entails G, leaves G ∧ ¬E forbidden. The time grows exponentially
with the number of alternatives in the worst case.

**The frames of `kelsen_model` and `joint_kelsen_model`.** At the state of a norm n:

| Frame | Transitions |
|---|---|
| `cumulative` | those allowed by n and by every norm it derives from (`grounds(O, N, Ms)`), each taken without regard to precedence |
| `separate` | those allowed by n alone |
| `resolved` | as `cumulative`, counting only prevailing norms, with their exceptions; the states are the valid norms |

In a model with the frame `resolved`, `lawful_transition(M, D, E)`, a transition from D
to E at every state, holds just when the action that leads from D to E
complies with the order.

### 14.2 Maps and arrays

Both are *persistent*: an operation makes a new map or array and leaves the old
one as it was, so backtracking needs no undoing.

A `map K V` (module `maps`) goes from ground keys to values. An operation on
one key takes logarithmic time. Maps with the same entries are equal.

| Goal or function | Meaning |
|---|---|
| `empty_map M` | the map without entries |
| `put_map K V M M2` | `M2` is `M` with the value `V` for `K` |
| `get_map K M V` | the value of `K`; fails if there is none |
| `remove_map K M M2` | `M2` is `M` without `K` |
| `map_size M` | the number of entries (a function) |
| `map_to_list M L`, `map_keys M Ks`, `map_values M Vs` | pairs `pr K V`, keys, values, in the order of the keys |
| `list_to_map L M` | from a list of pairs; the last value of a key counts |
| `update_map K P D M M2` | the value `V` of `K` (`D` if there is none) becomes `W`, where `P V W` |

An `array A` (module `arrays`) finds its elements by position, from 0. It is a
tree whose nodes have 32 children; `set_array` copies one path of it.

| Goal or function | Meaning |
|---|---|
| `list_to_array L A`, `array_to_list A L` | conversions |
| `new_array N X A` | `N` times `X` |
| `array_size A` | the number of elements (a function) |
| `get_array I A X` | element `I`; fails if there is none |
| `set_array I X A A2` | `A2` is `A` with `X` at `I`; fails if there is no element `I` |
| `push_array X A A2` | `A2` is `A` with `X` after the last element |

### 14.3 JSON and dates

```prolog
kind json ::= jnull | jtrue | jfalse | jint int | jreal real | jstr string
            | jarr (list json) | jobj (list (pair string json)).
```

| Goal (module `json`) | Meaning |
|---|---|
| `string_to_json T J` | reads a JSON text (RFC 8259); fails if it is not one, and `io_error` tells where |
| `json_to_string J T`, `json_to_text J T` | writes it on one line; indented |
| `member_json N J V` | the member `N` of an object |
| `at_json Path J V` | follows member names: `at_json ["user", "name"] J V` |
| `to_json X J` | `J` is the value `X`, of any type made of numbers, strings and kinds with constructors |
| `from_json J X` | back, by the type that is expected of `X`; fails if `J` has another form, and `io_error` tells where |

The members of an object keep the order of the text. An integer that does not
fit in 64 bits is read as a `jreal`.

`to_json` and `from_json` need no code for a kind; the compiler describes the type to them:

| Value | JSON |
|---|---|
| `int`, `real`, `string` | a number, a number, a string |
| a list | an array |
| a list of `pr K V` where `K` is a `string` | an object, whose members are the pairs in their order |
| `pr A B` | an array of two |
| a value of kind `json` | itself: for parts whose form is not known |
| a constructor without arguments, `dot` | its name, `"dot"` |
| with one argument, `circle 1.5` | `{"circle": 1.5}` |
| with several, `at 1 2` | `{"at": [1, 2]}` |

```prolog
kind shape ::= circle real | box int int | group string (list shape) | dot.

type read_shape  string -> shape -> o.
read_shape T S :- string_to_json T J, from_json J S.

to_json (group "g" [dot, box 2 3]) J, json_to_string J T    -- {"group":["g",["dot",{"box":[2,3]}]]}
read_shape "{\"group\": [\"g\", [{\"circle\": \"big\"}]]}" S
     -- fails; io_error: JSON, at ["group"][1][0]["circle"]: expected a number, found the string "big"
```

- An integer is accepted where a `real` is expected, not the other way round.
- The value must be ground. Types without constructors, such as `map`, have no JSON form, which is an
  error when compiling: use `map_to_list` and `list_to_map`.
- A predicate for values of any type passes the description on, as with `send_term` (§14.4):
  `type save  string -> A -> typerep A -> o.`

A *time* in the module `dates` is a number of milliseconds since 1970-01-01
00:00 UTC. The calendar is the Gregorian one.

```prolog
kind date      ::= date int int int.            -- year, month, day
kind datetime  ::= datetime date int int int.   -- date, hour, minute, second
```

| Goal | Meaning |
|---|---|
| `now T`, `stopwatch T` | the time; microseconds since some fixed moment, for measuring |
| `local_offset T M` | at the time `T`, local time is `M` minutes ahead of UTC |
| `date_to_days D N`, `days_to_date N D` | days since 1970-01-01; the first fails if there is no such date |
| `valid_date D`, `weekday D W` | a test; 1 is Monday, 7 is Sunday |
| `add_days K D D2`, `days_between D1 D2 N` | `D2` is `K` days after `D`; `D2` is `N` days after `D1` |
| `time_to_datetime T D`, `time_to_local T D` | in UTC; in local time |
| `datetime_to_time D T` | from UTC |
| `date_to_string`, `string_to_date` | `2026-12-16` |
| `datetime_to_string`, `string_to_datetime` | `2026-12-16T09:30:00` |

### 14.4 The network

The module `net` has TCP connections. A process that waits for the network does
not hold up the others. An operation that cannot be done fails, and `io_error`
tells why.

| Goal or function | Meaning |
|---|---|
| `listen Host Port L` | accept connections; `""` is every address of the machine, port 0 a free one. Use `"127.0.0.1"` for programs on the same machine |
| `port_of L` | the port (a function) |
| `accept L S` | the next connection |
| `connect Host Port S` | connect to a listener |
| `connect_tls Host Port S` | the same, encrypted: see below |
| `connect_tls_with Ca Host Port S`, `listen_tls Host Port Cert Key L` | with certificates of one's own |
| `send_text S T` | send a text |
| `receive_line S L`, `receive_text S N T` | the next line, which fails at the end of the connection; `N` bytes, or fewer at the end |
| `send_term S X`, `receive_term S X` | send and receive a term |
| `close_socket S`, `close_listener L` | sockets are not collected: close them. A process that waits for one that is closed fails |
| `serve_socket L P` | runs `P S` as a process for every connection `S`; `P` must close it |
| `encode_term X T`, `decode_term T X` | the same encoding as a string, for example for files |

**Types.** The receiver checks that a term has the type it expects, and
`receive_term` fails if it has not. Terms made of `int`, `real`, `string` and
kinds with constructors can be sent. Channels, goals and functions cannot; the
compiler rejects them.

The type must be known where the term is sent or received. A polymorphic
predicate takes it as a last argument of type `typerep A`, which the compiler
supplies in calls:

```prolog
type send_all  list socket -> A -> typerep A -> o.
send_all nil _ _.
send_all (S :: L) X R :- send_term S X R, send_all L X R.

send_all [S1, S2] (ask 1 [2])       -- the last argument is left out
```

**Encrypted connections.** `connect` and `listen` neither encrypt nor
authenticate: with them, listen on `"127.0.0.1"` unless other machines have to
connect. For everything else there is TLS (version 1.2 or newer). Only opening is
different; the operations on the socket and the listener are the same:

```prolog
connect_tls "example.com" 443 S, send_text S "GET / HTTP/1.0\r\nHost: example.com\r\n\r\n"

listen_tls "" 4433 "server.pem" "server.key" L, serve_socket L answer
connect_tls_with "server.pem" "my.server" 4433 S
```

- `connect_tls` succeeds only if the server proves with a certificate that it is
  `Host` (a name or an address). The certificate must be vouched for by an
  authority that the system trusts, or, with `connect_tls_with`, by a certificate
  in the file `Ca`. There is no way to switch this off.
- `listen_tls` takes the certificate of the server, with those that vouch for it,
  and its key, as files in PEM format. The server does not ask clients for a
  certificate: if it must know who they are, the program has to find out.
- The handshake of a server takes place when the connection is first used, in the
  process that uses it, so a slow client does not hold up the others.
- A connection that breaks off is an error (`io_error`), not the end of the input.
- TLS uses the OpenSSL library (version 3; on Linux also 1.1) of the computer on
  which the program runs. It is loaded at the first use, so other programs do not need it. If it
  is not found, set `EDOXA_LIBSSL` to the file name of `libssl`.

### 14.5 HTTP

The module `http` is a client of HTTP/1.1, for `http://` and `https://` URLs.
The runtime does the exchange on a connection of its own: while a process waits
for a server the others go on, and it can be cancelled (`within`, `cancel`). A
request that cannot be made fails, and `io_error` tells why. A response with any
status, 404 or 500 too, is a response.

```prolog
kind response ::= response int (list (pair string string)) string.
```

| Goal | Meaning |
|---|---|
| `http_get Url R` | GET |
| `http_request Method Url Headers Body R` | any method; `Headers` is a list of `pr Name Value` |
| `http_request_with Ca Method Url Headers Body R` | trusting the certificates in the file `Ca` (`""`: those the system trusts) |
| `http_get_within Ms Url R` | GET; fails if there is no response within `Ms` milliseconds, and closes the connection |
| `http_get_ok Url Body` | GET; fails unless the status is 2xx |
| `status_of R S`, `body_of R B`, `header_of Name R V` | the parts; the names of the headers of a response are in lower case |

```prolog
Url = "https://earthquake.usgs.gov/fdsnws/event/1/query?eventid=us2000ar20&format=geojson",
(http_get_ok Url B -> string_to_json B J, ... ; io_error E, print E, nl)

http_request "POST" Url [pr "Content-Type" "application/json"] Json R
```

- HTTPS checks the server's certificate as `connect_tls` does (§14.4).
- Up to 5 redirections (301, 302, 303, 307, 308) are followed; after that the last
  response is the answer. A 303, and a 301 or 302 of a method other than GET and
  HEAD, continues with GET and no body. `Authorization` and `Cookie` are not sent
  to another host.
- The client sends `Host`, `Connection: close`, `Content-Length` when there is a
  body, and `User-Agent: edoxa` and `Accept: */*` unless `Headers` has them. It
  reads bodies by `Content-Length`, chunked, or to the end of the connection.
- A body is a string of bytes, which may be binary (an image, gzip). Text is in
  the server's encoding: `to_utf8 "latin1" B` converts it.
- Not supported: user names in URLs, compression, keep-alive, proxies.

### 14.6 CSV

The module `csv` reads and writes CSV as in RFC 4180: fields in double quotes may
hold the delimiter, line ends and doubled quotes; lines may end with LF, CRLF or
CR; empty lines are skipped. A row is a `list string`.

| Goal or function | Meaning |
|---|---|
| `csv_rows Text Rows` | the rows of a text, with `,` |
| `csv_rows_with Delim Enc Text Rows` | with another delimiter (`";"`, `"\t"`) and encoding (`"utf8"`, `"latin1"`, `"cp1252"`) |
| `read_csv File Rows`, `read_csv_with Delim Enc File Rows` | the same from a file |
| `csv_table Text Tab`, `csv_table_with Delim Enc Text Tab`, `read_csv_table File Tab` | the same rows as `array (array string)` (§14.2): for large files, since the collector follows a node of up to 32 rows, not a cell for each field (262,144 rows: a quarter less memory, 40% less of the collector's time) |
| `rows_to_csv Rows`, `rows_to_csv_with Delim Rows` | the text of rows (functions); a field is quoted when it must be; every row ends with a newline |
| `csv_records Rows Recs` | the first row names the fields: each other row becomes a list of `pr Name Value`; a missing field is `""` |
| `csv_pairs Header Row Pairs`, `csv_field Name Rec V` | one record; the field `Name` of a record |

```prolog
read_csv_with ";" "latin1" "clues.csv" Rows, csv_records Rows Recs,
forall (member R Recs) (csv_field "NOM_LOC" R N, print N, nl)
```

A quoted field that is not closed fails, and `io_error` names the line.

### 14.7 Explanations

`explain G P` (module `proofs`) proves the goal `G`, with the same solutions in the same
order, and gives the proof of each as a term `P`:

```prolog
module tort.
accumulate proofs.

type damaged, excused  string -> string -> o.
type liable            string -> o.
damaged "ann" "fence".
damaged "bob" "car".
excused "bob" "car".
liable X :- damaged X Thing, not (excused X Thing).

main :- explain (liable "ann") P, print_proof P.
```

```
liable "ann"                              tort.edoxa:9
  damaged "ann" "fence"                   tort.edoxa:6  (fact)
  not (excused "ann" "fence")             no proof was found
```

```prolog
kind proof ::= step call string (list proof)   -- goal, "file:line" of the clause, its proofs
             | fact call string                -- a clause without a body
             | given call                      -- not looked into
             | assumed call string (list proof) -- by a clause of D, in D => G at that line
             | known call (list piece)         -- left out by cut_proof: the reader knows it
             | absent call                     -- not G: no proof of G was found
             | reason (list piece) proof.      -- a clause with because
```

- `G` must be a call of a predicate, written out: `explain (liable X) P`. A goal in a
  variable, or one of several parts, is an error of compilation; give it a predicate.
- A `call` is a goal as it was proved. A program can print it (`term_to_string`), compare
  it and ask for its name (`call_name`), but not take it apart.
- The proof of a condition has the branch that was taken, and before it the proof of the
  condition, or `absent` where `else` was taken. `once G` has the proof of `G`.
- A clause may end in a **reason**, which is printed in place of its goal:

  ```prolog
  liable X :- damaged X T, not (excused X T)
      because "Art. 1910: %s damaged the %s without an excuse" [X, T].
  damaged "ann" "fence" because "the police report 12/3".
  ```

  ```
  Art. 1910: ann damaged the fence without an excuse  tort.edoxa:9
    the police report 12/3                  tort.edoxa:6  (fact)
    not (excused "ann" "fence")             no proof was found
  ```

  Each `%s` stands for an argument, of any type, and `%%` for a percent sign. The arguments
  can use the variables of the clause and call functions (if one fails, the step has no
  reason). The compiler checks their number. `because` changes nothing else in the
  clause, costs nothing without `explain`, and is an ordinary name elsewhere. A
  function has no reasons.
- Equations, functions, and what `builtin` declares (comparisons, `print`) are left out.
- A predicate that calls a **closure** shows the proof of what it called: in
  `every (X\ likes X "tea") L` that of each `likes`. This holds for abstractions, for
  predicates with some arguments given (`every (likes "bob") L`) and for closures passed on
  as arguments, but not for one taken out of a term. `map`, `filter`, `foldl` and `some` of
  `lists` give the proofs for all elements below one step.
- In **`D => G`** a goal proved by a clause of `D` is `assumed`, with the proofs of the
  body of that clause. The proof of `D => G` is that of `G`.
- **`kelsen` and `agents`** are looked into where a question is answered (`valid`,
  `prevailing`, `is_forbidden`, `complies`, `stands_against`, `true_in`, `plan`, ...). Their
  steps are sentences, and only name what matters; their helpers are left out:

  ```
  the norm occupancy prevails for court: no norm above it defeats it
    the norm occupancy applies to court
      the norm occupancy is valid
        occupancy derives its validity from a basic norm: ["constitution", "reception", "occupancy"]
      lit possession (-1.0) is known to hold
        possession has the certainty -1.0, and -1.0 is asked for
  ```

  A module of the library names these predicates with `explain valid, prevailing.`;
  the modules of a program are always looked into, and need no such line.
- `given` stands for goals whose clauses are not looked into: the rest of the
  library, `extern`, `solutions` and `findall`, processes and messages, `pi`, and closures
  out of a term.
- `absent` is a statement about the search and the clauses of the program. It does not
  say that the goal is false in the world.

| Predicate | |
|---|---|
| `print_proof P`, `proof_to_string P` | the proof as an indented text |
| `proof_leaves P Ls` | what it rests on: its `fact`, `assumed`, `given` and `absent` parts, in order |
| `reason_text Pieces` | the text of a `reason` |
| `proof_uses P Name` | the predicate `Name` proves a part of it |

**Why not.** `explain_not G R` succeeds if `G` has no solution, and `R` says why:

```prolog
explain_not (liable "bob") R, print_refusal R
```

```
liable "bob"                              (not proved)
  not (excused "bob" "car")               tort.edoxa:9  (fails, for it holds:)
    excused "bob" "car"                   tort.edoxa:8  (fact)
```

For each clause that matches a goal, `R` has the first goal of the body that cannot be proved,
with the values that the goals before it gave: once for each way to prove those (up to
5, then `others`). A goal that calls a predicate of the program is explained in turn; for
`not G`, the proof of `G` is the reason. A clause with `because` shows its text after `not:`.

```prolog
kind refusal ::= unproved call (list attempt)  -- why each clause that matches does not prove it
               | fails call                    -- a comparison, an equation, the library, C, a closure
               | refuted call (list proof)     -- not G, but G has these proofs
               | contrary (list proof)         -- the same in a clause of the library
               | deeper call                   -- below the depth asked for
               | untold.                       -- a helper of the library fails
kind attempt ::= attempt string (list piece) refusal   -- "file:line" of the clause, its reason
               | others.
```

| Predicate | |
|---|---|
| `explain_not G R` | why `G` fails, down to 5 goals below `G`; fails if `G` has a solution |
| `explain_not_to N G R` | the same, down to `N` goals |
| `print_refusal R`, `refusal_to_string R` | as an indented text |

- `G` is written out, as for `explain`, and `kelsen` and `agents` are looked into likewise.
- The search for the reason proves goals of `G` again: what they print or write happens
  again, and it takes longer than `G` itself, the more so the deeper it goes.
- That a goal fails says that the program has no proof of it, not that it is false.
- What a closure does is not looked into: `every P L` fails at `call P X`.

**Answering *why?*** The module `why` serves questions on a channel. The program says
which questions there are and how each is answered:

```prolog
accumulate why.
kind question ::= liable_is string | pays_is string.
type answers  question -> answer -> o.
answers (liable_is X) (since P)     :- explain (liable X) P.
answers (liable_is X) (since_not R) :- explain_not (liable X) R.
answers (pays_is X) (since P)       :- explain (pays X) P.

... serve_why answers c, c ! why "cem" (pays_is "ann") Reply, Reply ? since P, print_proof P ...
```

What somebody has been told is remembered by name, and a later answer leaves it out. Once cem
has asked about `liable_is "ann"`, `pays_is "ann"` is answered with:

```
pays "ann"                                tort.edoxa:13
  Art. 1910: ann damaged the fence without an excuse  (known)
  not (insured "ann" "liability")         no proof was found
```

| Message, predicate | |
|---|---|
| `why From Q Reply` | the answer: `since P`, `since_not R`, or `no_answer` if `answers` fails |
| `why_in_full From Q Reply` | the same, with nothing left out |
| `tell_why From P Reply` | cut the proof `P` for `From`; for the handler of an agent, which explains its own state |
| `already_knows From Cs` | `From` knows the goals `Cs` |
| `call_of G C` | `C` is the goal `G`, written out, as it stands in a proof; `G` is not proved |
| `cut_proof Cs P Q` | without a server: `Q` is `P` with `known` for each step whose goal matches one of `Cs`, where a variable stands for anything |
| `proof_goals P Cs` | the goals that `P` proves, without those that rest on an assumption |
| `proof_account P A`, `print_account A` | a proof in words (`account Goal Note Parts`), which `send_term` can send to another program, as it cannot a goal |
| `settled P`, `settled_refusal R` | with a constant (`'_1'`) for each variable without a value: a message must have none. The server does this |

- The goal that was asked about is never cut, nor are assumptions and `absent`.
- The server does not know if the state it once explained has changed: use `why_in_full` then.
- What is told about a goal that fails (`since_not`) is neither cut nor remembered.

A program pays only for what it explains: the compiler makes a second version of the
predicates that an `explain` reaches, and the others stay as they are. A proof is as
large as the computation. In the worst case, a recursion that only counts, making
the proof took 2 to 4 times as long as the goal alone, and about 250 bytes a step.

### 14.8 Rules as data

The module `meta` gives a program its own clauses as terms:

```prolog
accumulate lists, meta.

rules_of (liable _) Rs, print_rules Rs
```

```
liable A :- damaged A B, not (excused A B) because "Art. 1910: " A " damaged the " B.
```

```prolog
kind clause ::= rule string (list tm) body string (list tm)     -- name, arguments, body, "file:line", because
              | equation string (list tm) tm body string.       -- of a function: name, arguments, value, body, place
kind body ::= atom string (list tm) | value tm string (list tm) | apply tm (list tm) | same tm tm
            | both (list body) | either (list body) | cond body body body | neg body
            | under (list assumption) body | unread string.
kind tm ::= num int | dec real | txt string | app string (list tm) | pred string (list tm)
          | opaque string | var string.
```

A term of any type has the kind `tm`, so rules about different types can stand in one list; the
types are not checked there. A variable of a rule is a variable of Edoxa, new in each use of
`rules_of`. A clause is as the compiler has it after its first steps:
`F is twice A + 1` is `D = twice A, F = D + 1`, and an abstraction is a predicate of its own,
such as `adults__lambda1`.

| Predicate | |
|---|---|
| `rules_of (p _) Rs` | the clauses of `p`, which is written out with its arguments; not their values, only which predicate it is, matters |
| `theory_of (p _) Rs` | those and the clauses of all that they call, in the library too |
| `prove Rs B` | the solutions of the body `B` by the rules `Rs`, in the order of Edoxa |
| `derive Rs B Ds`, `print_derivation Ds` | the same, with how it was proved |
| `to_tm X`, `from_tm T X` | a value as a `tm`, and back; `from_tm` fails if `T` is not of the type expected of `X`, or has variables |
| `compare_rules Old New Gone Added` | the rules that only `Old` has, and those that only `New` has |
| `same_rule R S` | the same but for the names of variables and the place |
| `rule_name R`, `rule_place R`, `calls_in B Ns` | parts of a rule |
| `rule_to_string R`, `print_rules Rs`, `body_to_string B` | as text |

`examples/metaprogramming.edoxa` is a short tour: it reads a rule, changes it, runs both versions
and has a small interpreter of its own.

Rules can be changed before they are used, for instance to ask what a reform would do:

```prolog
type without_excuse  clause -> clause -> o.
without_excuse (rule N Xs (both [G, neg _]) Pl Why) (rule N Xs G Pl Why).

theory_of (liable _) Rs,
filter (R\ rule_name R = "liable") Rs Old, exclude (R\ rule_name R = "liable") Rs Others,
map without_excuse Old New, append New Others Reform,
prove Reform (atom "liable" [txt "bob"])
```

- The program itself does not change: `prove` interprets the rules it is given. It is
  slower than compiled code.
- `prove` knows the comparisons, arithmetic, `^`, `size`, `abs`, `int_to_string`, `int_to_real`, `term_to_string`,
  `findall`, `solutions`, `print` and `nl`. For any other name without a rule, and for processes and
  `pi` (`unread`), the program stops with an error, so that a gap does not pass for a "no".
- Two modules that declare the same name, with as many arguments, have it with the module in
  front (`kelsen.step`). Clauses assumed with `=>` when `rules_of` runs are not in the list.
- A reason that calls functions is left out.

### 14.9 Checks: goals that the compiler runs

```prolog
check "every shop has a keeper" :- not (shop S, not (keeps _ S)).

never "the norms %s and %s are opposed, and neither precedes the other" [I, J] :-
    town O, antinomy O "ann" [belief open_day 1.0, belief holiday 1.0] I J.
```

```
town.edoxa:8: error: check failed: every shop has a keeper
town.edoxa:10: error: the norms rest and trade are opposed, and neither precedes the other
```

| Item | An error of compilation |
|---|---|
| `check "text" :- G.` | if `G` has no solution |
| `never "text" [X, ...] :- G.` | for each solution of `G`; `%s` in the text stands for a term, as in `because`. The first 10 solutions are shown |

A check can use the facts and rules of the program and most of the library: norms (`antinomy`,
`coherent`), the rules themselves (`rules_of`, §14.8), proofs, JSON. `examples/compile_checks.edoxa`
shows each. It tells about the values that the goal tries, such as the situations it is given, not
about all that could occur.

- The checks of all modules of the program run, but not those of the library, whenever it is compiled,
  also with `--check`, as the editor does on opening and saving a file. `--no-checks` leaves them out.
- A goal may only compute. What prints, reads files, uses the network, the clock or random numbers, starts
  programs or calls C code (`extern c`, `extern cpp`) is refused, also if it is only reached by way of other predicates.
- An error in a goal, or more than 10 seconds for all checks (`--check-seconds`), is an error at the check
  and ends the checks.
- The checks are compiled as a program of their own, so the program itself does not grow. This takes
  about 0.2 seconds more for a small program, and nothing if it has no checks.
- In a module that declares a predicate `check` or `never` itself, these are clauses of the predicate.

### 14.10 Test data: values of any kind

```prolog
accumulate lists, json, samples.

never "%s is lost in JSON" [X] :- samples 300 Xs, member X Xs, not (back_and_forth X).
```

| Goal (module `samples`) | Meaning |
|---|---|
| `samples N Xs` | `N` different values, the smallest first; all of them if the type has fewer |
| `random_samples Seed N Xs` | `N` values made at random from the number `Seed`: larger ones, extreme numbers, and texts with quotes, line ends and letters outside ASCII. A value can come twice |
| `counterexample P X` | `X` is a value for which `P` fails, the first of `samples 200`, or else of 200 random ones; fails if there is none |

The type of the list says which values: `int`, `real`, `string` and kinds with constructors. It must be known
where the goal is written, as for `send_term` (§14.4); a predicate for any type passes a `typerep A` on.
The size of a value is the number of its constructors, plus the size of its numbers and texts (0, then 1 and -1, ...).
The same goal gives the same values on every computer, so it can be used in a check (§14.9). Values that pass are no proof
that all do.

### 14.11 Macros

A macro says what a piece of program stands for. It is replaced before names and types are looked at.

```prolog
macro unless C G = (if C then true else G).          -- a goal, a term or a type

macro facts P [] { }                                 -- declarations and clauses
macro facts P [X | Xs] {
    P X.
    facts P Xs.
}

type prime  int -> o.
facts prime [2, 3, 5, 7].
```

- **Patterns.** Macros of one name are tried in the order of the text, and the first whose pattern fits is used. In a
  pattern a variable stands for any part, a second time for the same part, and a name, number or text for itself. A
  phrase must start with a name or a variable: `Who owes What within Days` fits `ann owes money within 10`. Its words must
  not be operators.
- **Operators.** If a pattern starts with a variable or a bracket, the name after it is an infix operator from there on, and in
  the modules that accumulate the module: `macro A unless C = (if C then true else A).` Its priority is 950, between `not` (900) and
  `=>` (960), without chaining. `macro infixl 500 A plus B = A + B.` gives another; `infix`, `infixl` and `infixr` are `xfx`, `yfx` and
  `xfy`, and the numbers go from 1 to 1149. An operand of several words in the pattern is in parentheses. Operators of the language
  and words of `agent`, `system` and `model` blocks cannot be declared again.
- **Two forms.** `macro p ... = term.` can be used wherever a term, goal, clause or type can. `macro p ... { ... }` stands for
  items: `kind`, `type`, clauses, checks, blocks such as `agent`, and uses of macros. Its use is an item too.
- **Blocks.** `contract sale { a. b. }` is the same as `contract sale [a, b].`: a block is the last argument, as a list.
- **Names.** In a body, `Name ## "_duties"` is one name made of two parts (names, texts, numbers), and `#Name` is the text of
  `Name`.
- **Variables.** The variables of a body that are not in the pattern are new in each use, and its bound names do not
  capture those of an argument. An argument is a term, not text, so `twice (1 + 2)` needs no parentheses in the body.
- **Arguments** are seen as they are written. If no pattern fits, macros in them are replaced first.
- **Repetition** is by recursion over a list. A macro that does not end is an error.
- A macro is known from its definition on, and in the modules that accumulate its module. Its name cannot be that of a
  predicate, function or kind of the module.
- Macros only rewrite: they do not compute. Use the predicates of the program for that.

`edoxac file.edoxa --check --expand` prints what each use of a macro for items makes. `examples/contracts.edoxa` defines a
notation for contracts, which `examples/sale.edoxa` uses:

```prolog
contract sale {
    seller owes delivery within 10.
    buyer owes payment within 30.
}
```

An error in what a macro makes is reported at the line of its use, with the place of the macro. A predicate is often enough,
and simpler for readers: a macro is for what a predicate cannot do, such as making declarations.

## 15. Diagnostics

`edoxac` reports errors with the file and the line. The main classes:

| Error | Example |
|---|---|
| lexical or syntax | `%` comment; `@a F` ("write @a(F)"); an unknown block item |
| undeclared name | a predicate, function, constructor or kind with no declaration |
| type error | an argument whose type does not match; no reading of an overloaded name type-checks; several readings type-check |
| undefined predicate | a declared predicate without clauses |
| a macro | no pattern fits; a macro without end; other errors in a line that uses a macro name it (§14.11) |
| a check | `check failed: ...`; a solution of `never`; a check that stops, or that does more than compute (§14.9) |
| blocks | an unknown template; a world not in its state; a nominal not in every state |

At run time:

- **instantiation error**: arithmetic on an unbound variable;
- **an equation outside the higher-order pattern fragment** that is still open where
  its result matters (§5);
- **an error in a process**: a message or a goal for a new process that is not
  ground, or sending on a closed channel (§8);
- **failure of `main`**;
- **failure of a process** that nobody watches (§8.2);
- **deadlock**.

An error in `main` ends the program. An error in another process ends that
process only (§8.2).

The negative tests in `edoxac/tests/errors/` show one example of each.
