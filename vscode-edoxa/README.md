# Edoxa Language for VS Code

Support for Edoxa, a logic programming language for agents based on λProlog and
the π-calculus (see `../edoxagrammar.md` and `../dokumentation/`).

## Features

- **Highlighting** of Edoxa's syntax:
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
  - `Edoxa: Check File`: `edoxac --check`; errors go to the Problems panel;
  - `Edoxa: Build File` (`Shift+F5`): compile to an executable next to the file (named after the module);
  - `Edoxa: Run File` (`F5`): compile and run in the `Edoxa` terminal;
  - `Edoxa: Show LLVM IR`: the generated LLVM IR, beside the source.
- **Debugging** (`Edoxa: Debug File`, or the bug button in the editor title bar): the file is
  compiled with `edoxac -g` and run under LLDB through `lldb-dap`. Breakpoints are set in the
  gutter of `.edoxa` files, as in any language; the call stack shows Edoxa lines, and the
  variables of a clause show Edoxa values (`"a"`, `[1, 2]`, `_10` for an unbound variable). The
  commands of `edoxa-lldb` work in the Debug Console: `edoxa step`, `edoxa next`, `edoxa finish`,
  `edoxa where`, `edoxa vars`, `edoxa processes`, `edoxa errors`, and `b path/3` for every clause
  of a predicate.
- **Errors on save:** every Edoxa file is checked with `edoxac --check` when it is opened or saved, and the compiler's errors are shown in the editor and the Problems panel.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `edoxa.compilerPath` | empty | the path to `edoxac`. Empty means: `edoxac/build/edoxac` in the workspace folder or one of the file's parent folders, then `edoxac` on the `PATH`. |
| `edoxa.checkOnSave` | `true` | check Edoxa files when they are opened and saved |
| `edoxa.includeDirs` | `[]` | extra directories for accumulated modules (`edoxac -I`) |
| `edoxa.lldbDapPath` | empty | the path to `lldb-dap`. Empty means: Xcode's (`xcrun -f lldb-dap`) on macOS, then `lldb-dap` on the `PATH`. |

## Debugging

`lldb-dap` comes with Xcode (macOS) and with LLVM 18 or later (Linux: the `lldb` package);
no other extension is needed. On macOS, LLDB may first ask for permission to control
programs: allow it, or turn on Developer Mode (`DevToolsSecurity -enable`).

`F5` runs the file without the debugger. To debug with `F5` instead, or to give the program
arguments, add a configuration to `.vscode/launch.json` (Run and Debug, *create a launch.json
file*, *Edoxa (LLDB)*):

```json
{
  "type": "edoxa",
  "request": "launch",
  "name": "Debug Edoxa file",
  "source": "${file}",
  "args": ["--workers", "2"]
}
```

`source` is compiled with `-g` for each session; `program` instead names a program already
compiled with `edoxac -g`. `cwd`, `stopOnEntry` and `initCommands` (more LLDB commands) are
optional.

`npm run test-debugger` checks the whole path (compile, launch, breakpoint, stack, variables,
a Edoxa command) without VS Code.

## Installing

The compiler must be built (`cd ../edoxac && make`) or installed (`make install`) first.

1. **From a VSIX file.** Run `npx @vscode/vsce package` in this folder, which makes `edoxa-language-0.3.0.vsix`. In VS Code, open the Extensions view, then use `...` > *Install from VSIX...* and choose that file.
2. **For development.** Open this folder in VS Code and press `F5`. A new VS Code window starts with the extension loaded.

## Changing the highlighting

`syntaxes/edoxa.tmLanguage.json` is made by `tools/make-grammar.js`, which takes the
names of the library from `../edoxac/lib`. After changing either:

```sh
npm run grammar
npm install && npm test    # compares every Edoxa file of the project with edoxac's lexer
```

## Files and the former `.k` extension

The extension recognises `.edoxa` files only. The language used to be called K
and its files ended in `.k`; the compiler still accepts them. Other tools also
use `.k` (the K Framework, kdb+/q), so the extension does not claim it. To
highlight old `.k` files as Edoxa in a workspace, add to `.vscode/settings.json`:

```json
{ "files.associations": { "*.k": "edoxa" } }
```

## Without the extension

`../.vscode/tasks.json` defines the tasks *Edoxa: check file*, *Edoxa: build file*,
*Edoxa: run file*, *Edoxa: build the compiler* and *Edoxa: run the test suites*
(Terminal > Run Task). They use the same error matcher, so edoxac's errors
reach the Problems panel even without the extension.
