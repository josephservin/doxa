# K Language for VS Code

Support for K, a logic programming language for agents based on λProlog and
the π-calculus (see `../kgrammar.md` and `../dokumentation/`).

## Features

- **Highlighting** of K's syntax:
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
  - `K: Check File`: `kc --check`; errors go to the Problems panel;
  - `K: Build File` (`Shift+F5`): compile to an executable next to the file (named after the module);
  - `K: Run File` (`F5`): compile and run in the `K` terminal;
  - `K: Show LLVM IR`: the generated LLVM IR, beside the source.
- **Errors on save:** every K file is checked with `kc --check` when it is opened or saved, and kc's errors are shown in the editor and the Problems panel.

## Settings

| Setting | Default | Meaning |
|---|---|---|
| `k.compilerPath` | empty | the path to `kc`. Empty means: `kc/build/kc` in the workspace folder or one of the file's parent folders, then `kc` on the `PATH`. |
| `k.checkOnSave` | `true` | check K files when they are opened and saved |
| `k.includeDirs` | `[]` | extra directories for accumulated modules (`kc -I`) |

## Installing

The compiler must be built first: `cd ../kc && make`.

1. **From a VSIX file.** Run `npx @vscode/vsce package` in this folder, which makes `k-language-0.1.2.vsix`. In VS Code, open the Extensions view, then use `...` > *Install from VSIX...* and choose that file.
2. **For development.** Open this folder in VS Code and press `F5`. A new VS Code window starts with the extension loaded.

## Other uses of `.k`

The K Framework (Runtime Verification) also uses `.k`. If its extension is
installed, choose this one for a workspace in `.vscode/settings.json`:

```json
{ "files.associations": { "*.k": "k" } }
```

## Without the extension

`../.vscode/tasks.json` defines the tasks *K: check file*, *K: build file*,
*K: run file*, *K: build the compiler* and *K: run the test suites*
(Terminal > Run Task). They use the same error matcher, so kc's errors
reach the Problems panel even without the extension.
