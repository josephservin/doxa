#ifndef EDOXA_READER_H
#define EDOXA_READER_H

#include <algorithm>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "lexer/token.h"
#include "reader/term.h"

// Operator definitions (see ops.cpp)
enum OpType { xfx, xfy, yfx, fy, fx };
struct OpDef {
  int Prec = 0;
  OpType Type = xfx;
};
bool agentInfixOp(const std::string &Name, OpDef &Out);
bool agentPrefixOp(const std::string &Name, OpDef &Out);
bool modelInfixOp(const std::string &Name, OpDef &Out);
bool modelPrefixOp(const std::string &Name, OpDef &Out);
bool infixOp(const std::string &Name, OpDef &Out);
bool prefixOp(const std::string &Name, OpDef &Out);

// Reads Edoxa terms in lambdaProlog syntax:
//   application by juxtaposition   append (X :: L1) L2 (X :: L3)
//   abstraction                    x\ p x       X\ Y\ q X Y
//   lists                          [1, 2 | T]   nil   X :: L
// An application f a b is the term f(a, b); a variable or an abstraction in
// head position gives call(F, a, b). An abstraction x\ T is the term
// '\'(X, T), with its bound variable renamed apart.
class Reader {
public:
  Reader(std::vector<Token> Toks, std::string File);

  bool atEnd() const { return cur().Kind == tok_eof; }

  // Read a term terminated by the end token '.'; null after a syntax error
  // (the reader then skips to the next end token)
  TermP readClause();

  // Token-level access, used for agent blocks
  const Token &cur() const { return Toks[Pos]; }
  // The token N places after the current one (the last token past the end)
  const Token &peek(size_t N) const { return Toks[std::min(Pos + N, Toks.size() - 1)]; }
  void advance() {
    if (Pos + 1 < Toks.size()) {
      ++Pos;
    }
  }
  bool isPunct(const char *P) const { return cur().Kind == tok_punct && cur().Text == P; }
  bool isName(const char *N) const { return cur().Kind == tok_name && cur().Text == N; }
  // Parse a term at the given priority, without requiring an end token
  TermP parseTerm(int MaxPrec);
  void skipToEnd();
  // If the current declaration ends in '= "text"', remove that and give the text
  bool takeDefinition(std::string &Text);
  // clause because "text" [args].  If the current declaration has this form, it
  // ends before 'because' from now on, and what follows is one of its own
  bool splitBecause();
  // Does the current declaration (up to its end token) contain the name N?
  bool declHas(const char *N) const {
    for (size_t I = Pos; I < Toks.size() && Toks[I].Kind != tok_end && Toks[I].Kind != tok_eof; ++I) {
      if (Toks[I].Kind == tok_name && Toks[I].Text == N) {
        return true;
      }
    }
    return false;
  }
  // Does the current declaration contain the punctuation P?
  bool declHasPunct(const char *P) const {
    for (size_t I = Pos; I < Toks.size() && Toks[I].Kind != tok_end && Toks[I].Kind != tok_eof; ++I) {
      if (Toks[I].Kind == tok_punct && Toks[I].Text == P) {
        return true;
      }
    }
    return false;
  }
  // Inside an agent or system block the item keywords are prefix operators
  // (believe, action, norm, ...) and the item operators (pre, when, obliges,
  // ...) are infix operators; inside a model block, those of model blocks
  bool InAgent = false;
  bool InModel = false;
  const std::map<std::string, OpDef> *Ops = nullptr; // those that macros declare: macro A unless B = ...
  bool blockInfix(const std::string &N, OpDef &D) const {
    if (Ops) {
      auto It = Ops->find(N);
      if (It != Ops->end()) {
        D = It->second;
        return true;
      }
    }
    return (InAgent && agentInfixOp(N, D)) || (InModel && modelInfixOp(N, D));
  }
  bool blockPrefix(const std::string &N, OpDef &D) const {
    return (InAgent && agentPrefixOp(N, D)) || (InModel && modelPrefixOp(N, D));
  }
  const std::string &file() const { return File; }
  // Applied to each term that parseTerm and readClause give: macros (front/macro.h)
  std::function<TermP(const TermP &)> Expand;
  // The next tokens, before the current one
  void insert(const std::vector<Token> &Ts) { Toks.insert(Toks.begin() + (long)Pos, Ts.begin(), Ts.end()); }
  // Another reader has numbered variables for the same clause: number them otherwise
  void countFrom(int Use) { Suffix = "m" + std::to_string(Use) + "$"; }

private:
  std::vector<Token> Toks;
  std::string File;
  size_t Pos = 0;
  int Counter = 0;
  std::string Suffix;
  std::string number() { return "$" + Suffix + std::to_string(++Counter); }
  bool Failed = false;
  std::vector<std::pair<std::string, std::string>> Bound; // binder name -> variable

  const Token &ahead(size_t N = 1) const;
  bool expectPunct(const char *P);
  void error(const std::string &Msg);

  TermP parse(int MaxPrec, int &Prec);
  TermP parseLeft(int MaxPrec, int &Prec);
  TermP primary();
  TermP standardApp(int &Prec);
  bool startsBinder() const;
  TermP binder(int MaxPrec);
  bool startsArg() const;
  bool startsTerm() const;
  std::string boundName(const std::string &N) const;
};

#endif
