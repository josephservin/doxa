#include "front/macro.h"
#include "logger/logger.h"

#include <algorithm>
#include <cctype>
#include <set>

static bool isPunct(const Token &T, const char *P) { return T.Kind == tok_punct && T.Text == P; }
static bool isName(const Token &T, const char *N) { return T.Kind == tok_name && T.Text == N; }

static Token endToken(int Line) {
  Token T;
  T.Kind = tok_end;
  T.Text = ".";
  T.Line = Line;
  return T;
}

static std::vector<Token> closed(std::vector<Token> Ts, int Line) {
  Ts.push_back(endToken(Line));
  Token E;
  E.Line = Line;
  Ts.push_back(E);
  return Ts;
}

bool readMacro(Reader &R, Macro &M) {
  M.File = R.file();
  M.Line = R.cur().Line;
  std::vector<Token> Pattern;
  auto Bad = [&](const std::string &Why) {
    LogErrorAt(M.File, M.Line, Why);
    R.skipToEnd();
    return false;
  };
  // infix 950, infixl 500, infixr 600: then an operator between two patterns
  if ((R.isName("infix") || R.isName("infixl") || R.isName("infixr")) && R.peek(1).Kind == tok_int) {
    M.IsOp = M.OpGiven = true;
    M.Op.Type = R.isName("infix") ? xfx : R.isName("infixl") ? yfx : xfy;
    R.advance();
    if (R.cur().Int < 1 || R.cur().Int > 1149) {
      return Bad("the priority of an operator is a number from 1 to 1149");
    }
    M.Op.Prec = (int)R.cur().Int;
    R.advance();
  } else if (R.cur().Kind != tok_name) {
    M.IsOp = true;
    M.Op = {950, xfx}; // looser than = and not, tighter than , and =>
  }
  if (M.IsOp) { // the operator is after the first token or bracket
    size_t I = 0;
    int Open = 0;
    do {
      Open += isPunct(R.peek(I), "(") || isPunct(R.peek(I), "[");
      Open -= isPunct(R.peek(I), ")") || isPunct(R.peek(I), "]");
      ++I;
    } while (Open > 0 && R.peek(I).Kind != tok_end && R.peek(I).Kind != tok_eof);
    OpDef D;
    const Token &O = R.peek(I);
    M.Name = O.Text;
    if (O.Kind != tok_name || O.Text == "=") {
      return Bad("expected the name of a macro, or an operator as in macro A unless B = ...");
    }
    if (infixOp(M.Name, D) || prefixOp(M.Name, D) || M.Name == "\\" || M.Name == "@" || M.Name == "#" || M.Name == "##") {
      return Bad(M.Name + " is an operator of the language already");
    }
    if (agentInfixOp(M.Name, D) || agentPrefixOp(M.Name, D) ||
        modelInfixOp(M.Name, D) || modelPrefixOp(M.Name, D)) {
      return Bad(M.Name + " is a word of agent, system or model blocks already");
    }
  } else {
    M.Name = R.cur().Text;
  }
  int Depth = 0;
  while (Depth || !(isName(R.cur(), "=") || isPunct(R.cur(), "{"))) {
    const Token &T = R.cur();
    if (T.Kind == tok_eof || T.Kind == tok_end) {
      return Bad("write a macro as macro " + M.Name + " X Y = term.  or macro " + M.Name + " X Y { declarations }");
    }
    Depth += isPunct(T, "(") || isPunct(T, "[");
    Depth -= isPunct(T, ")") || isPunct(T, "]");
    Pattern.push_back(T);
    R.advance();
  }
  M.Items = isPunct(R.cur(), "{");
  R.advance();
  for (Depth = 0;; R.advance()) {
    const Token &T = R.cur();
    if (T.Kind == tok_eof) {
      return Bad(M.Items ? "the block of the macro " + M.Name + " is not closed" : "the macro " + M.Name + " has no end");
    }
    if (M.Items ? !Depth && isPunct(T, "}") : T.Kind == tok_end) {
      break;
    }
    Depth += isPunct(T, "{");
    Depth -= isPunct(T, "}");
    M.Body.push_back(T);
  }
  R.advance();
  if (M.Items && R.cur().Kind == tok_end) {
    R.advance();
  }
  if (M.Items ? !M.Body.empty() && M.Body.back().Kind != tok_end && !isPunct(M.Body.back(), "}") : M.Body.empty()) {
    LogErrorAt(M.File, M.Line, M.Items ? "the last declaration of the macro " + M.Name + " has no '.'"
                                       : "the macro " + M.Name + " has no body");
    return false;
  }
  std::map<std::string, OpDef> Ops;
  if (R.Ops) {
    Ops = *R.Ops;
  }
  if (M.IsOp && (M.OpGiven || !Ops.count(M.Name))) {
    Ops[M.Name] = M.Op;
  }
  Reader P(closed(Pattern, M.Line), M.File);
  P.Ops = &Ops;
  M.Pattern = P.readClause();
  if (!M.Pattern) {
    return false;
  }
  if (M.Pattern->K != Term::Functor || M.Pattern->Name != M.Name || (M.IsOp && M.Pattern->Args.size() != 2)) {
    LogErrorAt(M.File, M.Line, M.IsOp ? "the pattern of an operator is A " + M.Name + " B, with ( ) around parts of several words"
                                      : "a macro starts with its name: macro " + M.Name + " X Y ...");
    return false;
  }
  return true;
}

void scanMacros(const std::vector<Token> &Toks, const std::string &File, MacroTable &Out, const MacroFinder &Imported) {
  Reader R(Toks, File);
  std::map<std::string, OpDef> Ops;
  R.Ops = &Ops;
  bool Start = true, Predicate = false; // Predicate: the module declares a predicate macro
  int Depth = 0;
  while (!R.atEnd()) {
    if (Start && !Depth && R.isName("macro") && !Predicate) {
      R.advance();
      auto M = std::make_shared<Macro>();
      if (readMacro(R, *M)) {
        Out[M->Name].push_back(M);
        if (M->IsOp) {
          Ops.insert({M->Name, M->Op});
        }
      }
      continue;
    }
    if (Start && !Depth && (R.isName("type") || R.isName("func")) && R.peek(1).Kind == tok_name &&
        R.peek(1).Text == "macro") {
      Predicate = true;
    }
    if (Start && !Depth && (R.isName("accumulate") || R.isName("import"))) {
      for (R.advance(); R.cur().Kind == tok_name || R.isPunct(","); R.advance()) {
        if (R.cur().Kind != tok_name) {
          continue;
        }
        if (const MacroTable *T = Imported(R.cur().Text)) {
          for (auto &[N, Ms] : *T) {
            Out.insert({N, Ms});
            for (auto &M : Ms) {
              if (M->IsOp) {
                Ops.insert({N, M->Op});
              }
            }
          }
        }
      }
    }
    Depth += R.isPunct("{");
    Depth -= R.isPunct("}");
    Start = R.cur().Kind == tok_end || R.isPunct("}");
    R.advance();
  }
}

// ---------------------------------------------------------------------------

const Macro *Expander::find(const std::string &Name) const {
  auto It = Table.find(Name);
  return It == Table.end() ? nullptr : It->second[0].get();
}

static bool equal(const TermP &A, const TermP &B) {
  if (A->K != B->K || A->Name != B->Name || A->Args.size() != B->Args.size() || A->I != B->I || A->F != B->F) {
    return false;
  }
  for (size_t I = 0; I < A->Args.size(); ++I) {
    if (!equal(A->Args[I], B->Args[I])) {
      return false;
    }
  }
  return true;
}

bool Expander::match(const TermP &P, const TermP &T, Bindings &B) {
  if (P->isVar()) {
    auto R = B.insert({P->Name, T});
    return R.second || equal(R.first->second, T);
  }
  // Who owes What: read as Who applied to owes and What, and so is ann owes money
  if (P->K == Term::Functor && P->Name == "call" && P->Args.size() > 1 && P->Args[0]->isVar() &&
      T->K == Term::Functor) {
    size_t N = P->Args.size() - 1;
    if (T->Args.size() < N) {
      return false;
    }
    size_t First = T->Args.size() - N;
    TermP Head;
    if (T->Name == "call") {
      if (!First) {
        return false;
      }
      Head = First == 1 ? T->Args[0] : Term::app("call", {T->Args.begin(), T->Args.begin() + First}, T->Line);
    } else {
      Head = Term::app(T->Name, {T->Args.begin(), T->Args.begin() + First}, T->Line);
    }
    if (!match(P->Args[0], Head, B)) {
      return false;
    }
    for (size_t I = 0; I < N; ++I) {
      if (!match(P->Args[I + 1], T->Args[First + I], B)) {
        return false;
      }
    }
    return true;
  }
  if (P->K != T->K || P->Args.size() != T->Args.size()) {
    return false;
  }
  if (P->Args.empty()) {
    return equal(P, T);
  }
  if (P->Name != T->Name) {
    return false;
  }
  for (size_t I = 0; I < P->Args.size(); ++I) {
    if (!match(P->Args[I], T->Args[I], B)) {
      return false;
    }
  }
  return true;
}

// A term as the user wrote it: without the numbers of bound and new variables
static std::string text(const TermP &T) {
  std::string S = T->str(), Out;
  for (size_t I = 0; I < S.size(); ++I) {
    if (S[I] == '$' && I) {
      if (I + 1 < S.size() && S[I + 1] == 'm') { // $m<use>, $m<use>$<number>
        ++I;
      }
      while (I + 1 < S.size() && isdigit((unsigned char)S[I + 1])) {
        ++I;
      }
      continue;
    }
    Out += S[I];
  }
  for (size_t P; (P = Out.find("(call ")) != std::string::npos;) {
    Out.erase(P + 1, 5); // Who owes What
  }
  bool Around = Out.size() > 1 && Out[0] == '(' && T->K == Term::Functor && !T->Args.empty();
  return Around ? Out.substr(1, Out.size() - 2) : Out;
}

const Macro *Expander::choose(const TermP &T, Bindings &B, size_t &Extra) {
  const std::vector<MacroP> &Ms = Table.at(T->Name);
  if (++Uses > 100000 || Depth > 1000) {
    if (Uses < 1000000) {
      LogErrorAt(File, T->Line, "the macro " + T->Name + " does not come to an end");
    }
    if (Uses > 100000) { // of the whole file: say it once
      Uses = 1000000;
    }
    return nullptr;
  }
  size_t Most = Ms[0]->Items ? 0 : T->Args.size();
  for (Extra = 0; Extra <= Most; ++Extra) {
    TermP U = Extra ? Term::app(T->Name, {T->Args.begin(), T->Args.end() - (long)Extra}, T->Line) : T;
    for (auto &M : Ms) {
      B.clear();
      if (match(M->Pattern, U, B)) {
        LogMacro(File, T->Line, T->Name, M->File, M->Line);
        return M.get();
      }
    }
  }
  // a macro sees its arguments as they are written; if they do not fit, macros in them
  // are replaced first
  if (TermP U = inside(T); !U) {
    return nullptr;
  } else if (U != T) {
    return choose(U, B, Extra);
  }
  std::string S = text(T);
  LogErrorAt(File, T->Line, "no pattern of the macro " + T->Name + " fits " + (S.size() > 200 ? S.substr(0, 200) + "..." : S) +
                                "; the first is " + text(Ms[0]->Pattern));
  return nullptr;
}

// Can the atom N stand as a name wherever a name can?
static bool plainName(const std::string &N) {
  OpDef D;
  return !N.empty() && !infixOp(N, D) && !prefixOp(N, D) && N != "\\" && N != "@" && N != "then";
}

static Token given(const TermP &T, int Line, const std::map<std::string, OpDef> &Ops) {
  Token K;
  K.Line = Line;
  K.Given = true;
  K.Kind = tok_term;
  K.T = T;
  if (T->K == Term::Var) {
    K.Kind = tok_var;
    K.Text = T->Name;
  } else if (T->K == Term::String) {
    K.Kind = tok_string;
    K.Text = T->Name;
  } else if (T->isAtom() && plainName(T->Name) && !Ops.count(T->Name)) {
    K.Kind = tok_name;
    K.Text = T->Name;
  } else if (T->K == Term::Int && T->I >= 0) {
    K.Kind = tok_int;
    K.Int = T->I;
    K.Text = std::to_string(T->I);
  } else {
    K.Text = text(T);
  }
  return K;
}

bool Expander::fill(const Macro &M, const Bindings &B, int Line, std::vector<Token> &Out) {
  const std::vector<Token> &Ts = M.Body;
  std::string New = "$m" + std::to_string(Uses);
  auto Param = [&](const Token &T) -> TermP {
    auto It = T.Kind == tok_var && !T.Given ? B.find(T.Text) : B.end();
    return It == B.end() ? nullptr : It->second;
  };
  // The text of an operand of ##
  auto Piece = [&](size_t I, std::string &S) {
    if (I >= Ts.size()) {
      return false;
    }
    TermP P = Param(Ts[I]);
    if (P ? P->isAtom() || P->K == Term::String : Ts[I].Kind == tok_string || Ts[I].Kind == tok_name || Ts[I].Kind == tok_int) {
      S += P ? P->Name : Ts[I].Text;
      return true;
    }
    if (P && P->K == Term::Int) {
      S += std::to_string(P->I);
      return true;
    }
    LogErrorAt(File, Line, "macro " + M.Name + ": ## joins names, texts and numbers, not " + (P ? text(P) : Ts[I].Text));
    return false;
  };
  size_t Item = Out.size(); // where the current declaration starts
  int Last = Line;          // the last line of its arguments: errors are reported there
  auto Close = [&] {
    for (size_t I = Item; I < Out.size(); ++I) {
      Out[I].Line = Last;
    }
    if (Last != Line) {
      LogMacro(File, Last, M.Name, M.File, M.Line);
    }
    Item = Out.size();
    Last = Line;
  };
  for (size_t I = 0; I < Ts.size(); ++I) {
    const Token &T = Ts[I];
    if (I + 1 < Ts.size() && isName(Ts[I + 1], "##")) {
      Token K = T;
      K.Kind = tok_name;
      K.Given = true;
      K.Text.clear();
      if (!Piece(I, K.Text)) {
        return false;
      }
      while (I + 1 < Ts.size() && isName(Ts[I + 1], "##")) {
        if (!Piece(I + 2, K.Text)) {
          return false;
        }
        I += 2;
      }
      Out.push_back(K);
      continue;
    }
    if (isName(T, "#") && I + 1 < Ts.size() && Param(Ts[I + 1])) { // #X: the text of X
      TermP P = Param(Ts[++I]);
      Token K = T;
      K.Kind = tok_string;
      K.Text = P->K == Term::String || P->isAtom() ? P->Name : text(P);
      Out.push_back(K);
      continue;
    }
    if (TermP P = Param(T)) {
      Last = std::max(Last, P->Line);
      Token K = given(P, Line, Ops);
      K.LayoutBefore = T.LayoutBefore;
      Out.push_back(K);
      continue;
    }
    Token K = T;
    if (T.Kind == tok_var && !T.Given && T.Text != "_") {
      K.Text += New;
    }
    Out.push_back(K);
    if (T.Kind == tok_end) {
      Close();
    }
  }
  Close();
  return true;
}

TermP Expander::inside(const TermP &T) {
  std::vector<TermP> Args;
  bool Same = true;
  // long lists without recursion
  if (T->is("::", 2)) {
    std::vector<std::pair<TermP, int>> Es;
    TermP L = T;
    for (; L->is("::", 2); L = L->Args[1]) {
      Es.push_back({term(L->Args[0]), L->Line});
      if (!Es.back().first) {
        return nullptr;
      }
      Same &= Es.back().first == L->Args[0];
    }
    TermP End = term(L);
    if (!End) {
      return nullptr;
    }
    if (Same && End == L) {
      return T;
    }
    for (size_t I = Es.size(); I--;) {
      End = Term::app("::", {Es[I].first, End}, Es[I].second);
    }
    return End;
  }
  for (auto &A : T->Args) {
    Args.push_back(term(A));
    if (!Args.back()) {
      return nullptr;
    }
    Same &= Args.back() == A;
  }
  return Same ? T : Term::app(T->Name, Args, T->Line);
}

TermP Expander::term(const TermP &T) {
  if (Table.empty() || T->K != Term::Functor) {
    return T;
  }
  const Macro *M = find(T->Name);
  if (!M) {
    return inside(T);
  }
  if (M->Items) {
    LogErrorAt(File, T->Line, "the macro " + T->Name + " stands for declarations: it is an item of its own, not a part of a term");
    return nullptr;
  }
  Bindings B;
  std::vector<Token> Out;
  size_t Extra = 0;
  if (!(M = choose(T, B, Extra)) || !fill(*M, B, T->Line, Out)) {
    return nullptr;
  }
  Reader R(closed(Out, T->Line), File);
  R.Ops = &Ops;
  R.countFrom(Uses);
  TermP X = R.readClause();
  if (!X) {
    return nullptr;
  }
  if (Extra) { // the result is a function or predicate, applied to the rest
    bool Plain = X->K == Term::Functor && X->Name != "\\" && X->Name != "call";
    std::vector<TermP> Args = Plain ? X->Args : std::vector<TermP>{X};
    if (X->Name == "call" && X->K == Term::Functor) {
      Args = X->Args;
    }
    Args.insert(Args.end(), T->Args.end() - (long)Extra, T->Args.end());
    X = Term::app(Plain ? X->Name : "call", Args, T->Line);
  }
  ++Depth;
  X = term(X);
  --Depth;
  return X;
}

bool Expander::items(const TermP &T, std::vector<Token> &Out) {
  Bindings B;
  size_t Extra = 0;
  const Macro *M = choose(T, B, Extra);
  if (!M || !fill(*M, B, T->Line, Out)) {
    return false;
  }
  if (Show) {
    printf("%s:%d: %s\n", File.c_str(), T->Line, text(T).c_str());
    std::string Line;
    int Braces = 0;
    for (size_t I = 0; I < Out.size(); ++I) {
      const Token &K = Out[I];
      std::string S = K.T && K.Kind == tok_term ? "(" + text(K.T) + ")" : K.Kind == tok_string ? "\"" + K.Text + "\"" : K.Text;
      if (size_t D = S.find('$'); K.Kind == tok_var && D != std::string::npos) {
        S = S.substr(0, D);
      }
      Braces -= isPunct(K, "}");
      bool Tight = K.Kind == tok_end || isPunct(K, ",") || isPunct(K, ")") || isPunct(K, "]") || !K.LayoutBefore;
      Line += (Line.empty() || Tight ? "" : " ") + S;
      if (K.Kind == tok_end || isPunct(K, "{") || isPunct(K, "}")) {
        printf("    %s%s\n", std::string((size_t)std::max(0, Braces) * 4, ' ').c_str(), Line.c_str());
        Line.clear();
      }
      Braces += isPunct(K, "{");
    }
  }
  return true;
}
