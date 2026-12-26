#!/usr/bin/env node
// Minimal Language Server Protocol (LSP) server for Edoxa.
// Zero external dependencies; speaks Content-Length JSON-RPC over stdio.
//
// Provides:
//   - Diagnostics (via `edoxac --check` on open/save)
//   - Document symbols (module, kind, type, func, mode, foreign, macro, agent, template, system, model)
//   - Go to definition (current file + accumulated modules / edoxac/lib)
//   - Hover (declared signature + leading doc comment)
//   - Completion (keywords + in-scope declared symbols)
'use strict';

const cp = require('child_process');
const fs = require('fs');
const path = require('path');
const { fileURLToPath, pathToFileURL } = require('url');

const KEYWORDS = [
  'module', 'accumulate', 'kind', 'type', 'func', 'mode', 'foreign', 'macro', 'extern',
  'agent', 'template', 'system', 'model', 'norm', 'precedence', 'desire',
  'believe', 'unknown', 'action', 'goal', 'value', 'prefer', 'intend',
  'if', 'then', 'else', 'once', 'not', 'pi', 'sigma', 'spawn', 'bang', 'nu',
  'in', 'out', 'det', 'semidet', 'nondet', 'multi', 'failure', 'o', 'int', 'real', 'string', 'list',
];

const DECL_RE = /^\s*(module|kind|type|func|mode|foreign|macro|agent|template|system|model)\s+(?:(?:native)\s+)?(?:"[^"]*"\s+)?([a-zA-Z_][a-zA-Z0-9_]*)/;
const ERROR_RE = /^(.*\.(?:edoxa|k)):(\d+): (error|warning): (.*)$/;

const docs = new Map(); // uri -> text
let rootDir = process.cwd();
let compilerOverride = '';
let includeDirs = [];

function sendMessage(msg) {
  const body = Buffer.from(JSON.stringify(msg), 'utf8');
  process.stdout.write(`Content-Length: ${body.length}\r\n\r\n`);
  process.stdout.write(body);
}

function sendResponse(req, result) {
  sendMessage({ jsonrpc: '2.0', id: req.id, result });
}

function sendNotification(method, params) {
  sendMessage({ jsonrpc: '2.0', method, params });
}

function uriToPath(uri) {
  try {
    return fileURLToPath(uri);
  } catch {
    return uri;
  }
}

function findCompiler(file) {
  if (compilerOverride && fs.existsSync(compilerOverride)) return compilerOverride;
  const starts = [];
  if (file) starts.push(path.dirname(file));
  starts.push(rootDir, path.resolve(__dirname, '..'));
  for (const start of starts) {
    for (let dir = start; ; dir = path.dirname(dir)) {
      for (const cand of [
        path.join(dir, 'edoxac', 'build', 'edoxac'),
        path.join(dir, 'build', 'edoxac'),
      ]) {
        if (fs.existsSync(cand)) return cand;
      }
      if (path.dirname(dir) === dir) break;
    }
  }
  return 'edoxac';
}

function findLibDir(file) {
  const comp = findCompiler(file);
  if (path.isAbsolute(comp)) {
    const c1 = path.resolve(path.dirname(comp), '..', 'lib');
    if (fs.existsSync(c1)) return c1;
    const c2 = path.resolve(path.dirname(comp), '..', 'share', 'edoxa', 'lib');
    if (fs.existsSync(c2)) return c2;
  }
  const c3 = path.join(rootDir, 'edoxac', 'lib');
  return fs.existsSync(c3) ? c3 : '';
}

function indexFile(text, filePath) {
  const lines = text.split('\n');
  const symbols = [];
  const imports = [];
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const accM = /^\s*accumulate\s+([^.]+)\./.exec(line);
    if (accM) {
      for (const part of accM[1].split(',')) {
        const mod = part.trim();
        if (mod) imports.push(mod);
      }
    }
    const m = DECL_RE.exec(line);
    if (!m) continue;
    const kind = m[1];
    const name = m[2];
    const col = line.indexOf(name);
    // Collect immediately preceding `--` comment lines for hover docs
    const comments = [];
    for (let j = i - 1; j >= 0 && comments.length < 6; j--) {
      const cm = /^\s*--\s?(.*)$/.exec(lines[j]);
      if (!cm) break;
      comments.unshift(cm[1]);
    }
    symbols.push({
      kind,
      name,
      file: filePath,
      line: i,
      col: col >= 0 ? col : 0,
      endCol: (col >= 0 ? col : 0) + name.length,
      signature: line.trim(),
      doc: comments.join('\n').trim(),
    });
  }
  return { symbols, imports };
}

function wordAt(text, pos) {
  const lines = text.split('\n');
  const line = lines[pos.line] || '';
  const isWord = ch => /[a-zA-Z0-9_]/.test(ch);
  let s = pos.character;
  let e = pos.character;
  while (s > 0 && isWord(line[s - 1])) s--;
  while (e < line.length && isWord(line[e])) e++;
  return line.slice(s, e);
}

function collectSymbols(uri) {
  const filePath = uriToPath(uri);
  const text = docs.get(uri) || (fs.existsSync(filePath) ? fs.readFileSync(filePath, 'utf8') : '');
  const idx = indexFile(text, filePath);
  const all = [...idx.symbols];
  const libDir = findLibDir(filePath);
  const dirs = [path.dirname(filePath), ...includeDirs];
  if (libDir) dirs.push(libDir);
  const seen = new Set([filePath]);
  for (const mod of idx.imports) {
    for (const d of dirs) {
      const p = path.join(d, mod + '.edoxa');
      if (!seen.has(p) && fs.existsSync(p)) {
        seen.add(p);
        try {
          const mText = fs.readFileSync(p, 'utf8');
          all.push(...indexFile(mText, p).symbols);
        } catch {}
        break;
      }
    }
  }
  return all;
}

function lspSymbolKind(k) {
  switch (k) {
    case 'module': return 2;   // Module
    case 'kind': return 23;    // Struct / Type
    case 'agent':
    case 'template':
    case 'system':
    case 'model': return 5;    // Class
    case 'func':
    case 'type':
    case 'macro':
    case 'foreign': return 12; // Function
    default: return 13;        // Variable
  }
}

function publishDiagnostics(uri) {
  const file = uriToPath(uri);
  if (!file.endsWith('.edoxa') && !file.endsWith('.k')) return;
  const compiler = findCompiler(file);
  const args = [file, '--check'];
  for (const d of includeDirs) args.push('-I', d);
  cp.execFile(compiler, args, { cwd: path.dirname(file), timeout: 30000 }, (_err, stdout, stderr) => {
    const out = (stdout || '') + (stderr || '');
    const diags = [];
    for (const line of out.split('\n')) {
      if (/the main module must define main/.test(line)) continue;
      const m = ERROR_RE.exec(line);
      if (!m) continue;
      const lineNo = Math.max(0, parseInt(m[2], 10) - 1);
      diags.push({
        range: {
          start: { line: lineNo, character: 0 },
          end: { line: lineNo, character: 200 },
        },
        severity: m[3] === 'warning' ? 2 : 1,
        source: 'edoxac',
        message: m[4],
      });
    }
    sendNotification('textDocument/publishDiagnostics', { uri, diagnostics: diags });
  });
}

function handleMessage(msg) {
  if (msg.method === 'initialize') {
    const p = msg.params || {};
    if (p.rootUri) rootDir = uriToPath(p.rootUri);
    else if (p.rootPath) rootDir = p.rootPath;
    if (p.initializationOptions) {
      compilerOverride = p.initializationOptions.compilerPath || '';
      includeDirs = p.initializationOptions.includeDirs || [];
    }
    sendResponse(msg, {
      capabilities: {
        textDocumentSync: 1, // Full
        hoverProvider: true,
        definitionProvider: true,
        documentSymbolProvider: true,
        completionProvider: { triggerCharacters: ['.'] },
      },
      serverInfo: { name: 'edoxa-lsp', version: '0.1.0' },
    });
    return;
  }

  if (msg.method === 'shutdown') {
    sendResponse(msg, null);
    return;
  }

  if (msg.method === 'exit') {
    process.exit(0);
  }

  if (msg.method === 'textDocument/didOpen') {
    const td = msg.params.textDocument;
    docs.set(td.uri, td.text);
    publishDiagnostics(td.uri);
    return;
  }

  if (msg.method === 'textDocument/didChange') {
    const td = msg.params.textDocument;
    if (msg.params.contentChanges && msg.params.contentChanges.length) {
      docs.set(td.uri, msg.params.contentChanges[msg.params.contentChanges.length - 1].text);
    }
    return;
  }

  if (msg.method === 'textDocument/didSave') {
    const td = msg.params.textDocument;
    const f = uriToPath(td.uri);
    if (fs.existsSync(f)) docs.set(td.uri, fs.readFileSync(f, 'utf8'));
    publishDiagnostics(td.uri);
    return;
  }

  if (msg.method === 'textDocument/documentSymbol') {
    const uri = msg.params.textDocument.uri;
    const f = uriToPath(uri);
    const text = docs.get(uri) || (fs.existsSync(f) ? fs.readFileSync(f, 'utf8') : '');
    const { symbols } = indexFile(text, f);
    const result = symbols.map(s => ({
      name: s.name,
      detail: s.signature,
      kind: lspSymbolKind(s.kind),
      range: {
        start: { line: s.line, character: 0 },
        end: { line: s.line, character: s.signature.length },
      },
      selectionRange: {
        start: { line: s.line, character: s.col },
        end: { line: s.line, character: s.endCol },
      },
    }));
    sendResponse(msg, result);
    return;
  }

  if (msg.method === 'textDocument/definition') {
    const uri = msg.params.textDocument.uri;
    const text = docs.get(uri) || '';
    const w = wordAt(text, msg.params.position);
    if (!w) { sendResponse(msg, null); return; }
    const hits = collectSymbols(uri).filter(s => s.name === w);
    const locs = hits.map(s => ({
      uri: pathToFileURL(s.file).href,
      range: {
        start: { line: s.line, character: s.col },
        end: { line: s.line, character: s.endCol },
      },
    }));
    sendResponse(msg, locs.length === 1 ? locs[0] : (locs.length ? locs : null));
    return;
  }

  if (msg.method === 'textDocument/hover') {
    const uri = msg.params.textDocument.uri;
    const text = docs.get(uri) || '';
    const w = wordAt(text, msg.params.position);
    if (!w) { sendResponse(msg, null); return; }
    const hit = collectSymbols(uri).find(s => s.name === w);
    if (!hit) { sendResponse(msg, null); return; }
    const parts = ['```edoxa\n' + hit.signature + '\n```'];
    if (hit.doc) parts.push(hit.doc);
    sendResponse(msg, {
      contents: { kind: 'markdown', value: parts.join('\n\n') },
    });
    return;
  }

  if (msg.method === 'textDocument/completion') {
    const uri = msg.params.textDocument.uri;
    const syms = collectSymbols(uri);
    const items = [];
    const seen = new Set();
    for (const kw of KEYWORDS) {
      seen.add(kw);
      items.push({ label: kw, kind: 14 });
    }
    for (const s of syms) {
      if (seen.has(s.name)) continue;
      seen.add(s.name);
      items.push({
        label: s.name,
        kind: s.kind === 'kind' ? 22 : 3,
        detail: s.signature,
      });
    }
    sendResponse(msg, items);
    return;
  }

  if (msg.id !== undefined) {
    sendResponse(msg, null);
  }
}

// Content-Length framing parser on stdin
let inBuf = Buffer.alloc(0);
process.stdin.on('data', chunk => {
  inBuf = Buffer.concat([inBuf, chunk]);
  for (;;) {
    const headerEnd = inBuf.indexOf('\r\n\r\n');
    if (headerEnd < 0) return;
    const header = inBuf.slice(0, headerEnd).toString('ascii');
    const m = /Content-Length:\s*(\d+)/i.exec(header);
    if (!m) {
      inBuf = inBuf.slice(headerEnd + 4);
      continue;
    }
    const len = parseInt(m[1], 10);
    const total = headerEnd + 4 + len;
    if (inBuf.length < total) return;
    const json = inBuf.slice(headerEnd + 4, total).toString('utf8');
    inBuf = inBuf.slice(total);
    try {
      handleMessage(JSON.parse(json));
    } catch (err) {
      process.stderr.write(`edoxa-lsp parse error: ${err.message}\n`);
    }
  }
});
