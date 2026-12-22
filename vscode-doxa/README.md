# Doxa Language for VS Code

Support for Doxa, a logic programming language for agents based on λProlog and
the π-calculus (see `../doxagrammar.md` and `../dokumentation/`).

## Features

- **Highlighting** of Doxa's syntax:
  - declarations (`module`, `kind ... ::=`, `type`, `func`, `foreign`, `mode`), with the names they declare;
  - clause heads;
  - agent, system and model blocks, whose keywords are ordinary names elsewhere (`believe`, `action`, `desire`, `intend`, `pre`, `post`, `when`, `promotes`, `prefer`, `on`, ...);
  - quantifiers and control (`pi`, `sigma`, `nu`, `not`, `if`/`then`/`else`, `forall`, `once`);
  - process operators (`!`, `?`, `|`, `spawn`, `bang`, `tau`, `after`, `stop`);
  - variables, binders (`X\`), the predicates, functions and constructors of the whole standard library;
  - nominals (`@a`, `@a(F)`);
  - strings with `printf` placeholders, numbers, `--` and `/* */` comments.
- **Editing:**
  - comment toggling (`Cmd+/` gives `--`);
  - bracket matching and auto-closing;
  - indentation after `:-`, `-->`, `::=` and `{`;
  - folding between `-- -----` separator lines.
- **Snippets:** `module`, `main`, `pred`, `func`, `mode` (a mode declaration, checked by the compiler), `kind`, `dcg`, `agent`, `template`, `on`, `ask` (request with a reply channel), `server`, `solutions`, `if`, `forall`.
- **Commands** (Command Palette, the editor title bar, keys):
  - `Doxa: Check File`: `doxac --check`; errors go to the Problems panel;
  - `Doxa: Build File` (`Shift+F5`): compile to an executable next to the file (named after the module);
  - `Doxa: Run File` (`F5`): compile and run in the `Doxa` terminal;
  - `Doxa: Show LLVM IR`: the generated LLVM IR, beside the source.
- **Debugging** (`Doxa: Debug File`, or the bug button in the editor title bar): the file is
  compiled with `doxac -g` and run under LLDB through `lldb-dap`. Breakpoints are set in the
  gutter of `.doxa` files, as in any language; the call stack shows Doxa lines, and the
  variables of a clause show Doxa values (`"a"`, `[1, 2]`, `_10` for an unbound variable). The
  commands of `doxa-lldb` work in the Debug Console: `doxa step`, `doxa next`, `doxa finish`,
  `doxa where`, `doxa vars`, `doxa processes`, `doxa errors`, and `b path/3` for every clause
  of a predicate.
- **Errors on save:** every Doxa file is checked with `doxac --check` when it is opened or saved, and the compiler's errors are shown in the editor and the Problems panel.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `doxa.compilerPath` | empty | the path to `doxac`. Empty means: `doxac/build/doxac` in the workspace folder or one of the file's parent folders, then `doxac` on the `PATH`. |
| `doxa.checkOnSave` | `true` | check Doxa files when they are opened and saved |
| `doxa.includeDirs` | `[]` | extra directories for accumulated modules (`doxac -I`) |
| `doxa.lldbDapPath` | empty | the path to `lldb-dap`. Empty means: Xcode's (`xcrun -f lldb-dap`) on macOS, then `lldb-dap` on the `PATH`. |

## Debugging

`lldb-dap` comes with Xcode (macOS) and with LLVM 18 or later (Linux: the `lldb` package);
no other extension is needed. On macOS, LLDB may first ask for permission to control
programs: allow it, or turn on Developer Mode (`DevToolsSecurity -enable`).

`F5` runs the file without the debugger. To debug with `F5` instead, or to give the program
arguments, add a configuration to `.vscode/launch.json` (Run and Debug, *create a launch.json
file*, *Doxa (LLDB)*):

```json
{
  "type": "doxa",
  "request": "launch",
  "name": "Debug Doxa file",
  "source": "${file}",
  "args": ["--workers", "2"]
}
```

`source` is compiled with `-g` for each session; `program` instead names a program already
compiled with `doxac -g`. `cwd`, `stopOnEntry` and `initCommands` (more LLDB commands) are
optional.

`npm run test-debugger` checks the whole path (compile, launch, breakpoint, stack, variables,
a Doxa command) without VS Code.

## Installing

The compiler must be built (`cd ../doxac && make`) or installed (`make install`) first.

1. **From a VSIX file.** Run `npx @vscode/vsce package` in this folder, which makes `doxa-language-0.3.0.vsix`. In VS Code, open the Extensions view, then use `...` > *Install from VSIX...* and choose that file.
2. **For development.** Open this folder in VS Code and press `F5`. A new VS Code window starts with the extension loaded.

## Changing the highlighting

`syntaxes/doxa.tmLanguage.json` is made by `tools/make-grammar.js`, which takes the
names of the library from `../doxac/lib`. After changing either:

```sh
npm run grammar
npm install && npm test    # compares every Doxa file of the project with doxac's lexer
```

## Files and the former `.k` extension

The extension recognises `.doxa` files only. The language used to be called K
and its files ended in `.k`; the compiler still accepts them. Other tools also
use `.k` (the K Framework, kdb+/q), so the extension does not claim it. To
highlight old `.k` files as Doxa in a workspace, add to `.vscode/settings.json`:

```json
{ "files.associations": { "*.k": "doxa" } }
```

## Without the extension

`../.vscode/tasks.json` defines the tasks *Doxa: check file*, *Doxa: build file*,
*Doxa: run file*, *Doxa: build the compiler* and *Doxa: run the test suites*
(Terminal > Run Task). They use the same error matcher, so doxac's errors
reach the Problems panel even without the extension.
