// VS Code support for Edoxa: commands to check, build and run a Edoxa file with edoxac,
// and edoxac's errors in the Problems panel (on open and on save).
'use strict';
const vscode = require('vscode');
const cp = require('child_process');
const fs = require('fs');
const path = require('path');
const os = require('os');

let diagnostics;
let output;
// for each checked file, the files its last check reported errors in
const reported = new Map();

// edoxac: the setting, else edoxac/build/edoxac in a workspace folder or one of the
// parent folders of the file, else edoxac on the PATH
function compilerPath(file) {
  const configured = vscode.workspace.getConfiguration('edoxa').get('compilerPath');
  if (configured) {
    return configured;
  }
  const starts = (vscode.workspace.workspaceFolders || []).map(f => f.uri.fsPath);
  if (file) {
    starts.push(path.dirname(file));
  }
  for (const start of starts) {
    for (let dir = start; ; dir = path.dirname(dir)) {
      for (const candidate of [path.join(dir, 'edoxac', 'build', 'edoxac'), path.join(dir, 'build', 'edoxac')]) {
        if (fs.existsSync(candidate)) {
          return candidate;
        }
      }
      if (path.dirname(dir) === dir) {
        break;
      }
    }
  }
  return 'edoxac';
}

function includeArgs() {
  const dirs = vscode.workspace.getConfiguration('edoxa').get('includeDirs') || [];
  return dirs.flatMap(d => ['-I', d]);
}

// file.edoxa:12: error: message   (the file as edoxac was given it, or a library path)
const ERROR = /^(.*\.(?:edoxa|k)):(\d+): (error|warning): (.*)$/;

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
    d.source = 'edoxac';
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

function edoxac(args, file, done) {
  const exe = compilerPath(file);
  cp.execFile(exe, args, { cwd: path.dirname(file), timeout: 120000 }, (err, stdout, stderr) => {
    if (err && err.code === 'ENOENT') {
      vscode.window.showErrorMessage(
        `edoxac not found (${exe}). Build it with "make" in edoxac/, or set "edoxa.compilerPath".`);
      return;
    }
    done(err, (stdout || '') + (stderr || ''));
  });
}

function currentEdoxaFile() {
  const editor = vscode.window.activeTextEditor;
  if (!editor || editor.document.languageId !== 'edoxa') {
    vscode.window.showWarningMessage('Open a Edoxa file (.edoxa) first.');
    return undefined;
  }
  return editor.document;
}

// Library modules (no main) are checked with --check only for their errors
function isMissingMain(text) {
  return /the main module must define main/.test(text);
}

function check(doc, quiet) {
  edoxac([doc.fileName, '--check', ...includeArgs()], doc.fileName, (err, text) => {
    const clean = publish(doc.fileName, text.split('\n').filter(l => !isMissingMain(l)).join('\n'));
    if (!quiet) {
      if (clean) {
        vscode.window.setStatusBarMessage('$(check) Edoxa: no errors', 4000);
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
  output.appendLine(`edoxac ${args.join(' ')}`);
  edoxac(args, doc.fileName, (err, text) => {
    output.append(text);
    publish(doc.fileName, text);
    output.appendLine(err ? 'build failed' : 'built');
  });
}

async function run(doc) {
  await doc.save();
  const exe = compilerPath(doc.fileName);
  let term = vscode.window.terminals.find(t => t.name === 'Edoxa');
  if (!term) {
    term = vscode.window.createTerminal('Edoxa');
  }
  term.show(true);
  const q = s => `'${s.replace(/'/g, `'\\''`)}'`;
  const inc = includeArgs().map(q).join(' ');
  term.sendText(`cd ${q(path.dirname(doc.fileName))} && ${q(exe)} ${q(doc.fileName)} ${inc} --run`);
  check(doc, true);
}

async function emitLLVM(doc) {
  await doc.save();
  const base = path.join(path.dirname(doc.fileName), path.basename(doc.fileName, path.extname(doc.fileName)));
  edoxac([doc.fileName, '--emit-llvm', '-o', base, ...includeArgs()], doc.fileName, async (err, text) => {
    if (err) {
      publish(doc.fileName, text);
      vscode.window.showErrorMessage('Edoxa: the file has errors');
      return;
    }
    const ir = await vscode.workspace.openTextDocument(base + '.ll');
    vscode.window.showTextDocument(ir, vscode.ViewColumn.Beside);
  });
}

// ---- debugging, through lldb-dap ---------------------------------------------

function execFileP(file, args, opts) {
  return new Promise(resolve => {
    cp.execFile(file, args, opts || {}, (err, stdout, stderr) => resolve({ err, out: (stdout || '') + (stderr || '') }));
  });
}

// lldb-dap: the setting, else Xcode's (xcrun), else on the PATH
async function lldbDapPath() {
  const configured = vscode.workspace.getConfiguration('edoxa').get('lldbDapPath');
  if (configured) {
    return configured;
  }
  if (process.platform === 'darwin') {
    const r = await execFileP('xcrun', ['-f', 'lldb-dap']);
    if (!r.err && r.out.trim()) {
      return r.out.trim().split('\n')[0];
    }
  }
  return 'lldb-dap';
}

// edoxa_lldb.py, next to the compiler: debug/ in the source tree, or
// share/edoxa/debug/ in an installation
async function lldbScript(exe) {
  if (!path.isAbsolute(exe)) {
    const r = await execFileP('/bin/sh', ['-c', 'command -v "$0"', exe]);
    exe = r.out.trim();
  }
  if (!exe) {
    return undefined;
  }
  exe = fs.realpathSync(exe);
  const bin = path.dirname(exe);
  for (const p of [path.join(bin, '..', 'debug', 'edoxa_lldb.py'), path.join(bin, '..', 'share', 'edoxa', 'debug', 'edoxa_lldb.py')]) {
    if (fs.existsSync(p)) {
      return p;
    }
  }
  return undefined;
}

// Compile file with -g into a folder of temporary files; the program's path
async function buildForDebugging(file) {
  const dir = path.join(os.tmpdir(), 'edoxa-debug');
  fs.mkdirSync(dir, { recursive: true });
  const program = path.join(dir, path.basename(file, path.extname(file)));
  const exe = compilerPath(file);
  output.appendLine(`edoxac -g ${file}`);
  const r = await execFileP(exe, [file, '-g', '-o', program, ...includeArgs()], { cwd: path.dirname(file), timeout: 120000 });
  publish(file, r.out);
  if (r.err) {
    output.appendLine(r.out);
    vscode.window.showErrorMessage(r.err.code === 'ENOENT' ? `edoxac not found (${exe})` : 'Edoxa: the file has errors');
    return undefined;
  }
  return program;
}

// A launch configuration of type edoxa:
//   { "type": "edoxa", "request": "launch", "name": "...", "source": "${file}",
//     "args": [], "cwd": "${fileDirname}", "stopOnEntry": false }
// or "program" for a program already compiled with edoxac -g. It becomes
// lldb-dap's own launch request, with the Edoxa commands of edoxa_lldb.py.
const debugConfigurations = {
  resolveDebugConfiguration(folder, config) {
    if (!config.type && !config.request && !config.name) {
      const doc = vscode.window.activeTextEditor && vscode.window.activeTextEditor.document;
      if (!doc || doc.languageId !== 'edoxa') {
        return undefined;
      }
      config = { type: 'edoxa', request: 'launch', name: 'Debug Edoxa file', source: doc.fileName };
    }
    return config;
  },
  async resolveDebugConfigurationWithSubstitutedVariables(folder, config) {
    if (!config.program) {
      const source = config.source || (vscode.window.activeTextEditor && vscode.window.activeTextEditor.document.fileName);
      if (!source || !/\.(edoxa|k)$/.test(source)) {
        vscode.window.showErrorMessage('Edoxa: give "source" (a .edoxa file) or "program" in the launch configuration');
        return undefined;
      }
      const doc = vscode.workspace.textDocuments.find(d => d.fileName === source);
      if (doc && doc.isDirty) {
        await doc.save();
      }
      config.program = await buildForDebugging(source);
      if (!config.program) {
        return undefined;
      }
      config.cwd = config.cwd || path.dirname(source);
    }
    const script = await lldbScript(compilerPath(config.source || config.program));
    if (script) {
      config.initCommands = [`command script import "${script}"`, ...(config.initCommands || [])];
    } else {
      output.appendLine('edoxa_lldb.py not found: debugging without the Edoxa commands');
    }
    config.args = config.args || [];
    return config;
  }
};

async function debugFile(doc) {
  await doc.save();
  const folder = vscode.workspace.getWorkspaceFolder(doc.uri);
  vscode.debug.startDebugging(folder, { type: 'edoxa', request: 'launch', name: `Debug ${path.basename(doc.fileName)}`, source: doc.fileName });
}

function activate(context) {
  diagnostics = vscode.languages.createDiagnosticCollection('edoxa');
  output = vscode.window.createOutputChannel('Edoxa');
  const withDoc = f => () => {
    const doc = currentEdoxaFile();
    if (doc) {
      f(doc);
    }
  };
  context.subscriptions.push(
    diagnostics,
    output,
    vscode.commands.registerCommand('edoxa.check', withDoc(async doc => { await doc.save(); check(doc, false); })),
    vscode.commands.registerCommand('edoxa.build', withDoc(build)),
    vscode.commands.registerCommand('edoxa.run', withDoc(run)),
    vscode.commands.registerCommand('edoxa.emitLLVM', withDoc(emitLLVM)),
    vscode.commands.registerCommand('edoxa.debug', withDoc(debugFile)),
    vscode.debug.registerDebugConfigurationProvider('edoxa', debugConfigurations),
    vscode.debug.registerDebugAdapterDescriptorFactory('edoxa', {
      async createDebugAdapterDescriptor() {
        return new vscode.DebugAdapterExecutable(await lldbDapPath(), []);
      }
    }),
    vscode.workspace.onDidSaveTextDocument(doc => {
      if (doc.languageId === 'edoxa' && vscode.workspace.getConfiguration('edoxa').get('checkOnSave')) {
        check(doc, true);
      }
    }),
    vscode.workspace.onDidOpenTextDocument(doc => {
      if (doc.languageId === 'edoxa' && vscode.workspace.getConfiguration('edoxa').get('checkOnSave')) {
        check(doc, true);
      }
    }));
  for (const doc of vscode.workspace.textDocuments) {
    if (doc.languageId === 'edoxa') {
      check(doc, true);
    }
  }
}

function deactivate() {}

module.exports = { activate, deactivate };
