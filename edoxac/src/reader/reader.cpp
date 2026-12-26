// The Edoxa term reader: operator precedence with application by juxtaposition
// and lambdaProlog abstractions.
#include "reader/reader.h"
#include "logger/logger.h"

Reader::Reader(std::vector<Token> Toks, std::string File)
    : Toks(std::move(Toks)), File(std::move(File)) {}

const Token &Reader::ahead(size_t N) const {
  return Pos + N < Toks.size() ? Toks[Pos + N] : Toks.back();
}

void Reader::error(const std::string &Msg) {
  if (!Failed) {
    LogErrorAt(File, cur().Line, Msg);
  }
  Failed = true;
}

bool Reader::expectPunct(const char *P) {
  if (!isPunct(P)) {
    error(std::string("expected '") + P + "' but found '" +
          (cur().Kind == tok_eof ? std::string("end of file") : cur().Text) + "'");
    return false;
  }
  advance();
  return true;
}

std::string Reader::boundName(const std::string &N) const {
  for (auto It = Bound.rbegin(); It != Bound.rend(); ++It) {
    if (It->first == N) {
      return It->second;
    }
  }
  return "";
}

// x\ or X\ : a binder
bool Reader::startsBinder() const {
  const Token &T = cur();
  return (T.Kind == tok_var || (T.Kind == tok_name && !T.Text.empty() && islower((unsigned char)T.Text[0]))) &&
         ahead().Kind == tok_name && ahead().Text == "\\";
}

// Can the current token start an argument of an application?
bool Reader::startsArg() const {
  const Token &T = cur();
  switch (T.Kind) {
  case tok_var:
  case tok_int:
  case tok_float:
  case tok_string:
  case tok_term:
    return true;
  case tok_punct:
    return T.Text == "(" || T.Text == "[";
  case tok_name: {
    if (startsBinder()) {
      return true;
    }
    OpDef D;
    return !infixOp(T.Text, D) && !blockInfix(T.Text, D) && !prefixOp(T.Text, D) && T.Text != "\\" &&
           !blockPrefix(T.Text, D) && !(T.Text == "@" && ahead().Kind == tok_name);
  }
  default:
    return false;
  }
}

// Can the current token start a term (after a prefix operator)?
bool Reader::startsTerm() const {
  if (startsArg()) {
    return true;
  }
  OpDef D;
  return cur().Kind == tok_name && (prefixOp(cur().Text, D) || blockPrefix(cur().Text, D) ||
                                    (cur().Text == "@" && ahead().Kind == tok_name));
}

// T with the variable Var for the variable (or the constant) N
static TermP renamed(const TermP &T, const std::string &N, bool IsVar, const std::string &Var) {
  if (T->K == (IsVar ? Term::Var : Term::Functor) && T->Name == N && T->Args.empty()) {
    return Term::var(Var, T->Line);
  }
  if (T->Args.empty()) {
    return T;
  }
  std::vector<TermP> Args;
  if (!IsVar && T->Name == N) {
    Args.push_back(Term::var(Var, T->Line));
  }
  for (auto &A : T->Args) {
    Args.push_back(renamed(A, N, IsVar, Var));
  }
  return Term::app(!IsVar && T->Name == N ? "call" : T->Name, Args, T->Line);
}

TermP Reader::binder(int MaxPrec) {
  const Token T = cur();
  advance(); // the name
  advance(); // '\'
  std::string Var = T.Text + number();
  Bound.push_back({T.Text, Var});
  int P;
  TermP Body = parse(MaxPrec, P);
  Bound.pop_back();
  if (!Body) {
    return nullptr;
  }
  if (T.Given) { // X\ G where X and G are arguments of a macro: X is bound in G
    Body = renamed(Body, T.Text, T.Kind == tok_var, Var);
  }
  return Term::app("\\", {Term::var(Var, T.Line), Body}, T.Line);
}

TermP Reader::primary() {
  const Token T = cur();
  switch (T.Kind) {
  case tok_int:
    advance();
    return Term::integer(T.Int, T.Line);
  case tok_float:
    advance();
    return Term::floating(T.Float, T.Line);
  case tok_string:
    advance();
    return Term::string(T.Text, T.Line);
  case tok_term:
    advance();
    return T.T;
  case tok_var: {
    advance();
    std::string B = T.Given ? "" : boundName(T.Text);
    if (!B.empty()) {
      return Term::var(B, T.Line);
    }
    if (T.Text == "_") {
      return Term::var("_" + number(), T.Line);
    }
    return Term::var(T.Text, T.Line);
  }
  case tok_name: {
    advance();
    std::string B = T.Given ? "" : boundName(T.Text);
    if (!B.empty()) {
      return Term::var(B, T.Line);
    }
    return Term::atom(T.Text, T.Line);
  }
  case tok_punct:
    if (T.Text == "(") {
      advance();
      int P;
      TermP Inner = parse(1200, P);
      if (!Inner || !expectPunct(")")) {
        return nullptr;
      }
      return Inner;
    }
    if (T.Text == "[") {
      advance();
      if (isPunct("]")) {
        advance();
        return Term::atom("nil", T.Line);
      }
      std::vector<TermP> Elems;
      TermP Tail;
      for (;;) {
        int P;
        TermP E = parse(999, P);
        if (!E) {
          return nullptr;
        }
        Elems.push_back(E);
        if (isPunct(",")) {
          advance();
          continue;
        }
        if (isPunct("|")) {
          advance();
          Tail = parse(999, P);
          if (!Tail) {
            return nullptr;
          }
        }
        if (!expectPunct("]")) {
          return nullptr;
        }
        break;
      }
      TermP L = Tail ? Tail : Term::atom("nil", T.Line);
      for (size_t I = Elems.size(); I-- > 0;) {
        L = Term::app("::", {Elems[I], L}, T.Line);
      }
      return L;
    }
    if (T.Text == "{") {
      // { G }: a goal inside a DCG body
      advance();
      int P;
      TermP Inner = parse(1200, P);
      if (!Inner || !expectPunct("}")) {
        return nullptr;
      }
      return Term::app("{}", {Inner}, T.Line);
    }
    error("unexpected '" + T.Text + "'");
    return nullptr;
  case tok_end:
    error("unexpected end of clause");
    return nullptr;
  case tok_eof:
    error("unexpected end of file");
    return nullptr;
  }
  return nullptr;
}

TermP Reader::parseLeft(int MaxPrec, int &Prec) {
  Prec = 0;
  if (startsBinder()) {
    return binder(MaxPrec);
  }
  const Token T = cur();
  if (T.Kind == tok_name) {
    // negative numeric literals
    if (T.Text == "-" && !ahead().LayoutBefore && (ahead().Kind == tok_int || ahead().Kind == tok_float)) {
      advance();
      Token N = cur();
      advance();
      return N.Kind == tok_int ? Term::integer(-N.Int, T.Line) : Term::floating(-N.Float, T.Line);
    }
    // if C then T else E: self-delimiting, so it may stand anywhere a goal
    // or a term may (also inside a conjunction); the else branch extends to
    // the right as far as the context allows
    if (T.Text == "if" && !boundName(T.Text).size() && (ahead().Kind != tok_punct || ahead().Text == "(" ||
                                                        ahead().Text == "[")) {
      advance();
      int P;
      TermP C = parse(1149, P);
      if (!C) {
        return nullptr;
      }
      if (!isName("then")) {
        error("expected 'then' after the condition of 'if'");
        return nullptr;
      }
      advance();
      TermP Th = parse(1149, P);
      if (!Th) {
        return nullptr;
      }
      TermP R = Term::app("if", {Term::app("then", {C, Th}, T.Line)}, T.Line);
      if (isName("else")) {
        advance();
        TermP El = parse(MaxPrec < 1170 ? std::max(MaxPrec, 999) : 1170, P);
        if (!El) {
          return nullptr;
        }
        R = Term::app("else", {R, El}, T.Line);
      }
      Prec = 1;
      return R;
    }
    // f(a, b): standard notation when '(' follows the name directly
    if (ahead().Kind == tok_punct && ahead().Text == "(" && !ahead().LayoutBefore) {
      return standardApp(Prec);
    }
    // @a and @a(F): the nominal a, and F at the world (or moment) a names, as
    // in hybrid logic. The formula is always in parentheses.
    if (T.Text == "@" && ahead().Kind == tok_name) {
      advance();
      TermP Nom = Term::atom(cur().Text, cur().Line);
      advance();
      if (isPunct("(")) {
        advance();
        int P;
        TermP Arg = parse(1200, P);
        if (!Arg || !expectPunct(")")) {
          return nullptr;
        }
        return Term::app("@", {Nom, Arg}, T.Line);
      }
      if (startsTerm()) {
        error("write @" + Nom->Name + "(F): the formula after a nominal is in parentheses");
        return nullptr;
      }
      return Term::app("@", {Nom}, T.Line);
    }
    OpDef D;
    if ((prefixOp(T.Text, D) || blockPrefix(T.Text, D)) && !boundName(T.Text).size()) {
      advance();
      if (startsTerm()) {
        int OpPrec = D.Prec > MaxPrec ? MaxPrec : D.Prec;
        int ArgMax = D.Type == fy ? OpPrec : OpPrec - 1;
        int P;
        TermP Arg = parse(ArgMax, P);
        if (!Arg) {
          return nullptr;
        }
        Prec = OpPrec;
        return Term::app(T.Text, {Arg}, T.Line);
      }
      return Term::atom(T.Text, T.Line);
    }
  }
  if (T.Kind == tok_var && ahead().Kind == tok_punct && ahead().Text == "(" && !ahead().LayoutBefore) {
    return standardApp(Prec);
  }
  return primary();
}

// name(a1, ..., an) is name a1 ... an;  Var(a1, ..., an) is call Var a1 ... an
TermP Reader::standardApp(int &Prec) {
  const Token T = cur();
  TermP Head = primary(); // the name or variable
  advance();              // '('
  std::vector<TermP> Args;
  if (!isPunct(")")) {
    for (;;) {
      int P;
      TermP A = parse(999, P);
      if (!A) {
        return nullptr;
      }
      Args.push_back(A);
      if (!isPunct(",")) {
        break;
      }
      advance();
    }
  }
  if (!expectPunct(")")) {
    return nullptr;
  }
  Prec = 0;
  if (Head->K == Term::Var) {
    Args.insert(Args.begin(), Head);
    return Term::app("call", Args, T.Line);
  }
  return Term::app(T.Text, Args, T.Line);
}

static bool applicable(const TermP &T) {
  if (T->K == Term::Var) {
    return true;
  }
  return T->K == Term::Functor;
}

TermP Reader::parse(int MaxPrec, int &Prec) {
  TermP Left = parseLeft(MaxPrec, Prec);
  if (!Left) {
    return nullptr;
  }
  for (;;) {
    // Application by juxtaposition: f a b
    if (Prec == 0 && applicable(Left) && startsArg()) {
      std::vector<TermP> Args;
      while (startsArg()) {
        TermP A = startsBinder() ? binder(MaxPrec) : primary();
        if (!A) {
          return nullptr;
        }
        Args.push_back(A);
      }
      if (Left->K == Term::Var || Left->is("\\", 2) || Left->Name == "call") {
        std::vector<TermP> All{Left};
        All.insert(All.end(), Args.begin(), Args.end());
        Left = Term::app("call", All, Left->Line);
      } else {
        auto N = Term::app(Left->Name, Left->Args, Left->Line);
        N->Args.insert(N->Args.end(), Args.begin(), Args.end());
        Left = N;
      }
      continue;
    }
    const Token &T = cur();
    std::string Name;
    if (T.Kind == tok_name || (T.Kind == tok_punct && (T.Text == "," || T.Text == "|"))) {
      Name = T.Text;
    } else {
      return Left;
    }
    OpDef D;
    if (!(infixOp(Name, D) || blockInfix(Name, D)) || D.Prec > MaxPrec) {
      return Left;
    }
    int LeftMax = D.Type == yfx ? D.Prec : D.Prec - 1;
    int RightMax = D.Type == xfy ? D.Prec : D.Prec - 1;
    if (Prec > LeftMax) {
      return Left;
    }
    int Line = T.Line;
    advance();
    int P;
    TermP Right = parse(RightMax, P);
    if (!Right) {
      return nullptr;
    }
    Left = Term::app(Name, {Left, Right}, Line);
    Prec = D.Prec;
  }
}

TermP Reader::parseTerm(int MaxPrec) {
  Failed = false;
  int P;
  TermP T = parse(MaxPrec, P);
  return T && Expand ? Expand(T) : T;
}

void Reader::skipToEnd() {
  while (cur().Kind != tok_end && cur().Kind != tok_eof) {
    advance();
  }
  if (cur().Kind == tok_end) {
    advance();
  }
}

TermP Reader::readClause() {
  Failed = false;
  int P;
  TermP T = parse(1200, P);
  if (T && cur().Kind != tok_end) {
    error("operator expected before '" + cur().Text + "'");
    T = nullptr;
  }
  if (!T) {
    skipToEnd();
    return nullptr;
  }
  advance();
  return Expand ? Expand(T) : T;
}

bool Reader::takeDefinition(std::string &Text) {
  size_t E = Pos;
  while (Toks[E].Kind != tok_end && Toks[E].Kind != tok_eof) {
    ++E;
  }
  if (E < Pos + 2 || Toks[E - 1].Kind != tok_string || Toks[E - 2].Kind != tok_name || Toks[E - 2].Text != "=") {
    return false;
  }
  Text = Toks[E - 1].Text;
  Toks.erase(Toks.begin() + E - 2, Toks.begin() + E);
  return true;
}

bool Reader::splitBecause() {
  // It ends the declaration: because "text" . or because "text" [ ... ] .
  auto Ends = [&](size_t I) {
    if (Toks[I].Kind != tok_name || Toks[I].Text != "because" || Toks[I + 1].Kind != tok_string) {
      return false;
    }
    int Depth = 0;
    for (I += 2; Toks[I].Kind == tok_punct || Depth; ++I) {
      if (Toks[I].Kind == tok_end || Toks[I].Kind == tok_eof) {
        break;
      }
      if (Toks[I].Kind == tok_punct) {
        Depth += Toks[I].Text == "[" || Toks[I].Text == "(";
        Depth -= Toks[I].Text == "]" || Toks[I].Text == ")";
        if (!Depth) {
          ++I;
          break;
        }
      }
    }
    return Toks[I].Kind == tok_end;
  };
  int Depth = 0;
  for (size_t I = Pos; Toks[I].Kind != tok_end && Toks[I].Kind != tok_eof; ++I) {
    const Token &T = Toks[I];
    if (T.Kind == tok_punct) {
      Depth += T.Text == "(" || T.Text == "[" || T.Text == "{";
      Depth -= T.Text == ")" || T.Text == "]" || T.Text == "}";
    }
    // At the start of a goal it is an ordinary name, as everywhere else
    if (Depth || I == Pos || Toks[I - 1].Text == "," || Toks[I - 1].Text == ":-" || !Ends(I)) {
      continue;
    }
    Toks[I].Kind = tok_end;
    Toks[I].Text = ".";
    return true;
  }
  return false;
}
