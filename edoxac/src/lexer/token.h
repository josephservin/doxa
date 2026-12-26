#ifndef EDOXA_TOKEN_H
#define EDOXA_TOKEN_H

#include <memory>
#include <string>

// Token kinds of the Edoxa lexer (lambdaProlog lexical syntax): variables start
// with an upper-case letter or '_', constants are lower-case identifiers,
// quoted 'names' or sequences of symbol characters.
enum TokenKind {
  tok_eof,
  tok_name,   // foo, 'Foo bar', +, =<, ::, the abstraction backslash
  tok_var,    // X, _Y, _
  tok_int,    // 42
  tok_float,  // 3.14, 1.0e-3
  tok_string, // "text"
  tok_punct,  // ( ) [ ] { } , |
  tok_term,   // a term that was read before: an argument in the body of a macro
  tok_end,    // the '.' that ends a clause or declaration
};

struct Token {
  TokenKind Kind = tok_eof;
  std::string Text; // name, variable, string contents or punctuation
  long long Int = 0;
  double Float = 0;
  int Line = 0;
  // True when layout (whitespace or a comment) precedes the token.
  // A '(' without layout after a name starts an argument list: f(X)
  bool LayoutBefore = true;
  // From an argument of a macro: no binder of its body binds it
  bool Given = false;
  std::shared_ptr<struct Term> T; // tok_term
};

#endif
