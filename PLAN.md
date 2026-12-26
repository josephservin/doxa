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
| Analysis of *Towards a Formal Language in Law* | done |
| Grammar (λProlog + π-calculus + agents) | done: [edoxagrammar.md](edoxagrammar.md) |
| Lexer and term reader for the grammar | done (`edoxac/src/lexer`, `edoxac/src/reader`) |
| Front end: declarations, clauses, goals, processes, agent blocks and templates | done (`edoxac/src/front`) |
| Name resolution and type checking for kinds and types | done (`edoxac/src/check`) |
| Mode and determinism inference (replacing declarations) | done (`edoxac/src/check/infer.cpp`) |
| LLVM code generation and runtime (CPS, trail, scheduler, channels, `pi`, `=>`, `stop`) | done (`edoxac/src/codegen`, `edoxac/runtime`) |
| Standard library in the new syntax | done: `builtin`, `lists`, `agents`, `karo`, `bratman`, `cl`, `hybrid`, `kelsen`, `ihl` (`edoxac/lib`) |
| Atkinson's theory, *Pierson v. Post*, trains, diet in the new syntax, with agent blocks | done (`atkinson/`); same results as the previous version |
| Miller & Nadathur ch. 11 in Edoxa | done (`edoxac/examples/miller.edoxa`); same output as before |
| Tests | done: `edoxac/tests/run.sh` (211), `make -C atkinson test` (4), `case_study/pierson/run.sh` (3), `case_study/earthquake/run.sh` (12) |
| *Pierson v. Post* as posed by Atkinson & Bench-Capon (2005), in the multi-agent model of *LanguageInLaw.pdf* | done: [case_study/pierson/__pierson_post_case.md](case_study/pierson/__pierson_post_case.md), with its sources in `case_study/pierson/` |
| The earthquake of Shams et al. (2017) by a team of agents: a coordinator and five crews that exchange messages, norms with deadlines and costs, replanning after events, sanctions | done (2026-12-22): [case_study/earthquake/__earthquake_case.md](case_study/earthquake/__earthquake_case.md) |
| A headquarters for the earthquake: a Go web application (Tailwind) that runs the compiled program with a JSON trace and replays the missions (messages, plan, goals, norms with deadlines, beliefs, sanctions) | done (2026-12-22): [case_study/earthquake/hq/](case_study/earthquake/hq/), §10 of the case document |
| Language reference and technical report | done: [edoxac/docs/reference.md](edoxac/docs/reference.md), [docs/Edoxa-Technical-Report.md](docs/Edoxa-Technical-Report.md) |
| System and model blocks (Kelsenian norms, IHL models with `@a(F)`) | done (`edoxac/src/front`; modules `kelsen`, `ihl`) |
| Multi-agent IHL models: labelled transitions, per-agent knowledge, communication as refinement (`mkstate`, `iedge`, `ieq`, `iknow`, `comm_step`, `comm_ihl_model`); joint Kelsen models | done (`edoxac/lib/ihl.edoxa`, `edoxac/lib/kelsen.edoxa`; `edoxac/tests/multiagent_ihl_test.edoxa`) |
| Communication between agents: a sender must know what it says (`comm_ihl_model`, `comm_problems`); the steps of the model come from the messages that agents received (module `conversation`) | done (`edoxac/lib/ihl.edoxa`, `edoxac/lib/conversation.edoxa`; `edoxac/tests/comm_test.edoxa`, `conversation_test.edoxa`) |
| The deontic system OS (OS0–OS4, von Wright; from Mascardi, Martelli & Sterling 2003): O, P, F by the meaning of a state, exceptions, conflicts of several norms | done (`edoxac/lib/kelsen.edoxa`; `edoxac/tests/deontic_test.edoxa`) |
| The model K after precedence and exceptions (frame `resolved`): an action complies with the order just when every state of the model allows it | done (`edoxac/lib/kelsen.edoxa`; `edoxac/tests/frames_test.edoxa`) |
| A course of conduct (`conduct`): what an agent may do after what it has done, what it has broken for good and what it must still do; sanctions (`norm ... upon N`) for the delicts, and for the organs that do not apply them | done (`edoxac/lib/kelsen.edoxa`, `edoxac/src/front`; `edoxac/tests/sanctions_test.edoxa`) |
| Norms about actions: "a or b", a duty to refrain, actions not to be done together; what has been left undone (`breaches`); a conflict forbids nothing that has no part in it | done (`edoxac/lib/kelsen.edoxa`, `edoxac/src/front`; `edoxac/tests/actions_test.edoxa`) |
| *Pierson v. Post*: judges hear each other's arguments, resolution after deliberation, court record compared with the computed rulings, resolution in words | done (`case_study/pierson/pierson_post.edoxa`): 69 comparisons, all `ok` |
| Communication between judges (conference, belief and intention change, IHL knowledge) | explored only: [case_study/pierson/conference.edoxa](case_study/pierson/conference.edoxa) and §9 of the case document; not in `pierson_post.edoxa` by decision |
| Manual and grammars updated (court record, resolution in words, IHL communication) | done: [dokumentation/edoxalang.md](dokumentation/edoxalang.md), [edoxagrammar.md](edoxagrammar.md) §7.3, reference §14.1, report §3.5/§8.3 |
| Documents LaTeX-compatible and built to PDF | done: report, case document, reference, manual, grammar |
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
| Multi-agent IHL & norms helpers (`mas_helpers`: `obs_from_beliefs`, `shared_timeline`, `conduct_log`, `best_norm_option`, `targeted_sanction`) and `cc_multi`/`cc_nondet` mode checks | done 2026-12-25 (`edoxac/lib/mas_helpers.edoxa`, `edoxac/src/check/infer.cpp`; `mas_helpers_test`) |
| One script to build, test and rebuild the PDFs | done: [update_all.sh](update_all.sh) |

The previous version of Edoxa is archived in
`archive/k-v1.tar.gz`.

## Later

- **The earthquake simulation on real data** (next): the reason for the HTTP
  client and the CSV readers. The event is the M7.1 of 19 September 2017
  (Puebla–Morelos; USGS `us2000ar20`). Optimise only what the run shows to be
  slow.

  1. The scenario: done (2026-12-23). Jojutla, Atzala and Cholula: damaged
     structures, population, hospitals open that day, times by road, in
     [case_study/earthquake/data/](case_study/earthquake/data/README.md) (sources
     and limits there), read and checked by `puebla2017.edoxa`. The data has
     no number of people trapped or injured, nor beds.
     Two norms that pull apart: help at once (Ley General de Protección Civil,
     art. 21) and assess the whole area first (INSARAG).

  Next:
  2. A planner that scales: a first step done (2026-12-23), in Edoxa: `choose` and
     `choose_after` (`kelsen`) visit each state once instead of weighing every
     sequence, and give the same plan (checked against `best_plans_after` on
     20,000 random problems; `edoxac/tests/planner_test.edoxa` runs 300). The paper's
     problem with 8 actions: 8.3 s before, 1.5 ms now. Independent sites
     still multiply the states
     ([planner/sites.edoxa](case_study/earthquake/planner/sites.edoxa), 3 actions
     each, time for 2 of 3 of them): 5 sites 0.2 s, 6 1.5 s, 7 11 s. clingo, with a
     plain encoding (`sites.lp`), used only to compare: the same utilities; 0.04 s,
     0.7 s, and no proof of the optimum after 20 s. So clingo does not remove the
     limit, and Edoxa does not depend on it. Enough for three towns; for dozens of
     sites, plan each town by itself or accept a good plan without proof;
  3. Actions that take time: done (2026-12-23), module `schedules`
     (`choose_schedule`), after the definitions of Shams et al. Checked against all
     schedules, made one by one, on 20,000 random problems
     (`edoxac/tests/schedules_test.edoxa` runs 600). `puebla2017.edoxa` plans with it,
     with the times of travel. Found: with the times assumed, one team in Jojutla
     needs 19 h for the three towns, and cannot comply with both norms.
     A worth that falls with time: done (2026-12-23), `choose_fading`, checked in the
     same way. Found: when a rescue is worth the same at any time and the survey
     weighs more than help, Jojutla, the worst hit, is rescued last, 17 h after the
     start; when it is worth as many as survive (figures of 1990, Philippines:
     data/README.md), Jojutla comes first in every case tried, also for a team that
     starts in Cholula.
     Several teams at once: done (2026-12-23), `choose_teams`; one team is now a case of
     it. Actions of different teams overlap unless they conflict (Definition 6 of Shams et
     al.), and an action may be put off so that a deadline is still open when a team is
     free. The search goes on from the most promising course (A*), with an estimate of
     the soonest that each desire and each obligation could still be met. Checked against
     all joint schedules, with two teams, on random problems (more than 900 for the present search,
     and 20,000 with one team), and by a case for each reason to put off. Found: two teams
     from Jojutla finish the three towns in 11 to 12 h instead of 19, and break one norm once
     instead of twice, whichever weighs more. Time to plan 24 h with two teams: 1 s in steps
     of 5 minutes, about 10 s by minutes (before A*: 13 s in steps of 10 minutes, and no end in 80 s
     by minutes). Three teams, one of them in Cholula, are the fewest tried that break no
     norm; less than 1 s in steps of 5 minutes.
     Planning again in the middle: done (2026-12-23), `choose_again`: what was done until
     now, what is under way, and news that change facts (roads and hospitals are facts in
     `puebla2017.edoxa`). Checked against all the ways to go on, on 700 random problems
     with news and delays; without news, planning again at any time loses nothing.
     Headquarters and teams as agents: done (2026-12-23), `field2017.edoxa` (the scenario is
     shared with `puebla2017.edoxa` in `mission2017.edoxa`). Each knows only what it has seen
     or been told; the same events are carried out with headquarters told at once, by radio,
     and without radio. What closes, and when, are arguments. Found: when both roads
     out of Jojutla close at 1:00, with the radio all three towns are helped by 13:50; without
     it Cholula never is, because the team that could go does not know that it is needed.
     Checked on 66 cases that to be told at once is never worse than to find out.
     A radio that is late, or silent for hours: done (2026-12-23). No agent knows how the radio
     is. A team that finds something out says what it will do alone until it gets orders;
     headquarters plan from the time when their orders will be heard; orders given without
     knowing what the team knows are not followed; when there is contact again, all tell
     what they did and know. Checked on 72 cases, with three rules broken on purpose. Found,
     in the case above: with messages an hour late Cholula is helped by 14:50, with silence
     until 8:00 by 14:40.
     News that may be false: done (2026-12-23), `rumour2017.edoxa` (the agents are now in
     `field.edoxa`, shared with `field2017.edoxa`). Headquarters hear a rumour and how often its source is
     right, and keep how likely it is (Bayes; two sources that contradict each other are
     weighed together). They compare the plan that relies on the road or hospital with the one that
     does without it, each in both cases, the trip in vain included. Checked on 29
     cases that the worth foreseen is the worth obtained, and that to weigh is never worse
     on average than to believe or to ignore; three rules broken on purpose are caught.
     Found, at 4:00: the hospital of Zacatepec is worth avoiding from 60% on, that of Izucar already from
     31%, the road Jojutla - Cholula only from 73%. Limits: the rumours and the reliabilities
     are invented; before any rumour, true and false are taken as equally likely, and sources as independent;
     only these two kinds of plan are compared; with several doubts the worth foreseen is an
     estimate; the teams do not hear rumours, and a trip that succeeds does not
     tell headquarters that a rumour was false.
     Breaking off an action under way: done (2026-12-23), `choose_or_break`. Checked against
     all the ways to go on, on more than 300 random problems. In `field.edoxa` a team turns back when
     headquarters tell it in time that its road has closed or its hospital is evacuated; the way
     back is as long as what it has driven, and a rescue that is left is lost. What an action
     relies on must now hold until half way, not only at the start. Checked on 16 closures and
     9 rumours, most of them during a trip, with three rules broken on purpose. Found: when the road Jojutla -
     Cholula closes at 5:25 with a team on it, the three towns are helped by 13:35 if
     headquarters are told at once, by 13:50 if the team finds it out and has a radio, by
     15:05 without radio. Limits: a team breaks off only on orders from headquarters; past half
     way it always gets through.
     The missions of 2017 in the headquarters web application: done (2026-12-23),
     `hq/static/field.html`: what closes or what is said, when, and the radio are chosen in the page.
     The missions of 2017 in clingo, to compare: done (2026-12-24),
     [planner/compare.sh](case_study/earthquake/planner/compare.sh), with a general encoding
     (`mission2017.lp`) and facts written by Edoxa from the same data (`mission_facts.edoxa`).
     In steps of 5 minutes all 14 cases (12 of `puebla2017.edoxa`, and three and four teams from
     Jojutla) have the same utility, end and number of actions, and Edoxa's judge accepts
     clingo's plans. Time, Edoxa's search and all of clingo 5.8.2 with `--opt-strategy=bb,inc`: one team
     up to 0.1 s and 0.01 to 4 s (up to 6.5 s with other seeds); two teams 1.4 and 1.7 s, about 1 to 3 s;
     four teams 28 s and 1 s. By minutes: one team up to 0.1 s, and clingo with one thread
     no proof in 60 s for 4 of 7; two teams 16 and 23 s, clingo 16 s and no proof in 60 s (34 s with
     4 threads). With its default strategy clingo has no proof in 20 s for 9 of the 12.
     So Edoxa is better with fine steps and one team, clingo with more teams, where the
     search in Edoxa grows fast: equal teams that start in the same place are not yet treated
     as interchangeable, which may be the reason (to check). Not tried: clingo-dl, made for times.
     Next:
     - two teams that work together on one rescue: how much faster is not known;
     - in `field.edoxa`: a team sent to look whether a rumour is true, and what a trip that
       succeeds says about it;
     - durations in the syntax of actions (`lasting 60`);
  4. quantities (people trapped, litres of water), which real norms need.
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
- **Mandra (UAEMéx HPC cluster, https://mandra.uaemex.mx/acerca.html)**
  (planned; to be tested once cluster access is available):
  - **What already works:** portable static Linux binaries (`make dist` with
    `STATIC_LLVM=1`), intra-node multi-core scheduling (`--workers $SLURM_CPUS_PER_TASK`),
    unboxed `int`/`real` native entries, C FFI (`--link`, `-L`, `-l`), and
    inter-node TCP/TLS typed-term messaging (`net`).
  - **To add/test on Mandra:**
    - *Done (2026-12-25):* `-march=native` (and `-mcpu=<cpu>`) option in
      `edoxac/src/main.cpp` for AVX2/AVX-512 on compute nodes;
    - thin `mpi` C FFI module (`--link mpi_ext.c -lmpi`) to use OpenMPI/MPICH
      across nodes over the Mellanox interconnect;
    - benchmark GC pause scaling at high core counts (64–128+ workers) to decide
      whether parallel marking / per-process young generations are needed;
    - sample `sbatch` job script for multi-agent simulations and parameter
      sweeps;
    - **GPU / CUDA — Option 1 (C/CUDA FFI offload, recommended first):**
      - add contiguous flat `double*`/`int64_t*` buffer accessors to
        `edoxac/runtime/edoxart.h` so `cudaMemcpy` avoids walking linked lists;
      - add a thin `cuda.edoxa` / `cuda_ext.cu` wrapper (alloc/free, host↔device
        copy, `matmul`/cuBLAS kernels), linked via `nvcc -c` +
        `edoxac --link kernel.o -lcudart` (locally testable via Accelerate/Metal);
      - optional `edoxa.toml` `[build]` hook to invoke `nvcc`.
    - **GPU / CUDA — Option 2 (direct LLVM NVPTX/AMDGPU kernel backend, later):**
      - define a restricted data-parallel kernel subset (no GC, trail,
        backtracking, `pi`, channels, or closures — only `int`/`real` + flat
        buffers);
      - lower annotated kernels to a separate LLVM `Module` targeting
        `nvptx64-nvidia-cuda` (or `amdgpu`);
      - add a CUDA Driver API launcher (`cuInit`, `cuModuleLoadData`,
        `cuMemAlloc`, `cuMemcpy*`, `cuLaunchKernel`).
- The rest of the chapter's programme, as Edoxa libraries:
  - Kripke/IHL models and forcing (□, ◇, @, nominals): done (`ihl`, model
    blocks);
  - Kelsenian norms (a precedence preorder, conflict resolution): done
    (`kelsen`, system blocks);
  - deontic O/P: the system OS done (`kelsen`), for states of affairs and for
    actions, with a course of conduct and sanctions; the order of actions, through
    norms with a deadline (below). Remaining: the agent keeps no record itself (the
    program keeps a `conduct`), and the model K looks at the next action alone; a
    sanction says what the organ must do, not to whom;
  - from Shams, De Vos, Padget & Vasconcelos (2017), *Practical reasoning with
    norms for autonomous software agents* (converted in
    `doxastic/literature/md/`):
    1. *Done (2026-12-22):* `norm n obliges|forbids who does a within N after c`
       (`instances` in `kelsen`, reference §14; `tests/deadlines_test.edoxa`).
       Permissions make no exceptions to these norms, and an instance already
       violated stands against nothing more, as in the paper.
       **Norms triggered by an action, with a deadline:** ⟨o|f, a_con, a_sub, dl, c⟩,
       "once a_con is done, do (or do not do) a_sub within dl", with an instance
       for each time a_con is done (their Definitions 5 and 11–14). The order of a
       `conduct` gives the times; e.g. `norm notice obliges tenant does warn within 2
       after give_notice`. This removes the limit "the order of actions".
    2. *Done (2026-12-22):* `norm n ... costing 5`, `desire d when f worth 18`;
       `weigh`, `plans`, `best_plans` and `choose` in `kelsen` (reference §14;
       `tests/choice_test.edoxa`, with the paper's disaster scenario: 43, their answer
       set 3). Each action takes one step, and a plan may be a loss, as in the paper;
       the BDI loop (`deliberate`) does not use it yet.
       **Breaking a norm as a choice with a cost:** a sanction (or a norm) carries a
       cost, a goal a value; the agent's `plan` weighs them (their utility, Eq. 19).
       `kelsen` still says that a breach is a breach: only the agent's decision weighs
       the cost.
    3. **Their disaster scenario as the test of the ASP idea** (see "To decide").
  - ontologies (FIPA): an ontology is a `kind`, and each agent is typed by its
    own; translating between ontologies remains (see "To decide").
- Communication between agents:
  - block syntax for multi-agent models (e.g. `a sees b by ag:act in s`);
  - what the agents know at the start (`Obs`) is still written by hand; it
    could come from their beliefs, but a belief may be false;
  - timelines that several agents share (`hybrid`): at present each agent has its own.
- *Pierson v. Post* with communicating judges (fill the model's `ieq`, or a
  conference round): only if decided, since results may differ from the
  paper's.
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

*LanguageInLaw.pdf* (pp. 85–88) requires ontologies as specified by FIPA, the
Foundation for Intelligent Physical Agents. It names "strongly translatable"
ontologies, with a French and an English ontology of fruit as the example, but
does not define a translation. At present, agents with different kinds cannot
understand each other's propositions. FIPA's messages (FIPA-ACL) are not in the
chapter lists them as a gap.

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

- which of these the project needs, on a real example. Edoxa does not need a solver
  to be correct: its search can do all of this, but it learns nothing from a
  failed branch. So measure first: write the disaster scenario of Shams et al.
  (2017, Appendix A: 7 actions, 2 goals, 2 norms) in Edoxa, and compare the plans
  and the time, as the length of plans grows, with their ASP encoding (§4.2, about
  50 lines, with proofs that it finds exactly the right plans). Only if Edoxa is
  too slow at the sizes legal examples need, a solver, as an optional module for
  the search alone; judging and explaining stay in Edoxa;
- how to connect the two: the solver as a library called through `extern`, or as
  a separate program;
- how terms go over: ASP works on finite sets of facts, without Edoxa's functions and
  bound variables;
- an answer set is a whole solution, not a proof: how an agent would explain
  a conclusion it got from the solver.

The chapter (p. 84) asks whether ASP makes a new language unnecessary. It calls ASP
monotonic; ASP is nonmonotonic, which is what suits it to rules with exceptions.

### Ideas from the D language

*Status: noted 2026-12-25; only the C and C++ bindings are done.*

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
5. **Code run by the compiler** (CTFE in D): check fixed norms and ontologies
   while compiling, so that an antinomy is an error of compilation. Probably after
   `CodegenSession` and the JIT.
6. **A report of allocations** (`-profile=gc` in D): where a program allocates.
   Simpler than a checked `@nogc`.

To avoid: many annotations (`@safe`, `pure`, `nothrow`, `@nogc`), since Edoxa
infers and lets one state only what is to be checked; a second standard library
and a hard break between versions, as D1 and D2 had, so a policy of compatibility
is due while the version is 0.1; code made from strings, where Edoxa has λ-terms.

### Explanations: the proof of a goal as a term

*Status: step 1 is done (2026-12-26): `edoxac/src/check/explain.cpp`,
`edoxac/lib/proofs.edoxa`, reference §14.7. Steps 2 to 5 are a design.*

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
    | assumed call                   -- a clause added by => (step 3)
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
| a call of a closure (`map P L`) | `given` at first |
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
   library (`--explain-main=all`): their output does not change. `kind proof`, `explain` and `print_proof`, for clauses with calls, `,`, `;`,
   if-then-else, `not` and `once`; everything else is `given`. Test: for every
   program in `tests/` that this covers, `explain G _` has the same solutions as `G`,
   in the same order.
2. **Reasons in words.** A clause may carry a text, which `print_proof` shows in place
   of the call. For the law this is the point: the article, not the predicate.

   ```prolog
   liable X :- damaged X T, not (excused X T)
       because "Art. 1910: %s damaged %s without an excuse" [X, T].
   ```
3. `=>`, closures written at the call, and library modules that opt in
   (`kelsen` and `agents` first). Compare the result with what `atkinson` and
   `kelsen` explain by hand, and with the opinions of
   `case_study/pierson/pierson_post.edoxa`.
4. **Why not.** `explain_not G R`: for each clause of `G`, the first goal of its body
   that failed, and why, down to a given depth. Harder than a proof: a goal that
   fails has no single reason, and the search may not end.
5. An agent that answers *why?*: a proof in a message, cut at what the receiver
   knows already.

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
- The keyword `because` must stay an ordinary name elsewhere, as `mode` does.
- `absent` in an open world: an agent that does not know that X is excused has not
  shown that X is not. The words of `print_proof` must not claim more.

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

## Testing
- *Pierson v. Post* (Atkinson & Bench-Capon 2005), with judges as agent blocks in the multi-agent model of Vidal-López et al. (2023), documented in [case_study/pierson/__pierson_post_case.md](case_study/pierson/__pierson_post_case.md) with sources in `case_study/pierson/`.
- Cross-checked against the Atkinson & Bench-Capon papers.

