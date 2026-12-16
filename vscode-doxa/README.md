# Doxa Language for VS Code

Support for Doxa, a logic programming language for agents based on λProlog and
the π-calculus (see `../doxagrammar.md` and `../dokumentation/`).

## Features

- **Highlighting** of Doxa's syntax:
  - declarations (`module`, `kind ... ::=`, `type`, `func`, `foreign`), with the names they declare;
  - clause heads;
  - agent blocks and their keywords (`believe`, `action`, `desire`, `intend`, `pre`, `post`, `when`, `promotes`, `prefer`, `on`, ...);
  - quantifiers and control (`pi`, `sigma`, `nu`, `not`, `if`/`then`/`else`, `forall`, `once`);
  - process operators (`!`, `?`, `|`, `spawn`, `bang`, `tau`, `stop`);
  - variables, binders (`X\`), built-in and library predicates (including `kelsen`, `ihl`, `hybrid`, `karo`, `cl`, `bratman`);
  - nominals (`@a`, `@a(F)`) and the constructors of IHL formulas, models and norms (`iprop`, `idia_act`, `to_do`, `obliged`, ...);
  - strings with `printf` placeholders, numbers, `--` and `/* */` comments.
- **Editing:**
  - comment toggling (`Cmd+/` gives `--`);
  - bracket matching and auto-closing;
  - indentation after `:-`, `-->`, `::=` and `{`;
  - folding between `-- -----` separator lines.
- **Snippets:** `module`, `main`, `pred`, `func`, `kind`, `dcg`, `agent`, `template`, `on`, `ask` (request with a reply channel), `server`, `solutions`, `if`, `forall`.
- **Commands** (Command Palette, the editor title bar, keys):
  - `Doxa: Check File`: `doxac --check`; errors go to the Problems panel;
  - `Doxa: Build File` (`Shift+F5`): compile to an executable next to the file (named after the module);
  - `Doxa: Run File` (`F5`): compile and run in the `Doxa` terminal;
  - `Doxa: Show LLVM IR`: the generated LLVM IR, beside the source.
- **Errors on save:** every Doxa file is checked with `doxac --check` when it is opened or saved, and the compiler's errors are shown in the editor and the Problems panel.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `doxa.compilerPath` | empty | the path to `doxac`. Empty means: `doxac/build/doxac` in the workspace folder or one of the file's parent folders, then `doxac` on the `PATH`. |
| `doxa.checkOnSave` | `true` | check Doxa files when they are opened and saved |
| `doxa.includeDirs` | `[]` | extra directories for accumulated modules (`doxac -I`) |

## Installing

The compiler must be built first: `cd ../doxac && make`.

1. **From a VSIX file.** Run `npx @vscode/vsce package` in this folder, which makes `doxa-language-0.2.0.vsix`. In VS Code, open the Extensions view, then use `...` > *Install from VSIX...* and choose that file.
2. **For development.** Open this folder in VS Code and press `F5`. A new VS Code window starts with the extension loaded.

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
