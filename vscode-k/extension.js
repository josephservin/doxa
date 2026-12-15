// VS Code support for K: commands to check, build and run a K file with kc,
// and kc's errors in the Problems panel (on open and on save).
'use strict';
const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const path = require('path');

let diagnostics;
let output;
// for each checked file, the files its last check reported errors in
const reported = new Map();

// kc: the setting, else kc/build/kc in a workspace folder or one of the
// parent folders of the file, else kc on the PATH
function compilerPath(file) {
  const configured = vscode.workspace.getConfiguration('k').get('compilerPath');
  if (configured) {
    return configured;
  }
  const starts = (vscode.workspace.workspaceFolders || []).map(f => f.uri.fsPath);
  if (file) {
    starts.push(path.dirname(file));
  }
  for (const start of starts) {
    for (let dir = start; ; dir = path.dirname(dir)) {
      for (const candidate of [path.join(dir, 'kc', 'build', 'kc'), path.join(dir, 'build', 'kc')]) {
        if (fs.existsSync(candidate)) {
          return candidate;
        }
      }
      if (path.dirname(dir) === dir) {
        break;
      }
    }
  }
  return 'kc';
}

function includeArgs() {
  const dirs = vscode.workspace.getConfiguration('k').get('includeDirs') || [];
  return dirs.flatMap(d => ['-I', d]);
}

// file.k:12: error: message   (the file as kc was given it, or a library path)
const ERROR = /^(.*\.k):(\d+): (error|warning): (.*)$/;

function publish(source, text) {
  const byFile = new Map();
  for (const line of text.split('\n')) {
    const m = ERROR.exec(line);
    if (!m) {
      continue;
    }
    const file = path.isAbsolute(m[1]) ? m[1] : path.resolve(path.dirname(source), m[1]);
    const lineNo = Math.max(0, parseInt(m[2], 10) - 1);
    const d = new vscode.Diagnostic(
      new vscode.Range(lineNo, 0, lineNo, Number.MAX_SAFE_INTEGER),
      m[4],
      m[3] === 'warning' ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Error);
    d.source = 'kc';
    if (!byFile.has(file)) {
      byFile.set(file, []);
    }
    byFile.get(file).push(d);
  }
  for (const file of reported.get(source) || [source]) {
    diagnostics.delete(vscode.Uri.file(file));
  }
  diagnostics.delete(vscode.Uri.file(source));
  for (const [file, ds] of byFile) {
    diagnostics.set(vscode.Uri.file(file), ds);
  }
  reported.set(source, [...byFile.keys()]);
  return byFile.size === 0;
}

function kc(args, file, done) {
  const exe = compilerPath(file);
  cp.execFile(exe, args, { cwd: path.dirname(file), timeout: 120000 }, (err, stdout, stderr) => {
    if (err && err.code === 'ENOENT') {
      vscode.window.showErrorMessage(
        `kc not found (${exe}). Build it with "make" in kc/, or set "k.compilerPath".`);
      return;
    }
    done(err, (stdout || '') + (stderr || ''));
  });
}

function currentKFile() {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'k') {
    vscode.window.showWarningMessage('Open a K file (.k) first.');
    return undefined;
  }
  return editor.document;
}

// Library modules (no main) are checked with --check only for their errors
function isMissingMain(text) {
  return /the main module must define main/.test(text);
}

function check(doc, quiet) {
  kc([doc.fileName, '--check', ...includeArgs()], doc.fileName, (err, text) => {
    const clean = publish(doc.fileName, text.split('\n').filter(l => !isMissingMain(l)).join('\n'));
    if (!quiet) {
      if (clean) {
        vscode.window.setStatusBarMessage('$(check) K: no errors', 4000);
      } else {
        vscode.commands.executeCommand('workbench.actions.view.problems');
      }
    }
  });
}

async function build(doc) {
  await doc.save();
  output.clear();
  output.show(true);
  const args = [doc.fileName, ...includeArgs()];
  output.appendLine(`kc ${args.join(' ')}`);
  kc(args, doc.fileName, (err, text) => {
    output.append(text);
    publish(doc.fileName, text);
    output.appendLine(err ? 'build failed' : 'built');
  });
}

async function run(doc) {
  await doc.save();
  const exe = compilerPath(doc.fileName);
  let term = vscode.window.terminals.find(t => t.name === 'K');
  if (!term) {
    term = vscode.window.createTerminal('K');
  }
  term.show(true);
  const q = s => `'${s.replace(/'/g, `'\\''`)}'`;
  const inc = includeArgs().map(q).join(' ');
  term.sendText(`cd ${q(path.dirname(doc.fileName))} && ${q(exe)} ${q(doc.fileName)} ${inc} --run`);
  check(doc, true);
}

async function emitLLVM(doc) {
  await doc.save();
  const base = path.join(path.dirname(doc.fileName), path.basename(doc.fileName, '.k'));
  kc([doc.fileName, '--emit-llvm', '-o', base, ...includeArgs()], doc.fileName, async (err, text) => {
    if (err) {
      publish(doc.fileName, text);
      vscode.window.showErrorMessage('K: the file has errors');
      return;
    }
    const ir = await vscode.workspace.openTextDocument(base + '.ll');
    vscode.window.showTextDocument(ir, vscode.ViewColumn.Beside);
  });
}

function activate(context) {
  diagnostics = vscode.languages.createDiagnosticCollection('k');
  output = vscode.window.createOutputChannel('K');
  const withDoc = f => () => {
    const doc = currentKFile();
    if (doc) {
      f(doc);
    }
  };
  context.subscriptions.push(
    diagnostics,
    output,
    vscode.commands.registerCommand('k.check', withDoc(async doc => { await doc.save(); check(doc, false); })),
    vscode.commands.registerCommand('k.build', withDoc(build)),
    vscode.commands.registerCommand('k.run', withDoc(run)),
    vscode.commands.registerCommand('k.emitLLVM', withDoc(emitLLVM)),
    vscode.workspace.onDidSaveTextDocument(doc => {
      if (doc.languageId === 'k' && vscode.workspace.getConfiguration('k').get('checkOnSave')) {
        check(doc, true);
      }
    }),
    vscode.workspace.onDidOpenTextDocument(doc => {
      if (doc.languageId === 'k' && vscode.workspace.getConfiguration('k').get('checkOnSave')) {
        check(doc, true);
      }
    }));
  for (const doc of vscode.workspace.textDocuments) {
    if (doc.languageId === 'k') {
      check(doc, true);
    }
  }
}

function deactivate() {}

module.exports = { activate, deactivate };
