---
title: "The Edoxa Language Grammar and Formal Specification"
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

Edoxa is a statically typed logic programming language for autonomous agents, combining higher-order logic programming with the π-calculus process algebra and practical reasoning (BDI) architecture.

Its design unifies two foundational traditions:
- **λProlog** (Miller & Nadathur, *Programming with Higher-Order Logic*): kinds, types, higher-order terms, lambda abstractions `x\ t`, generic universal quantification `pi`, existential quantification `sigma`, and hypothetical implication goals `=>`.
- **The π-calculus** (Milner; Miller & Nadathur ch. 11): mobile communication names (channels), synchronous message sending `!` and receiving `?`, channel restriction `nu`, parallel composition `|`, guarded non-deterministic choice `+`, and replicated input `bang`.

The foundational insight of Edoxa is: **a process is a goal**. A π-calculus process and a logic goal share the same syntactic category (`o`), allowing concurrent communication and logical proof search to compose seamlessly:
- A process definition is a clause of a predicate.
- Sequential process continuation `x(y).P` is logical conjunction `X ? Y, P`.
- The inert process `0` is the trivially true goal `true`.
- Agents package a structured knowledge base (beliefs, actions, desires, values, preferences, intentions) with an event-driven process that serves messages on an inbox channel.
- Intentions are executed through the formal BDI execution step `execute(K, K1, E)`.

Edoxa programs are compiled by `edoxac` into LLVM IR and then into native machine code.

---

## 1. Lexical Syntax

```ebnf
program         ::= 'module' name '.' { item }

variable        ::= [A-Z_][A-Za-z0-9_]*
name            ::= [a-z][A-Za-z0-9_']*
                |   "'" { char | "\'" | "\\" } "'"
symbol          ::= [+*/\\^<>=~:.?@#&$!-]
symbol_seq      ::= symbol+
const           ::= name
constant        ::= name | symbol_seq
bound_var       ::= [a-z][A-Za-z0-9_']* | [A-Z_][A-Za-z0-9_]*
integer         ::= [0-9]+ ('_' [0-9]+)*
real            ::= [0-9]+ '.' [0-9]+ [ ('e' | 'E') ['+' | '-'] [0-9]+ ]
string          ::= '"' { char | '\n' | '\t' | '\r' | '\"' | '\\' | '""' } '"'
comment         ::= '--' { not_newline } ( '\n' | eof )
                |   '/*' { any_char } '*/'
end             ::= '.' ( whitespace | comment | eof )
```

### Lexical Rules and Definitions

1. **`name` (Identifiers):**
   A `name` is either:
   - An unquoted alphanumeric identifier beginning with an ASCII lower-case letter (`[a-z]`), followed by letters, digits, underscores, or primes `'` (e.g., `member`, `tree`, `append`, `tompkins`, `step'`).
   - A single-quoted name `'...'` (e.g., `'Hello world'`, `'+'`), which allows arbitrary characters within quotes.
   Every module name, kind constructor, type name, agent identifier, action name, desire, value, and standard-notation predicate/function symbol is a `name`.

2. **`const` and `constant`:**
   - `const` denotes an identifier (`name`), used in type declarations, function signatures, and relation heads.
   - `constant` encompasses both alphanumeric `name` tokens and symbolic operator sequences `symbol_seq` (e.g., `+`, `-`, `:-`, `-->`, `::=`, `=>`, `!`, `?`, `=<`).

3. **`variable`:**
   Variables begin with an upper-case ASCII letter (`[A-Z]`) or an underscore `_` (e.g., `X`, `Reply`, `_Val`, `_`). The single underscore `_` represents an anonymous variable whose bindings are discarded.

4. **`bound_var`:**
   Variables bound by a lambda abstraction `\` or quantifiers (`pi`, `sigma`, `nu`). By convention, lower-case letters represent bound object-level variables/channels (e.g., `x\ p x`), while upper-case letters represent logical variables (e.g., `X\ X > 0`).

5. **Numbers:**
   - Integers: decimal digit sequences, optionally separated by underscores for readability (`1_000_000`).
   - Reals (Floats): IEEE-754 double precision floats requiring digits on both sides of the decimal point (`1.0`, `0.5`, `1.2e-4`).

6. **Strings:**
   Double-quoted string literals with standard escape sequences (`\n`, `\t`, `\r`, `\"`, `\\`) and doubled quotes (`""`). Strings support `printf`-style format specifiers (`%d`, `%s`, `%.2f`).

7. **Comments:**
   - Line comments start with `--` followed by whitespace or non-symbol characters (as in Haskell) and continue to the end of the line. Note: `-->` is the DCG connective, not a comment.
   - Block comments are enclosed in `/* ... */`.
   - Prolog-style `%` comments are strictly invalid and rejected with a compiler error.

8. **Clause Terminator (`end`):**
   The period `.` acts as a clause or declaration terminator *only* when immediately followed by layout (whitespace, newline, comment) or end-of-file. A period adjacent to symbol characters is scanned as an operator.

9. **Layout Sensitivity for Function Calls:**
   - Directly adjacent opening parenthesis `name(...)` denotes standard Prolog/Mercury notation (`parent(ada, bob)` is equivalent to `parent ada bob`).
   - An opening parenthesis preceded by whitespace `name (...)` treats the parenthesized expression as a single argument.

### Reserved Keywords

- **Module and Type Declarations:** `module`, `accumulate`, `import`, `kind`, `type`, `func`, `typeabbrev`, `foreign`, `extern`.
- **Logic & Quantifiers:** `pi`, `sigma`, `nu`, `not`, `forall`, `once`, `if`, `then`, `else`, `is`, `true`, `fail`.
- **Processes (π-calculus):** `spawn`, `bang`, `tau`, `stop`.
- **Agent Blocks (context-sensitive):** `agent`, `template`, `believe`, `unknown`, `action`, `desire`, `derived`, `intend`, `prefer`, `uses`, `receives`, `pre`, `post`, `when`, `worth`, `promotes`, `demotes`, `by`, `on`, `method`, `steps`, `moment`, `obeys`.
- **Norms, in agent and system blocks (context-sensitive):** `system`, `norm`, `obliges`, `permits`, `forbids`, `does`, `within`, `after`, `upon`, `costing`, `under`, `basic`, `precedence`.
- **Model blocks (context-sensitive):** `model`, `state`, `extends`, `knows`, `sees`, `same`, `holds`, `at`, `in`, `nominal`, `formula`, `and`, `or`, `implies`, `box`, `dia`, `single`.
- **Nominals (everywhere):** `@`. `@a` is the nominal `a`, and `@a(F)` is the satisfaction operator of hybrid logic (§4).
- **Goal Formulas:** `some`, `check`.

---

## 2. Modules and Declarations

```ebnf
item        ::= 'module' name '.'
            |   'accumulate' name { ',' name } '.'
            |   'import' name { ',' name } '.'
            |   'kind' name { ',' name } kindexpr '.'
            |   'kind' name { tyvar } [ ':' kindexpr ] '::=' alt { '|' alt } '.'
            |   'type' const { ',' const } typeexpr '.'
            |   'func' const { ',' const } typeexpr '.'
            |   'typeabbrev' name { tyvar } typeexpr '.'
            |   'foreign' string const [ '(' modes ')' ] [ det ] ':' typeexpr '.'      (* deprecated *)
            |   'mode' name '(' modes ')' det '.'
            |   'explain' name { ',' name } '.'      (* only in the library: explanations look into them *)
            |   externblock
            |   agentblock
            |   systemblock
            |   modelblock
            |   clause

kindexpr    ::= 'type'
            |   'type' '->' kindexpr

alt         ::= const { typeatom }

externblock ::= 'extern' ( 'c' | 'cpp' ) string { ',' string }
                { 'link' string { ',' string } | 'source' string { ',' string } }
                '{' { externitem } '}' [ '.' ]
            |   'extern' 'runtime' '{' { externitem } '}' [ '.' ]
externitem  ::= 'kind' name '=' string [ 'free' string ] '.'
            |   'func' const { ',' const } typeexpr [ '=' string ] '.'
            |   'type' const { ',' const } [ '(' xmodes ')' ] [ det ] typeexpr [ '=' string ] '.'
xmodes      ::= ( mode | 'free' ) { ',' ( mode | 'free' ) }

modes       ::= mode { ',' mode }
mode        ::= 'in' | 'out'
det         ::= 'det' | 'semidet' | 'multi' | 'nondet' | 'cc_multi' | 'cc_nondet' | 'erroneous' | 'failure'
```

**Modes and determinism are inferred.** For predicates written in Edoxa, the
compiler infers the modes (which arguments are inputs and which outputs) and
the determinism (how many solutions a call can have) from the clauses. A
predicate of an `extern` block is implemented in C, so the compiler cannot see its
code, and the declaration has to state them. For example, `type string_to_int (in, out)
string -> int -> o = "edoxa_str_to_int".` (in `extern runtime` of `builtin.edoxa`) says
that the first argument is an input, the second an output, and that a call has
at most one solution.

A Edoxa predicate may also state a mode as a promise, which the compiler checks
against what it infers: `mode lookup (in, out) semidet.` Only `semidet` and
`nondet` are accepted, and a predicate without a declaration is inferred as
before (see the reference, §13.2).

### Declarations Explanation

| Declaration Form | Role | Example |
|---|---|---|
| `module M.` | Declares the current module unit | `module court.` |
| `accumulate M1, M2.` | Imports visible items from other modules | `accumulate lists.` |
| `kind K type -> type.` | Declares a type constructor and its kind | `kind tree type -> type.` |
| `kind K ::= C1 \| C2.` | Declares an algebraic data type and its constructors in BNF | `kind bool ::= true \| false.` |
| `type P T1 -> ... -> o.` | Declares a logical predicate or process relation | `type ancestor person -> person -> o.` |
| `type C T1 -> ... -> K.` | Declares a data constructor of kind `K` | `type node tree A -> A -> tree A -> tree A.` |
| `func F T1 -> ... -> Tn.` | Declares an evaluated function defined by equations | `func square int -> int.` |
| `typeabbrev A T.` | Defines a type abbreviation / alias | `typeabbrev name string.` |
| `extern runtime { ... }` | Names functions of the runtime | `extern runtime { func + int -> int -> int = "edoxa_int_add". }` |
| `extern c "header.h" link "lib" { ... }` | Calls C or C++ functions without a wrapper (reference, §4) | `extern c "math.h" link "m" { func hypot real -> real -> real. }` |
| `mode P (M1, ..., Mn) D.` | States a mode and its determinism, checked by the compiler | `mode lookup (in, out) semidet.` |

### Constructor Definitions (BNF Style)

Constructors can be declared together with their kind using `::=`:
```prolog
kind person ::= ada | bob | dan.
kind tree A : type -> type ::= leaf | node (tree A) A (tree A).
kind shape ::= circle real | rect real real | group (list shape).
```
This desugars into individual `kind` and `type` declarations:
```prolog
kind tree type -> type.
type leaf tree A.
type node tree A -> A -> tree A -> tree A.
```

---

## 3. Types and Kinds

```ebnf
typeexpr    ::= tyvar
            |   name { typeatom }
            |   typeexpr '->' typeexpr
            |   '(' typeexpr ')'

typeatom    ::= tyvar
            |   name
            |   '(' typeexpr ')'

tyvar       ::= variable
```

### Arrow Convention and Classification

Types are curried and right-associative: `A -> B -> C` is `A -> (B -> C)`. The final return type determines the nature of the identifier:
- If the final type is proposition `o`, the identifier is a **predicate** (or **process**), defined by `:-` clauses.
- If the final type is an algebraic kind (e.g. `tree A`), the identifier is a **constructor**.
- If declared with `func` and the final type is not `o`, the identifier is a **function**, defined by equations `=`.

### Built-in Types

| Type | Kind | Values / Construct |
|---|---|---|
| `o` | `type` | Propositions, logic goals, and concurrent processes |
| `int` | `type` | Signed 64-bit integers (`-42`, `0`, `100`) |
| `real` | `type` | IEEE-754 64-bit floating point numbers (`3.14`, `-0.5`) |
| `string` | `type` | UTF-8 string literals (`"hello\n"`) |
| `char` | `type` | Character codepoints |
| `list A` | `type -> type` | Linked lists: `nil`, `X :: Xs`, `[a, b, c]` |
| `pair A B` | `type -> type -> type` | Pairs: `pr(X, Y)` |
| `channel A` | `type -> type` | Typed π-calculus channels carrying values of type `A` |
| `agent P` | `type -> type` | Structured agent knowledge state over propositions `P` |
| `formula P` | `type -> type` | Atkinson goal formula over belief literals `P` |
| `belief P` | `type -> type` | Belief tuple `belief(P, Certainty)` |
| `event` | `type` | BDI execution outcome (`acted`, `succeeded`, `failed`, `idle`) |

Channels are strictly sorted: only values of type `A` can be transmitted over a `channel A`. Channels can carry other channels (`channel (channel int)`), enabling π-calculus mobile network reconfiguration.

---

## 4. Terms and Expressions

```ebnf
term        ::= term infixop term
            |   prefixop term
            |   head { arg }
            |   name '(' term { ',' term } ')'
            |   variable '(' term { ',' term } ')'
            |   bound_var '\' term
            |   '(' 'if' goal 'then' term 'else' term ')'
            |   '@' name [ '(' term ')' ]
            |   primary

head        ::= name | variable | '(' term ')' | bound_var '\' term
arg         ::= primary

primary     ::= name
            |   variable
            |   integer
            |   real
            |   string
            |   list
            |   '{' goal '}'
            |   '(' term ')'

list        ::= '[' ']'
            |   '[' term { ',' term } [ '|' term ] ']'
```

### Term Syntax Semantics

1. **Juxtaposition vs. Standard Notation:**
   `f a b` (juxtaposition) and `f(a, b)` (standard notation with direct parenthesis) are identical AST representations.
2. **Lambda Abstraction (`\`):**
   `X\ Body` denotes anonymous abstraction $\lambda X.\,\text{Body}$. The scope of `\` extends as far to the right as syntactically permitted. If `Body` is of type `o`, it is an anonymous predicate; if `Body` is a value, it is an anonymous function.
3. **Eager Function Evaluation:**
   Calls to functions declared with `func` or in an `extern` block evaluate eagerly inside terms:
   ```prolog
   X is square(3) + 1.
   ```
4. **Conditional Terms:**
   `if C then T else E` enclosed in parentheses produces a value: `abs(X, if (X < 0) then (0 - X) else X)`.
5. **Nominals (`@`):**
   `@a` is the nominal `a`, true at exactly the point it names, and `@a(F)` is the satisfaction operator of hybrid logic: `F` holds at the point `a` names. **The formula is always in parentheses**: `@five(here(holding))`, `@actual(not possession)`, `@a(F and G)`. A term after a nominal without parentheses, as in `@a F`, is a syntax error ("write @a(F)"). Inside a juxtaposition, `@a(F)` is one argument: `f (@a(F))`, or `f(@a(F))`.
   - In terms and goals, `@a` stands for `nom("a")` and `@a(F)` for `sat("a", F)`, the hybrid formulas of module `hybrid`. So `hsat(H, 1, @five(F))` is `at_moment(H, "five", F)`.
   - In an agent block, the item `@a : beliefs` declares the moment `a` (the same as `moment a : beliefs`, §7).
   - In a model block, `@a` is the declared nominal `a`, and `@a(F)` is `iat("a", F)` (§7.2).
   - `@` followed directly by `(` is standard notation for a name `@`: `@(X, Y)`.

---

## 5. Clauses, Goals, and Processes

```ebnf
clause      ::= atom [ ':-' goal ] [ 'because' string [ list ] ] '.'     (* a reason, for explanations *)
            |   atom '=' term [ ':-' goal ] '.'
            |   atom '-->' dcgbody '.'
            |   'check' string ':-' goal '.'                                 (* run by the compiler *)
            |   'macro' const { pattern } '=' term '.'                       (* rewrites terms *)
            |   'macro' const { pattern } '{' { item } '}'                   (* makes declarations and clauses *)
            |   'macro' [ ( 'infix' | 'infixl' | 'infixr' ) int ] pattern const pattern ( '=' term '.' | '{' { item } '}' )
                                                                             (* const is an infix operator *)
            |   'never' string [ list ] ':-' goal '.'

atom        ::= const { arg }
            |   const '(' [ term { ',' term } ] ')'

dcgbody     ::= dcgbody ',' dcgbody
            |   dcgbody ';' dcgbody
            |   '(' dcgbody '->' dcgbody ';' dcgbody ')'
            |   'if' dcgbody 'then' dcgbody 'else' dcgbody
            |   'not' dcgbody
            |   list
            |   '{' goal '}'
            |   atom
            |   variable
```

### Goals and Concurrent Processes

```ebnf
goal        ::= 'true'
            |   'fail'
            |   goal ',' goal
            |   goal '&' goal
            |   goal ';' goal
            |   goal '|' goal
            |   goal '+' goal
            |   'not' goal
            |   '(' goal '->' goal ';' goal ')'
            |   'if' goal 'then' goal 'else' goal
            |   'pi' bound_var '\' goal
            |   'sigma' bound_var '\' goal
            |   'nu' bound_var '\' goal
            |   clauses '=>' goal
            |   'forall' arg arg
            |   'once' arg
            |   term '=' term
            |   term '\=' term
            |   term '==' term
            |   term 'is' term
            |   term relop term
            |   term '!' term
            |   term '?' term
            |   'tau'
            |   'after' arg
            |   'spawn' arg
            |   'bang' '(' term '?' term ',' goal ')'
            |   'stop'
            |   atom
            |   variable { arg }
            |   '(' goal ')'

relop       ::= '<' | '>' | '=<' | '>='
guarded     ::= guard [ ',' goal ]
guard       ::= term '?' term | term '!' term | 'tau' | 'after' arg

clauses     ::= dclause { ',' dclause }
dclause     ::= atom | atom ':-' goal | 'pi' bound_var '\' dclause
```

### Unification of π-Calculus and Logic Goals

| π-calculus Construct | Edoxa Syntax | Semantics |
|---|---|---|
| Inactive process $0$ | `true` | Succeeds immediately; null concurrent process |
| Failure / Deadlock | `fail` | Initiates logical backtracking; process deadlock |
| Output prefix $\bar{x}\langle v \rangle.P$ | `X ! V, P` | Synchronous transmission of value `V` on channel `X`, continuing with `P` |
| Input prefix $x(y).P$ | `X ? Y, P` | Synchronous pattern-matching reception on channel `X` binding `Y`, continuing with `P` |
| Silent transition $\tau.P$ | `tau, P` | Internal silent computation step |
| Timeout (not in the π-calculus) | `after N, P` | Waits N milliseconds, continuing with `P`; a guard of a choice |
| Parallel composition $P \mid Q$ | `P \| Q` | Concurrently runs processes `P` and `Q` |
| Non-deterministic choice $P + Q$ | `(P) + (Q)` | Guarded summation: first branch whose guard succeeds commits |
| Channel restriction $(\nu x)P$ | `nu x\ P` | Allocates a fresh private channel `x` scoped over `P` |
| Replicated server $!x(y).P$ | `bang (X ? Y, P)` | Spawns a persistent receiver on channel `X` |
| Asynchronous process spawn | `spawn P` | Spawns process `P` as an independent task in the scheduler |
| Process termination | `stop` | Halts the current process immediately |
| Universal quantification $\forall x.\,G$ | `pi x\ G` | Generic proof: introduces fresh eigenvariable `x` |
| Existential quantification $\exists x.\,G$ | `sigma x\ G` | Introduces fresh logical unification variable `x` |
| Hypothetical implication $D \Rightarrow G$ | `D => G` | Assumes local clauses `D` during proof of goal `G` |

### Function Equations and DCGs

1. **Equations:** `f(X) = R :- G.` desugars to `f(X, Result) :- G, Result = R.`.
2. **Definite Clause Grammars (DCG):** `H --> B.` expands to `H(S0, S) :- B'.`, threading input list differences. `{ Goal }` escapes into standard logic goals consuming no tokens.

---

## 6. Complete Operator Precedence Table

Priorities follow ISO Prolog convention: **lower priority numbers bind more tightly**.

| Priority | Associativity | Infix Operators | Prefix Operators | Description |
|---|---|---|---|---|
| 1200 | `xfx` | `:-`, `-->` | | Clause definition, DCG rule |
| 1195 | `xfx` | `::=` | | Kind constructor specification |
| 1190 | `xfx` | `uses` * | | Template inheritance |
| 1180 | `xfx` | `receives` * | | Channel message type binding |
| 1175 | `xfx` | `:` | | Type annotation, agent ontology header |
| 1170 | `xfy` / `xfx` | `else`, `post` * (`xfx`) | | Conditional branch, action postcondition |
| 1160 | `fx` / `xfx` | `when` *, `pre` * (`xfx`) | `if` (`fx`) | Desire trigger, action precondition, if-condition |
| 1150 | `xfy` / `xfx` | `\|`, `then` (`xfx`) | | Parallel composition `P \| Q`, if-branch |
| 1100 | `xfy` | `;` | | Disjunction, choice |
| 1050 | `xfy` | `->` | | Implication in if-then-else `(C -> T ; E)` |
| 1000 | `xfy` | `,`, `&` | | Conjunction, process sequencing |
| 960 | `xfy` | `=>` | | Hypothetical implication goal |
| 900 | `fy` | | `not` | Negation-as-failure |
| 700 | `xfx` | `=`, `\=`, `==`, `<`, `=<`, `>=`, `is`, `!`, `?`, `promotes` *, `demotes` * | | Unification, comparison, evaluation, channel I/O, value links |
| 700 | `xfy` | `>` | | Greater-than, preference ordering `v1 > v2` |
| 650 | `xfx` | `by` * | | Intention plan, promotion weight |
| 600 | `xfy` | `::` | | List constructor `X :: Xs` |
| 500 | `yfx` | `+`, `-`, `^` | | Addition / guarded choice, subtraction, string concatenation |
| 400 | `yfx` | `*`, `/`, `div`, `mod` | | Multiplication, division, integer quotient, remainder |
| 200 | `fy` | | `~`, `-` | Bitwise / arithmetic negation |

*\* Operators marked with an asterisk are active as infix operators only within agent and template blocks and their headers.*

Further operators active only inside blocks:

| Priority | Associativity | Operators | Where |
|---|---|---|---|
| 1170 | `xfx` | `steps` | agent blocks: `method T N steps S1, S2` |
| 1165 | `xfx` | `under` | agent and system blocks: `norm ... under N` |
| 1163 | `xfx` | `costing`, `worth` | agent and system blocks: `norm ... costing C`; agent blocks: `desire D when F worth V` |
| 1162 | `xfx` | `upon` | agent and system blocks: `norm ... upon N` (a sanction) |
| 1155 | `fx` (prefix) | `method`, `moment`, `norm` | agent and system blocks |
| 1150 | `fy` (prefix) | `basic`, `precedence`, `obeys` | agent and system blocks |
| 1110 | `xfx` | `obliges`, `permits`, `forbids` | agent and system blocks |
| 1105 | `xfx` | `after` | agent and system blocks: `norm ... does A after C` |
| 1100 | `xfx` | `within` | agent and system blocks: `norm ... does A within N` |
| 700 | `xfx` | `does` | agent and system blocks: `pierson does interfere` |
| 1170 | `xfx` | `knows`, `in` | model blocks |
| 1155 | `fx` (prefix) | `state`, `same`, `holds`, `nominal`, `formula` | model blocks |
| 1140 | `xfx` | `extends` | model blocks |
| 1120 | `xfy` | `implies` | model blocks |
| 1105 | `xfx` | `at` | model blocks: `holds p at w` |
| 1100 | `xfy` | `or` | model blocks |
| 1000 | `xfy` | `and` | model blocks |
| 700 | `xfx` | `sees` | model blocks |
| 200 | `fy` (prefix) | `box`, `dia`, `single` | model blocks |
| — | (nominal) | `@a`, `@a(F)` | everywhere (§4) |

---

## 7. Agents and Practical Reasoning (BDI)

An agent packages:
1. A structured mental state: **Beliefs** with certainty degrees $\in [-1.0, 1.0]$, **Actions** with preconditions and effects, **Desires** with goal conditions, **Values** promoted or demoted by desires, **Preferences** over values, and **Intentions** (committed desires with operational plans).
2. A concurrent process serving messages arriving on its private inbox channel.

```ebnf
agentblock  ::= ( 'agent' | 'template' ) name ':' typeexpr
                    [ 'receives' typeexpr ]
                    [ 'uses' name { ',' name } ]
                '{' { agentitem '.' } '}'

agentitem   ::= 'believe' belief { ',' belief }
            |   'unknown' term { ',' term }
            |   'action' name [ 'pre' conds ] [ 'post' effects ]
            |   'desire' name [ 'when' formula ] [ 'worth' integer ]
            |   'derived' name 'when' formula [ 'worth' integer ]
            |   'intend' name [ 'by' list ]
            |   name 'promotes' name [ 'by' real ]
            |   name 'demotes'  name [ 'by' real ]
            |   'prefer' name { '>' name }
            |   'method' name name [ 'pre' conds ] 'steps' name { ',' name }
            |   'moment' name [ ':' belief { ',' belief } ]
            |   '@' name [ ':' belief { ',' belief } ]
            |   'obeys' name { ',' name }
            |   normitem
            |   'on' term variable variable [ ':-' goal ]

belief      ::= term [ '=' real ]
            |   'not' term
            |   'unknown' term

conds       ::= cond { ',' cond }
cond        ::= term
            |   'not' term
            |   term '>=' real
            |   term '=<' real

effects     ::= eff { ',' eff }
eff         ::= term
            |   'not' term
            |   term '=' real

formula     ::= cond
            |   formula ',' formula
            |   formula ';' formula
            |   'not' formula
            |   'some' bound_var '\' formula
            |   'check' term
            |   '(' formula ')'
```

### Agent Declarations Explanation

- `agent Name : PropType receives MsgType uses T1, T2 { ... }`:
  Declares an agent with ontology propositions `PropType`, input message type `MsgType`, inheriting definitions from templates `T1, T2`.
- `believe P, not Q, R = 0.8`:
  Sets certainty of beliefs: positive literals default to `1.0`, negated literals `not P` default to `-1.0`, and arbitrary real certainty values $\in [-1.0, 1.0]$ can be declared.
- `unknown P`:
  Declares epistemic uncertainty (certainty = `0.0`).
- `action A pre Pre post Post`:
  Defines action `A` requiring preconditions `Pre` and asserting postcondition effects `Post`.
- `desire D when F worth V`:
  Defines active desire `D` satisfied when goal formula `F` holds. Reaching it is worth `V` > 0 to the agent (0 when `worth` is left out); see `best_plans`, module `kelsen`.
- `derived D when F`:
  Defines a derived desire that becomes active only once explicitly adopted via `adopt(D, K, K1)`.
- `intend D by [A1, A2]`:
  Initializes the agent with an active commitment to desire `D` backed by plan `[A1, A2]`.
- `D promotes V by Degree` / `D demotes V by Degree`:
  Connects desire satisfaction to moral or legal values `V`.
- `prefer V1 > V2 > V3`:
  Declares the agent's audience (strict transitive ordering over values).
- `on(Msg, Self, NewSelf) :- Goal`:
  Message handler responding to `Msg` arriving in the inbox, transforming knowledge `Self` into `NewSelf`.
- `method Task Name pre Conds steps S1, S2`:
  The abstract task `Task` can be done by the steps `S1, S2` (abstract tasks or actions) when `Conds` are known (module `bratman`, Bratman's refinement of intentions).
- `moment Name : B1, not B2`, or `@Name : B1, not B2`:
  A nominal naming a moment of the agent's timeline; the beliefs of a moment are those of the one before, changed by `B1, not B2` (module `hybrid`).
- `obeys S1, S2`:
  The normative systems (system blocks) the agent is subject to.
- `norm ...`, `basic ...`, `precedence ...`:
  The agent's own norms (see §7.1); its normative system is named after the agent.

### 7.1. Normative Systems (Kelsen)

```ebnf
systemblock ::= 'system' name ':' typeexpr '{' { normitem '.' } '}'

normitem    ::= 'basic' name { ',' name }
            |   'precedence' name '>' name { '>' name }
            |   'norm' name modality target [ 'when' formula ] [ 'upon' name { ',' name } ]
                [ 'costing' integer ] [ 'under' name { ',' name } ]

modality    ::= 'obliges' | 'permits' | 'forbids'
target      ::= formula                         -- ought-to-be (addressed to everyone)
            |   addressees 'does' act           -- ought-to-do
            |   addressees 'does' name deadline -- ought-to-do, with a deadline
deadline    ::= 'within' integer [ 'after' name ] | 'after' name [ 'within' integer ]
act         ::= name | '(' actformula ')'
actformula  ::= name | 'not' actformula | actformula ',' actformula | actformula ';' actformula
            |   '(' actformula ')'
addressees  ::= name | '[' name { ',' name } ']' | 'anyone'
```

- `basic N`: a basic norm (*Grundnorm*) of the system, presupposed and not derived.
- `norm N M T when C under A`: the norm `N` obliges, permits or forbids `T` when `C` holds; it derives its validity from the norm `A`, which may belong to another system (a normative connection).
- `norm N M Who does A within K after C`: a norm with a deadline (after Shams et al., 2017). Each time `C` is done, `A` is obliged (`obliges`) or forbidden (`forbids`) in the next `K` actions; without `after`, from the beginning of the period; without `within`, to its end. The time of an action is its place in the agent's course of conduct (`instances`, module `kelsen`). A permission has no deadline.
- `norm N M T costing C`: breaking the norm costs `C` ≥ 0 (0 when left out); only obligations and prohibitions can be broken. The norms do not stop an agent from breaking them: `best_plans` (module `kelsen`, after Shams et al., 2017, Eq. 19) weighs the worth of the desires a plan reaches against the cost of the norms it breaks, and a plan that breaks a norm is still a delict.
- `norm N M T upon D1, D2`: a sanction. The norm applies only once one of the norms `D1`, `D2` (of the module, not basic norms) has been broken (`sanctions`, module `kelsen`).
- `precedence N1 > N2`: `N1` ranks above `N2`. Precedence is closed reflexively and transitively.

### 7.2. Models of Intuitionistic Hybrid Logic

```ebnf
modelblock  ::= 'model' name '{' { modelitem '.' } '}'

modelitem   ::= 'state' name [ 'extends' name { ',' name } ] [ 'knows' name { ',' name } ]
            |   name 'sees' name { ',' name 'sees' name } 'in' name
            |   'same' name { ',' name } 'in' name
            |   'holds' name 'at' name { ',' name } 'in' name
            |   'nominal' name '=' name { ',' name '=' name }
            |   'formula' name ':' hformula

hformula    ::= name                            -- a proposition, or a declared nominal
            |   'top' | 'bot'
            |   hformula 'and' hformula
            |   hformula 'or' hformula
            |   hformula 'implies' hformula
            |   'not' hformula
            |   'box' hformula | 'dia' hformula
            |   '@' name                        -- the nominal a
            |   '@' name '(' hformula ')'       -- @a(F)
            |   'single' name                   -- the operator Q
            |   '(' hformula ')'
```

- `state S extends S1 knows W1, W2`: the state of knowledge `S` lies above `S1` (`S1 ≤ S`) and knows the worlds `W1, W2` as well as those of `S1`. Everything declared at a state (worlds, `sees`, `same`, `holds`) also holds at the states that extend it, so the model grows monotonically by construction.
- `W1 sees W2 in S`: accessibility ($\prec_S$); `same W1, W2 in S`: identification ($\sim_S$); `holds P at W in S`: valuation ($\nu_S$). Every world named must be a world of `S`.
- `nominal A = W`: the nominal `A` names the world `W`, which must be a world of every state.
- `formula Name : F`: a named formula, checked against the model's nominals.

### 7.3. Multi-Agent IHL Models and Communication

Multi-agent models have no block syntax: they are terms of the module `ihl`,
built by a program. Their abstract syntax:

```ebnf
kstate      ::= 'kstate' name worlds same access val              -- single-agent (model blocks)
            |   'mkstate' name worlds same edges eqs val          -- multi-agent

edges       ::= '[' [ iedge { ',' iedge } ] ']'
iedge       ::= 'iedge' world agent action world                  -- D -(Ag:Act)-> E
eqs         ::= '[' [ ieq { ',' ieq } ] ']'
ieq         ::= 'ieq' agent world world                           -- Ag cannot tell D from E

ihf         ::= ...                                               -- the formulas of 7.2, and
            |   'ibox_act' agent action ihf | 'idia_act' agent action ihf    -- [Ag:Act] F, <Ag:Act> F
            |   'ibox_ag' agent ihf | 'idia_ag' agent ihf                    -- [Ag] F, <Ag> F
            |   'iknow' agent ihf                                            -- K_Ag F
            |   'iep_dia' agent ihf                                          -- Ag considers F possible

comm_step   ::= 'comm_step' name agent agent prop                 -- (Next, Sender, Receiver, Prop)
```

All of `name`, `world`, `agent`, `action` and `prop` are strings.

**Semantics.** At a state s and a world d:

- $d \approx_{s,\mathit{Ag}} e$ is the `ieq` pairs of `Ag` at s together with $\sim_s$, closed to an equivalence (`ep_same`);
- the global accessibility $\prec_s$ is the union of all edges at s, whatever the agent and action, so `ibox` and `idia` range over every agent;
- `ibox_act(Ag, Act, F)` holds when F holds at (t, e) for every t ≥ s and every edge `iedge(d, Ag, Act, e)` at t; `idia_act(Ag, Act, F)` when F holds at (s, e) for some such edge at s; `ibox_ag` and `idia_ag` are the same over every action of `Ag`;
- `iknow(Ag, F)` holds when F holds at (t, e) for every t ≥ s and every e with $d \approx_{t,\mathit{Ag}} e$; `iep_dia(Ag, F)` when F holds at (s, e) for some e with $d \approx_{s,\mathit{Ag}} e$.

All agents share the worlds of a state. An agent follows only the edges labelled with its name and knows only what holds in every world it cannot tell apart; no relation takes an agent into another agent's worlds. `@a(F)` (`iat`) evaluates F at the world named `a` from any world and carries no agent: it is the observer's operator.

**Communication.**
```prolog
type comm_problems   string -> list string -> list (pair string string) ->
                     list (pair string (list string)) -> list comm_step -> list string -> o.
type comm_ihl_model  string -> list string -> list iedge -> list (pair string string) ->
                     list (pair string (list string)) -> list comm_step ->
                     list (pair string string) -> ihl_model -> o.
comm_ihl_model InitS Worlds Edges Val Obs Steps Noms M
```

- `Obs` gives each agent the propositions it observes at `InitS`.
- At every state, `ieq(Ag, D, E)` holds for D ≠ E exactly when D and E agree on every proposition `Ag` observes there (`build_ieqs`).
- Each `comm_step(Next, Sender, Receiver, Prop)` makes a state `Next` above the previous one, with the same worlds, edges and valuation. The step can happen only in the worlds where `Sender` knows `Prop`; at `Next`, `Receiver` tells these worlds from the others. If there is no such world, `comm_ihl_model` fails.
- `comm_problems D Worlds Val Obs Steps Ps` gives the steps whose sender does not know `Prop` when `D` is the actual world.

Indistinguishability therefore only shrinks along ≤ (contravariant) while edges only grow (covariant), and `ihl_problems` checks both conditions. Knowledge $K_{\mathit{Ag}}$ F, once true, stays true. Communication does not give the receiver the sender's worlds, which both share already: it removes the receiver's uncertainty between them.

Restrictions:

- A step passes a proposition only. Beliefs and intentions of agents change in the module `agents` (`set_belief`, `drop`, `intend`; inside an agent block `intend` is a keyword, so call it through a wrapper defined outside the block).
- Channel messages (`C ! V`) become `comm_step`s only for agents served with `serve_recorded` (module `conversation`), and only the messages that the program's `Reads` takes as claims.

Example (`case_study/pierson/conference.edoxa`): with `Obs = [pr "trollope" ["malice"], pr "livingston" []]` and the step `comm_step "message 1" "trollope" "livingston" "malice"`, `iknow "livingston" (iprop "malice")` fails at `before` and holds at `message 1`.

### Agent Block Desugaring and Internal Representation

An agent block `agent a : T receives M { ... }` generates:
```prolog
type a         agent T -> o.                  -- a(K): binds initial state K
type a_handle  M -> agent T -> agent T -> o.  -- dispatches incoming messages
type a_start   channel M -> o.                -- spawns concurrent server process
a_start Inbox :- a K, serve_agent a_handle K Inbox.
```

With methods, moments or norms, it also generates:
```prolog
type a_methods   list (method T) -> o.        -- the methods (module bratman)
type a_mind      mind T -> o.                 -- a_mind M :- a K, a_methods Ms, M = mind K Ms [].
type a_timeline  list (moment T) -> o.        -- the named moments (module hybrid)
type a_order     lorder T -> o.               -- its own norms and the systems it obeys,
                                              -- merged (module kelsen)
type a_model     kframe -> ihl_model -> o.    -- a_model F M :- a K, a_order O,
                                              --   kelsen_model O [K] F M.
```

A system block `system s : T { ... }` generates `type s lorder T -> o.` and
`type s_model list (agent T) -> kframe -> ihl_model -> o.` (the system as an
IHL model for the given agents, module `kelsen`), and a
model block `model m { ... }` generates `type m ihl_model -> o.` and
`type m_formula string -> ihf -> o.` (module `ihl`). A module with such
blocks accumulates `bratman`, `hybrid`, `kelsen` or `ihl` automatically.

The underlying state `K` has kind `agent T`:
```prolog
agent(Name, Beliefs, Actions, Desires, Values, Preferences, Intentions)
```
where a desire is `desire(Name, Goal, Status, Worth)`.

The message loop spawned by `serve_agent` executes:
```prolog
loop K :- Inbox ? Msg, (if (a_handle Msg K K1) then loop K1 else loop K).
```

---

## 8. Operational Semantics and Execution Model

Edoxa programs are executed either as compiled standalone executables or as interacting systems of concurrent processes.

### 8.1. Program Entrypoint (`main`)

Every standalone executable requires a top-level proposition `main`:
```prolog
type main o.
main :- goal.
```
The compiler `edoxac` automatically exports `main` as the runtime entry point. The runtime initializes the concurrent scheduler, trail, and channel managers, evaluates `main`, and runs the spawned processes until none of them can continue.

### 8.2. Process Concurrency and Scheduling

By default, channel communication in Edoxa is synchronous and unbuffered, based on π-calculus reduction:
$$\frac{}{(X \mathbin{!} V, P) \mid (X \mathbin{?} Y, Q) \longrightarrow P \mid Q\{V/Y\}}$$

$$\frac{}{(\tau, P) + M \longrightarrow P}$$

$$\frac{}{\nu x.\,P \mid Q \equiv \nu x.\,(P \mid Q) \quad (x \notin \mathrm{fn}(Q))}$$

- **Synchronous Rendezvous:** A sender `X ! V` suspends until a receiver `X ? Y` is ready on channel `X`, and vice-versa. When both rendezvous, the value `V` is unified with pattern `Y`, and both continuations resume concurrently.
- **Asynchronous Spawn:** `spawn P` starts goal `P` as an independent process, a coroutine of the Edoxa runtime scheduler.
- **Timeouts:** The guard `after N` fires when N milliseconds have passed and no other branch of the choice has fired.
- **Buffers and Closing:** `buffered N C` (module `processes`) creates a channel on which a sender waits only when N messages are pending. After `close C`, `C ? X` fails once the buffer is empty.
- **Failure:** A spawned process that fails ends alone. When a branch of `P | Q` fails, the others are cancelled and the composition fails.
- **Backtracking Boundaries:** Pure logic goals backtrack upon failure across choices `;`. Communication side-effects (`!`, `?`), channel restrictions `nu`, and process spawns `spawn` are committed and not undone on backtracking.

---

### 8.3. The BDI Execution Step (`execute`)

The primary operational engine for agent practical reasoning is the BDI execution cycle provided by the standard library module `agents` (accumulated automatically in any module containing agent blocks).

#### Specification of `execute`

```prolog
type execute  agent P -> agent P -> event -> o.
```

`execute(K, K0, E)` takes the current agent knowledge state `K`, advances the agent's current intention by exactly one operational step, transitions the knowledge to `K0`, and yields an outcome event `E`.

#### The `event` Kind

```prolog
kind event ::= acted string        -- performed an action step of the current plan
             | succeeded string    -- current intention goal achieved; popped from stack
             | failed string       -- intention impossible (no plan exists); dropped
             | idle.               -- no intentions remaining on the stack
```

#### Transition Rules for `execute(K, K1, E)`

Given agent $K$ with intention stack $I = \text{intentions}(K)$:

1. **Idle Transition:**
   If the intention stack is empty ($I = [\ ]$):
   $$\text{execute}(K, K, \text{idle})$$
   The state remains unchanged and `idle` is reported.

2. **Success Transition:**
   If the top intention is $\text{intention}(D, \text{Plan})$ and the desire $D$'s goal formula $F$ already holds in the current world beliefs ($\text{achieved}(K, D)$):
   $$\text{execute}(K, \text{set\_intentions}(\text{Rest}, K), \text{succeeded}(D))$$
   The satisfied intention $D$ is popped from the intention stack, and `succeeded(D)` is reported.

3. **Action Execution Transition:**
   If the top intention is $\text{intention}(D, [A \mid \text{Steps}])$, action $A$ is registered in the agent's action library, and its preconditions are known to hold in the current world ($\text{sat\_s}(W, \text{Pre})$):
   $$\text{execute}(K, K_1, \text{acted}(A))$$
   where $K_1$ updates world beliefs with action $A$'s effects via $\text{perform}(A, K, K_2)$, and sets the top intention to $\text{intention}(D, \text{Steps})$.

4. **Replanning Transition:**
   If the current plan $[A \mid \text{Steps}]$ is blocked (preconditions not satisfied) or empty, but means-end reasoning finds a new valid plan $[A' \mid \text{Steps}']$ to achieve goal $F$ ($\text{plan}(K, F, [A' \mid \text{Steps}'])$):
   $$\text{execute}(K, K_1, \text{acted}(A'))$$
   Action $A'$ is executed, and the intention is updated with remaining steps $\text{Steps}'$.

5. **Failure Transition:**
   If the intention is unachieved and no plan can be constructed to reach goal $F$:
   $$\text{execute}(K, \text{set\_intentions}(\text{Rest}, K), \text{failed}(D))$$
   The unachievable intention $D$ is dropped from the commitment stack, and `failed(D)` is reported.

---

### 8.4. Deliberation and Autonomous Pursuit

`execute` coordinates with deliberation and loop predicates to form the complete agent lifecycle:

```prolog
-- Deliberate: if the agent has no intention, commit to the best reachable option
type deliberate  agent P -> agent P -> o.
deliberate(K, K1) :-
    ( intentions(K, []), options(K, [pr(D, P) | _]) -> intend(D, P, K, K1) ; K1 = K ).

-- Pursue: deliberate and execute until idle or step limit exhausted
type pursue    agent P -> agent P -> list event -> o.
type pursue_n  int -> agent P -> agent P -> list event -> o.
pursue(K, K1, Es) :- pursue_n(50, K, K1, Es).
pursue_n(N, K, K1, Es) :-
    deliberate(K, K0),
    execute(K0, K2, E),
    ( E = idle -> K1 = K2, Es = []
    ; N =< 1   -> K1 = K2, Es = [E]
    ; pursue_n(N - 1, K2, K1, Es1), Es = [E | Es1] ).
```

#### Message-Driven vs. Autonomous Execution

Agents can be driven externally via inbox messages:
```prolog
on(act(Reply), K, K1) :-
    deliberate(K, K0),
    execute(K0, K1, E),
    Reply ! E.
```
Or pursue goals autonomously until completion:
```prolog
on(run(Reply), K, K1) :-
    pursue(K, K1, Events),
    Reply ! Events.
```

---

## 9. Standard Library Reference

### Module `builtin` (Implicitly accumulated by all modules)

- **Kinds:** `int`, `real`, `string`, `char`, `list A`, `pair A B`, `channel A`, `poly`.
- **Constructors:** `nil`, `::`, `pr(A, B)`, `i(Int)`, `r(Real)`, `s(String)`.
- **Arithmetic:** `+`, `-`, `*`, `/`, `div`, `mod`, `~`, `abs`, `min`, `max`, `sqrt`.
- **Conversion:** `int_to_real`, `truncate`, `round`, `floor`, `ceiling`.
- **Relational Comparisons:** `<`, `>`, `=<`, `>=`.
- **Strings:** `^` (concat), `size`, `int_to_string`, `real_to_string`, `term_to_string`, `join`, `pad_left`, `pad_right`, `format`, `string_to_int`, `string_to_real`.
- **I/O:** `print`, `write`, `nl`, `printf`, `flush`, `error`.
- **Higher-Order Search:** `solutions(P, L)` (sorted, unique), `findall(P, L)` (unsorted).
- **Concurrency Primitives:** `new_channel(C)`, `spawn(P)`, `stop`, `replicate(C, P)`.
- **Input, Files, Environment:** `read_line`, `read_file`, `write_file`, `append_file`, `file_exists`, `io_error`, `program_args`, `getenv`, `halt`.

### Module `lists` (`accumulate lists.`)

- `member(X, L)`, `memb(X, L)` (first match only).
- `append(L1, L2, L3)`.
- `length(L, N)`, `rev(L, R)`.
- `nth(N, L, X)` (1-indexed), `last(L, X)`.
- `select(X, L, Remainder)`, `delete(X, L, Remainder)`.
- `map(P, L1, L2)`, `filter(P, L, Out)`, `exclude(P, L, Out)`.
- `foldl(P, L, Acc0, Acc)`.
- `all(P, L)`, `some(P, L)`.
- `condense(ListOfLists, Flattened)`.
- `remove_dups(L, Unique)`.
- `sum(L, Total)`.
- `phrase(NonTerminal, List)` (DCG evaluation).

### Module `agents` (Implicitly accumulated by modules containing agent blocks)

- **Agent Parts:** `agent_name(K, N)`, `world(K, W)`, `actions(K, As)`, `desires(K, Ds)`, `values(K, Vs)`, `audience(K, O)`, `intentions(K, Is)`.
- **Epistemic Queries:** `cert(W, P, C)`, `known(W, Cond)`, `assumable(W, Cond)`, `sat_s(W, Conds)`, `sat_a(W, Conds)`, `true_in(W, Formula)`, `possible_in(W, Formula)`.
- **State Updates:** `after(W, Action, W1)`, `realises(W, Action, Conds)`, `brings_about(W, Action, Formula)`, `perform(ActionName, K, K1)`, `adopt(DesireName, K, K1)`.
- **BDI Reasoning:** `plan(K, Formula, Plan)`, `options(K, OptionsList)`, `deliberate(K, K1)`, `execute(K, K1, Event)`, `pursue(K, K1, Events)`, `intend(Desire, Plan, K, K1)`, `drop(Desire, K, K1)`, `achieved(K, Desire)`.
- **Process Driver:** `serve_agent(Handler, K, InboxChannel)`.

### Process and data libraries (`accumulate processes.`, ...)

- `processes`: `start(P, Pid)`, `await(Pid, Outcome)`, `watch(Pid, C)`, `cancel(Pid)`, `within(Ms, G)`, `supervise(N, G, Outcome)`, `buffered(N, C)`, `close(C)`, `each(C, P)`; outcomes `finished`, `failed(Why)`, `cancelled`.
- `net`: `listen`, `port_of`, `accept`, `connect`, `send_text`, `receive_line`, `receive_text`, `send_term`, `receive_term`, `encode_term`, `decode_term`, `close_socket`, `close_listener`, `serve_socket`.
- `maps`: `empty_map`, `put_map`, `get_map`, `remove_map`, `update_map`, `map_size`, `map_to_list`, `list_to_map`, `map_keys`, `map_values`.
- `arrays`: `list_to_array`, `array_to_list`, `new_array`, `array_size`, `get_array`, `set_array`, `push_array`.
- `json`: the kind `json`; `string_to_json`, `json_to_string`, `json_to_text`, `member_json`, `at_json`.
- `dates`: the kinds `date` and `datetime`; `now`, `stopwatch`, `add_days`, `days_between`, `weekday`, `valid_date` and conversions.

See the [language reference](edoxac/docs/reference.md), §8 and §14.2–14.4.

### Agent libraries (`accumulate karo.`, ...; accumulated automatically by the blocks that need them)

- `karo`: the KARO logic (B, K, D, [α], ⟨α⟩, ability, opportunity, Can, goals, possible intention, commit, uncommit).
- `bratman`: Bratman's intentions as partial plans: `bratman_step`, `bratman_run`, `admissible`, `intends_that`, `expects`.
- `kelsen`: norms and deontic operators: `valid`, `precedes`, `prevailing`, `antinomy`, `conflicting`, `coherent`, `breaches`, `broken`, `outstanding`, `complies_after`, `sanctions`, `is_obliged`, `is_permitted`, `is_forbidden`, `complies`, `lawful_actions`, `merge_orders`, `norm_relation` ($R^n_{a,g}$), `kelsen_model` (the system as an IHL model, frames `cumulative`, `separate` and `resolved`).
- `hybrid`: nominals, @ and time over timelines: `hsat`, `at_moment`, `bel_at`, `well_named`.
- `cl`: Cohen and Levesque's AGoal, PGoal and Intend over finite runs: `clsat`, `cl_record`.
- `ihl`: intuitionistic hybrid logic on finite models: `isat`, `forces`, `ihl_valid`, `persistent`, `ihl_problems`.
  Multi-agent models and communication (§7.3): `mkstate`, `iedge`, `ieq`, `ibox_act`, `idia_act`, `ibox_ag`, `idia_ag`, `iknow`, `iep_dia`, `comm_step`, `comm_ihl_model`, `comm_problems`.
- `conversation`: the steps of such a model from the messages received: `recorder`, `serve_recorded`, `recorded`, `claim`, `comm_steps`; `heard(Sender, Receiver, Prop)`.

See [dokumentation/edoxalang.md](dokumentation/edoxalang.md), chapters 6–11.

---

## 10. Example

This program is `edoxac/tests/court.edoxa`:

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
defendant) has been achieved. Larger programs: `atkinson/diet.edoxa`,
`atkinson/pierson.edoxa` (four judges as agent processes), `atkinson/trains.edoxa`,
`edoxac/examples/bdi.edoxa` (desires, intentions, planning and replanning),
`edoxac/examples/clauses.edoxa` and `edoxac/examples/fibonacci.edoxa`.

---

## 11. What Edoxa adds to λProlog and to the π-calculus

| | Added by Edoxa |
|---|---|
| To λProlog | the process goals `!` `?` `nu` `\|` `+` `spawn` `bang` `tau` `after` `stop`; typed channels; agent blocks with goal formulas and intentions (BDI); `not`, if-then-else, `forall`, `once`; functions by equations (`func`); the standard notation `f(a, b)`; DCG rules; kinds with constructors (`::=`); `extern` blocks for C and C++ |
| To the π-calculus | typed values and pattern-matching input; logic variables and backtracking within a process; predicates as process definitions; timeouts, buffered channels, watching and cancelling processes; agents |
| Not included | a search for the solutions of equations outside the pattern fragment (an unbound function applied to anything but distinct `pi` constants): they wait until something else decides them; the cut (`!` is output; use `once` or if-then-else) |
