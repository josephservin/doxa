---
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

# Doxa — Project Handoff

*Last updated: 2026-12-24*

---

## 0. Where to Continue (2026-12-24)

- **State**: branch `language-completeness`, pushed to GitHub, not merged into `main`. The compiler and the library have not changed since `8031f5c`. All suites pass (§1).
- **Last done**: the missions of 2017 planned by clingo too, to compare; a PhD project description; the roadmap in [PLAN.md](PLAN.md) corrected (§2.M, §2.N).
- **Not committed, for the user to decide**: `__doxa_fundamentals.md` and its PDF (a new comparison of Doxa with Jason and JaCaMo), `assets/` (holds the PDF of Gasparini et al.), `case_study/earthquake/README.md`.
- **Suggested next step**: in `schedules`, treat teams with the same actions in the same place as interchangeable. Four equal teams take Doxa 28 s and clingo 1 s; that this is the reason is a guess, to be tested first.
- **Waiting for the user**: the blanks of the PhD proposal (supervisor, university, start, funding, contact, deadline).
- **Designed but not built**: sending a team to check a rumour. The proposal leaves it to the PhD student as a research question.
- **Before starting**: the folder is synchronized by a file service that once put old versions back. Run `git status` and look for files with "conflicted" in their name. The files may also change while one works: look at `git diff --cached` before each commit.

---

## 1. Project Overview & Verified Build Status

**Doxa** (`doxac`) is a statically typed higher-order logic and multi-agent programming language compiled to native ARM64 machine code via LLVM ($\ge 21$, currently linked with LLVM 23.1.5), unifying three formal traditions:

1. **$\lambda$Prolog** (Miller & Nadathur, *Programming with Higher-Order Logic*): kinds, types, functions (`func`), hereditary Harrop clauses (`:-`), higher-order $\lambda$-abstractions (`X\ ...`), generic universal quantification (`pi`), existential quantification (`sigma`), and hypothetical assumptions (`=>`).
2. **The $\pi$-calculus** (Milner; Miller & Nadathur ch. 11): processes as goals (`o`), typed mobile channels (`channel A`), restriction (`nu`), synchronous rendezvous (`!`, `?`), parallel composition (`|`), guarded choice (`+`), `spawn`, and `bang` / `replicate`.
3. **Practical, Modal & Legal Reasoning** (*Towards a Formal Language in Law* [`TFLL`], Vidal-López et al., 2023; Braüner & de Paiva, 2006; Atkinson & Bench-Capon, 2005–2007; Bratman, 1987; Cohen & Levesque, 1990): declarative `agent`, `template`, `system`, and `model` blocks lowered by `doxac` and backed by pure-Doxa libraries in `doxac/lib/`.

### Current Verification Status (All Green)
- **Compiler & Standard Library (`doxac/`)**: `sh doxac/tests/run.sh` $\to$ **`211 passed, 0 failed`** (2026-12-24): programs, some also with `-g` and `-O0`, the tracer, negative diagnostics, and repeated runs under collector stress, preemption and parallel workers.
- **Atkinson Case Studies (`atkinson/`)**: `make -C atkinson test` $\to$ **`4 passed, 0 failed`** (`diet`, `pierson`, `trains`, `objections`).
- ***Pierson v. Post* Case Study (`case_study/`)**: `sh case_study/pierson/run.sh` $\to$ **`3 passed, 0 failed`** (`pierson_post` output diff, `paper` — no `DIFFERS` among the 69 comparisons, `atkinson` — final rulings agree with `atkinson/pierson.doxa`).
- **Earthquake Case Study (`case_study/earthquake/`)**: `sh case_study/earthquake/run.sh` $\to$ **`12 passed, 0 failed`**; its web application: `go test ./...` in `hq/` $\to$ ok. Doxa against clingo: `planner/compare.sh` $\to$ 14 of 14 cases equal.
- **Proofs (`proofs/`)**: `sh proofs/check.sh` $\to$ **`28 proved, 0 failed`** (Lean 4.37.0, standard axioms only).
- **Documents**: the technical report, language reference, manual, grammars, `ANALYSIS.md` and the case document all build to PDF with zero warnings (commands in §5).
- **Findings Notebook (`__doxa_fundamentals.md` $\to$ `__doxa_fundamentals.pdf`)**: Builds cleanly with zero errors via Pandoc + Citeproc + `findings_links.lua` + XeLaTeX against [refs.bib](refs.bib).
- **All at once** (last full run, 2026-12-16; on 2026-12-24 the suites were run one by one, and of the PDFs only this one was rebuilt): `sh update_all.sh` $\to$ **`11 ok, 0 failed, 3 already current`** in about 1 min: the doxac build, the 3 suites, the proofs, `conference.doxa`, and the **8 PDFs** (technical report 19 pp., case document 23, reference 20, manual 48, `doxagrammar` 20, `ANALYSIS` 5, `HANDOFF` 9, `__doxa_fundamentals` 19).

---

## 2. What Was Completed in Recent Sessions (2026-12-13, 2026-12-15)

### A. Internal Multi-Agent Semantic Coupling & Communicative Refinement in IHL
Resolved the architectural gap where operational multi-agent communication existed in Doxa's $\pi$-calculus layer (`serve_agent` / `agent_loop` in [doxac/lib/agents.doxa](doxac/lib/agents.doxa)), while baseline `kelsen_model` in [doxac/lib/kelsen.doxa](doxac/lib/kelsen.doxa) isolated each agent in disjoint 1-step islands (`"ag:now" -> "ag:act"`), dropping `(Agent, Action)` labels and leaving epistemic structure empty.

1. **Extended [doxac/lib/ihl.doxa](doxac/lib/ihl.doxa) (100% backward-compatible with `kstate` and `model` blocks)**:
   - Added labeled transitions `kind iedge ::= iedge string string string string` (`iedge(FromWorld, Agent, Action, ToWorld)`).
   - Added agent-indexed epistemic equivalences `kind ieq ::= ieq string string string` (`ieq(Agent, World1, World2)`).
   - Added coupled state constructor `mkstate(S, Worlds, Same, Edges, EpEqs, Val)` to `kind kstate`.
   - Added six multi-agent modal & epistemic operators to `kind ihf`:
     - `ibox_ag(Ag, F)` ($\Box_g \varphi$) and `idia_ag(Ag, F)` ($\Diamond_g \varphi$)
     - `ibox_act(Ag, Act, F)` ($[g : a]\varphi$) and `idia_act(Ag, Act, F)` ($\langle g : a\rangle\varphi$)
     - `iknow(Ag, F)` ($\mathbf{K}_g \varphi$: intuitionistic knowledge across $\approx_{t, g}$ for all $t \ge s$) and `iep_dia(Ag, F)` ($\hat{\mathbf{K}}_g \varphi$: epistemic possibility at $s$)
     - Unlabeled `ibox`/`idia` automatically quantify over the global coalition union $\prec_s = \bigcup_{g, a} \prec_{s, g, a}$.
   - Added `comm_step(NextState, Sender, Receiver, Prop)` and `comm_ihl_model(InitS, Worlds, Edges, Val, InitObs, Steps, Noms, M)` modeling inter-agent communication as contravariant epistemic refinement along $(S, \le)$.
   - Extended `ihl_problems` to mechanically verify both **covariant labeled-transition monotonicity** ($s \le t \implies {\xrightarrow{g:a}_s} \subseteq {\xrightarrow{g:a}_t}$) and **contravariant epistemic refinement** ($s \le t \land d, e \in W_s \land d \not\sim_t e \implies (d \approx_{t, g} e \implies d \approx_{s, g} e)$).

2. **Extended [doxac/lib/kelsen.doxa](doxac/lib/kelsen.doxa) (100% backward-compatible with `kelsen_model`)**:
   - Added `allows_in` and `allowed_in` (evaluating norm applicability and prohibitions against the **current joint world's belief state `W`** rather than an agent's frozen initial beliefs).
   - Added `joint_kelsen_model(O, Ks, SharedW0, F, Horizon, M)` unrolling multi-agent actions up to depth `Horizon` over a **single shared world domain $D$** starting from `"now"` (`SharedW0`), so one agent's action causally updates the shared beliefs seen by all other agents and dynamically activates or defeats Kelsenian norms at subsequent steps.

3. **Added Verification Suite [doxac/tests/multiagent_ihl_test.doxa](doxac/tests/multiagent_ihl_test.doxa)** (expected output in [doxac/tests/expected/multiagent_ihl_test.out](doxac/tests/expected/multiagent_ihl_test.out)):
   - Joint 2-step *Pierson v. Post* model (`{post, pierson, court}`): `0` `ihl_problems`, strategic interference (`<pierson:interfere> [post] not possession` = `yes`), two-agent causal-deontic composition (`<pierson:interfere> <court:find_for_defendant> not_ownership` = `yes`, `<pierson:interfere> <court:find_for_plaintiff> ownership` = `no`, `<post:capture> <court:find_for_plaintiff> ownership` = `yes`), normative protection at `no_interference`, and two-step `dia (dia decided)` = `yes`.
   - Communicative refinement (`pre_trial <= testimony`): `0` `ihl_problems`, `K_court malice` transitions from `no` to `yes` after `comm_step("testimony", "post", "court", "malice")`, `E_court not_malice` drops from `yes` to `no`, `persistent(MC, iknow("court", iprop("malice")))` = `yes`, and `bad_epistemic` catches forgotten distinctions.

4. **Documented Full Theory & Proof in [__doxa_fundamentals.md](__doxa_fundamentals.md) (Section F5)**:
   - Recorded the full two-layer ($\pi$-calculus vs. IHL) analysis, critique of baseline 1-agent islands, formal Definition, checked Covariant–Contravariant Duality Theorem, and *Pierson v. Post* verification results, and rebuilt [__doxa_fundamentals.pdf](__doxa_fundamentals.pdf).

### B. Compiler Path Refresh & Scope Cleanup
- Relinked `doxac/build/doxac` so `DOXAC_LIB_DIR` and `DOXAC_RUNTIME_LIB` point to the active workspace path (`/Users/schneider/nahmaschine/οντολογια/doxalang/doxac/...`).
- Removed out-of-scope presheaf-automata library/test files and bibliography entries, keeping `doxac/lib/`, [refs.bib](refs.bib), and [__doxa_fundamentals.md](__doxa_fundamentals.md) aligned with [ANALYSIS.md](ANALYSIS.md).

### C. *Pierson v. Post* Case Study (`examples/` renamed to `case_study/`)
[case_study/pierson/pierson_post.doxa](case_study/pierson/pierson_post.doxa) follows Atkinson & Bench-Capon 2005 and the multi-agent model of `LanguageInLaw.pdf` (the Vidal 2024/Mercury paper is deliberately not used). Four agents (L, T, B, A) argue at three levels; the program reproduces all 12 decisions of the paper.
- **Judges hear each other's arguments**: `decide L Heard Reply`; the rules `entertains`, `rejects` and `dismissed` decide what a judge does with an argument it heard, and a decision may rest only on a value in the judge's own ordering (`R < 99`). Hearing shares *arguments*, never beliefs.
- **Resolution after deliberation**: `show_final` / `resolution` print each judge's knowledge and the 2–2 tally.
- **Court record** (`court_record`): the historical judgment (3 Cai. R. 175, 1805; Tompkins for the court, Livingston dissenting) is hard-coded and compared against the computed rulings (`ok` / `DIFFERS`).
- **Resolution in words** (`opinions`, lines 637–715): an opinion for each of the four judges, built only from strings written in the program (phrase tables `decision_words`, `value_words`, `level_question`, `role_words`, argument texts, templates), followed by a note saying so.
- Output: 258 lines, 69 comparisons, all `ok` ([case_study/pierson/expected/pierson_post.out](case_study/pierson/expected/pierson_post.out)); `run.sh` reads verdicts only from Level 3.

### D. Communication Between Judges — Exploratory (program unchanged)
- In the IHL model of the hearing (`hearing_model`) every state is `mkstate N Worlds nil Edges nil Val`: `ieq` is empty and each judge has only its own `iedge` path (`N@facts` $\to$ `N@levelL`), so **judges do not communicate inside the model**; no judge ever enters another's world. `@` (`iat`) is the observer's operator, not an agent's access.
- Communication in `comm_ihl_model` works on $\approx$: each agent observes some propositions; $d \approx_g e$ iff $d, e$ agree on them; `comm_step` refines the receiver's $\approx$, so knowledge only grows; only a proposition passes. Since 2026-12-17 the sender is checked: the receiver learns that the world is one where the sender knows the proposition, `comm_ihl_model` fails when there is none, and `comm_problems` explains. The library `conversation` derives the steps from the messages agents received (the receiver notes a claim before its handler runs, so the record respects causality).
- [case_study/pierson/conference.doxa](case_study/pierson/conference.doxa) is a proof of concept: name passing of Livingston's inbox to Trollope, a persuasion rule (`set_belief`, `drop`, `commit_to` — a wrapper because `intend` is a keyword inside agent blocks), and the same exchange as an IHL model (`K_livingston malice`: no $\to$ yes, 0 problems). Conclusion: current Doxa can model communication between judges and changes of beliefs/intentions; it is **not** implemented in `pierson_post.doxa` by the user's decision.

### E. Documentation
- Written in full: [doxac/docs/reference.md](doxac/docs/reference.md) (language reference) and [docs/Doxa-Technical-Report.md](docs/Doxa-Technical-Report.md) (technical report: formalism, compiler, runtime, libraries, case studies, verification, limitations). PLAN.md rows marked done.
- [case_study/pierson/__pierson_post_case.md](case_study/pierson/__pierson_post_case.md) (`PPC`): §8 the program step by step from its actual output; §9 communication between judges (9.1 real courts, 9.2 comparison, 9.3 what Doxa can do, 9.4 how a judge reaches other worlds in the IHL model).
- Technical report §3.5 / §8.2 / new §8.3 / §10 and manual [dokumentation/doxalang.md](dokumentation/doxalang.md) (§11 subsection "Agents and communication", Examples 4 and 5) updated with the court record, the resolution in words and the IHL communication explanation.
- Language reference [doxac/docs/reference.md](doxac/docs/reference.md): new §14.1 "Multi-agent IHL models and communication" — the constructors `iedge`, `ieq`, `mkstate`, `comm_step`; the semantics of `ibox_act`/`idia_act`/`ibox_ag`/`idia_ag`/`iknow`/`iep_dia`; how `comm_ihl_model` builds states from observed propositions; `comm_problems` and the module `conversation`; notes (propositions only, the sender is the one the message names, `intend` keyword in agent blocks); the `conference.doxa` example.
- Grammar [doxagrammar.md](doxagrammar.md) (formerly two files, `kgrammar.md` and `KLANGUAGEGRAMMAR.md`, merged into one): new §7.3 "Multi-Agent IHL Models and Communication" — abstract syntax of `kstate`/`mkstate`, `iedge`, `ieq`, the agent formulas and `comm_step`; their semantics; `comm_ihl_model`; restrictions; the `conference.doxa` example. The `ihl` library entry in §9 points to it.
- Made LaTeX-compatible (YAML header, STIX fonts, `fvextra` line breaking, math outside code, backslash-before-pipe fix) and built to PDF: the technical report, reference, manual, `doxagrammar.md`, `ANALYSIS.md`, the case document, and later `HANDOFF.md` itself (`HANDOFF.pdf`; its title stays the first heading, not in the YAML header).
- Fixed in `HANDOFF.md`: three lines where earlier edits had turned `$\to$` into a tab and `$\approx$` into a bell character (Python string escapes); the other edited documents were checked and are clean. When inserting LaTeX with Python, use raw strings (`r"""..."""`).
- Constraint kept: the Mercury mentions in the language documents (`doxagrammar.md`, `doxac/tests/standard.doxa`, `doxalang.md`) stay.

### F. One Script to Update Everything: [update_all.sh](update_all.sh)
- Steps: (1) `make -C doxac all`; (2) `doxac/tests/run.sh`, `make -C atkinson test`, `case_study/pierson/run.sh` (each must report `0 failed`), and `conference.doxa` (must compile, run, report `IHL model: 0 problems` and `K_livingston malice = yes` at `message 1`); (3) the 9 PDFs (including `HANDOFF.pdf`), each with its own pandoc options, built inside its folder.
- A PDF is rebuilt only when its `.md` is newer, unless `--force`. Options: `--docs` (PDFs only), `--tests` (build and tests only), `--help`.
- A summary line (ok / failed / already current); exit status 1 on any failure; one log per step in `build_logs/`.
- Never touches expected outputs (accept a new Pierson output deliberately with `sh case_study/pierson/run.sh --update`), or any `.doxa`/`.md` source.

### G. Reference Literature Conversion (`langsyntax/*.pdf` $\to$ `.md`)
- Converted all **8 PDFs** (711 total pages) in `langsyntax/` to standalone Markdown with full LaTeX math compatibility (`$...$` inline and `$$...$$` display delimiters) using MinerU 4.4.0 (`mineru-kit parse -f markdown --tier standard`):
  - `Atkinson and Bench-Capon - 2005 - Legal Case-based Reasoning as Practical Reasoning.md` (39 pp.)
  - `Atkinson et al. - Attacks on a Presumptive Argument Scheme in Multi-Agent Systems pre-conditions in terms of beliefs.md` (11 pp.)
  - `Atkinson-2007-Practical reasoning as presumptive argumentation using action based alternating transition systems_2.md` (20 pp.)
  - `Braüner - 2011 - Hybrid Logic and its Proof-Theory.md` (246 pp.)
  - `Braüner and De Paiva - 2006 - Intuitionistic hybrid logic.md` (25 pp.)
  - `LanguageInLaw.md` (16 pp.)
  - `Meyer-2012-BDI Logics.md` (32 pp.)
  - `programming_with_higher-order_logic.md` (322 pp.)
- Normalized 6 MinerU `\$` delimiter-escape glitches across 4 files; verified all 8 `.md` files have balanced `$`/`$$` delimiters (`0` odd, `0` `\$`) and pass `pandoc -f markdown -t latex` with exit code `0`.

---

### H. Atkinson and Objections as Libraries (2026-12-15)
- [doxac/lib/atkinson.doxa](doxac/lib/atkinson.doxa) is a copy of [atkinson/atkinson.doxa](atkinson/atkinson.doxa): any Doxa program can now write `accumulate atkinson.` without the file being in its own folder. [doxac/lib/objections.doxa](doxac/lib/objections.doxa) is a copy of [atkinson/objections.doxa](atkinson/objections.doxa) whose `main` is renamed `objections_report` (a library must not define `main`); it accumulates `atkinson` and brings the example agents `ann`, `bob`, `carol`.
- The originals stay in `atkinson/` and still build there (`atkinson/Makefile` uses the local `atkinson.doxa`). **The two copies can drift apart**: after changing one, update the other (or make the `atkinson/` programs use the library copy).
- New test [doxac/tests/atkinson_test.doxa](doxac/tests/atkinson_test.doxa) accumulates `objections` and calls `objections_report`; its output equals `atkinson/expected/objections.out`.
- Tried and reverted at the user's request: moving `pierson.doxa`/`objections.doxa` into `doxac/examples` and `doxac/tests`, and moving `atkinson.doxa` into `doxac/lib`.
- Doxa's real-number type is called `real` (λProlog's name, an IEEE double); there is no `float` alias (the runtime primitives are named `doxa_float_*`).

---

### I. Language Completeness (2026-12-16)
The five gaps found when comparing Doxa with other languages were closed.
- **Input and files** ([doxac/lib/builtin.doxa](doxac/lib/builtin.doxa)): `read_line`, `read_file`, `write_file`, `append_file`, `file_exists`, `io_error`, `program_args`, `getenv`, `halt`, `split`, `lines_of`, `trim`, `substring`, `string_index`.
- **Higher-order pattern unification** ([doxac/runtime/term.cpp](doxac/runtime/term.cpp)): `T_LAM` (abstractions found by unification), `T_APP` (an unbound function applied), stamps on variables and `pi` constants for scope, raising and pruning. Equations outside the fragment are delayed (`delay`, `resumeDelayed`) and an error where they are still open and matter; the compiler emits `doxa_settled` and `doxa_needed` only if the program applies unbound functions. [doxac/examples/miller_patterns.doxa](doxac/examples/miller_patterns.doxa) states Miller & Nadathur ch. 11 as in the book, with the same output as `miller.doxa`.
- **Garbage collection** ([doxac/runtime/heap.cpp](doxac/runtime/heap.cpp)): conservative, non-moving mark-sweep; weak trail. Runtime code must keep term pointers on the C stack or in `doxaVec`, never in `malloc`ed memory.
- **Last calls**: procedures with at most one solution return their last call (`doxa_tail`) to a loop (`doxa_run`). Loops that leave choice points still use stack: write `once`.
- **Scheduling** ([doxac/runtime/sched.cpp](doxac/runtime/sched.cpp)): one process at a time, FIFO, preempted after 1,000,000 steps (`--quantum N`, 0: never; still deterministic); `--workers N` runs them in parallel. `doxa_polling` is on only while another process can run.
- **Lazy substitution** ([doxac/runtime/term.cpp](doxac/runtime/term.cpp), "Abstractions as data"): `subst` copies `CopyDepth` levels and leaves `T_APP` cells of arity 0 (met once: -1) with a term and an `Env`. `deref` evaluates them, so code that derefs before it looks at a tag never sees one.
- **Remembered scopes** ([doxac/runtime/term.cpp](doxac/runtime/term.cpp), `levelOf`, `Solver::keep`): compound cells keep the newest stamp in them, in `i`. Values that depend on bindings are pushed on the trail, so a trail entry may be a structure, not only a variable.
- **Assumed clauses** ([doxac/runtime/sched.cpp](doxac/runtime/sched.cpp), "Assumptions"): the clauses of `=>` are indexed by one argument (`PredDecl::IndexArg`, chosen in codegen) in a persistent hash trie, and skipped by the keys of the others. `keyOf` must give equal keys, or 0, to all terms that unify.
- **Encrypted connections** ([doxac/runtime/tls.cpp](doxac/runtime/tls.cpp)): OpenSSL, loaded with `dlopen` at the first use; certificates and host names are always checked.
- **Benchmarks** ([benchmarks/](benchmarks/)): `benchmarks/run.sh` times Doxa, Mercury, SICStus, SWI-Prolog and ELPI. SICStus has not been measured: it needs a licence.
- **Proofs** ([proofs/](proofs/)): CPS scheme against SLD resolution, last calls, implication (`=>`) with the context in a variable of the process, trail, scheduler against the $\pi$-calculus, cancellation, the scope of `pi` constants, pattern solutions. They concern hand-written models, not the C++ code.
- **Bugs fixed on the way**: an abstraction whose body is a single outer variable did not capture it; a spawned process could see its parent undo bindings; bindings made in a branch of `|` were not undone when the parent backtracked; `%s` in `printf` was cut at 511 bytes.
- **Behaviour change**: `pi` now enforces scope, so `sigma Y\ pi x\ (x = Y)` fails. No existing program or expected output changed.

### J. Processes, Network and Data Libraries (2026-12-16)
- **Libraries**: `processes` (handles, outcomes, `within`, `supervise`, buffered channels), `net` (TCP, typed terms), `maps`, `arrays`, `json`, `dates`; the guard `after N`. Processes are now coroutines on worker threads ([doxac/runtime/context.cpp](doxac/runtime/context.cpp)), not threads.
- **Bugs fixed**: (1) a process that failed before its parent reached `await` was reported as unwatched, with exit status 1; (2) `receive_term` / `decode_term` could reject valid numbers under preemption, because `errno` was read after an allocation; (3) a false `deadlock` when a process was cancelled as it began to wait. Tests: `watch_late`, `cancel_race`, `errors/unwatched`, and `network --quantum 20`.
- **Slow test**: `data` took minutes with `--gc-stress`. Its large loops are now in `data_large`, which runs without it.
- **Known gaps at that time**, closed since: `--profile` did nothing, and `doxac` had no `-g`.
- **Documentation**: reference §8, §13.3, §14.2–14.4; manual chapters 12–14; technical report §6.3–6.5; grammar §5, §8.2, §9.

### K. Debugger, and a Hang of the Network Library (2026-12-16)
- **Debugger**: `doxac -g` ([doxac/src/codegen/codegen.cpp](doxac/src/codegen/codegen.cpp), `DebugInfo`) and [doxac/debug/doxa_lldb.py](doxac/debug/doxa_lldb.py); start with `doxac/debug/doxa-lldb prog`. Test: `make -C doxac test-debugger`. Reference §13.6, manual chapter 15, report §5.6. The layout of `doxaTerm` is checked by a `static_assert` in `runtime/rt.h`; after changing `Proc` or `Offer`, run the test.
- **Tracer**: `prog --trace`, for programs compiled with `-g` ([doxac/runtime/tools.cpp](doxac/runtime/tools.cpp); in `codegen.cpp`, `traceInfo` and `traceOr`). Reference §13.7, report §5.6.
- **Installation**: `doxac` finds its runtime and library from its own path (`findToolchain` in [doxac/src/main.cpp](doxac/src/main.cpp)), so `make install` gives a toolchain that can be moved; it needs the same LLVM. Test: `make -C doxac test-install`.
- **VS Code extension 0.3.0**: the grammar is made by [vscode-doxa/tools/make-grammar.js](vscode-doxa/tools/make-grammar.js); run it after adding names to `doxac/lib`. Test: `npm test` in `vscode-doxa/`.
- **Linux**: on arm64, all suites pass in the OrbStack machine `doxa-test` (Ubuntu 24.04, LLVM 23 of apt.llvm.org), which is kept for tests. On x86-64, tested on `mandra` (Rocky Linux 9.6, Xeon, LLVM 23.1.7 and LLDB 22 of conda-forge; see [doxac/README.md](doxac/README.md)). All suites pass, and 12,190 random runs with up to 32 workers were right. **Bug fixed**: `newContext` in [doxac/runtime/context.cpp](doxac/runtime/context.cpp) started processes with a misaligned stack on x86-64, so nearly every program crashed. Also fixed there: `doxa processes`, and `b path/3` in newer versions of LLDB.
- **Parallel collector**: the workers that a collection stops now help with it: `shareWork` and `waitForCollection` in [doxac/runtime/sched.cpp](doxac/runtime/sched.cpp), `Marker`, `donate` and `heapMark` in [doxac/runtime/heap.cpp](doxac/runtime/heap.cpp). Work is shared for the marking and for pruning the trails. With 32 workers on `mandra`, three test programs take 2.2, 9.6 and 4.9 times less. A program uses more memory with 8 workers or more, as the threshold is higher (`heapInit`). Times and checks: report §6.2. `--gc-stress` with `--workers` always shares the work, so the tests cover it.
- **Machine numbers**: `int` and `real` values stay in registers within a clause, and procedures with at most one solution get native entries (`$n`, `$b`); see "Numbers" at the top of [doxac/src/codegen/codegen.cpp](doxac/src/codegen/codegen.cpp), and report §5.5. Fibonacci of 40 takes 0.38 s instead of 24. Switched off by `-g`. The fields of `doxaTerm` that the generated code reads are checked by the `static_assert` in `runtime/rt.h`. A goal that binds variables must be counted (`Binds`), or its bindings are not undone. Native entries allocate nothing, so they call `doxa_poll`. Test: `tests/numbers.doxa`.
- **Test script**: `make -C doxac test` failed on a fresh checkout, because `tests/run.sh` is stored without the permission to execute. The Makefile now runs it with `sh`.
- **Bug fixed**: closing a socket could hang the whole program for ever on macOS, in state `U`, where even `kill -9` does not end it. `close()` waited for the poller thread, which was in `poll()` on the same socket. `closeFd` in [doxac/runtime/sched.cpp](doxac/runtime/sched.cpp) now makes the poller let go of it first. The test `close_race` exercises this, but did not provoke the hang on the old runtime; a C++ program without Doxa did.

### L. Speed, Debugger and Distribution (2026-12-17 to 2026-12-23)
Details: [PLAN.md](PLAN.md), report §6.6, reference §13.
- **Runtime**: a young generation in the collector, allocation inline, compact cells, strings that know their length and share their bytes, destination passing. The speed track is closed; reopen it only if a real program needs it.
- **Libraries**: CSV (`csv_table`), an HTTP/1.1 client; norms with deadlines, costs of a breach, sanctions and courses of conduct (`kelsen`).
- **Tools**: a debugger built into the runtime (`--debug`), a working profiler (`--profile`, with `-g`), mode declarations and `--dump`. The user does not want Python for the debugger; elsewhere it is fine.
- **Distribution**: `make dist` (LLVM inside the package), `Formula/doxa.rb`. Remaining: a tagged release, and Linux tests on every commit.

### M. The Earthquake of 19 September 2017 (2026-12-23 and 2026-12-24)
In [case_study/earthquake/](case_study/earthquake/); every step, its checks and its limits are in [PLAN.md](PLAN.md), "Later".
- **Data**: three towns, hospitals, roads and damage of 2017, with sources in [data/README.md](case_study/earthquake/data/README.md). Durations, costs, closures and rumours are assumed or invented.
- **Planner** (`schedules`): A* over time; several teams, worth that falls with time, planning again in the middle, breaking off an action under way. Checked against all possible plans on random problems.
- **Agents** (`field.doxa`, `field2017.doxa`, `rumour2017.doxa`): headquarters and teams that know only what they saw or were told; a radio that is late or silent; news that may be false, weighed by the reliability of the source.
- **Web application**: `hq/static/field.html`.
- **clingo** ([planner/compare.sh](case_study/earthquake/planner/compare.sh)): equal results in 14 of 14 cases in steps of 5 minutes. Doxa is faster with one team and with steps of 1 minute, clingo with more teams. clingo needs `--opt-strategy=bb,inc`: with its default strategy, 9 of 12 missions had no proof in 20 s. Not tried: clingo-dl (not installed).

### N. PhD Project (2026-12-24)
- [case_study/phd_project/proposal.md](case_study/phd_project/proposal.md), for candidates; the user would be the supervisor. The same text is in a private Claude Doc; the two are not linked, so change both.
- Question: how should a team bound by duties act when its information is late, missing or possibly false, and when is it worth finding out? Five research questions, a plan of three years.
- The claim that nobody treats all the parts together rests on a first search, not on a full review. Closest work: Gasparini et al. (2018). Two objections to expect: penalties that add up, and general models that can already express this.

---

## 3. Standard Library Architecture (`doxac/lib/`)

| Module | Formal Role & Key Types / Predicates |
|---|---|
| [doxac/lib/builtin.doxa](doxac/lib/builtin.doxa) | Core sorts (`int`, `real`, `string`, `char`, `list`, `pair`, `channel`), arithmetic, string/printf I/O, `solutions`/`findall`/`sort`, and $\pi$-calculus primitives (`new_channel`, `spawn`, `stop`, `replicate`). |
| [doxac/lib/lists.doxa](doxac/lib/lists.doxa) | Higher-order and relational list utilities (`member`, `memb`, `append`, `nth`, `map`, `filter`, `foldl`, `all`, `some`, `remove_dups`). |
| [doxac/lib/processes.doxa](doxac/lib/processes.doxa) | Process handles and outcomes (`start`, `await`, `watch`, `cancel`), time limits (`within`), `supervise`, buffered and closed channels. |
| [doxac/lib/net.doxa](doxac/lib/net.doxa) | TCP connections, lines and typed terms between programs (`send_term`, `receive_term`, `serve_socket`). |
| [doxac/lib/maps.doxa](doxac/lib/maps.doxa), [doxac/lib/arrays.doxa](doxac/lib/arrays.doxa), [doxac/lib/json.doxa](doxac/lib/json.doxa), [doxac/lib/dates.doxa](doxac/lib/dates.doxa) | Persistent maps and arrays; JSON texts as terms; the clock and the calendar. |
| [doxac/lib/agents.doxa](doxac/lib/agents.doxa) | Atkinson value-based BDI agents (`agent P`, `belief`, `action`, `desire`, `formula`, `vlink`, `intention`), graded satisfaction (`sat_s`, `sat_a`, `true_in`), planning & execution (`options`, `deliberate`, `execute`, `pursue`), and $\pi$-calculus inbox servers (`serve_agent`). |
| [doxac/lib/atkinson.doxa](doxac/lib/atkinson.doxa), [doxac/lib/objections.doxa](doxac/lib/objections.doxa) | Practical reasoning as presumptive argumentation: AS1/AS2, the 30 objections, value-based frameworks, AATS, critical questions (`atkinson`); a worked example of four objections as a library (`objections`). Copies of the files in `atkinson/`. |
| [doxac/lib/karo.doxa](doxac/lib/karo.doxa) | Dynamic mental-state logic ($\langle\alpha\rangle, [\alpha], B, K, D, \mathrm{Can}, \mathrm{Com}$) and mental transitions `karo_step` (`do`, `revise`, `commit`, `uncommit`). |
| [doxac/lib/bratman.doxa](doxac/lib/bratman.doxa) | Bratman's intention theory (`mind P`), partial-plan refinement trees, consistency, filter of admissibility, inertia, and 3 reconsideration/drop rules. |
| [doxac/lib/cl.doxa](doxac/lib/cl.doxa) | Cohen–Levesque linear-time temporal/intentional evaluation (`clsat`) over finite runs (`Happ`, weak until `U`, `AGoal`, `PGoal`, `Intend`). |
| [doxac/lib/hybrid.doxa](doxac/lib/hybrid.doxa) | Named temporal timelines of agent mental states (`moment P`, `history P`), hybrid temporal operators (`here`, `nom`, `sat` / `@t`, `future`, `past`, `henceforth`, `sofar`), `bel_at` ($\mathrm{Bel}_g^t\varphi$), and `run_timeline`. |
| [doxac/lib/ihl.doxa](doxac/lib/ihl.doxa) | Finite birelational Intuitionistic Hybrid Logic model checker (`kstate` & coupled multi-agent `mkstate`, `isat`, `forces`, `ihl_valid`, `persistent`, `comm_ihl_model`, and 9-condition validator `ihl_problems`). |
| [doxac/lib/schedules.doxa](doxac/lib/schedules.doxa) | Plans whose actions take time, for one team or several, with norms with deadlines and desires that fade (`choose_schedule`, `choose_teams`, `choose_again`, `choose_or_break`, `weigh_teams`). |
| [doxac/lib/csv.doxa](doxac/lib/csv.doxa), [doxac/lib/http.doxa](doxac/lib/http.doxa) | CSV files; an HTTP/1.1 client. |
| [doxac/lib/kelsen.doxa](doxac/lib/kelsen.doxa) | Kelsenian legal orders (`lorder P`, `norm`, `basic`, `precedes`, `connections`, `validity_chain`), OS1 deontic operators (`is_obliged`, `is_permitted`, `is_forbidden`, `antinomy`, `lawful_actions`), single-agent-island `kelsen_model`, and coupled multi-agent `joint_kelsen_model`. |

---

## 4. Repository Map

| Path | Contents |
|---|---|
| [PLAN.md](PLAN.md) | High-level Doxa compiler status and roadmap |
| [ANALYSIS.md](ANALYSIS.md) | Element-by-element audit of *Towards a Formal Language in Law* (`LanguageInLaw.pdf`) |
| [doxagrammar.md](doxagrammar.md) | The Doxa grammar and formal specification, with a worked example (including `agent`, `system`, `model`, and `@a(F)`) $\to$ `.pdf` |
| [__doxa_fundamentals.md](__doxa_fundamentals.md) | Formal findings notebook $\to$ [__doxa_fundamentals.pdf](__doxa_fundamentals.pdf) ([refs.bib](refs.bib), [findings_links.lua](findings_links.lua)) |
| [update_all.sh](update_all.sh) | Builds doxac, runs every test suite, rebuilds stale PDFs (logs in `build_logs/`) |
| [HANDOFF.md](HANDOFF.md) | This file $\to$ [HANDOFF.pdf](HANDOFF.pdf) |
| `doxac/src/` & `doxac/runtime/` | C++17 + LLVM Doxa compiler (`doxac/build/doxac`) and runtime archive (`doxac/build/libdoxart.a`) |
| `doxac/examples/` & `doxac/tests/` | Reference programs (`bdi`, `clauses`, `fibonacci`, `miller`, `miller_patterns`) and the automated tests |
| `atkinson/` | Atkinson practical-reasoning & argumentation suite (`atkinson.doxa`, `pierson.doxa`, `trains.doxa`, `diet.doxa`) |
| `case_study/pierson/` | *Pierson v. Post* multi-agent case (`pierson_post.doxa`, `conference.doxa`, `run.sh`, `expected/`, `__pierson_post_case.md` $\to$ `.pdf`) |
| `case_study/earthquake/` | The earthquake of 2017: paper's scenario, data, planner, agents, rumours, web application (`hq/`), clingo (`planner/`) |
| `case_study/phd_project/` | Description of a PhD project (`proposal.md`) |
| `proofs/` | Lean 4 proofs (`Cps`, `Assume`, `Trail`, `Pi`, `Cancel`, `Scope`, `Pattern`) and `check.sh` |
| `docs/` | Technical report (`Doxa-Technical-Report.md` $\to$ `.pdf`) |
| `doxac/docs/` | Language reference (`reference.md` $\to$ `.pdf`) |
| `dokumentation/` | Language manual and modal/argumentation notes (`doxalang.md`, `objections-modal.md`, `dizzyideas.md`) |
| `langsyntax/` | Reference literature PDFs & LaTeX-compatible `.md` conversions (`LanguageInLaw`, Miller & Nadathur, Braüner & de Paiva, Atkinson et al., Meyer et al.) |
| `vscode-doxa/` | VS Code syntax highlighting extension for `.doxa` source files |

---

## 5. Essential Commands

```bash
# 1. Build doxac
make -C doxac all

# 2. Run all 211 compiler + standard-library tests
sh doxac/tests/run.sh

# 3. Run the 4 Atkinson practical-reasoning suites
make -C atkinson test

# 4. Rebuild the formal findings PDF
pandoc __doxa_fundamentals.md -f markdown+tex_math_single_backslash \
  --citeproc --top-level-division=chapter \
  --lua-filter=findings_links.lua --pdf-engine=xelatex \
  -o __doxa_fundamentals.pdf

# 5. Run the Pierson v. Post case study (3 checks)
sh case_study/pierson/run.sh

# 6. Run the judges' conference proof of concept
(cd case_study/pierson && ../../doxac/build/doxac conference.doxa --run)

# 7. Rebuild the other PDFs (xelatex)
(cd docs && pandoc Doxa-Technical-Report.md --pdf-engine=xelatex -o Doxa-Technical-Report.pdf)
(cd case_study/pierson && pandoc __pierson_post_case.md --pdf-engine=xelatex -o __pierson_post_case.pdf)
(cd doxac/docs && pandoc -f markdown+gfm_auto_identifiers reference.md --pdf-engine=xelatex -o reference.pdf)
(cd dokumentation && pandoc -f markdown+gfm_auto_identifiers doxalang.md --pdf-engine=xelatex -o doxalang.pdf)
# likewise doxagrammar.md, ANALYSIS.md at the top level

# 8. All of the above at once: build doxac, run every suite (incl. conference.doxa),
#    rebuild stale PDFs (--force: all PDFs; --docs / --tests: one part only)
sh update_all.sh

# 9. Check the proofs (needs Lean, through elan)
sh proofs/check.sh

# 10. The earthquake: the 12 checks; Doxa against clingo (needs clingo, about 1 min)
sh case_study/earthquake/run.sh
case_study/earthquake/planner/compare.sh

# 11. The web application of the earthquake: http://127.0.0.1:8090/field.html
(cd case_study/earthquake/hq && go run .)
```

---

## 6. Natural Next Steps & Open Directions

1. **Syntactic Sugar in `doxac/src/front/front.cpp` for Coupled Multi-Agent Blocks**:
   - Currently `mkstate`, `joint_kelsen_model`, `comm_ihl_model`, and the indexed formulas (`ibox_ag`, `idia_ag`, `ibox_act`, `idia_act`, `iknow`, `iep_dia`) are used directly as Doxa library constructors/predicates.
   - Optionally extend `model` blocks (e.g., `a sees b by ag:act in s0`, `knows ag : F`) and `system` blocks (auto-generating `<sys>_joint_model(Ks, SharedW0, F, Horizon, M)`) in `front.cpp` and document them in [doxagrammar.md](doxagrammar.md) and [dokumentation/doxalang.md](dokumentation/doxalang.md).
2. **Multi-Agent Coupling in Temporal Timelines ([doxac/lib/hybrid.doxa](doxac/lib/hybrid.doxa) & [doxac/lib/cl.doxa](doxac/lib/cl.doxa))**:
   - Notice `hybrid.doxa` currently advances single-agent timelines (`run_timeline(K, Names, Acts, H)`) independently across `list (history P)`. Applying the same shared-world + communicative-step pattern would let multi-agent `history P` timelines synchronize shared environmental effects and inter-agent messages across named moments `@t`.
3. **Remaining Argumentation Objections & Deontic Extensions**:
   - All 30 objections are now in [atkinson/atkinson.doxa](atkinson/atkinson.doxa); `2c`, `3b`, `11b` and `11c` are tested in [atkinson/objections.doxa](atkinson/objections.doxa). See [dokumentation/objections-modal.md](dokumentation/objections-modal.md) (§Part III).
   - Extend `doxac/lib/kelsen.doxa` to FIPA ontology translation morphisms (to decide: see [PLAN.md](PLAN.md)). The system OS is done since 2026-12-17: `is_forbidden` is entailment by the forbidden states, with exceptions, `coherent` and `conflicting`; norms about actions are formulas too (`to_act`, `does (a ; b)`), with `breaches` for a finished course of conduct; a conflict does not spread (`banned`). A course of conduct (`conduct`, `complies_after`, `broken`, `outstanding`) and sanctions (`norm ... upon N`, `sanctions`, `delicts`) are done too. The frame `resolved` of `kelsen_model` takes precedence and exceptions into account and agrees with `complies`; `pierson_post.doxa` keeps `cumulative` on purpose (it asks what occupancy alone says) ([ANALYSIS.md](ANALYSIS.md) lines 92, 98).
4. **Compiler & Runtime Roadmap ([PLAN.md](PLAN.md), "Later")**:
   - Determinism of closures held in a variable or captured by a lambda (those written at the call are done); relate the Lean models to the generated code.
5. **Communicating Hearing in *Pierson v. Post* (only if the user asks)**:
   - Fill the empty `ieq` field of `hearing_model` (e.g. via `comm_ihl_model` from what each judge observes after the hearing), keeping the `iedge` paths so the paper's decisions stay unchanged; and/or add a conference round in the $\pi$-calculus layer with a case-specific persuasion rule. Either may change results versus Atkinson & Bench-Capon — ask first.
   - The two library gaps found here are closed (sender check, `conversation`). Still by hand: `Worlds`, `Val` and `Obs` at the start of a conversation.
