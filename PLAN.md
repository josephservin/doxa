# Doxa — status and roadmap

Doxa is a logic programming language for agents, based on the π-calculus:

- λProlog-style logic (Miller & Nadathur): kinds, types, clauses,
  abstractions, `pi`, `sigma`, `=>`;
- π-calculus processes as goals: `!`, `?`, `nu`, `|`, `+`, `bang`, `spawn`;
- agent blocks for Atkinson-style agents;
- compiled with LLVM.

The grammar is in [doxagrammar.md](doxagrammar.md).

## Status

| Item | State |
|---|---|
| Analysis of *LanguageInLaw.pdf* | done: [ANALYSIS.md](ANALYSIS.md) |
| Grammar (λProlog + π-calculus + agents) | done: [doxagrammar.md](doxagrammar.md) |
| Lexer and term reader for the grammar | done (`doxac/src/lexer`, `doxac/src/reader`) |
| Front end: declarations, clauses, goals, processes, agent blocks and templates | done (`doxac/src/front`) |
| Name resolution and type checking for kinds and types | done (`doxac/src/check`) |
| Mode and determinism inference (replacing declarations) | done (`doxac/src/check/infer.cpp`) |
| LLVM code generation and runtime (CPS, trail, scheduler, channels, `pi`, `=>`, `stop`) | done (`doxac/src/codegen`, `doxac/runtime`) |
| Standard library in the new syntax | done: `builtin`, `lists`, `agents`, `karo`, `bratman`, `cl`, `hybrid`, `kelsen`, `ihl` (`doxac/lib`) |
| Atkinson's theory, *Pierson v. Post*, trains, diet in the new syntax, with agent blocks | done (`atkinson/`); same results as the previous version |
| Miller & Nadathur ch. 11 in Doxa | done (`doxac/examples/miller.doxa`); same output as before |
| Tests | done: `doxac/tests/run.sh` (183), `make -C atkinson test` (4), `case_study/pierson/run.sh` (3), `case_study/earthquake/run.sh` (4) |
| *Pierson v. Post* as posed by Atkinson & Bench-Capon (2005), in the multi-agent model of *LanguageInLaw.pdf* | done: [case_study/pierson/__pierson_post_case.md](case_study/pierson/__pierson_post_case.md), with its sources in `case_study/pierson/` |
| The earthquake of Shams et al. (2017) by a team of agents: a coordinator and five crews that exchange messages, norms with deadlines and costs, replanning after events, sanctions | done (2026-12-22): [case_study/earthquake/__earthquake_case.md](case_study/earthquake/__earthquake_case.md) |
| A headquarters for the earthquake: a Go web application (Tailwind) that runs the compiled program with a JSON trace and replays the missions (messages, plan, goals, norms with deadlines, beliefs, sanctions) | done (2026-12-22): [case_study/earthquake/hq/](case_study/earthquake/hq/), §10 of the case document |
| Language reference and technical report | done: [doxac/docs/reference.md](doxac/docs/reference.md), [docs/Doxa-Technical-Report.md](docs/Doxa-Technical-Report.md) |
| System and model blocks (Kelsenian norms, IHL models with `@a(F)`) | done (`doxac/src/front`; modules `kelsen`, `ihl`) |
| Multi-agent IHL models: labelled transitions, per-agent knowledge, communication as refinement (`mkstate`, `iedge`, `ieq`, `iknow`, `comm_step`, `comm_ihl_model`); joint Kelsen models | done (`doxac/lib/ihl.doxa`, `doxac/lib/kelsen.doxa`; `doxac/tests/multiagent_ihl_test.doxa`) |
| Communication between agents: a sender must know what it says (`comm_ihl_model`, `comm_problems`); the steps of the model come from the messages that agents received (module `conversation`) | done (`doxac/lib/ihl.doxa`, `doxac/lib/conversation.doxa`; `doxac/tests/comm_test.doxa`, `conversation_test.doxa`) |
| The deontic system OS (OS0–OS4, von Wright; from Mascardi, Martelli & Sterling 2003): O, P, F by the meaning of a state, exceptions, conflicts of several norms | done (`doxac/lib/kelsen.doxa`; `doxac/tests/deontic_test.doxa`) |
| The model K after precedence and exceptions (frame `resolved`): an action complies with the order just when every state of the model allows it | done (`doxac/lib/kelsen.doxa`; `doxac/tests/frames_test.doxa`) |
| A course of conduct (`conduct`): what an agent may do after what it has done, what it has broken for good and what it must still do; sanctions (`norm ... upon N`) for the delicts, and for the organs that do not apply them | done (`doxac/lib/kelsen.doxa`, `doxac/src/front`; `doxac/tests/sanctions_test.doxa`) |
| Norms about actions: "a or b", a duty to refrain, actions not to be done together; what has been left undone (`breaches`); a conflict forbids nothing that has no part in it | done (`doxac/lib/kelsen.doxa`, `doxac/src/front`; `doxac/tests/actions_test.doxa`) |
| *Pierson v. Post*: judges hear each other's arguments, resolution after deliberation, court record compared with the computed rulings, resolution in words | done (`case_study/pierson/pierson_post.doxa`): 69 comparisons, all `ok` |
| Communication between judges (conference, belief and intention change, IHL knowledge) | explored only: [case_study/pierson/conference.doxa](case_study/pierson/conference.doxa) and §9 of the case document; not in `pierson_post.doxa` by decision |
| Manual and grammars updated (court record, resolution in words, IHL communication) | done: [dokumentation/doxalang.md](dokumentation/doxalang.md), [doxagrammar.md](doxagrammar.md) §7.3, reference §14.1, report §3.5/§8.3 |
| Documents LaTeX-compatible and built to PDF | done: report, case document, reference, manual, both grammars, `ANALYSIS.md`, `__doxa_fundamentals.md`, `HANDOFF.md` |
| Higher-order pattern unification, with scoped `pi` constants | done (`doxac/runtime/term.cpp`; `doxac/tests/patterns.doxa`, `doxac/examples/miller_patterns.doxa`) |
| Garbage collection and constant-stack last calls | done (`doxac/runtime/heap.cpp`, `doxac/src/codegen`; `doxac/tests/memory.doxa`) |
| `int` and `real` as machine numbers, native entries | done (`doxac/src/codegen/codegen.cpp`; `doxac/tests/numbers.doxa`; times in report §5.5) |
| Matching of constructors in place, selection of the clause, results of recursive predicates inferred | done (`doxac/src/codegen/codegen.cpp`, `doxac/src/check/infer.cpp`; `doxac/tests/matching.doxa`; comparison with SWI-Prolog in report §5.5) |
| Collections shared by the workers | done (`doxac/runtime/heap.cpp`, `sched.cpp`; times in report §6.2) |
| Preemption (`--quantum`) and parallel processes (`--workers`) | done (`doxac/runtime/sched.cpp`; `doxac/tests/fair.doxa`, `parallel.doxa`) |
| Input, files, string splitting, program arguments | done (`builtin`; `doxac/tests/files.doxa`) |
| Watching and cancelling processes, time limits, buffered channels; TCP with typed terms; maps, arrays, JSON, dates | done (`processes`, `net`, `maps`, `arrays`, `json`, `dates`; `doxac/tests/faults.doxa`, `network.doxa`, `data.doxa`) |
| Strings that know their length (`byte_at`, `string_index_from`, code points, `to_utf8`); HTTP/1.1 client over TCP and TLS; CSV (RFC 4180, UTF-8, Latin-1, Windows-1252) | done 2026-12-22 (`doxac/runtime/net.cpp`, `csv.cpp`; `http`, `csv`; `doxac/tests/text.doxa`, `http_client.doxa`); a scan of 2.3 MB a byte at a time went from 160 s to 0.2 s |
| `foreign native`: primitives called with machine numbers (`size`, `substring`, `string_index`, `string_index_from`, `byte_at`) | done 2026-12-23 (`doxac/src/codegen/codegen.cpp` `foreignNative`, `doxac/runtime/builtins.cpp`; reference §4); the same scan: 179 ms to 6 ms (2.4 ns a byte) |
| Debugger: `doxac -g`, and LLDB with commands that follow clauses and processes | done (`doxac/debug`; `doxac/tests/debugger.sh`) |
| Tracer: `doxac -g`, then `prog --trace` reports call, exit, redo and fail | done (`doxac/runtime/tools.cpp`; `doxac/tests/debugger/ports.doxa`) |
| Debugger built into the runtime: `prog --debug` stops at those events (step, next, out, continue, breakpoints on predicates, backtrace, arguments) and shows where each call is in the source (`ports.doxa:15`; `main` and calls from the runtime: where the predicate is declared); LLDB stays for crashes in the runtime | done 2026-12-23 (`doxac/runtime/tools.cpp`, `doxa_site` set before each call by code compiled with `-g`; `doxac/tests/debugger/steps.txt`; reference §13.7) |
| Proofs about models of the CPS scheme, the trail, the scheduler and pattern unification | done in Lean 4: [proofs/](proofs/), `sh proofs/check.sh` (28 theorems); `=>`, `pi` scope and cancellation added 2026-12-22 |
| `make install`: a toolchain that can be moved, with `doxa-lldb` | done (`doxac/tests/install.sh`) |
| Linux on x86-64 and arm64, besides macOS on arm64 | done; tested by hand, not yet on every commit |
| VS Code extension 0.3.0: highlighting checked against the lexer of `doxac` | done (`vscode-doxa/`) |
| One script to build, test and rebuild the PDFs | done: [update_all.sh](update_all.sh) |

The previous version of Doxa is archived in
`archive/k-v1.tar.gz`.

## Later

- **Doxa code as fast as C++ for text, CSV and HTTP** (from 2026-12-23; the
  measure is `doxac/tests/csv_doxa.doxa`, a CSV reader in Doxa checked against
  the one in C++: run it with the argument `bench`). Most important first:
  1. *Done (2026-12-23):* faster calls to small foreign functions: `foreign
     native` (reference §4); a `byte_at` loop went from 78 to 2.4 ns a byte.
     *Done (2026-12-23):* `byte_at` and `size` inline: the compiled code follows
     bound variables, checks the tag and the length, and loads the byte; the
     rest goes to the runtime (report §5.5). A loop over 189 MB: 1.5 to 1.0 ns a
     byte (C: 0.5). The CSV reader in Doxa: plain 118 to 101 ms, mixed 80 to
     69 ms (C++: about 87 and 53). Remaining: `string_index_from`; and the
     checks still run for each byte, since the poll call in the loop keeps LLVM
     from moving them out of it (a check of the string once before the loop).
  2. *Done (2026-12-23):* no backtracking state for if-then-else in deterministic
     loops. The compiler already dropped the mark of a condition that binds
     nothing; two things kept it: a foreign native call counted as binding, and
     a call that cannot succeed (`failure`, e.g. `io_fail`) was not taken as the
     end of its branch, so the results of its procedure were no longer returned
     as numbers. Now a foreign native call compares a known result instead of
     binding it, and what follows a `failure` call is dead. The CSV reader in
     Doxa: 430–700 ms to 130–390 ms (C++: 65–105 ms). *Done (2026-12-23):* tests
     on terms too (`Ps = nil`, `J = C1` after a call that gives `J`): the mode
     analysis records which side of an equation is ground before it, and an
     argument that is ground at the call is ground; such a test compares and
     binds nothing, so it needs no mark (`doxac/tests/ground.doxa`).
  3. *Done (2026-12-23):* strings that can hold a zero byte. The runtime, the
     lexer (`\xHH`, `\0`) and the code of literals go by length; unification,
     order, hashing, printing (`write` shows `\xHH`), files, maps, the codec,
     JSON (`\u0000`), sockets and HTTP keep every byte. A name for the system (a
     file, a variable of the environment, a host, a certificate) with a zero byte
     fails, and `io_error` says why (`doxac/tests/bytes.doxa`). Was: Strings know their length, so the storage
     is nearly ready, but the runtime and the foreign functions still assume
     NUL-terminated C strings (`strlen`, C APIs). A `bytes` type, or an audit that
     makes strings safe for any byte. CSV does not need it; HTTP in Doxa does
     (gzip bodies, images, Protobuf).
  4. Small library pieces, in Doxa once 1 exists: parse an integer or a hex number
     from a slice without copying it; lowercase; character classes; a string
     builder (or `concat` of a list of slices, which is linear already).
  5. Found by the CSV comparison (Doxa 4–10 times slower than C++ before item 2,
     1.4–5 times after it, 2026-12-23):
     - building a list front to back (`Rows = Row :: More, recurse ... More`)
       makes a variable for each tail, binds it and trails it: give the call the
       address of the hole instead (destination passing), so a cons is one cell.
       *Done (2026-12-23):* the entry `$dst` of procedures with at most one
       solution (`doxac/src/codegen/codegen.cpp`; `doxac/tests/dest.doxa`;
       report §5.5): 5 million elements 382 to 159 ms and 512 to 256 MB; the CSV
       reader in Doxa 150 to 125 ms (plain) and 145 to 85 ms (mixed); quoted
       fields gain little, since they gather pieces in reverse and join them
       (item 4, a string builder). Not yet: procedures with several solutions
       (a store would have to be undone on backtracking), and clause bodies
       that are not native entries;
     - the collector's marking is half of the time: every collection marks all
       that the parse has built so far. A young generation, or not counting the
       bound variables of item 5's first point, would cut it.
       *Done (2026-12-23):* a young generation that moves nothing
       (`doxac/runtime/heap.cpp`; report §6.2): the marks are kept, a minor
       collection traces only the young, and the remembered set is the
       trails (bindings), the H_PTRS records, and a card table that the
       destination stores mark. A big live table with much garbage beside it:
       400 to 165 ms, collecting 272 to 41 ms. When most young data survives
       (the CSV reader in Doxa) it saves nothing, and a major collection follows;
       memory there is 690 to 965 MB at most. `--gc-full` turns it off. Not
       yet: a young generation per process, which would also let collections
       not stop every worker;
     - `currentWorker()` and thread-local lookups in `heapAlloc` and the trail are
       about 10% of the time: pass the worker, or cache it.
     - a string literal was a new cell, made at each use (`"\""` in the loop
       of quoted fields). *Done (2026-12-23):* a literal is a constant cell of
       the module, made by the compiler. Quoted fields, 10 parses with full
       collections: 4.2 to 3.3 s, collecting 2.8 to 2.1 s, 121 to 110 MB live.
       A string builder would not help much: joining the pieces is 2–3% of
       the time; collecting is the rest.
  6. Bulk data laid out flat, as close to C as possible (decided 2026-12-23: the
     aim is speed, not the design of another language; the terms of beliefs,
     plans, norms and messages stay as they are). Cheapest first:
     1. *Done (2026-12-23):* flat containers in the library: `csv_table` gives
        `array (array string)` (the `arrays` module). For 262,144 rows: 195 to
        142 MB live, a collection 31 to 18 ms, reading 5–20% faster. The rest is
        the fields: a string is a cell of 32 bytes and a copy of its bytes, so
        2 is the next step; a small array also costs a cell for its size and one
        for its shift (small numbers could be shared, preallocated);
     2. *Done (2026-12-23):* slices that share the bytes of their string:
        `substring`, `split`, `lines_of`, `trim` and the fields of `csv_rows` and
        `csv_table` (all but those with a doubled quote) point into the text they
        come from, and keep it alive; `copy_string` lets a small piece go of a
        large text. The collector already kept a block alive for a pointer into
        its middle. `csv_table`, 262,144 rows: 142 to 118 MB live, reading 79 ms
        (lists: 113 ms, 171 MB); slices and copies take the same time, slices
        keep about 20 MB less. Of the 118 MB, about 50 are the cells of the
        strings and 54 the arrays of the rows (a cell for the array, two boxed
        numbers and a node per row): small numbers shared, or a compact form for
        small arrays, is the next gain (`doxac/tests/bytes.doxa`). *Done
        (2026-12-23):* the numbers from -256 to 1023 are made once, outside the
        heap, and shared (`doxa_int` in `doxac/runtime/term.cpp`): 118 to 102 MB
        (mixed rows: 107 to 91 MB), a collection 18 to 15 ms. *Done
        (2026-12-23):* an array of at most 32 elements is one cell that holds
        them, `$sarray(x0, ..., xn-1)`, instead of a cell for the array and a
        node (`doxac/runtime/data.cpp`; the sizes around 32 in
        `doxac/tests/data.doxa`): 102 to 86 MB (mixed: 91 to 75 MB), reading
        75 to 68 ms, a collection 17 to 13 ms. Of the 86 MB, about 50 are the
        strings: a slice is a cell of 32 bytes for a pointer and a length.
        *Done (2026-12-23):* a string is a cell of 16 bytes (its length in
        `arity`, a pointer to its bytes at offset 8; `strLen` in
        `doxac/runtime/rt.h`), and a string that is made, not cut, has its bytes
        right after the cell, in one allocation instead of two: 86 to 62 MB
        (mixed: 75 to 55 MB), reading 68 to 55–63 ms; the lists of rows 171 to
        147 MB. Strings of 2^31 bytes or more keep their length in `i` (a cell
        of 24 bytes; not tested, for want of memory);
     3. compact lists in the runtime: a list built at once (by a foreign
        function) is one block that `X :: Xs` takes apart like cells. Invisible
        to programs, but unification, matching, comparison, printing, the
        collector and the codec must all know it.
     4. *Done (2026-12-23):* compact structures. A structure with arguments was a
        cell of 40 bytes (tag, arity, constructor index, a level, the name, a
        pointer to the arguments) and its arguments: a list cell 56 bytes,
        64 in the heap, 80% of what the collector marked in a parsed CSV. Now
        it is a header of 16 bytes (tag, arity, the number of its constructor,
        its level in 32 bits) and its arguments: a list cell is 32 bytes. Each
        pair of a name and an index has a number: the compiler numbers those of
        the program and `main` gives the runtime their names (`doxa_ctors`),
        the runtime numbers the others when it meets them; unification and
        clause selection compare numbers. Atoms are cells of the module
        (`doxac/runtime/rt.h`, report §6). The CSV benchmark as a whole: 2.13 to
        1.80 s, collecting 785 to 587 ms, at most 461 to 325 MB; quoted fields
        in Doxa 220 to 170 ms; the quoted parse 2.9 to 2.4 s. A list of N
        elements built front to back is 30–40% faster for most N, as one
        collection fewer is needed; where the thresholds fall alike (5, 20 and
        40 million) it is 15–30% slower, since a collection at the same number
        of bytes marks more cells;
        *Tried and dropped (2026-12-23):* a smaller growth step for the
        threshold. Those slow sizes are not a matter of bytes against cells:
        with cells of 32 bytes the two give the same thresholds. They come from
        the doubling: a heap that grows by g between collections marks between
        1/(g-1) and g/(g-1) times its final size, so some sizes pay for a large
        collection near their end, under any g. A smaller g narrows the gap but
        raises both ends. Measured: a list of 8 million elements 164 ms at 2,
        218 at 1.75, 343 at 1.5; 30 million 712, 790, 1270; the CSV benchmark
        1.8 s at 2, 1.96 at 1.75, 2.24 at 1.5. The growth stays 2. What would
        help a growing heap instead: minor collections in which everything
        survives are 60–65% of the collecting in that loop, and marking with
        every worker, since a collection stops them all anyway. *Done
        (2026-12-23):* the first was not a matter of going to full collections
        sooner: such a minor collection cost as much as a major one because it
        traced the young list twice. The remembered set looked for old objects
        in the dirty cards while marking went on, and took young objects that
        marking had reached for old ones. Now the old objects are found before
        marking (`findOld` in `doxac/runtime/heap.cpp`): a minor collection of
        128 MB of young data 58 to 30 ms; a list built front to back 5–20%
        faster at every size from 2 to 40 million elements (5 million: 143 to
        112 ms); the quoted parse 2.4–2.5 to 2.3–2.5 s; the CSV benchmark the
        same. Without the switch to major collections after a minor one in
        which most survived, results were mixed (40 million: 900 ms, but 16
        million 533 instead of 327): it stays;
     Lessons from D, whose collector is like ours (mark and sweep, not moving,
     not generational) and whose programs still come close to C, by allocating
     less (2026-12-23):
     - slices with interior pointers: the collector keeps a block alive for a
       pointer into its middle: checked, and used by 2;
     - blocks without pointers are not scanned: done already (`H_DATA`);
     - values that are not boxed: every `int` in a term is a cell of 32 bytes;
       small ones (-256 to 1023) are shared now. Tagging numbers in the pointer
       would remove the rest, but every use of a term would have to test it;
     - arenas: the short-lived data of a parse or of a process in a region that
       is freed at once, the collector looking only at what is still referred to;
     - a hint before a bulk load: let the threshold grow ahead of it, instead of
       collecting several times while the data piles up;
     - parallel marking: a collection already stops every worker; they could
       share the marking instead of waiting.
     Lessons from Appel, *Modern Compiler Implementation in C* (chapters 13,
     15, 16.3, 18.4, 21.6; read 2026-12-23), most gain first:
     - allocation in about four instructions (§13.7): inline the fast path in
       compiled code, with the allocation state at hand instead of a
       thread-local lookup, and one check for the cells built together. A cons
       was `doxa_struct`, `newTerm`, `heapAlloc`, `currentWorker()`, a size
       class lookup and a bitmap scan. *Done (2026-12-23):* structures built in
       the generated code with one call of `doxa_alloc_cell` (a fast path of
       about twenty instructions), small integers without a call (report
       §5.5); 5 million list cells 150 to 128 ms. Minor collections also skip
       dirty cards that hold only young objects, and back off when most of the
       young survive: the churn benchmark 165 to 120 ms. Not yet: the
       thread-local lookup of the worker is still a call on macOS (pass it in
       compiled code), and one check for several cells;
     - bounds checks that LLVM can remove (§18.4): `byte_at` and `size` inline
       as a load and an unsigned compare (item 1 above), so that LLVM sees the
       loop. *Done (2026-12-23)* (item 1); the bounds check stays, as the poll
       check in each loop keeps LLVM from proving it away;
     - escape analysis (§15.6): continuation environments and closures that
       do not outlive their function on the stack, not in the heap; and a check
       that closures keep no more alive than they use (§13, Appel 1992);
     - higher-order calls specialized when the closure is known (§15.4, §16.3
       expansion): `map`, `foldl`, `filter` become loops;
     - boxing (§16.3): coercions at the boundary, as the native entries do for
       numbers, extended to fields and array elements of a known numeric type,
       rather than tags in every pointer;
     - a copying young generation (§13.3–13.4, §21.6): bump allocation, cost in
       proportion to what survives, survivors laid out depth first for the
       cache, a nursery the size of the second-level cache, promotion after 2–3
       collections. It needs exact roots: LLVM's stack maps (statepoints), or
       first pinning the blocks that the stacks point to ("mostly copying").
       The present young generation moves nothing, promotes at once, and still
       sweeps the whole heap.
     **Text and bytes, decided (2026-12-23):** one type `string`, as in Go: any
     bytes, text in UTF-8 by convention, checked at the boundaries (`to_utf8`, and
     `valid_utf8` to add). No immutable `bytes` type beside it, which would double
     the operations of strings, files, sockets, HTTP and CSV. A separate type is
     worth it for a *mutable* buffer only: appended to and
     changed in place while one process owns it.
- **The debugger, next steps** (after 2026-12-23):
  - show a variable of the clause by its name (`p X`): the tracer knows the
    arguments of a call but not the variables of the clause that runs; `-g`
    could give each clause a table of its slots, as it does for LLDB;
  - stop at a line (`b ports.doxa:15`) as well as at a predicate;
  - the place of each call in `--trace` too, behind an option, since it makes
    the lines longer;
  - replace the Python of `doxa_lldb.py` (show terms with a C++ function of the
    runtime, called from LLDB commands), for crashes in the runtime;
  - a Debug Adapter Protocol server on top of `--debug`, for VS Code.
- **From the LLVM toolkit, not yet used** (noted 2026-12-23):
  - a JIT (LLVM's ORC): an interactive prompt that compiles and runs a query at
    once, as `?-` does in Prolog. Needs the LLVM context, builder and module,
    now global variables of the compiler (`doxac/src/codegen/codegen.h`), to
    become an object made for each query; the same change would let modules be
    compiled in parallel;
  - compiling for the machine that builds the program (its CPU, as
    `-march=native`) instead of a generic one: a small gain for programs that
    are not moved to another machine, behind an option.
- The rest of the chapter's programme, as Doxa libraries:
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
       (`instances` in `kelsen`, reference §14; `tests/deadlines_test.doxa`).
       Permissions make no exceptions to these norms, and an instance already
       violated stands against nothing more, as in the paper.
       **Norms triggered by an action, with a deadline:** ⟨o|f, a_con, a_sub, dl, c⟩,
       "once a_con is done, do (or do not do) a_sub within dl", with an instance
       for each time a_con is done (their Definitions 5 and 11–14). The order of a
       `conduct` gives the times; e.g. `norm notice obliges tenant does warn within 2
       after give_notice`. This removes the limit "the order of actions".
    2. *Done (2026-12-22):* `norm n ... costing 5`, `desire d when f worth 18`;
       `weigh`, `plans`, `best_plans` and `choose` in `kelsen` (reference §14;
       `tests/choice_test.doxa`, with the paper's disaster scenario: 43, their answer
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
  *Doxa: Debug File* and launch configurations of type `doxa`
  (`vscode-doxa/test/debugger.js`).
- Shipping to other computers: done (2026-12-22). `make dist` makes a package with
  LLVM inside `doxac`, which needs only the system's C++ compiler
  (`tests/dist.sh`; Linux in containers with `tests/linux-dist.sh`, arm64 and
  x86-64); `Formula/doxa.rb` makes the repository a Homebrew tap (`--HEAD`,
  until there is a release). Remaining: a tagged release with packages, and a
  stable URL in the formula; macOS packages need the macOS of Homebrew's LLVM.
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

*Status: a proposal under consideration; nothing is implemented.*

*LanguageInLaw.pdf* (pp. 85–88) requires ontologies as specified by FIPA, the
Foundation for Intelligent Physical Agents. It names "strongly translatable"
ontologies, with a French and an English ontology of fruit as the example, but
does not define a translation. At present, agents with different kinds cannot
understand each other's propositions. FIPA's messages (FIPA-ACL) are not in the
chapter; [ANALYSIS.md](ANALYSIS.md) lists them as a gap.

Proposed steps, in this order:

1. **Declared translations** between two kinds, e.g. `citron` ↦ `lemon`. Doxa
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
  [manual](dokumentation/doxalang.md)) is another way to match vocabularies. A score
  does not say whether a legal conclusion still holds after the translation; it
  could at most suggest translations for a person to confirm.

### Answer set programming (ASP)

*Status: only an idea, to look at later; nothing is decided or implemented.*

Doxa runs the agents; an ASP solver, such as clingo, does the searches over
many combinations, which Doxa programs have to write themselves. Where it could help:

- **Argumentation:** which sets of arguments can be accepted together (Dung's
  extensions, value-based frameworks).
- **Conflicting norms:** every way to resolve a conflict. `conflicting`
  (`kelsen`) tries the combinations one by one, which is slow with many norms.
- **Planning and timetables**, with constraints and a best solution.

To look at first:

- which of these the project needs, on a real example. Doxa does not need a solver
  to be correct: its search can do all of this, but it learns nothing from a
  failed branch. So measure first: write the disaster scenario of Shams et al.
  (2017, Appendix A: 7 actions, 2 goals, 2 norms) in Doxa, and compare the plans
  and the time, as the length of plans grows, with their ASP encoding (§4.2, about
  50 lines, with proofs that it finds exactly the right plans). Only if Doxa is
  too slow at the sizes legal examples need, a solver, as an optional module for
  the search alone; judging and explaining stay in Doxa;
- how to connect the two: the solver as a library called through `foreign`, or as
  a separate program;
- how terms go over: ASP works on finite sets of facts, without Doxa's functions and
  bound variables;
- an answer set is a whole solution, not a proof: how an agent would explain
  a conclusion it got from the solver.

The chapter (p. 84) asks whether ASP makes a new language unnecessary. It calls ASP
monotonic; ASP is nonmonotonic, which is what suits it to rules with exceptions.

### Optional determinism declarations, checked by the compiler

*Status: only an idea; nothing is decided or implemented.*

The compiler infers modes and determinism (`doxac/src/check/infer.cpp`), and
declarations were dropped for Doxa code. Inference reports what the clauses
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
- `foreign` already writes modes and determinism this way
  (`foreign "doxa_str_to_int" string_to_int (in, out) semidet : ...`), so the
  parser can reuse it; `mode` is the only new keyword (no Doxa code uses it as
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
   read as ordinary modules (`-I doxac/lib/.`): in `agents`, `kelsen`, `ihl`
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
   `examples/determinism.doxa`; tests `modes`, `errors/mode_check`,
   `errors/mode_syntax`):
   ```
   lk.doxa:2: error: lookup/2 is declared semidet, but in mode (in, out) it is nondet:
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

## Testing
- As an example of the Doxa language's capabilities, solve the problem of Pierson vs Post posed in Atkinson*.pdf (Atkinson & Bench-Capon 2005), with the judges as agent blocks and the multi-agent model of LanguageInLaw.pdf; document the results in case_study/pierson/__pierson_post_case.md; put the scripts and all sources in case_study/.
- Also we need to take into account all paper form Atkinson-.pdf to compare the answer

