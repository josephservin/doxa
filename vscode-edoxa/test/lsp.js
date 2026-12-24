#!/usr/bin/env node
// Smoke test for vscode-edoxa/lsp.js (initialize, documentSymbol, hover, definition, completion, diagnostics).
'use strict';

const cp = require('child_process');
const assert = require('assert');
const fs = require('fs');
const path = require('path');
const { pathToFileURL } = require('url');

const lspPath = path.join(__dirname, '..', 'lsp.js');
const sample = path.join(__dirname, '..', '..', 'edoxac', 'examples', 'bdi.edoxa');
const sampleUri = pathToFileURL(sample).href;
const sampleText = fs.readFileSync(sample, 'utf8');

const proc = cp.spawn(process.execPath, [lspPath], { stdio: ['pipe', 'pipe', 'pipe'] });
let buf = Buffer.alloc(0);
let id = 1;
const waiters = [];
const notifs = [];

function frame(obj) {
  const body = Buffer.from(JSON.stringify(obj), 'utf8');
  proc.stdin.write(`Content-Length: ${body.length}\r\n\r\n`);
  proc.stdin.write(body);
}

function request(method, params) {
  const myId = id++;
  frame({ jsonrpc: '2.0', id: myId, method, params });
  return new Promise(resolve => waiters.push({ id: myId, resolve }));
}

function notify(method, params) {
  frame({ jsonrpc: '2.0', method, params });
}

function waitNotif(method, timeoutMs = 15000) {
  const i = notifs.findIndex(n => n.method === method);
  if (i >= 0) return Promise.resolve(notifs.splice(i, 1)[0]);
  return new Promise((resolve, reject) => {
    const t = setTimeout(() => reject(new Error(`timeout waiting for ${method}`)), timeoutMs);
    waiters.push({ method, resolve: n => { clearTimeout(t); resolve(n); } });
  });
}

proc.stdout.on('data', chunk => {
  buf = Buffer.concat([buf, chunk]);
  for (;;) {
    const end = buf.indexOf('\r\n\r\n');
    if (end < 0) return;
    const m = /Content-Length:\s*(\d+)/i.exec(buf.slice(0, end).toString('ascii'));
    const len = parseInt(m[1], 10);
    if (buf.length < end + 4 + len) return;
    const msg = JSON.parse(buf.slice(end + 4, end + 4 + len).toString('utf8'));
    buf = buf.slice(end + 4 + len);
    if (msg.id !== undefined) {
      const i = waiters.findIndex(w => w.id === msg.id);
      if (i >= 0) waiters.splice(i, 1)[0].resolve(msg.result);
    } else if (msg.method) {
      const i = waiters.findIndex(w => w.method === msg.method);
      if (i >= 0) waiters.splice(i, 1)[0].resolve(msg);
      else notifs.push(msg);
    }
  }
});

(async () => {
  try {
    const init = await request('initialize', { rootUri: pathToFileURL(path.resolve(__dirname, '..', '..')).href });
    assert.strictEqual(init.serverInfo.name, 'edoxa-lsp');
    assert.strictEqual(init.capabilities.hoverProvider, true);

    notify('textDocument/didOpen', {
      textDocument: { uri: sampleUri, languageId: 'edoxa', version: 1, text: sampleText },
    });

    const diag = await waitNotif('textDocument/publishDiagnostics');
    assert.strictEqual(diag.params.diagnostics.length, 0, 'bdi.edoxa should have 0 diagnostics');

    const syms = await request('textDocument/documentSymbol', { textDocument: { uri: sampleUri } });
    assert.ok(syms.length > 0, 'expected document symbols');

    const comps = await request('textDocument/completion', {
      textDocument: { uri: sampleUri },
      position: { line: 0, character: 0 },
    });
    assert.ok(comps.some(c => c.label === 'agent'), 'expected agent keyword completion');

    // Find `main` declaration and verify hover returns its signature
    const mainSym = syms.find(s => s.name === 'main');
    if (mainSym) {
      const hov = await request('textDocument/hover', {
        textDocument: { uri: sampleUri },
        position: mainSym.selectionRange.start,
      });
      assert.ok(hov && hov.contents.value.includes('main'), 'expected hover for main');

      const def = await request('textDocument/definition', {
        textDocument: { uri: sampleUri },
        position: mainSym.selectionRange.start,
      });
      assert.ok(def, 'expected definition for main');
    }

    await request('shutdown', null);
    notify('exit', null);
    console.log(`ok    edoxa-lsp smoke test (${syms.length} symbols, 0 diagnostics, hover/def/completion ok)`);
    process.exit(0);
  } catch (err) {
    console.error('FAIL  edoxa-lsp:', err);
    proc.kill();
    process.exit(1);
  }
})();
