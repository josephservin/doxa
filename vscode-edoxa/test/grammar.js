// Test of the highlighting, with the engine of VS Code: in every Edoxa file of the
// project, comments, strings and numbers must be what the lexer of edoxac
// (edoxac/src/lexer/lexer.cpp) takes for them, and no declaration or block may
// reach into what follows it.
//   npm install && npm test
'use strict';
const fs = require('fs');
const path = require('path');
const tm = require('vscode-textmate');
const onig = require('vscode-oniguruma');

const ROOT = path.join(__dirname, '..', '..');
const GRAMMAR = process.argv[2] || path.join(__dirname, '..', 'syntaxes', 'edoxa.tmLanguage.json');

function sources(dir, out = []) {
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    if (e.isDirectory() && !/^(\.|node_modules|build|errors$|archive$)/.test(e.name)) {
      sources(path.join(dir, e.name), out);
    } else if (e.name.endsWith('.edoxa')) {
      out.push(path.join(dir, e.name));
    }
  }
  return out;
}

// For every character: c comment, s string, q quoted name, n number, space other
function lex(text) {
  const sym = c => c !== undefined && '+-*/\\^<>=~:.?@#&$'.includes(c);
  const out = new Array(text.length).fill(' ');
  let i = 0;
  const take = (kind, end) => { out.fill(kind, i, end); i = end; };
  const dashes = at => /^--+/.test(text.substr(at, 2)) && !sym(text[at + /^-+/.exec(text.slice(at, at + 400))[0].length]);
  while (i < text.length) {
    const c = text[i], rest = () => text.slice(i);
    if (/\s/.test(c)) {
      i++;
    } else if (dashes(i)) {
      const e = text.indexOf('\n', i);
      take('c', e < 0 ? text.length : e);
    } else if (text.startsWith('/*', i)) {
      const e = text.indexOf('*/', i + 2);
      take('c', e < 0 ? text.length : e + 2);
    } else if (/[A-Z_]/.test(c)) {
      i += /^[A-Za-z0-9_]+/.exec(rest())[0].length;
    } else if (/[a-z]/.test(c)) {
      i += /^[A-Za-z0-9_']+/.exec(rest())[0].length;
    } else if (/[0-9]/.test(c)) {
      take('n', i + /^[0-9][0-9_]*(\.[0-9]+)?([eE][-+]?[0-9]+)?/.exec(rest())[0].length);
    } else if (c === '"' || c === "'") {
      let e = i + 1;
      while (e < text.length && (text[e] !== c || text[e + 1] === c)) {
        e += text[e] === '\\' || text[e] === c ? 2 : 1;
      }
      take(c === '"' ? 's' : 'q', e + 1);
    } else if (sym(c) && !(c === '\\' && text[i + 1] !== '=')) {
      while (sym(text[i])) {
        i++;
      }
    } else {
      i++;
    }
  }
  return out;
}

// In sample.edoxa: the text of a line, a word of it, its scope
const SCOPES = [
  ['believe door_open', 'believe', 'keyword.other.agent.edoxa'],
  ['model m', 'state', 'keyword.other.model.edoxa'],
  ['at X Y', 'knows', undefined], // an ordinary name outside blocks
  ['at X Y', 'put_map', 'support.function.library.edoxa'],
  ['at X Y', '@now', 'constant.other.nominal.edoxa'],
  ['within 100', 'after', 'keyword.control.process.edoxa'],
  ['foreign', 'semidet', 'storage.modifier.mode.edoxa'],
  ['extern runtime', 'runtime', 'storage.modifier.language.edoxa'],
  ['func +', '+', 'entity.name.function.edoxa'],
  ['type stop_now', 'failure', 'storage.modifier.mode.edoxa'],
  ['extern c', 'extern', 'keyword.other.declaration.edoxa'],
  ['extern c', 'link', 'keyword.other.declaration.edoxa'],
  ['type opened', 'opened', 'entity.name.function.edoxa'],
  ['kind file', 'free', 'storage.modifier.mode.edoxa'],
  ['type opened', 'out', 'storage.modifier.mode.edoxa'],
  ['| other', 'other', 'entity.name.function.constructor.edoxa'],
  ['q X', 'because', 'keyword.other.because.edoxa'],
  ['macro unless', 'macro', 'keyword.other.declaration.edoxa'],
  ['A plus', 'macro', 'keyword.other.declaration.edoxa'],
  ['A plus', 'infixl', 'storage.modifier.operator.edoxa'],
  ['macro unless', 'unless', 'entity.name.function.preprocessor.edoxa'],
  ['check "', 'check', 'keyword.other.check.edoxa'],
  ['never "', 'never', 'keyword.other.check.edoxa'],
  ['s -->', '-->', 'keyword.operator.definition.edoxa']
];

const KIND = [[/^comment/, 'c'], [/^string\.quoted\.double/, 's'], [/^string\.quoted\.single/, 'q'], [/^constant\.numeric/, 'n']];

async function main() {
  await onig.loadWASM(fs.readFileSync(require.resolve('vscode-oniguruma/release/onig.wasm')).buffer);
  const registry = new tm.Registry({
    onigLib: Promise.resolve({ createOnigScanner: p => new onig.OnigScanner(p), createOnigString: s => new onig.OnigString(s) }),
    loadGrammar: async () => tm.parseRawGrammar(fs.readFileSync(GRAMMAR, 'utf8'), 'edoxa.json')
  });
  const grammar = await registry.loadGrammar('source.edoxa');
  let files = 0, lines = 0, wrong = 0;
  for (const file of sources(ROOT)) {
    const text = fs.readFileSync(file, 'utf8');
    const truth = lex(text);
    let state = tm.INITIAL, at = 0;
    const bad = (line, what) => {
      if (++wrong <= 20) {
        console.log(`${path.relative(ROOT, file)}:${line + 1}: ${what}`);
      }
    };
    files++;
    text.split('\n').forEach((line, no) => {
      lines++;
      if (/^(type|kind|func|module|agent|system|model|template)\s/.test(line) && state.depth > 1 && truth[at] !== 'c') {
        bad(no, 'something before this line has not ended');
      }
      const r = grammar.tokenizeLine(line, state);
      state = r.ruleStack;
      for (const [start, word, scope] of path.basename(file) === 'sample.edoxa' ? SCOPES : []) {
        const token = line.includes(start) && r.tokens.find(t => line.slice(t.startIndex, t.endIndex).trim() === word);
        if (line.includes(start) && (!token || token.scopes.filter(x => !/^(source|meta)/.test(x)).pop() !== scope)) {
          bad(no, `'${word}' should be ${scope}, but is ${token && token.scopes.slice(1)}`);
        }
      }
      for (const t of r.tokens) {
        let kind = ' ';
        for (const scope of t.scopes) {
          for (const [re, k] of KIND) {
            kind = kind === ' ' && re.test(scope) ? k : kind;
          }
        }
        for (let i = t.startIndex; i < Math.min(t.endIndex, line.length); i++) {
          if (truth[at + i] !== kind && !/\s/.test(line[i])) {
            bad(no, `'${line.slice(t.startIndex, t.endIndex)}' is ${JSON.stringify(kind)}, for edoxac ${JSON.stringify(truth[at + i])}`);
            break;
          }
        }
      }
      at += line.length + 1;
    });
    if (state.depth > 1) {
      bad(text.split('\n').length - 1, 'something has not ended at the end of the file');
    }
  }
  console.log(`${files} files, ${lines} lines, ${wrong} differences`);
  process.exit(wrong ? 1 : 0);
}
main();
