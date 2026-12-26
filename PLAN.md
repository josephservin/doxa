# Edoxa — status and roadmap

Edoxa is a logic programming language for agents, based on the π-calculus:

- λProlog-style logic (Miller & Nadathur): kinds, types, clauses,
  abstractions, `pi`, `sigma`, `=>`;
- π-calculus processes as goals: `!`, `?`, `nu`, `|`, `+`, `bang`, `spawn`;
- agent blocks for Atkinson-style agents;
- compiled with LLVM.

The grammar is in [edoxagrammar.md](edoxagrammar.md).

## Status

| Item | State |
|---|---|
| Grammar (λProlog + π-calculus + agents) | done: [edoxagrammar.md](edoxagrammar.md) |
| Lexer and term reader for the grammar | done (`edoxac/src/lexer`, `edoxac/src/reader`) |
| Front end: declarations, clauses, goals, processes, agent blocks and templates | done (`edoxac/src/front`) |
| Name resolution and type checking for kinds and types | done (`edoxac/src/check`) |
| Mode and determinism inference (replacing declarations) | done (`edoxac/src/check/infer.cpp`) |
| LLVM code generation and runtime (CPS, trail, scheduler, channels, `pi`, `=>`, `stop`) | done (`edoxac/src/codegen`, `edoxac/runtime`) |
| Standard library in the new syntax | done: `builtin`, `lists`, `agents`, `karo`, `bratman`, `cl`, `hybrid`, `kelsen`, `ihl` (`edoxac/lib`) |
| Miller & Nadathur ch. 11 in Edoxa | done (`edoxac/examples/miller.edoxa`); same output as before |
| Tests | done: `make -C edoxac test` (`edoxac/tests/run.sh`, `extern.sh`, `explain.sh`, `cli.sh`, `ffi.sh`, `ecosystem.sh`) |
| Language reference, manual, grammar and technical report, with PDFs | done: [edoxac/docs/reference.md](edoxac/docs/reference.md), [dokumentation/edoxalang.md](dokumentation/edoxalang.md), [edoxagrammar.md](edoxagrammar.md), [docs/Edoxa-Technical-Report.md](docs/Edoxa-Technical-Report.md) |
| System and model blocks (Kelsenian norms, IHL models with `@a(F)`) | done (`edoxac/src/front`; modules `kelsen`, `ihl`) |
| Multi-agent IHL models: labelled transitions, per-agent knowledge, communication as refinement (`mkstate`, `iedge`, `ieq`, `iknow`, `comm_step`, `comm_ihl_model`); joint Kelsen models | done (`edoxac/lib/ihl.edoxa`, `edoxac/lib/kelsen.edoxa`; `edoxac/tests/multiagent_ihl_test.edoxa`) |
| Communication between agents: a sender must know what it says (`comm_ihl_model`, `comm_problems`); the steps of the model come from the messages that agents received (module `conversation`) | done (`edoxac/lib/ihl.edoxa`, `edoxac/lib/conversation.edoxa`; `edoxac/tests/comm_test.edoxa`, `conversation_test.edoxa`) |
| The deontic system OS (OS0–OS4, von Wright; from Mascardi, Martelli & Sterling 2003): O, P, F by the meaning of a state, exceptions, conflicts of several norms | done (`edoxac/lib/kelsen.edoxa`; `edoxac/tests/deontic_test.edoxa`) |
| The model K after precedence and exceptions (frame `resolved`): an action complies with the order just when every state of the model allows it | done (`edoxac/lib/kelsen.edoxa`; `edoxac/tests/frames_test.edoxa`) |
| A course of conduct (`conduct`): what an agent may do after what it has done, what it has broken for good and what it must still do; sanctions (`norm ... upon N`) for the delicts, and for the organs that do not apply them | done (`edoxac/lib/kelsen.edoxa`, `edoxac/src/front`; `edoxac/tests/sanctions_test.edoxa`) |
| Norms about actions: "a or b", a duty to refrain, actions not to be done together; what has been left undone (`breaches`); a conflict forbids nothing that has no part in it | done (`edoxac/lib/kelsen.edoxa`, `edoxac/src/front`; `edoxac/tests/actions_test.edoxa`) |
| Higher-order pattern unification, with scoped `pi` constants | done (`edoxac/runtime/term.cpp`; `edoxac/tests/patterns.edoxa`, `edoxac/examples/miller_patterns.edoxa`) |
| Garbage collection and constant-stack last calls | done (`edoxac/runtime/heap.cpp`, `edoxac/src/codegen`; `edoxac/tests/memory.edoxa`) |
| `int` and `real` as machine numbers, native entries | done (`edoxac/src/codegen/codegen.cpp`; `edoxac/tests/numbers.edoxa`; times in report §5.5) |
| Matching of constructors in place, selection of the clause, results of recursive predicates inferred | done (`edoxac/src/codegen/codegen.cpp`, `edoxac/src/check/infer.cpp`; `edoxac/tests/matching.edoxa`; comparison with SWI-Prolog in report §5.5) |
| Collections shared by the workers | done (`edoxac/runtime/heap.cpp`, `sched.cpp`; times in report §6.2) |
| Preemption (`--quantum`) and parallel processes (`--workers`) | done (`edoxac/runtime/sched.cpp`; `edoxac/tests/fair.edoxa`, `parallel.edoxa`) |
| Input, files, string splitting, program arguments | done (`builtin`; `edoxac/tests/files.edoxa`) |
| Watching and cancelling processes, time limits, buffered channels; TCP with typed terms; maps, arrays, JSON, dates | done (`processes`, `net`, `maps`, `arrays`, `json`, `dates`; `edoxac/tests/faults.edoxa`, `network.edoxa`, `data.edoxa`) |
| Strings that know their length (`byte_at`, `string_index_from`, code points, `to_utf8`); HTTP/1.1 client over TCP and TLS; CSV (RFC 4180, UTF-8, Latin-1, Windows-1252) | done 2026-12-22 (`edoxac/runtime/net.cpp`, `csv.cpp`; `http`, `csv`; `edoxac/tests/text.edoxa`, `http_client.edoxa`); a scan of 2.3 MB a byte at a time went from 160 s to 0.2 s |
| `foreign native`: primitives called with machine numbers (`size`, `substring`, `string_index`, `string_index_from`, `byte_at`) | done 2026-12-23 (`edoxac/src/codegen/codegen.cpp` `foreignNative`, `edoxac/runtime/builtins.cpp`; reference §4); the same scan: 179 ms to 6 ms (2.4 ns a byte) |
| Debugger: `edoxac -g`, and LLDB with commands that follow clauses and processes | done (`edoxac/debug`; `edoxac/tests/debugger.sh`) |
| Tracer: `edoxac -g`, then `prog --trace` reports call, exit, redo and fail | done (`edoxac/runtime/tools.cpp`; `edoxac/tests/debugger/ports.edoxa`) |
| Debugger built into the runtime: `prog --debug` stops at those events (step, next, out, continue, breakpoints on predicates, backtrace, arguments) and shows where each call is in the source (`ports.edoxa:15`; `main` and calls from the runtime: where the predicate is declared); LLDB stays for crashes in the runtime | done 2026-12-23 (`edoxac/runtime/tools.cpp`, `edoxa_site` set before each call by code compiled with `-g`; `edoxac/tests/debugger/steps.txt`; reference §13.7) |
| Proofs about models of the CPS scheme, the trail, the scheduler and pattern unification | done in Lean 4: [proofs/](proofs/), `sh proofs/check.sh` (28 theorems); `=>`, `pi` scope and cancellation added 2026-12-22 |
| `make install`: a toolchain that can be moved, with `edoxa-lldb` | done (`edoxac/tests/install.sh`) |
| Linux on x86-64 and arm64, besides macOS on arm64 | done; GitHub Actions CI in `.github/workflows/ci.yml` |
| VS Code extension 0.3.0: highlighting checked against the lexer of `edoxac`, DAP server (`vscode-edoxa/dap.js`), baseline LSP server (`vscode-edoxa/lsp.js`) | done 2026-12-24 (`vscode-edoxa/test/dap.js`, `vscode-edoxa/test/lsp.js`) |
| Self-hosted `edoxa` package manager (`edoxa.toml`, `edoxa.lock`, SemVer 2.0.0 prereleases, lazy git checkouts, `[assumes]`/`paradox` checking, sparse HTTP registry `$EDOXA_REGISTRY`, `fmt`/`lint`/`doc`) | done 2026-12-24 (`edoxac/tools/edoxa_cli.edoxa`; `edoxac/tests/cli.sh`) |
| Clean C FFI (`-L`, `-l`, `--link`, `-x c`, auto-include `edoxart.h`, `edoxa_string_value`) | done 2026-12-24 (`edoxac/src/main.cpp`, `edoxac/runtime/edoxart.h`; `edoxac/tests/ffi.sh`) |
| `extern` blocks: C and C++ called from Edoxa types alone, with the glue written by `edoxac` and checked by the C++ compiler against the header; pointers freed by the collector, structures by value, callbacks, `...` | done 2026-12-25 (`edoxac/src/extern`, `edoxac/runtime/edoxa_extern.h`, `extern.cpp`; `edoxac/tests/extern.sh`; reference §4) |
| One syntax for C: `extern runtime` instead of `foreign`, `edoxaTerm *` for types without a C type, numbers passed as machine numbers; `sqlite` and `zlib` on their C libraries, with no `--link` | done 2026-12-26 (reference §4); adding two integers through `extern`: 26 to 1.1 ns a call. `foreign` still works, with a warning: remove it after the next release |
| Ecosystem libraries: `http`, `http_server`, `regex`, `crypto`, `zlib`, `sqlite` (bound params + multi-row queries) | done 2026-12-24 (`edoxac/lib/`; `edoxac/tests/ecosystem.sh`, `edoxac/tests/http_server_test.edoxa`) |
| Mode declarations (`det`, `semidet`, `multi`, `nondet`) + stronger clause exclusion (compound `sameInput`, nested body unifications, negated guards) | done 2026-12-24 (`edoxac/src/check/infer.cpp`, `edoxac/src/codegen/codegen.cpp`; `edoxac/tests/det_excl_test.edoxa`) |
| JaCaMo/Moise stack in pure Edoxa: `bdi_cycle` (AgentSpeak reactive BDI + `-!goal` recovery), `artifacts` (CArtAgO-style shared artifacts & workspaces), `moise` (SS/FS/NS organizations compiled to `kelsen.lorder`) | done 2026-12-25 (`edoxac/lib/bdi_cycle.edoxa`, `artifacts.edoxa`, `moise.edoxa`; `bdi_cycle_test`, `artifacts_test`, `moise_test`) |
| Planning in `kelsen` and `schedules`: `choose`, `choose_after`; actions that take time, several teams, planning again, breaking off an action (`choose_schedule`, `choose_fading`, `choose_teams`, `choose_again`, `choose_or_break`) | done 2026-12-23 (`edoxac/tests/planner_test.edoxa`, `schedules_test.edoxa`: compared with all plans on random problems) |
| `explain G P`, `explain_not G R`: the proof of a goal, or why it fails, as a term, with reasons in words (`because`) | done 2026-12-26 (`edoxac/src/check/explain.cpp`, `edoxac/lib/proofs.edoxa`, `why.edoxa`; `edoxac/tests/explain.sh`; reference §14.7) |
| Multi-agent IHL & norms helpers (`mas_helpers`: `obs_from_beliefs`, `shared_timeline`, `conduct_log`, `best_norm_option`, `targeted_sanction`) and `cc_multi`/`cc_nondet` mode checks | done 2026-12-25 (`edoxac/lib/mas_helpers.edoxa`, `edoxac/src/check/infer.cpp`; `mas_helpers_test`) |
| Rules as data: `rules_of`, `theory_of`, `prove`, `derive`, `compare_rules` (module `meta`) | done 2026-12-26 (`edoxac/src/check/meta.cpp`, `edoxac/lib/meta.edoxa`; `edoxac/tests/meta_test.edoxa`; reference §14.8) |
| Values of any kind as JSON and back (`to_json`, `from_json`), and on several lines (`term_to_text`) | done 2026-12-26 (`edoxac/runtime/codec.cpp`, `term.cpp`; `edoxac/tests/values_test.edoxa`; reference §14.3) |
| `check "..." :- G.` and `never "..." [X] :- G.`: goals that the compiler runs, such as that no two norms are opposed | done 2026-12-26 (`edoxac/src/check/checks.cpp`, `edoxac/lib/check__runner.edoxa`; `edoxac/tests/checks_test.edoxa`, `edoxac/tests/errors/check_*.edoxa`; reference §14.9) |
| Values of any kind for tests (module `samples`) | done 2026-12-26 (`edoxac/runtime/codec.cpp`; `edoxac/tests/samples_test.edoxa`; reference §14.10) |
| Macros: patterns, declarations, blocks, operators, hygiene, `--expand` | done 2026-12-26 (`edoxac/src/front/macro.cpp`; `edoxac/tests/macros_test.edoxa`, `edoxac/examples/contracts.edoxa`; reference §14.11) |
| One script to build, test and rebuild the PDFs | done: [update_all.sh](update_all.sh) |

The previous version of Edoxa is archived in
`archive/k-v1.tar.gz`.

## Later

- **Planning and norms**, what the language and its libraries still lack:
  - durations in the syntax of actions (`lasting 60`);
  - quantities (people, litres of water), which real norms need;
  - in `schedules`: equal teams that start in the same place are not treated as
    interchangeable, so the search grows fast with their number; an action that two
    teams do together;
  - in `choose`, independent parts of a problem multiply the states: plan each part
    by itself.
- **Speed for text, CSV and HTTP: closed (2026-12-23).** The measure was a CSV
  reader in Edoxa (`edoxac/tests/csv_edoxa.edoxa`, argument `bench`) against the
  one in C++. Plain and mixed fields now take about as long as in C++ (490 to
  55 ms, 405 to 75 ms); quoted fields 655 to 170 ms, still 2–3 times C++. The
  steps, their numbers, what was tried and dropped, and what remains: report
  §6.6. Decisions that stand:
  - bulk data is kept flat by the library (`csv_table`, arrays); the terms of
    beliefs, plans, norms and messages stay as they are;
  - text and bytes are one type, `string`: any bytes, UTF-8 by convention,
    checked at the boundaries (`to_utf8`; `valid_utf8` to add). A separate type
    only for a mutable buffer that one process owns;
  - the collector's threshold grows by 2 (smaller steps were measured: slower).

  To reopen only if a real program needs it, largest gain first: a copying
  young generation over exact roots (LLVM stack maps); integers in the
  pointer; marking shared by the workers; a young generation per process.
  Smaller leftovers: `string_index_from` inline; `$dst` for procedures with
  several solutions; small library pieces (parse a number from a slice,
  lowercase, character classes).
- **The debugger, next steps** (after 2026-12-23):
  - show a variable of the clause by its name (`p X`): the tracer knows the
    arguments of a call but not the variables of the clause that runs; `-g`
    could give each clause a table of its slots, as it does for LLDB;
  - *Done (2026-12-24):* stop at a line (`b ports.edoxa:15`) as well as at a
    predicate (`edoxac/runtime/tools.cpp`, `vscode-edoxa/dap.js`);
  - *Done (2026-12-24):* the place of each call in `--trace` too, behind an
    option (`--trace-loc` in `edoxac/runtime/tools.cpp`);
  - replace the Python of `edoxa_lldb.py` (show terms with a C++ function of the
    runtime, called from LLDB commands), for crashes in the runtime;
  - *Done (2026-12-24):* a Debug Adapter Protocol server on top of `--debug-json`,
    for VS Code (`vscode-edoxa/dap.js`, `vscode-edoxa/test/dap.js`).
- **From the LLVM toolkit, not yet used** (noted 2026-12-23):
  - *Done (2026-12-24):* interactive `?-` REPL via `edoxa repl [file.edoxa]`
    (compile-and-run loop in `edoxac/tools/edoxa_cli.edoxa`, supporting `:use`,
    `:show`, `:clear`, `:quit`, and session declarations). Full LLVM ORC JIT
    still needs the global context/builder/module in
    `edoxac/src/codegen/codegen.h` refactored into a per-query object;
  - *Done (2026-12-25):* `-march=native` and `-mcpu=<cpu>` options in
    `edoxac/src/main.cpp` (default stays `generic` for portable builds).
- **Clusters and GPUs.** Static Linux binaries, `--workers`, `-march=native` and typed
  terms over TCP/TLS (`net`) are there. To add:
  - a module `mpi`, with an `extern` block, for messages between nodes;
  - collection pauses with 64 workers and more: measure whether parallel marking or
    a young generation per process is needed;
  - flat buffers of `int` and `real` that C can read without walking a list
    (`edoxac/runtime/edoxart.h`), which a module `cuda` needs too (allocation, copies
    between host and device, cuBLAS), with an `edoxa.toml` hook to run `nvcc`;
  - later, kernels written in Edoxa: a subset without collector, trail, backtracking,
    `pi`, channels or closures, compiled by LLVM for NVPTX or AMDGPU.
- Logic and norms, as Edoxa libraries:
  - Kripke/IHL models and forcing (□, ◇, @, nominals): done (`ihl`, model
    blocks);
  - Kelsenian norms (a precedence preorder, conflict resolution): done
    (`kelsen`, system blocks);
  - deontic O/P: the system OS done (`kelsen`), for states of affairs and for
    actions, with a course of conduct and sanctions; the order of actions, through
    norms with a deadline (below). Remaining: the agent keeps no record itself (the
    program keeps a `conduct`), and the model K looks at the next action alone; a
    sanction says what the organ must do, not to whom;
  - norms with deadlines and costs (after Shams, De Vos, Padget & Vasconcelos 2017): done
    (2026-12-22), `norm n obliges|forbids who does a within N after c`, `costing 5`,
    `desire d when f worth 18`; `weigh`, `plans`, `best_plans` and `choose` in `kelsen`
    (reference §14; `tests/deadlines_test.edoxa`, `choice_test.edoxa`). Remaining: the BDI
    loop (`deliberate`) does not use them yet;
  - ontologies (FIPA): an ontology is a `kind`, and each agent is typed by its
    own; translating between ontologies remains (see "To decide").
- Communication between agents:
  - block syntax for multi-agent models (e.g. `a sees b by ag:act in s`);
  - what the agents know at the start (`Obs`) is still written by hand; it
    could come from their beliefs, but a belief may be false;
  - timelines that several agents share (`hybrid`): at present each agent has its own.
- Determinism of higher-order calls, so that loops over `map` need no `once`:
  done (2026-12-22) for closures written at the call (reference §13.2); a
  closure held in a variable, or captured by a lambda, is still nondet.
- Debugger: breakpoints from VS Code through `lldb-dap`: done (2026-12-22),
  *Edoxa: Debug File* and launch configurations of type `edoxa`
  (`vscode-edoxa/test/debugger.js`).
- Shipping to other computers: done (2026-12-22). `make dist` makes a package with
  LLVM inside `edoxac`, which needs only the system's C++ compiler
  (`tests/dist.sh`; Linux in containers with `tests/linux-dist.sh`, arm64 and
  x86-64); `Formula/edoxa.rb` makes the repository a Homebrew tap (the
  release `v0.1.0`, or `main` with `--HEAD`). Remaining: packages in the release;
  macOS packages need the macOS of Homebrew's LLVM.
- `--profile` of compiled programs: done (2026-12-22): samples each worker every
  millisecond, through the boxes of the tracer, and counts the calls (§13.8).
  It needs `-g`, which is three times slower; sampling the program counter would
  give the self time of optimized programs.
- Proofs: `pi` (the scope check), `=>` (the context in a variable of the
  process) and cancellation (the claim protocol): done (2026-12-22),
  `proofs/Assume.lean`, `Scope.lean`, `Cancel.lean`. Remaining: relate the
  models to the generated LLVM code; `after`, buffered and closed channels.

## To decide

### FIPA: ontologies and messages

*Status: done (2026-12-25) — [edoxac/lib/fipa.edoxa](edoxac/lib/fipa.edoxa), tested by [edoxac/tests/fipa_test.edoxa](edoxac/tests/fipa_test.edoxa) (ontology translations `ont_map`, `ont_total`, `ont_injective`, `ont_strongly_translatable`, `translate_msg` on receipt, `acl_to_heard` bridge into `conversation`, and FIPA-ACL `inform`/`request`/`agree`/`refuse` preconditions).*

Agents with different kinds cannot understand each other's propositions: a
vocabulary is a kind. FIPA, the Foundation for Intelligent Physical Agents,
specifies ontologies, some of them "strongly translatable" into each other, and
messages (FIPA-ACL).

Proposed steps, in this order:

1. **Declared translations** between two kinds, e.g. `citron` ↦ `lemon`. Edoxa
   checks that every concept is translated and that no two become the same, and,
   on finite examples, that the conclusions still hold.
2. **Translation on receipt:** an agent understands a message written in the
   vocabulary of another, building on the module `conversation`.
3. **A small set of message types** (`inform`, `request`, `agree`, `refuse`) with
   their conditions.

Use in law: a Roman-law agent and a common-law agent argue the same case, each
in its own terms.

Open questions:

- Must a translation cover every concept, or may it be partial? What happens to
  a message with a concept that has no translation?
- Must the sender of an `inform` know what it says, as `comm_step` requires now,
  or only believe it? Belief would allow for agents that are honestly mistaken.
  (To check against the FIPA specification, SC00037.)
- Similarity between concepts (Wu-Palmer, Appendix B of the
  [manual](dokumentation/edoxalang.md)) is another way to match vocabularies. A score
  does not say whether a legal conclusion still holds after the translation; it
  could at most suggest translations for a person to confirm.

### Answer set programming (ASP)

*Status: optional bridge done (2026-12-25) — [edoxac/lib/asp.edoxa](edoxac/lib/asp.edoxa), tested by [edoxac/tests/asp_test.edoxa](edoxac/tests/asp_test.edoxa) (`asp_solve` / `asp_solve_one` via `clingo` on `PATH`).*

Edoxa runs the agents; an ASP solver, such as clingo, does the searches over
many combinations, which Edoxa programs have to write themselves. Where it could help:

- **Argumentation:** which sets of arguments can be accepted together (Dung's
  extensions, value-based frameworks).
- **Conflicting norms:** every way to resolve a conflict. `conflicting`
  (`kelsen`) tries the combinations one by one, which is slow with many norms.
- **Planning and timetables**, with constraints and a best solution.

To look at first:

- which of these a program needs. Edoxa does not need a solver to be correct: its
  search can do all of this, but it learns nothing from a failed branch. Compared
  with clingo on plans (2026-12-24): Edoxa is better with fine steps of time and one
  team, clingo with more teams. So a solver stays an optional module for the search
  alone; judging and explaining stay in Edoxa;
- how to connect the two: the solver as a library called through `extern`, or as
  a separate program;
- how terms go over: ASP works on finite sets of facts, without Edoxa's functions and
  bound variables;
- an answer set is a whole solution, not a proof: how an agent would explain
  a conclusion it got from the solver.

### Ideas from the D language

*Status: noted 2026-12-25; the C and C++ bindings (4) and code run by the compiler (5) are done.*

D is strong in what makes a compiled language comfortable every day. In the
order in which they seem worth it:

1. **Tests beside the code** (`unittest` in D): a block in the module, run by
   `edoxa test` and shown by `edoxa doc` as an example that is known to work. A
   logic language can state more: that a goal fails, or how many solutions it has.

   ```prolog
   test "append joins two lists" :- append [1] [2] [1, 2].
   test "no such member" fails  :- memb 3 [1, 2].
   ```
2. **Cleanup that is certain** (`scope(exit)` in D): `sqlite_exec_params` in
   `sqlite` calls `sqlite_finalize` by hand on success and on failure. To decide:
   when it runs if the goal can still backtrack, or its process is cancelled;
   `setup_call_cleanup` of Prolog is a model for the first. (The pointers of
   `extern` blocks are freed by the collector, but nobody says when.)
3. **Contracts** (`in`, `out` and `invariant` in D): conditions before and after a
   predicate, checked at run time and left out of a release. `mode` and the `pre`
   and `post` of actions are already a part of this. Other keywords are needed:
   `in` and `out` are modes.
4. **C and C++ without wrappers** (ImportC in D): *done (2026-12-25)*, `extern`
   blocks, with pointers that are freed, structures by value, callbacks and `...`.
   Next:
   - `edoxa bind header.h`: write the block from the header;
   - callbacks that C keeps after the call, or makes from a thread of its own.
5. **Code run by the compiler** (CTFE in D): *done (2026-12-26)*, `check` and `never`: fixed norms
   and facts are checked while compiling, so that an antinomy is an error of compilation. Not a
   part: values computed by the compiler for the program.
6. **A report of allocations** (`-profile=gc` in D): where a program allocates.
   Simpler than a checked `@nogc`.

To avoid: many annotations (`@safe`, `pure`, `nothrow`, `@nogc`), since Edoxa
infers and lets one state only what is to be checked; a second standard library
and a hard break between versions, as D1 and D2 had, so a policy of compatibility
is due while the version is 0.1; code made from strings, where Edoxa has λ-terms.

### Explanations: the proof of a goal as a term

*Status: all five steps are done (2026-12-26): `edoxac/src/check/explain.cpp`,
`edoxac/lib/proofs.edoxa`, `edoxac/lib/why.edoxa`, reference §14.7.*

A program can say *that* a goal holds, but not *why*. Where a reason is given today,
it is written by hand for one theory (`explain` in `atkinson`, `stands_against` and
`validity_chain` in `kelsen`), and `--trace` shows every attempt, needs `-g` and
goes to standard error. The aim: any program can ask for the proof of a goal, as
a term that it can print, search, send or compare.

```prolog
type liable  string -> o.
liable X :- damaged X Thing, not (excused X Thing).

main :- explain (liable "ann") P, print_proof P.
```

```
liable "ann"                         tort.edoxa:12
  damaged "ann" "fence"              tort.edoxa:3   (fact)
  not (excused "ann" "fence")        no proof was found
```

**What the user sees** (a library module `proofs`, and one form of goal):

```prolog
kind proof ::=
      step call place (list proof)   -- a clause, and the proofs of its body
    | fact call place                -- a clause without a body
    | given call                     -- C, library or opaque: not looked into
    | assumed call place (list proof) -- by a clause added by =>
    | absent call.                   -- not G: G has no proof
```

- `explain G P` succeeds once for each solution of `G`, in the same order, and
  makes the same bindings. `G` must name a predicate: a goal that is only known
  at run time is an error of compilation at first.
- `call` holds the name of the predicate and its arguments. `place` is the file and
  line of the clause.
- `print_proof P` prints a tree; `proof_leaves P Ls` gives the facts that it rests
  on; `proof_uses P "liable"` tells if a predicate was used.

**How: a second version of each predicate, made by the compiler.** For a predicate
`p` that an `explain` reaches there is also `p$why`, with one more argument:

```prolog
liable$why X P :- damaged$why X Thing P1, not (excused X Thing),
                  P = step (liable X) "tort.edoxa:12" [P1, absent (excused X Thing)].
```

This happens after flattening and before the analysis of modes, so `p$why` is analysed and compiled
like any predicate, and `p` stays as it is: a program that does not explain
pays nothing. The alternatives:

- *An interpreter over clauses as terms*: smaller, and needed for programs that
  reason about their own rules, but slower, and a clause of any type needs a
  type for "a term of any type", which Edoxa does not have. Later, for that use.
- *From the tracer*: needs `-g`, and gives the search, not the proof.

**What a body becomes:**

| Goal | In the proof |
|---|---|
| a call of a predicate of the program | its own proof |
| `,` and `&` | the proofs of the parts, in the order of the text |
| `;`, if-then-else | the proof of the branch taken; for `then`, the condition too |
| `not G` | `absent G`: a statement about the search, not a proof |
| `once G` | the proof of `G` |
| `D => G` | the proof of `G`, in which uses of `D` are `assumed` |
| `=`, `is`, comparisons | left out; an option shows them |
| predicates of the library and of C | `given`, unless the module asks for more |
| a call of a closure (`map P L`) | the proofs of what `P` proves; `given` for a closure out of a term |
| `!`, `?`, `\|`, `+`, `spawn` | `given`: a proof ends at the border of a process |

**Tried by hand (2026-12-26):**

- The step must be made after the body. In the head, the variables that the body
  binds are not known yet: this is an error if the step contains text.
- Text is expensive. A chain of 100,000 steps, 100 times, took 0.17 s as it is and 5.5 s
  with a proof whose steps were formatted as they were made. This is the worst case:
  the predicate does nothing but add and compare integers. So `call` must keep
  the arguments as they are, and make text only when it is shown.
- A predicate that calls itself last no longer does in `p$why`. If the list of
  proofs is made first, with a hole that the last call fills, it would again.

**Measured with step 1:** a goal that only counts, explained, takes 2 to 4 times as
long as the goal alone (100 times 100,000 steps: 0.09 to 0.35 s, 0.40 to 0.82 s with
choice points), and about 250 bytes a step. A proof 5 million steps deep needs no
larger stack, so the hole for the last call was not needed.

**Steps**, each useful by itself:

1. *Done.* `tests/explain.sh` runs the programs of `tests/` and `examples/` with the
   proof of `main` being made (`edoxac --explain-main`), and again looking into the
   library (`--explain-main=all`): their output does not change. It covers calls,
   `,`, `;`, if-then-else, `not` and `once`; everything else is `given`.
2. **Reasons in words.** *Done.* A clause may end in a text, which `print_proof` shows
   in place of the call. For the law this is the point: the article, not the
   predicate. In the proof it is `reason Pieces Proof`: the compiler cuts the text at
   each `%s`, so that no text is made before the proof is printed.

   ```prolog
   liable X :- damaged X T, not (excused X T)
       because "Art. 1910: %s damaged %s without an excuse" [X, T].
   ```

   Not yet: a reason on the rules that blocks generate (norms, actions, beliefs).
3. *Done.* `=>`, closures, and library modules that opt in (`explain p, q.` in the
   module; `kelsen`, `agents`, and the loops of `lists`). A closure is passed twice, as
   it is and as one that also gives proofs; for `D => G` each clause of `D` is assumed
   twice in the same way. In the library only what opts in is shown, with a reason, since
   a call holds the whole legal order. The chain of validity and the norms that stand
   against an action are those that `validity_chain` and `stands_against` give
   (`edoxac/tests/explain_norms_test.edoxa`). Not yet: `findall` and `solutions` (so a
   prohibition names its norms, but not their proofs), `forall`, `pi`, and `atkinson`.
4. **Why not.** *Done.* `explain_not G R`: for each clause of `G`, the first goal of its
   body that cannot be proved, and why, down to a given depth (`explain_not_to N G R`).
   A goal that fails has no single reason: each way to prove the goals before it
   (up to 5) is one. That `not G` fails is explained by a proof of `G`. The compiler
   makes `p$try`, with a clause for each of `p`, and finds how far a body gets by
   running it again. Not yet: what fails inside a closure, and `forall`.
5. **An agent that answers *why?*** *Done* (module `why`): a proof in a message, cut at
   what the receiver knows already, which is what it was told before and what it says
   that it knows. A proof is sent with a constant for each variable without a
   value, since a message must be ground; to another program goes an `account`, in words.
   Not yet: explanations of failure are not cut; an item `why` in the agent block; and
   what was told is not forgotten when the state of the agent changes.

**To decide** (step 1 follows the proposals, but has no `opaque` yet; the name
stayed `explain`, since predicates are told apart by their number of arguments):

- How `call` keeps arguments of any type. (a) A cell of the runtime that prints and
  compares, but cannot be taken apart: simple, and enough for 1 and 2.
  (b) Constructors made for each predicate, so that a program can look inside: more
  useful, but the type of `proof` then depends on the program. Proposal: (a).
- An argument that is still unbound: shown as it is when the proof is printed, or
  as it was at that step? Proposal: when it is printed.
- Size: a proof is as large as the computation. A limit of depth, or `opaque p.`
  for predicates of no interest? Proposal: `opaque`, and depth only in printing.
- The name: `atkinson` already has an `explain` (with four arguments), so `explain`
  must be a form of goal only with two arguments, or be called otherwise, such as
  `proof_of G P`. Proposal: `proof_of`, if the first proves confusing in step 1.
- `absent` in an open world: an agent that does not know that X is excused has not
  shown that X is not. The words of `print_proof` must not claim more.

### Metaprogramming: programs that read, check and write programs

*Status: all five uses are done (2026-12-26): reference §14.3, §14.7 to §14.11.*

A clause can be an ordinary term in λProlog: its variables are bound by `x\` and
`pi`, so that a program can take it apart and build it without mixing up names. D
makes code from strings; Edoxa would use typed terms. What it would be for, the most
useful first:

1. **Agents that reason about rules.** With a rule as data, an agent can say why it
   applies, compare two versions of it, or propose a change. `kelsen` does this for
   norms, which are terms already; the clauses of a program are not.
2. **Explanations**: done without it, by a second version of each predicate. An
   interpreter in Edoxa over clauses as terms would be needed to explain rules that
   are only known at run time.
3. **Notations of one's own.** The blocks `agent`, `system` and `model` are written in
   the C++ of the compiler (`edoxac/src/front`). With macros a library could define
   a block `contract` or `protocol` itself.
4. **Code from a declaration**: printing, JSON or test data for a `kind`.
5. **Checks while compiling**: two norms that contradict each other as an error of
   compilation (see "Ideas from the D language", item 5).

What each needs:

- 1: *done.* `rules_of (liable _) Rs` gives the clauses as terms, and `prove` interprets them,
  changed or not. The question of their type is answered by one kind, `tm`, for the terms of
  all types: the types of rules are then not checked, but values go there and back
  (`to_tm`, `from_tm`). The clauses are those after flattening, where functions and
  abstractions are predicates, so that the interpreter is small. Not yet: rules read from
  text, `pi` and processes in `prove`, and a call of the compiled program for what has
  no rule.
- 3: *done*, by rewriting: a macro has patterns and a body, and recursion over lists is enough for
  blocks like `contract` in `edoxac/examples/contracts.edoxa`. The compiler runs no Edoxa code for it.
  A macro can declare an infix operator (`macro A unless B = ...`). Not yet: macros that compute, which could run as the checks do.
- 4: *printing and JSON are done* without macros: the compiler describes the type of a value to
  the runtime (`typerep`), as it does for `send_term`. Test data too (module `samples`), from the
  same description. Not yet: names for the arguments of a constructor, which JSON objects would use; `map`.

- 5: *done* without the JIT: `edoxac` compiles the checks as a program of their own, runs it with a
  limit of time and memory, and turns its output into errors. They may only compute, since the
  editor compiles a file when it is opened. Not yet: the line of the norm or fact at fault, not
  only that of the check; checks that a library makes on the modules that use it.

### Optional determinism declarations, checked by the compiler

*Status: only an idea; nothing is decided or implemented.*

The compiler infers modes and determinism (`edoxac/src/check/infer.cpp`), and
declarations were dropped for Edoxa code. Inference reports what the clauses
happen to do; it cannot report what the programmer meant. If two clauses of
`lookup` overlap by mistake, `lookup` is inferred `nondet` without a warning,
and the cost shows up elsewhere: choice points left behind in an agent's loop,
or a caller that now needs `once`.

The idea: keep inference as the default, and allow an optional `mode`
declaration, which the compiler checks against what it infers. The `type`
declaration stays as it is:

```prolog
type lookup  key -> val -> o.
mode lookup (in, out) semidet.
mode lookup (out, out) nondet.     -- optional: a second mode, on purpose
```

- Without a `mode` line, nothing changes.
- With one, a mismatch is an error at the predicate itself (as in Mercury),
  and the declaration becomes part of the module's interface: a change in the
  body cannot silently change the contract for the modules that accumulate it.

Why a separate `mode` line, and not a suffix on `type`
(`type lookup key -> val -> o semidet.`):

- `o semidet` reads as a type application (like `list int`);
- determinism depends on the mode (`code` can be `semidet` in `(in, out)` and
  `nondet` in `(out, in)`), and a suffix cannot say which mode it means;
- `extern` already writes modes and determinism this way
  (`type string_to_int (in, out) semidet string -> int -> o = ...`), so the
  parser can reuse it; `mode` is the only new keyword (no Edoxa code uses it as
  a name);
- Mercury also separates `:- pred` (the type) from `:- mode`.

Steps, each useful by itself:

1. **Say why.** `--dump` gives the reason for each `nondet`: the two clauses
   that overlap (with their lines), the body goal that is `nondet`, or "`=>`
   may extend it". `procAMO` in `infer.cpp` decides this already and drops the
   reason.
2. **Suggest a mode.** Under each `nondet` procedure, `--dump` says on which
   input arguments the clauses are exclusive ("semidet when argument 1 is
   input") and which call brought the `nondet` mode in (`Proc::Callers`).
3. **Look at the library** (`agents`, `kelsen`, `ihl`, `doxalogos`) with 1
   and 2: are its `nondet` procedures mostly accidents or intended searches?
   Step 4 only if mostly accidents.
   *Done (2026-12-22).* Dumps of all tests and examples, with the library
   read as ordinary modules (`-I edoxac/lib/.`): in `agents`, `kelsen`, `ihl`
   and `doxalogos`, 485 procedures are `nondet`. 299 of them only pass on the
   cause of a callee; the root causes are 45 predicates, and none of those
   read was an accident:
   - **Limits of the analysis** (deterministic in fact):
     - the result of a call matched against a constructor: `val`,
       `worlds_at`, `ontic_sim`, `ep_links` test `kst(M, S, kstate(...))`
       against `mkstate(...)`. Through `val`, `isat(in, in, in, in)`, the
       satisfaction relation of IHL, is `nondet`;
     - constructors below the top of a head argument: `act_form`
       (`to_do`/`to_act` inside `norm`), `sat` (`[lit(..) | _]`/`[all_of(..) | _]`);
     - a negated guard: `certainty`, and `objection_text` in `atkinson`;
     - closures: 39 procedures are the generic mode (no argument input) of a
       predicate passed to `map`, `filter`, `findall`, ..., and their recursive
       calls make further weak modes (`isat` has 8). In `kelsen.entails`, `map`
       with a lambda and `literals_in(out, out)` are the causes.
   - **Intended searches:** transitive closures (`above`, `chain_from`,
     `le_path`, `same_path`, `plaus_path`), the reasons or problems of a
     model (`against`, `stands_against`, `stands_against_after`,
     `conflicting`, `problem`, `dox_problem`), and "or" written as two clauses
     (`covers`, `excepts`). Some are also called as tests, with every argument
     input, where a second success is wasted work.
   - The 22 predicates whose hint names an input argument were not each read;
     most of their weak modes come from closures (above).

   So declarations would mostly confirm `nondet`; improving the analysis
   comes first: (a) a call whose result is matched against different
   constructors in each clause, (b) constructors below the top of a head
   argument, (c) the determinism of higher-order calls (see "Later").

4. **`mode` declarations**, with the errors of 1 and 2 as their explanation.
   *Done (2026-12-22), with `semidet` and `nondet` only* (reference §13.2;
   `examples/determinism.edoxa`; tests `modes`, `errors/mode_check`,
   `errors/mode_syntax`):
   ```
   lk.edoxa:2: error: lookup/2 is declared semidet, but in mode (in, out) it is nondet:
     the clauses at lines 3 and 5 both match lookup("a", _)
   ```

To look at in step 4:

- what counts as a mismatch: an inferred determinism *stricter* than the
  declared one should pass, as in Mercury;
- `det` and `multi` claim at least one solution, which is not inferred today
  (only "at most one"); either add that analysis, or accept only `semidet` and
  `nondet` at first;
- a mode the program declares but never calls: check it anyway, as an
  interface promise;
- how it fits with the determinism of higher-order calls (see "Later"): a
  declared `semidet` on a predicate argument could let `map` loops do without
  `once`.

### Becoming a practical general-purpose agent logic language

*Status: items 1–4 done (2026-12-25; tagged `v0.1.0`).*

Edoxa is already a **general-purpose agent logic language** at the core (LLVM
compilation, static Hindley–Milner kinds/types, `func`, GC, tail calls,
π-calculus concurrency, TCP/TLS, JSON, maps/arrays, file I/O, plus agent,
normative, epistemic, and doxastic libraries). To be practical for everyday
general-purpose use, these gaps must be addressed:

1. **Ecosystem and package manager:** the Cargo-model CLI is **self-hosted
   in Edoxa itself** ([edoxac/tools/edoxa_cli.edoxa](edoxac/tools/edoxa_cli.edoxa),
   compiled to native binary `edoxac/build/edoxa` and installed by `make install`,
   using [edoxac/lib/toml.edoxa](edoxac/lib/toml.edoxa)). It includes SemVer 2.0.0
   prerelease precedence, non-destructive `add`/`remove`, lazy git tag checkouts,
   actionable conflict errors, `[assumes]` / `paradox` checking on composition,
   and automated tests (`edoxac/tests/cli.sh`).
   Ecosystem libraries now include `http` (client), `http_server` (concurrent
   HTTP/1.1 server), `regex` (ECMAScript regex via `std::regex`), `crypto`
   (SHA-256, HMAC-SHA256, hex, CSPRNG, constant-time compare), `zlib` (C FFI
   over `libz`), and `sqlite` (C FFI over `libsqlite3`, with bound parameters
   and multi-row queries), verified by `edoxac/tests/ecosystem.sh`.
   Sparse HTTP package registry/index support is implemented via
   `$EDOXA_REGISTRY` (`<base>/<name>.toml`).

   *To look at for the `edoxa` manager:*
   - **Vocabulary & naming (checked 2026-12-24):** `doxeme` (unit/package, like
     Rust's crate), `syndoxa` (full composed program, or plain *program*), and
     `paradox` (conflict/error when doxemes contradict). `doxeme` and `syndoxa`
     are free on GitHub/npm/PyPI/domains; `endoxa` is taken on PyPI (an AI
     belief-revision library), and `Edoxa` itself is crowded (`mirror-shades/doxa`
     Zig tetralemma language, `Doxahq/doxa`, `doxa-cli`/`doxa-ai`/`doxapy` on
     PyPI, `doxa.dev`/`doxa.so`). `Edoxa` and `Edoxalang` are both clean.
   - **Explicit assumptions & `paradox` checking on composition:** let each
     doxeme (in `edoxa.toml` under `[assumes]` and/or in source syntax) declare
     its assumptions, e.g. `assumes currency = MXN`, `assumes tax = 0.16`.
     Before composing doxemes into a `syndoxa`, `edoxa_cli.edoxa` checks that all
     assumptions agree and rejects contradictions (e.g. `currency = MXN` vs.
     `currency = USD`) with a `paradox` error. Same principle across layers:
     package composition (`edoxa_cli.edoxa`), norm antinomies (`kelsen.edoxa`),
     and belief consistency (`doxalogos.edoxa`).
2. **Packaging and portability:** `make dist` already makes a package with LLVM
   inside `edoxac`, which needs only the system's C++ compiler, and
   `Formula/edoxa.rb` installs `v0.1.0` with Homebrew. GitHub Actions Linux CI
   is added at `.github/workflows/ci.yml`. Remaining: packages in the
   release.
3. **FFI and interoperability:** `edoxac` now supports `-L`, `-l`, and `--link`
   (compiling `.c` files cleanly as C with automatic `-I` for `edoxart.h`;
   verified by `edoxac/tests/ffi.sh`).
4. **IDE and developer tooling:** VS Code has syntax highlighting (`0.3.0`),
   a DAP server (`vscode-edoxa/dap.js` on top of `--debug-json`, with file:line
   and function breakpoints), and a baseline LSP server (`vscode-edoxa/lsp.js`:
   diagnostics, document symbols, go-to-definition, hover, completion).
   `edoxa fmt`, `edoxa lint`, and `edoxa doc` are now implemented in `edoxa_cli.edoxa`.
5. **Ergonomics for everyday code:** backtracking and relational style excel
   for search, compilers, parsers, rules, and symbolic AI, and π-calculus
   excels for concurrent services — while heavy mutable state, tight numerical
   kernels, and CRUD workflows remain more verbose than in Go, Rust, Python, or
   Haskell.
6. **Small language rough edges:** determinism of higher-order calls is done for
   closures written at the call; a closure held in a variable, or captured by a
   lambda, is still nondet, so such loops over `map` need `once` (see "Later").
   *Done (2026-12-24):* `det`/`multi` mode checks (`ALO` least fixpoint) and
   stronger head/body/guard exclusion (`det_excl_test.edoxa`).

Highest-leverage order: **(1) clean C FFI** *(done)*, **(2) Linux CI + tagged release `v0.1.0`** *(done)*, **(3) HTTP server/CLI/SQL/regex/zlib/crypto/registry** *(done)*, and **(4) LSP server + `fmt`/`lint`/`doc`** *(done)*.
