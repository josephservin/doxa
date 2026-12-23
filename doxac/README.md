# doxac — the Doxa compiler

Doxa is a logic programming language for agents, based on the π-calculus:

- λProlog-style logic (Miller & Nadathur, *Programming with Higher-Order
  Logic*): kinds, types, clauses, abstractions, `pi`, `sigma`, `=>`;
- π-calculus processes as goals: output `C ! V`, input `C ? X`, restriction
  `nu c\ P`, parallel composition `P | Q`, guarded choice `(P) + (Q)`,
  replication `bang`;
- agent blocks: knowledge (beliefs, actions, desires, values, preferences)
  plus message handlers.

The grammar is in [../doxagrammar.md](../doxagrammar.md).

`doxac` compiles Doxa to native code with **LLVM**. Its structure follows the LLVM
Kaleidoscope tutorial: a lexer, a parser that builds an AST, `codegen()`
into LLVM IR, and a driver that optimizes and emits an object file.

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
build/doxac tests/hello.doxa --run
```

`doxac [options] main.doxa`: `-o file`, `-I dir` (search for accumulated modules),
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
mamba create -p ~/doxa-env -c conda-forge llvmdev=23.1 clangxx=23.1 gxx_linux-64 make zlib zstd
mamba create -p ~/doxa-lldb -c conda-forge lldb    # for doxa-lldb; not in the same environment
export PATH=~/doxa-env/bin:$PATH LLDB=~/doxa-lldb/bin/lldb
make
```

```sh
make            # builds build/doxac and build/libdoxart.a
make test       # runs tests/run.sh
make test-debugger  # a session in LLDB
make test-install   # an installed and moved toolchain works on its own
make install        # to ~/.local, or PREFIX=<dir>
make dist           # a package for other computers (below)
make test-dist      # the package works with neither LLVM nor the source
```

On Linux, `llvm-config` is looked for in `PATH`, then in `/usr/lib/llvm-*`
(the packages `llvm-NN-dev`); `make LLVM_CONFIG=<path>` chooses another.

`make install` puts `doxac` and `doxa-lldb` in `<prefix>/bin`. They find the runtime
(`<prefix>/lib`) and the library (`<prefix>/share/doxa`) relative to themselves, so
the installed toolchain needs neither the source directory nor a fixed place. It
still needs LLVM: `doxac` uses the LLVM library it was built with, and links programs
with its `clang++`, or with the `c++` in `PATH` if that is gone.

### On other computers

`make dist` builds `build/doxa-<version>-<system>-<processor>.tar.gz`, in which
LLVM is part of `doxac` (`STATIC_LLVM=1`, which `make` and `make install` also
accept). Unpacked anywhere, with its `bin` in `PATH`, it needs only a C++ compiler
to link the programs: on macOS the Command Line Tools (`xcode-select --install`),
on Linux `g++` or `clang++`. It runs on the same system and processor, and on
macOS from the version that Homebrew's LLVM was built for (27.2 for LLVM 23.1).
`tests/dist.sh` tests a package; `tests/linux-dist.sh [linux/amd64]` builds and
tests one for Linux in containers.

| Variable | Effect |
|---|---|
| `DOXA_CXX` | the command that links programs, e.g. `/usr/bin/c++` |
| `DOXA_DSYMUTIL` | on macOS, the `dsymutil` of `doxac -g` |

With Homebrew, this repository is a tap, and the formula builds `main` with
LLVM inside `doxac`. While the repository is private, both steps need SSH
access to it on GitHub:

```sh
brew tap josephservin/doxa git@github.com:josephservin/doxa.git
brew trust --formula josephservin/doxa/doxa   # Homebrew asks this of a new tap
brew install --HEAD doxa
```

Its `doxac` comes before one in `~/.local/bin` only if `/opt/homebrew/bin` is
earlier in `PATH`.

## Layout

| Path | Contents | Kaleidoscope counterpart |
|---|---|---|
| `src/lexer/` | tokens, `Lexer::gettok()` | `lexer/` |
| `src/reader/` | terms, operator table, reader (juxtaposition, abstractions) | `parser/` |
| `src/front/` | declarations, clauses, goals, processes, agent blocks | `parser/` + `ast/` |
| `src/hlds/` | types, constructors, predicates, procedures, goals | `ast/` |
| `src/check/` | name resolution, type checking, flattening, inference of modes and determinism | — |
| `src/codegen/` | LLVM IR generation (continuation-passing procedures) | `ast/*::codegen()` |
| `src/main.cpp` | driver: pipeline, optimization, object emission, linking | `main.cpp` |
| `runtime/` | `libdoxart.a`: terms, unification, trail, process scheduler, channels, primitives, the tracer (`tools.cpp`) | — |
| `debug/` | the debugger: `doxa-lldb` starts LLDB with the commands of `doxa_lldb.py` (reference §13.6) | chapter 9, debug information |
| `lib/` | the standard library, in Doxa: `builtin` (seen by every module), `lists`, `processes` (watching, cancelling, time limits), `net` (TCP), `maps`, `arrays`, `json`, `dates`, `agents`, `atkinson` (practical reasoning as presumptive argumentation), `objections` (a worked example of its objections, as a library), `karo` (KARO logic of agents), `bratman` (Bratman's theory of intention), `kelsen` (norms), `hybrid` (nominals and time), `cl` (Cohen and Levesque), `ihl` (intuitionistic hybrid logic), `conversation` (a model of what agents know, from the messages they received) | — |
| `examples/`, `tests/` | Miller & Nadathur ch. 11 (`examples/miller.doxa`); tests with their expected output | — |
