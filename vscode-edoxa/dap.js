#!/usr/bin/env node
// Minimal Debug Adapter Protocol (DAP) server for Edoxa, built on top of the
// runtime's `--debug-json` protocol (edoxac/runtime/tools.cpp).
//
// Speaks standard Content-Length framed JSON-RPC over stdin/stdout with VS Code
// (or any DAP client). Uses dedicated fds 3 and 4 for the debugged program's
// command/event channel so its stdin/stdout/stderr stay untouched.
'use strict';

const cp = require('child_process');
const fs = require('fs');
const path = require('path');

let seq = 1;
let child = null;
let cmdStream = null;
let evtBuf = '';
let pendingWaiters = [];
let pendingFuncBps = [];
const pendingLineBps = new Map(); // filePath -> number[]
let launchStopOnEntry = false;
let launched = false;
let cwd = process.cwd();
let lastStopped = null;
let currentSource = '';
let disconnecting = false;

function sendMessage(msg) {
  msg.seq = seq++;
  const body = Buffer.from(JSON.stringify(msg), 'utf8');
  process.stdout.write(`Content-Length: ${body.length}\r\n\r\n`);
  process.stdout.write(body);
}

function sendResponse(req, body, success = true, message) {
  const res = {
    type: 'response',
    request_seq: req.seq,
    command: req.command,
    success,
  };
  if (body !== undefined) res.body = body;
  if (message !== undefined) res.message = message;
  sendMessage(res);
}

function sendEvent(event, body) {
  const ev = { type: 'event', event };
  if (body !== undefined) ev.body = body;
  sendMessage(ev);
}

function findCompiler(hint, file) {
  if (hint && fs.existsSync(hint)) return hint;
  const starts = [];
  if (file) starts.push(path.dirname(file));
  starts.push(cwd, path.resolve(__dirname, '..'));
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

function sendCmd(line) {
  if (cmdStream && !cmdStream.destroyed) {
    cmdStream.write(line + '\n');
  }
}

function waitForEvent(name) {
  return new Promise(resolve => {
    pendingWaiters.push({ name, resolve });
  });
}

function handleRuntimeLine(line) {
  line = line.trim();
  if (!line) return;
  let ev;
  try {
    ev = JSON.parse(line);
  } catch {
    return;
  }
  const idx = pendingWaiters.findIndex(w => w.name === ev.event);
  if (idx >= 0) {
    const w = pendingWaiters.splice(idx, 1)[0];
    w.resolve(ev);
  }
  if (ev.event === 'stopped') {
    lastStopped = ev;
    if (!launched) {
      // Initial stop before configurationDone: apply breakpoints and either
      // stay stopped (stopOnEntry) or continue.
      launched = true;
      for (const bp of pendingFuncBps) {
        sendCmd('b ' + bp);
      }
      for (const [f, lines] of pendingLineBps.entries()) {
        for (const ln of lines) {
          sendCmd(`b ${f}:${ln}`);
        }
      }
      if (launchStopOnEntry) {
        sendEvent('stopped', {
          reason: 'entry',
          threadId: 1,
          allThreadsStopped: true,
        });
      } else {
        sendCmd('c');
      }
    } else {
      sendEvent('stopped', {
        reason: ev.reason || 'step',
        threadId: 1,
        allThreadsStopped: true,
      });
    }
  }
}

function compileSource(compiler, source, includeDirs) {
  const out = source.replace(/\.(?:edoxa|k)$/, '') + '.dap';
  const args = [source, '-g', '-o', out];
  for (const d of includeDirs || []) {
    args.push('-I', d);
  }
  const res = cp.spawnSync(compiler, args, {
    cwd: path.dirname(source),
    encoding: 'utf8',
  });
  if (res.status !== 0) {
    const err = (res.stdout || '') + (res.stderr || '') || `edoxac failed with status ${res.status}`;
    throw new Error(err.trim());
  }
  return out;
}

function resolveFile(f) {
  if (!f) return currentSource || undefined;
  return path.isAbsolute(f) ? f : path.resolve(cwd, f);
}

function killChild() {
  if (child && child.exitCode === null) {
    try {
      sendCmd('q');
    } catch {}
    setTimeout(() => {
      if (child && child.exitCode === null) {
        child.kill('SIGTERM');
      }
    }, 100);
  }
}

async function handleRequest(req) {
  const args = req.arguments || {};
  switch (req.command) {
    case 'initialize': {
      sendResponse(req, {
        supportsConfigurationDoneRequest: true,
        supportsFunctionBreakpoints: true,
        supportsTerminateRequest: true,
        supportTerminateDebuggee: true,
      });
      sendEvent('initialized');
      break;
    }

    case 'launch': {
      try {
        cwd = args.cwd || (args.source ? path.dirname(args.source) : process.cwd());
        currentSource = args.source || '';
        launchStopOnEntry = !!args.stopOnEntry;
        launched = false;
        let program = args.program;
        if (!program) {
          if (!args.source) {
            sendResponse(req, undefined, false, 'launch requires either "source" or "program"');
            return;
          }
          const compiler = findCompiler(args.compilerPath, args.source);
          program = compileSource(compiler, args.source, args.includeDirs);
        }
        const progArgs = ['--debug-json=3,4', ...(args.args || [])];
        child = cp.spawn(program, progArgs, {
          cwd,
          stdio: ['pipe', 'pipe', 'pipe', 'pipe', 'pipe'],
        });
        cmdStream = child.stdio[3];
        const evtStream = child.stdio[4];
        evtStream.setEncoding('utf8');
        evtStream.on('data', chunk => {
          evtBuf += chunk;
          let nl;
          while ((nl = evtBuf.indexOf('\n')) >= 0) {
            const line = evtBuf.slice(0, nl);
            evtBuf = evtBuf.slice(nl + 1);
            handleRuntimeLine(line);
          }
        });
        child.stdout.on('data', d => sendEvent('output', { category: 'stdout', output: d.toString('utf8') }));
        child.stderr.on('data', d => sendEvent('output', { category: 'stderr', output: d.toString('utf8') }));
        child.on('exit', code => {
          sendEvent('exited', { exitCode: code == null ? 0 : code });
          sendEvent('terminated');
          if (disconnecting) {
            setTimeout(() => process.exit(0), 50);
          }
        });
        sendResponse(req);
      } catch (err) {
        sendResponse(req, undefined, false, err.message);
      }
      break;
    }

    case 'configurationDone': {
      sendResponse(req);
      break;
    }

    case 'setFunctionBreakpoints': {
      const names = (args.breakpoints || []).map(b => b.name).filter(Boolean);
      pendingFuncBps = names;
      if (child && launched) {
        sendCmd('d');
        for (const nm of names) sendCmd('b ' + nm);
        for (const [f, lines] of pendingLineBps.entries()) {
          for (const ln of lines) sendCmd(`b ${f}:${ln}`);
        }
      }
      sendResponse(req, {
        breakpoints: names.map(() => ({ verified: true })),
      });
      break;
    }

    case 'setBreakpoints': {
      const srcPath = (args.source && args.source.path) ? args.source.path : '';
      const lines = (args.breakpoints || []).map(b => b.line).filter(ln => ln > 0);
      if (srcPath) {
        pendingLineBps.set(srcPath, lines);
      }
      if (child && launched) {
        sendCmd('d');
        for (const nm of pendingFuncBps) sendCmd('b ' + nm);
        for (const [f, lns] of pendingLineBps.entries()) {
          for (const ln of lns) sendCmd(`b ${f}:${ln}`);
        }
      }
      sendResponse(req, {
        breakpoints: lines.map(line => ({ verified: true, line })),
      });
      break;
    }

    case 'threads': {
      sendResponse(req, { threads: [{ id: 1, name: 'Edoxa (single-worker debug)' }] });
      break;
    }

    case 'stackTrace': {
      if (!child || !lastStopped) {
        sendResponse(req, { stackFrames: [], totalFrames: 0 });
        return;
      }
      const p = waitForEvent('frames');
      sendCmd('bt');
      const ev = await p;
      const frames = (ev.frames || []).map(f => {
        const file = resolveFile(f.file);
        const frame = {
          id: f.id,
          name: f.port ? `${f.name} [${f.port}]` : f.name,
          line: f.line || 1,
          column: 1,
        };
        if (file) {
          frame.source = { name: path.basename(file), path: file };
        }
        return frame;
      });
      sendResponse(req, { stackFrames: frames, totalFrames: frames.length });
      break;
    }

    case 'scopes': {
      sendResponse(req, {
        scopes: [{ name: 'Arguments', variablesReference: 1, expensive: false }],
      });
      break;
    }

    case 'variables': {
      if (!child || !lastStopped) {
        sendResponse(req, { variables: [] });
        return;
      }
      const p = waitForEvent('args');
      sendCmd('a');
      const ev = await p;
      const variables = (ev.args || []).map(a => ({
        name: a.name,
        value: a.value,
        variablesReference: 0,
      }));
      sendResponse(req, { variables });
      break;
    }

    case 'continue': {
      sendResponse(req, { allThreadsContinued: true });
      sendCmd('c');
      break;
    }

    case 'next': {
      sendResponse(req);
      sendCmd('n');
      break;
    }

    case 'stepIn': {
      sendResponse(req);
      sendCmd('s');
      break;
    }

    case 'stepOut': {
      sendResponse(req);
      sendCmd('o');
      break;
    }

    case 'disconnect':
    case 'terminate': {
      disconnecting = true;
      sendResponse(req);
      killChild();
      if (!child || child.exitCode !== null) {
        setTimeout(() => process.exit(0), 50);
      }
      break;
    }

    default: {
      sendResponse(req, {});
      break;
    }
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
      handleRequest(JSON.parse(json));
    } catch (err) {
      process.stderr.write(`edoxa-dap parse error: ${err.message}\n`);
    }
  }
});
