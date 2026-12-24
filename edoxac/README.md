# edoxac — the Edoxa compiler

Edoxa is a logic programming language for agents, based on the π-calculus:

- λProlog-style logic (Miller & Nadathur, *Programming with Higher-Order
  Logic*): kinds, types, clauses, abstractions, `pi`, `sigma`, `=>`;
- π-calculus processes as goals: output `C ! V`, input `C ? X`, restriction
  `nu c\ P`, parallel composition `P | Q`, guarded choice `(P) + (Q)`,
  replication `bang`;
- agent blocks: knowledge (beliefs, actions, desires, values, preferences)
  plus message handlers.

The grammar is in [../edoxagrammar.md](../edoxagrammar.md).

`edoxac` compiles Edoxa to native code with **LLVM**: a lexer, a reader and a
front end, analyses of types, modes and determinism, code generation into LLVM
IR, and a driver that optimizes, emits an object file and links it with the
runtime.

> **Status:** the whole pipeline works on the new grammar: front end,
> resolution, type checking, inference of modes and determinism, LLVM code
> generation and the runtime. The tests, the Miller & Nadathur example and
> the Atkinson programs (`../atkinson`) pass. See [../PLAN.md](../PLAN.md).

## A first program

```prolog
module hello.
type main o.
main :- print "Hello, world!\n".
```

```sh
build/edoxac tests/hello.edoxa --run
```

`edoxac [options] main.edoxa`: `-o file`, `-I dir` (search for accumulated modules),
`--run`, `--check` (stop after analysis), `--dump` (print the inferred
procedures), `--emit-llvm`, `-c`, `-O0`/`-O2`, `-g` (for the debugger, and for the option `--trace` of the program). The compiled program has options of
its own, such as `--workers N` and `--quantum N`; see the
[language reference](docs/reference.md), §1.

## Build

Requirements:

- LLVM ≥ 21 with `llvm-config` (tested with Homebrew LLVM 23.1);
- a C++17 compiler: `clang++` of the same LLVM.

Tested on macOS (arm64) and Linux (x86-64 with Rocky Linux 9, arm64 with Ubuntu
24.04 and the packages of apt.llvm.org). Where the system has no
recent LLVM, conda-forge has one, and needs no administrator:

```sh
mamba create -p ~/edoxa-env -c conda-forge llvmdev=23.1 clangxx=23.1 gxx_linux-64 make zlib zstd
mamba create -p ~/edoxa-lldb -c conda-forge lldb    # for edoxa-lldb; not in the same environment
export PATH=~/edoxa-env/bin:$PATH LLDB=~/edoxa-lldb/bin/lldb
make
```

```sh
make            # builds build/edoxac and build/libedoxart.a
make test       # runs tests/run.sh
make test-debugger  # a session in LLDB
make test-install   # an installed and moved toolchain works on its own
make install        # to ~/.local, or PREFIX=<dir>
make dist           # a package for other computers (below)
make test-dist      # the package works with neither LLVM nor the source
```

On Linux, `llvm-config` is looked for in `PATH`, then in `/usr/lib/llvm-*`
(the packages `llvm-NN-dev`); `make LLVM_CONFIG=<path>` chooses another.

`make install` puts `edoxac` and `edoxa-lldb` in `<prefix>/bin`. They find the runtime
(`<prefix>/lib`) and the library (`<prefix>/share/edoxa`) relative to themselves, so
the installed toolchain needs neither the source directory nor a fixed place. It
still needs LLVM: `edoxac` uses the LLVM library it was built with, and links programs
with its `clang++`, or with the `c++` in `PATH` if that is gone.

### On other computers

`make dist` builds `build/edoxa-<version>-<system>-<processor>.tar.gz`, in which
LLVM is part of `edoxac` (`STATIC_LLVM=1`, which `make` and `make install` also
accept). Unpacked anywhere, with its `bin` in `PATH`, it needs only a C++ compiler
to link the programs: on macOS the Command Line Tools (`xcode-select --install`),
on Linux `g++` or `clang++`. It runs on the same system and processor, and on
macOS from the version that Homebrew's LLVM was built for (27.2 for LLVM 23.1).
`tests/dist.sh` tests a package; `tests/linux-dist.sh [linux/amd64]` builds and
tests one for Linux in containers.

| Variable | Effect |
|---|---|
| `EDOXA_CXX` | the command that links programs, e.g. `/usr/bin/c++` |
| `EDOXA_DSYMUTIL` | on macOS, the `dsymutil` of `edoxac -g` |

With Homebrew, this repository is a tap, and the formula builds `main` with
LLVM inside `edoxac`. While the repository is private, both steps need SSH
access to it on GitHub:

```sh
brew tap josephservin/doxa git@github.com:josephservin/doxa.git
brew trust --formula josephservin/doxa/edoxa   # Homebrew asks this of a new tap
brew install --HEAD edoxa
```

Its `edoxac` comes before one in `~/.local/bin` only if `/opt/homebrew/bin` is
earlier in `PATH`.

## Layout

| Path | Contents |
|---|---|
| `src/lexer/` | tokens, `Lexer::gettok()` |
| `src/reader/` | terms, operator table, reader (juxtaposition, abstractions) |
| `src/front/` | declarations, clauses, goals, processes, agent blocks |
| `src/hlds/` | types, constructors, predicates, procedures, goals |
| `src/check/` | name resolution, type checking, flattening, inference of modes and determinism |
| `src/codegen/` | LLVM IR generation (continuation-passing procedures) |
| `src/main.cpp` | driver: pipeline, optimization, object emission, linking |
| `runtime/` | `libedoxart.a`: terms, unification, trail, process scheduler, channels, primitives, the tracer (`tools.cpp`) |
| `debug/` | the debugger: `edoxa-lldb` starts LLDB with the commands of `edoxa_lldb.py` (reference §13.6) |
| `lib/` | the standard library, in Edoxa: `builtin` (seen by every module), `lists`, `processes` (watching, cancelling, time limits), `net` (TCP), `maps`, `arrays`, `json`, `dates`, `agents`, `atkinson` (practical reasoning as presumptive argumentation), `objections` (a worked example of its objections, as a library), `karo` (KARO logic of agents), `bratman` (Bratman's theory of intention), `kelsen` (norms), `hybrid` (nominals and time), `cl` (Cohen and Levesque), `ihl` (intuitionistic hybrid logic), `conversation` (a model of what agents know, from the messages they received) |
| `examples/`, `tests/` | Miller & Nadathur ch. 11 (`examples/miller.edoxa`); tests with their expected output |
