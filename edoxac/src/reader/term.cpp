#include "reader/term.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>

TermP Term::var(const std::string &N, int Line) {
  auto T = std::make_shared<Term>();
  T->K = Var;
  T->Name = N;
  T->Line = Line;
  return T;
}

TermP Term::atom(const std::string &N, int Line) { return app(N, {}, Line); }

TermP Term::app(const std::string &N, std::vector<TermP> Args, int Line) {
  auto T = std::make_shared<Term>();
  T->K = Functor;
  T->Name = N;
  T->Args = std::move(Args);
  T->Line = Line;
  return T;
}

TermP Term::integer(long long V, int Line) {
  auto T = std::make_shared<Term>();
  T->K = Int;
  T->I = V;
  T->Line = Line;
  return T;
}

TermP Term::floating(double V, int Line) {
  auto T = std::make_shared<Term>();
  T->K = Float;
  T->F = V;
  T->Line = Line;
  return T;
}

TermP Term::string(const std::string &S, int Line) {
  auto T = std::make_shared<Term>();
  T->K = String;
  T->Name = S;
  T->Line = Line;
  return T;
}

static bool needsQuotes(const std::string &N) {
  if (N.empty()) {
    return true;
  }
  if (N == "[]" || N == "{}" || N == ";" || N == "!" || N == ",") {
    return false;
  }
  if (islower((unsigned char)N[0])) {
    for (char C : N) {
      if (!isalnum((unsigned char)C) && C != '_' && C != '.') {
        return true;
      }
    }
    return false;
  }
  for (char C : N) {
    if (!strchr("+-*/\\^<>=~:.?@#&$", C)) {
      return true;
    }
  }
  return false;
}

std::string Term::str() const {
  std::ostringstream OS;
  switch (K) {
  case Var:
    return Name;
  case Int:
    OS << I;
    return OS.str();
  case Float:
    OS << F;
    if (OS.str().find_first_of(".e") == std::string::npos) {
      OS << ".0";
    }
    return OS.str();
  case String:
    return "\"" + Name + "\"";
  case Functor:
    break;
  }
  if (Name == "::" && Args.size() == 2) {
    std::string S = "[" + Args[0]->str();
    const Term *Rest = Args[1].get();
    while (Rest->K == Functor && Rest->Name == "::" && Rest->Args.size() == 2) {
      S += ", " + Rest->Args[0]->str();
      Rest = Rest->Args[1].get();
    }
    if (!(Rest->K == Functor && Rest->Name == "nil" && Rest->Args.empty())) {
      S += " | " + Rest->str();
    }
    return S + "]";
  }
  std::string N = needsQuotes(Name) ? "'" + Name + "'" : Name;
  if (Args.empty()) {
    return N;
  }
  if (Name == "\\" && Args.size() == 2) {
    return "(" + Args[0]->str() + "\\ " + Args[1]->str() + ")";
  }
  if (Args.size() == 2 && (Name == "," || Name == ";" || Name == "->" || Name == "=" ||
                           Name == ":-" || Name == "+" || Name == "-" || Name == "*" ||
                           Name == "/" || Name == "<" || Name == ">" || Name == "=<" ||
                           Name == ">=" || Name == "\\=" || Name == "^" || Name == "&" ||
                           Name == "=>" || Name == "is" || Name == "!" || Name == "?" ||
                           Name == "|" || Name == "div" || Name == "mod")) {
    return "(" + Args[0]->str() + " " + Name + " " + Args[1]->str() + ")";
  }
  std::string S = "(" + N;
  for (auto &A : Args) {
    S += " " + A->str();
  }
  return S + ")";
}

void termVars(const TermP &T, std::vector<std::string> &Out) {
  if (T->K == Term::Var) {
    if (std::find(Out.begin(), Out.end(), T->Name) == Out.end()) {
      Out.push_back(T->Name);
    }
    return;
  }
  for (auto &A : T->Args) {
    termVars(A, Out);
  }
}

bool listElements(const TermP &T, std::vector<TermP> &Out) {
  const Term *Cur = T.get();
  TermP CurP = T;
  while (CurP->K == Term::Functor && CurP->Name == "::" && CurP->Args.size() == 2) {
    Out.push_back(CurP->Args[0]);
    CurP = CurP->Args[1];
  }
  (void)Cur;
  return CurP->K == Term::Functor && CurP->Name == "nil" && CurP->Args.empty();
}

void flattenOp(const TermP &T, const char *Op, std::vector<TermP> &Out) {
  if (T->K == Term::Functor && T->Name == Op && T->Args.size() == 2) {
    flattenOp(T->Args[0], Op, Out);
    flattenOp(T->Args[1], Op, Out);
  } else {
    Out.push_back(T);
  }
}

TermP mkList(const std::vector<TermP> &Elems, TermP Tail, int Line) {
  TermP L = Tail ? Tail : Term::atom("nil", Line);
  for (size_t I = Elems.size(); I-- > 0;) {
    L = Term::app("::", {Elems[I], L}, Line);
  }
  return L;
}
