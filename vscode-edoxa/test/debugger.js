// Test of debugging through lldb-dap, as VS Code does it: compile
// edoxac/tests/debugger/trip.edoxa with -g, launch it under lldb-dap with
// edoxa_lldb.py, stop at a breakpoint in the .edoxa file, and look at the stack,
// the variables and a Edoxa command. Not part of npm test: LLDB needs the
// permission of the system (on macOS: Developer Mode).
//   node test/debugger.js        (npm run test-debugger)
'use strict';
const cp = require('child_process');
const fs = require('fs');
const os = require('os');
const path = require('path');
const root = path.join(__dirname, '..', '..', 'edoxac');
const source = path.join(root, 'tests', 'debugger', 'trip.edoxa');
const script = path.join(root, 'debug', 'edoxa_lldb.py');
const program = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'edoxa-dap-')), 'trip');
let dap = process.env.LLDB_DAP;
if (!dap) {
  try { dap = cp.execFileSync('xcrun', ['-f', 'lldb-dap']).toString().trim(); } catch (e) { dap = 'lldb-dap'; }
}
const build = cp.spawnSync(path.join(root, 'build', 'edoxac'), [source, '-g', '-o', program]);
if (build.status !== 0) { console.log(String(build.stderr || build.stdout)); process.exit(1); }
const line = 16; // path Y Z P.
const p = cp.spawn(dap, [], { stdio: ['pipe', 'pipe', 'ignore'] });
p.on('error', () => { console.log('skipped: there is no lldb-dap'); process.exit(0); });
let seq = 1, buf = Buffer.alloc(0);
const waiting = {}, events = [];
function send(command, args) {
  const msg = JSON.stringify({ seq, type: 'request', command, arguments: args });
  p.stdin.write(`Content-Length: ${Buffer.byteLength(msg)}\r\n\r\n${msg}`);
  return new Promise(r => { waiting[seq++] = r; });
}
p.stdout.on('data', d => {
  buf = Buffer.concat([buf, d]);
  for (;;) {
    const s = buf.toString('latin1');
    const h = s.indexOf('\r\n\r\n');
    if (h < 0) return;
    const n = parseInt(/Content-Length: (\d+)/.exec(s.slice(0, h))[1], 10);
    if (buf.length < h + 4 + n) return;
    const m = JSON.parse(buf.slice(h + 4, h + 4 + n).toString('utf8'));
    buf = buf.slice(h + 4 + n);
    if (m.type === 'response' && waiting[m.request_seq]) waiting[m.request_seq](m);
    if (m.type === 'event') events.push(m);
  }
});
const until = ev => new Promise(r => {
  const t = setInterval(() => { const e = events.find(x => x.event === ev); if (e) { clearInterval(t); r(e); } }, 50);
});
const failures = [];
const expect = (what, ok) => { if (!ok) failures.push(what); };
(async () => {
  setTimeout(() => { console.log('debugger (lldb-dap): FAILED (timeout)'); process.exit(1); }, 60000);
  await send('initialize', { adapterID: 'edoxa', linesStartAt1: true, columnsStartAt1: true, pathFormat: 'path' });
  const launch = send('launch', { program, args: [], cwd: path.dirname(source), initCommands: [`command script import "${script}"`] });
  await until('initialized');
  const bp = await send('setBreakpoints', { source: { path: source }, breakpoints: [{ line }] });
  expect('the breakpoint is verified', bp.body.breakpoints[0].verified);
  await send('configurationDone', {});
  const launched = await launch;
  if (!launched.success) { console.log('skipped: LLDB cannot run programs here'); p.kill(); process.exit(0); }
  const stop = await until('stopped');
  expect('it stops at the breakpoint', stop.body.reason === 'breakpoint');
  const st = await send('stackTrace', { threadId: stop.body.threadId, levels: 2 });
  const top = st.body.stackFrames[0];
  expect(`the top frame is trip.edoxa:${line}`, top.source && path.basename(top.source.path) === 'trip.edoxa' && top.line === line);
  const sc = await send('scopes', { frameId: top.id });
  const vars = (await send('variables', { variablesReference: sc.body.scopes[0].variablesReference })).body.variables;
  const val = n => (vars.find(v => v.name === n) || {}).value || '';
  expect('X is shown as "a"', / "a"$/.test(val('X')));
  expect('Z is shown as "d"', / "d"$/.test(val('Z')));
  const where = await send('evaluate', { expression: 'edoxa where', frameId: top.id, context: 'repl' });
  expect('edoxa where names path/3 and main/0', /path\/3 at trip\.edoxa:16[^]*main\/0/.test(where.body.result));
  await send('disconnect', { terminateDebuggee: true });
  if (failures.length) { console.log('debugger (lldb-dap): FAILED: ' + failures.join('; ')); process.exit(1); }
  console.log('debugger (lldb-dap): ok');
  process.exit(0);
})();
