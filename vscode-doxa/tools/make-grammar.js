// Writes syntaxes/doxa.tmLanguage.json. The names of the standard library come
// from the declarations in ../doxac/lib, so run this again after changing it:
//   node tools/make-grammar.js          (--check: only tell whether it is up to date)
'use strict';
const fs = require('fs');
const path = require('path');

const LIB = path.join(__dirname, '..', '..', 'doxac', 'lib');
const OUT = path.join(__dirname, '..', 'syntaxes', 'doxa.tmLanguage.json');

// ---------------------------------------------------------------------------
// The lexer (doxac/src/lexer/lexer.cpp)

const NAME = "[a-z][A-Za-z0-9_']*";
const SYM = '[-+*/\\\\^<>=~:.?@#&$]';
const BEFORE = "(?<![A-Za-z0-9_'])";
const AFTER = "(?![A-Za-z0-9_'])";
const END = '\\.(?=\\s|$|--|/\\*)'; // the end of a clause or declaration
const NAMES = `(?:${NAME}|'[^'\\n]*'|${SYM}+)(?:\\s*,\\s*(?:${NAME}|${SYM}+))*`;
const words = list => `${BEFORE}(?:${[...list].sort((a, b) => b.length - a.length || (a < b ? -1 : 1)).join('|')})${AFTER}`;
const caps = names => Object.fromEntries(names.map((n, i) => [i + 1, { name: n }]).filter(([, v]) => v.name));
const inc = (...names) => names.map(n => ({ include: '#' + n }));

const KEYWORDS = {
  'keyword.control.doxa': 'pi sigma nu not forall once if then else is',
  'keyword.control.process.doxa': 'spawn bang tau after stop',
  'constant.language.doxa': 'true false fail nil',
  'keyword.operator.word.doxa': 'div mod'
};
// Keywords only in blocks; elsewhere they are ordinary names
const BLOCK = 'believe unknown action desire derived intend prefer uses receives pre post when promotes demotes by on ' +
  'method steps moment obeys norm obliges permits forbids does within upon costing worth under basic precedence anyone some check';
const MODEL = 'state extends knows sees same holds at in nominal formula and or implies box dia single top bot';
const TYPES = 'int real string char list pair channel o type';

// ---------------------------------------------------------------------------
// The names that the library declares

function library() {
  const found = { functions: new Set(), constructors: new Set(), types: new Set() };
  for (const file of fs.readdirSync(LIB).filter(f => f.endsWith('.doxa')).sort()) {
    const text = fs.readFileSync(path.join(LIB, file), 'utf8')
      .replace(/"(?:[^"\\\n]|\\.)*"/g, '""').replace(/\/\*[^]*?\*\//g, '').replace(/--+(?![-+*/\\^<>=~:.?@#&$]).*/g, '');
    const word = new RegExp(`^${NAME}$`);
    const add = (set, names) => names.split(',').map(n => n.trim()).filter(n => word.test(n)).forEach(n => set.add(n));
    const declaration = /^(kind|type|func|foreign)\s+([^]*?)\.(?=\s|$)/gm;
    for (let m; (m = declaration.exec(text));) {
      const split = /^(?:""\s+)?([^\s,(]+(?:\s*,\s*[^\s,(]+)*)\s*([^]*)$/.exec(m[2]);
      if (!split) {
        continue;
      }
      const [, names, rest] = split;
      if (m[1] === 'kind') {
        add(found.types, names);
        const alternatives = rest.split('::=')[1] || (names.includes('::=') ? rest : '');
        alternatives.split('|').forEach(a => add(found.constructors, a.trim().split(/\s/)[0]));
      } else {
        add(m[1] !== 'type' || /(^|[\s>])o\s*$/.test(rest) ? found.functions : found.constructors, names);
      }
    }
  }
  const taken = new Set([...Object.values(KEYWORDS), TYPES].join(' ').split(' '));
  for (const set of Object.values(found)) {
    for (const n of set) {
      if (taken.has(n) || n.length < 2) {
        set.delete(n);
      }
    }
  }
  return found;
}

// ---------------------------------------------------------------------------
// The grammar

const lib = library();
const declaration = (begin, names, patterns) => ({
  begin, beginCaptures: caps(names),
  end: END, endCaptures: { 0: { name: 'punctuation.terminator.doxa' } },
  patterns
});
const ANY = ['comments', 'strings', 'quoted-names', 'numbers', 'nominals', 'binders', 'keywords', 'library', 'variables', 'operators', 'punctuation'];

const grammar = {
  $schema: 'https://raw.githubusercontent.com/martinring/tmlanguage/master/tmlanguage.json',
  comment: 'Made by tools/make-grammar.js: change that file, not this one',
  name: 'Doxa',
  scopeName: 'source.doxa',
  fileTypes: ['doxa'],
  patterns: inc('comments', 'declarations', 'blocks', 'clause-head', 'goals'),
  repository: {
    goals: { patterns: inc(...ANY) },
    comments: {
      patterns: [
        { name: 'comment.block.doxa', begin: '/\\*', end: '\\*/' },
        {
          comment: "two or more dashes not followed by another symbol: '-->' is a DCG rule",
          name: 'comment.line.double-dash.doxa',
          match: `(?<!${SYM})--+(?!${SYM}).*$`
        },
        { comment: 'the comments of Prolog are an error', name: 'invalid.illegal.comment.doxa', match: '%.*$' }
      ]
    },
    strings: {
      name: 'string.quoted.double.doxa',
      begin: '"',
      end: '"(?!")',
      patterns: [
        { name: 'constant.character.escape.doxa', match: '\\\\.|""' },
        { name: 'constant.other.placeholder.doxa', match: '%[-+ #0]*[0-9]*(?:\\.[0-9]+)?[a-zA-Z%]' }
      ]
    },
    'quoted-names': {
      name: 'string.quoted.single.doxa',
      match: "(?<![A-Za-z0-9_'])'(?:[^'\\\\\\n]|\\\\.|'')*'"
    },
    numbers: {
      name: 'constant.numeric.doxa',
      match: "(?<![A-Za-z0-9_'])[0-9][0-9_]*(?:\\.[0-9]+)?(?:[eE][-+]?[0-9]+)?"
    },
    nominals: { name: 'constant.other.nominal.doxa', match: `(?<!${SYM})@${NAME}` },
    'type-expression': {
      patterns: [
        ...inc('comments'),
        { name: 'keyword.operator.arrow.doxa', match: '->' },
        { name: 'support.type.builtin.doxa', match: words(TYPES.split(' ')) },
        { name: 'entity.name.type.doxa', match: BEFORE + NAME },
        { name: 'variable.other.type.doxa', match: '\\b[A-Z_][A-Za-z0-9_]*' }
      ]
    },
    declarations: {
      patterns: [
        declaration('^\\s*(module|accumulate|import)(?=\\s)', ['keyword.other.declaration.doxa'],
          [...inc('comments'), { name: 'entity.name.namespace.doxa', match: NAME }]),
        {
          ...declaration(`^\\s*(kind)\\s+(${NAME}(?:\\s*,\\s*${NAME})*)`,
            ['keyword.other.declaration.doxa', 'entity.name.type.doxa'], [
              {
                match: `(::=|\\|)\\s*(${NAME}|${SYM}+)?`,
                captures: caps(['keyword.operator.definition.doxa', 'entity.name.function.constructor.doxa'])
              },
              { comment: 'a constructor on the line after its bar', match: `(?<=\\|)\\s+(${NAME})`, captures: caps(['entity.name.function.constructor.doxa']) },
              ...inc('type-expression')
            ]),
          comment: 'kind tree A ::= leaf | node (tree A) A (tree A).   kind fact type.'
        },
        {
          ...declaration(`^\\s*(type|func)\\s+(${NAMES})`,
            ['keyword.other.declaration.doxa', 'entity.name.function.doxa'], inc('type-expression')),
          comment: 'type p, q  person -> o.   func f  int -> int.'
        },
        declaration(`^\\s*(typeabbrev)\\s+(${NAME})`, ['keyword.other.declaration.doxa', 'entity.name.type.doxa'],
          inc('type-expression')),
        {
          ...declaration(`^\\s*(foreign)\\s+("[^"]*")\\s+(${NAME}|${SYM}+)`,
            ['keyword.other.declaration.doxa', 'string.quoted.double.doxa', 'entity.name.function.doxa'], [
              { name: 'storage.modifier.mode.doxa', match: words('in out det semidet multi nondet cc_multi cc_nondet erroneous failure'.split(' ')) },
              ...inc('type-expression')
            ]),
          comment: 'foreign "doxa_sym" name (in, out) semidet : string -> int -> o.'
        },
        {
          ...declaration(`^\\s*(mode)\\s+(${NAME})(?=\\s*\\()`,
            ['keyword.other.declaration.doxa', 'entity.name.function.doxa'], [
              { name: 'storage.modifier.mode.doxa', match: words('in out det semidet multi nondet cc_multi cc_nondet erroneous failure'.split(' ')) },
              ...inc('punctuation')
            ]),
          comment: 'mode name (in, out) semidet.   (mode(X) :- ... is a clause)'
        }
      ]
    },
    blocks: {
      patterns: [
        ['agent|template|system', 'agent-item'], ['model', 'model-item']
      ].map(([kinds, items]) => ({
        comment: 'agent name : T receives M uses t1, t2 { items }',
        begin: `^\\s*(${kinds})\\s+(${NAME})(?=\\s*(?:[:{]|$|uses|receives))`,
        beginCaptures: caps(['keyword.other.declaration.doxa', 'entity.name.type.class.doxa']),
        end: `(?<=\\})|${END}`,
        patterns: [
          {
            begin: '\\{', beginCaptures: { 0: { name: 'punctuation.section.block.begin.doxa' } },
            end: '\\}', endCaptures: { 0: { name: 'punctuation.section.block.end.doxa' } },
            patterns: inc('comments', 'braces', items, 'goals')
          },
          { name: 'keyword.other.agent.doxa', match: words(['uses', 'receives']) },
          ...inc('type-expression')
        ]
      }))
    },
    braces: { comment: 'a goal in a DCG rule: { G }', begin: '\\{', end: '\\}', patterns: inc('comments', 'braces', 'goals') },
    'agent-item': { name: 'keyword.other.agent.doxa', match: words(BLOCK.split(' ')) },
    'model-item': { name: 'keyword.other.model.doxa', match: words(MODEL.split(' ')) },
    'clause-head': {
      comment: 'the predicate or function that a clause defines, at the start of a line',
      match: `^(${NAME})`,
      captures: caps(['entity.name.function.doxa'])
    },
    keywords: {
      patterns: Object.entries(KEYWORDS).map(([name, list]) => ({ name, match: words(list.split(' ')) }))
    },
    library: {
      patterns: [
        { name: 'support.function.library.doxa', match: words(lib.functions) },
        { name: 'support.constant.library.doxa', match: words(lib.constructors) }
      ]
    },
    binders: {
      comment: 'X\\ body   x\\ body',
      match: `${BEFORE}([A-Za-z_][A-Za-z0-9_']*)\\s*(\\\\)(?!=)`,
      captures: caps(['variable.parameter.doxa', 'keyword.operator.lambda.doxa'])
    },
    variables: {
      patterns: [
        { name: 'variable.language.anonymous.doxa', match: '\\b_(?![A-Za-z0-9_])' },
        { name: 'variable.other.doxa', match: '\\b[A-Z_][A-Za-z0-9_]*' },
        { comment: 'any other name: consumed whole, so that nothing matches inside it', match: NAME }
      ]
    },
    operators: {
      patterns: [
        { name: 'keyword.operator.definition.doxa', match: `(?<!${SYM})(?::-|-->|::=)(?!${SYM})` },
        { comment: 'send, receive, parallel composition', name: 'keyword.operator.process.doxa', match: `!|\\||(?<!${SYM})\\?(?!${SYM})` },
        { name: 'keyword.operator.logical.doxa', match: `;|(?<!${SYM})(?:=>|->|&)(?!${SYM})` },
        { name: 'keyword.operator.doxa', match: `(?!${END})${SYM}+` }
      ]
    },
    punctuation: {
      patterns: [
        { name: 'punctuation.separator.comma.doxa', match: ',' },
        { name: 'punctuation.terminator.doxa', match: END }
      ]
    }
  }
};

const text = JSON.stringify(grammar, null, 2) + '\n';
if (process.argv.includes('--check')) {
  const same = fs.existsSync(OUT) && fs.readFileSync(OUT, 'utf8') === text;
  console.log(same ? 'the grammar is up to date' : 'the grammar is out of date: run node tools/make-grammar.js');
  process.exit(same ? 0 : 1);
}
fs.writeFileSync(OUT, text);
console.log(`${lib.functions.size} predicates and functions, ${lib.constructors.size} constructors of the library`);
