#include "hlds/hlds.h"

TypeP Type::var(int Id) {
  auto T = std::make_shared<Type>();
  T->K = Var;
  T->VarId = Id;
  return T;
}

TypeP Type::con(const std::string &Name, std::vector<TypeP> Args) {
  auto T = std::make_shared<Type>();
  T->K = Con;
  T->Name = Name;
  T->Args = std::move(Args);
  return T;
}

TypeP Type::pred(std::vector<TypeP> Args) {
  auto T = std::make_shared<Type>();
  T->K = Pred;
  T->Args = std::move(Args);
  return T;
}

TypeP Type::func(std::vector<TypeP> Args) {
  auto T = std::make_shared<Type>();
  T->K = Func;
  T->Args = std::move(Args);
  return T;
}

static std::string shortName(const std::string &N) {
  // builtin.int -> int, list.list -> list
  size_t Dot = N.rfind('.');
  return Dot == std::string::npos ? N : N.substr(Dot + 1);
}

// Edoxa notation: list int, int -> int -> o, (A -> B) -> list A -> list B -> o
static std::string arg(const Type &T) {
  bool Simple = T.K == Type::Var || (T.K == Type::Con && (T.Args.empty() || T.Name == "{}")) ||
                (T.K == Type::Pred && T.Args.empty());
  return Simple ? T.str() : "(" + T.str() + ")";
}

std::string Type::str() const {
  switch (K) {
  case Var:
    return "T" + std::to_string(VarId);
  case Con: {
    if (Name == "{}") {
      std::string S = "{";
      for (size_t I = 0; I < Args.size(); ++I) {
        S += (I ? ", " : "") + Args[I]->str();
      }
      return S + "}";
    }
    std::string S = shortName(Name);
    for (auto &A : Args) {
      S += " " + arg(*A);
    }
    return S;
  }
  case Pred:
  case Func: {
    std::string S;
    size_t N = K == Pred ? Args.size() : Args.size() - 1;
    for (size_t I = 0; I < N; ++I) {
      const Type &A = *Args[I];
      S += (A.K == Pred || A.K == Func) && !(A.K == Pred && A.Args.empty()) ? "(" + A.str() + ")" : A.str();
      S += " -> ";
    }
    return S + (K == Pred ? "o" : arg(*Args.back()));
  }
  }
  return "?";
}

TypeP intType() { return Type::con("int"); }
TypeP floatType() { return Type::con("real"); }
TypeP stringType() { return Type::con("string"); }
TypeP charType() { return Type::con("char"); }

const char *detName(Det D) {
  switch (D) {
  case Det::Det: return "det";
  case Det::Semidet: return "semidet";
  case Det::Multi: return "multi";
  case Det::Nondet: return "nondet";
  case Det::CcMulti: return "cc_multi";
  case Det::CcNondet: return "cc_nondet";
  case Det::Erroneous: return "erroneous";
  case Det::Failure: return "failure";
  }
  return "?";
}

bool parseDet(const std::string &S, Det &D) {
  static const std::map<std::string, Det> M = {
      {"det", Det::Det},           {"semidet", Det::Semidet},     {"multi", Det::Multi},
      {"nondet", Det::Nondet},     {"cc_multi", Det::CcMulti},   {"cc_nondet", Det::CcNondet},
      {"erroneous", Det::Erroneous}, {"failure", Det::Failure}};
  auto It = M.find(S);
  if (It == M.end()) {
    return false;
  }
  D = It->second;
  return true;
}

bool atMostOne(Det D) {
  return D == Det::Det || D == Det::Semidet || D == Det::CcMulti || D == Det::CcNondet ||
         D == Det::Erroneous || D == Det::Failure;
}

bool canFail(Det D) {
  return D == Det::Semidet || D == Det::Nondet || D == Det::CcNondet || D == Det::Failure;
}

GoalP Goal::make(Kind K, int Line) {
  auto G = std::make_shared<Goal>();
  G->K = K;
  G->Line = Line;
  return G;
}

static std::string args(const std::vector<TermP> &As, size_t From = 0) {
  std::string S;
  for (size_t I = From; I < As.size(); ++I) {
    S += (I > From ? ", " : "") + As[I]->str();
  }
  return S;
}

std::string Goal::str() const {
  switch (K) {
  case True: return "true";
  case Fail: return "fail";
  case Conj:
  case Disj:
  case ParConj: {
    const char *Sep = K == Conj ? ", " : K == Disj ? " ; " : " & ";
    std::string S = "(";
    for (size_t I = 0; I < Sub.size(); ++I) {
      S += (I ? Sep : "") + Sub[I]->str();
    }
    return S + ")";
  }
  case ITE:
    return "(" + Sub[0]->str() + " -> " + Sub[1]->str() + " ; " + Sub[2]->str() + ")";
  case Not:
    return "not " + Sub[0]->str();
  case Some:
    return "some [...] " + Sub[0]->str();
  case Unify:
    return A->str() + " = " + B->str();
  case Call:
    return Args.empty() ? Name : Name + "(" + args(Args) + ")";
  case HOCall:
    return "call(" + args(Args) + ")";
  case Select:
    return "select(...)";
  case Pi:
    return "pi [...] " + Sub[0]->str();
  case Assume:
    return "(... => " + Sub[0]->str() + ")";
  case NewVars:
    return "true";
  }
  return "?";
}

std::string PredDecl::id() const {
  return Module + "." + Name + "/" + std::to_string(IsFunc ? arity() - 1 : arity());
}

TypeDef *Module::findType(const std::string &N, size_t Arity) const {
  for (auto &T : Types) {
    if (T->Name == N && T->Params.size() == Arity) {
      return T.get();
    }
  }
  return nullptr;
}

PredDecl *Module::findPred(const std::string &N, size_t Arity, bool IsFunc) const {
  for (auto &P : Preds) {
    if (P->Name == N && P->arity() == Arity && P->IsFunc == IsFunc) {
      return P.get();
    }
  }
  return nullptr;
}

Module *Program::find(const std::string &N) const {
  for (auto &M : Modules) {
    if (M->Name == N) {
      return M.get();
    }
  }
  return nullptr;
}
