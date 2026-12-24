#!/usr/bin/env node
// End-to-end smoke test for vscode-edoxa/dap.js against edoxac/tests/debugger/ports.edoxa.
'use strict';

const cp = require('child_process');
const assert = require('assert');
const path = require('path');

const dapPath = path.join(__dirname, '..', 'dap.js');
const source = path.join(__dirname, '..', '..', 'edoxac', 'tests', 'debugger', 'ports.edoxa');

const proc = cp.spawn(process.execPath, [dapPath], { stdio: ['pipe', 'pipe', 'pipe'] });
let buf = Buffer.alloc(0);
let seq = 1;
const waiters = [];
const events = [];

function send(command, args) {
  const req = { seq: seq++, type: 'request', command, arguments: args || {} };
  const body = Buffer.from(JSON.stringify(req), 'utf8');
  proc.stdin.write(`Content-Length: ${body.length}\r\n\r\n`);
  proc.stdin.write(body);
  return new Promise(resolve => waiters.push({ type: 'response', request_seq: req.seq, resolve }));
}

function waitEvent(name, timeoutMs = 15000) {
  const existing = events.findIndex(e => e.event === name);
  if (existing >= 0) return Promise.resolve(events.splice(existing, 1)[0]);
  return new Promise((resolve, reject) => {
    const t = setTimeout(() => reject(new Error(`timeout waiting for event ${name}`)), timeoutMs);
    waiters.push({
      type: 'event',
      event: name,
      resolve: ev => { clearTimeout(t); resolve(ev); },
    });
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
    const i = waiters.findIndex(w =>
      w.type === msg.type &&
      (w.type === 'response' ? w.request_seq === msg.request_seq : w.event === msg.event)
    );
    if (i >= 0) {
      waiters.splice(i, 1)[0].resolve(msg);
    } else if (msg.type === 'event') {
      events.push(msg);
    }
  }
});

(async () => {
  try {
    const init = await send('initialize', { adapterID: 'edoxa-dap' });
    assert.strictEqual(init.success, true);
    assert.strictEqual(init.body.supportsFunctionBreakpoints, true);

    await waitEvent('initialized');

    const bp = await send('setFunctionBreakpoints', { breakpoints: [{ name: 'likes' }] });
    assert.strictEqual(bp.body.breakpoints[0].verified, true);

    const lbp = await send('setBreakpoints', { source: { path: source }, breakpoints: [{ line: 15 }] });
    assert.strictEqual(lbp.body.breakpoints[0].verified, true);
    assert.strictEqual(lbp.body.breakpoints[0].line, 15);

    const launch = await send('launch', { source, stopOnEntry: false });
    assert.strictEqual(launch.success, true, launch.message);

    await send('configurationDone');

    const stopped = await waitEvent('stopped');
    assert.strictEqual(stopped.body.reason, 'breakpoint');

    const st1 = await send('stackTrace', { threadId: 1 });
    assert.ok(st1.body.stackFrames.length >= 1, 'expected at least one stack frame');
    assert.strictEqual(st1.body.stackFrames[0].line, 15, `expected line 15, got ${st1.body.stackFrames[0].line}`);

    await send('setBreakpoints', { source: { path: source }, breakpoints: [] });
    await send('continue', { threadId: 1 });
    const stopped2 = await waitEvent('stopped');
    assert.strictEqual(stopped2.body.reason, 'breakpoint');

    const st = await send('stackTrace', { threadId: 1 });
    assert.ok(st.body.stackFrames.length >= 1, 'expected at least one stack frame');
    assert.ok(st.body.stackFrames[0].name.startsWith('likes/2'), `got frame ${st.body.stackFrames[0].name}`);
    assert.ok(st.body.stackFrames[0].line > 0, 'expected positive line number');

    const vars = await send('variables', { variablesReference: 1 });
    assert.strictEqual(vars.body.variables.length, 2, 'likes/2 has 2 args');

    await send('disconnect');
    await waitEvent('terminated');
    console.log('ok    edoxa-dap smoke test (breakpoint -> stackTrace -> variables -> terminated)');
    proc.stdin.end();
    process.exit(0);
  } catch (err) {
    console.error('FAIL  edoxa-dap:', err);
    proc.kill();
    process.exit(1);
  }
})();
