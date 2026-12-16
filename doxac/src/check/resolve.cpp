// Name resolution: the scopes of modules, the kinds and their constructors.
//
// A kind is a type constructor (kind tree type -> type). A constant declared
// with a type whose result is a kind is a constructor of that kind
// (type node tree A -> A -> tree A -> tree A). Kinds have one global
// namespace. A module sees its own declarations and those of every module it
// accumulates, transitively (lambdaProlog's accumulate).
#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>
#include <functional>

static std::map<std::string, TypeDef *> TypeTable;
static std::map<const Module *, Scope> Scopes;

TypeDef *typeDefByName(const std::string &Q) {
  auto It = TypeTable.find(Q);
  return It == TypeTable.end() ? nullptr : It->second;
}

const Scope &scopeOf(const Module *M) { return Scopes.at(M); }

static std::string key(const std::string &N, size_t A) { return N + "/" + std::to_string(A); }

template <typename T>
static std::vector<T *> lookupIn(const std::map<std::string, std::vector<T *>> &Map,
                                 const std::string &Name, size_t Arity) {
  auto It = Map.find(key(Name, Arity));
  return It == Map.end() ? std::vector<T *>{} : It->second;
}

std::vector<PredDecl *> Scope::preds(const std::string &Name, size_t Arity) const {
  return lookupIn<PredDecl>(Preds, Name, Arity);
}

std::vector<PredDecl *> Scope::funcs(const std::string &Name, size_t Arity) const {
  return lookupIn<PredDecl>(Funcs, Name, Arity);
}

std::vector<Ctor *> Scope::ctors(const std::string &Name, size_t Arity) const {
  return lookupIn<Ctor>(Ctors, Name, Arity);
}

std::vector<PredDecl *> Scope::callables(const std::string &Name, size_t MinArity) const {
  std::vector<PredDecl *> Out;
  for (auto *Map : {&Preds, &Funcs}) {
    for (auto &E : *Map) {
      for (PredDecl *P : E.second) {
        size_t A = P->IsFunc ? P->arity() - 1 : P->arity();
        if (P->Name == Name && A >= MinArity &&
            std::find(Out.begin(), Out.end(), P) == Out.end()) {
          Out.push_back(P);
        }
      }
    }
  }
  return Out;
}

TypeP expandType(const TypeP &T) {
  TypeP Cur = T;
  for (int Depth = 0; Depth < 64 && Cur->K == Type::Con; ++Depth) {
    TypeDef *D = typeDefByName(Cur->Name);
    if (!D || D->K != TypeDef::Equiv || !D->EquivTo) {
      return Cur;
    }
    std::map<int, TypeP> Sub;
    for (size_t I = 0; I < D->Params.size() && I < Cur->Args.size(); ++I) {
      Sub[D->Params[I]] = Cur->Args[I];
    }
    std::function<TypeP(const TypeP &)> Apply = [&](const TypeP &X) -> TypeP {
      if (X->K == Type::Var) {
        auto It = Sub.find(X->VarId);
        return It == Sub.end() ? X : It->second;
      }
      auto Y = std::make_shared<Type>(*X);
      for (auto &A : Y->Args) {
        A = Apply(A);
      }
      return Y;
    };
    Cur = Apply(D->EquivTo);
  }
  return Cur;
}

namespace {

class Resolver {
public:
  Program &P;
  std::map<const Ctor *, const Module *> CtorModule;
  explicit Resolver(Program &P) : P(P) {}

  bool checkType(const TypeP &T, const std::string &File, int Line) {
    bool Ok = true;
    for (auto &A : T->Args) {
      Ok &= checkType(A, File, Line);
    }
    if (T->K != Type::Con) {
      return Ok;
    }
    TypeDef *D = typeDefByName(T->Name);
    if (!D) {
      LogErrorAt(File, Line, "undefined kind " + T->Name);
      return false;
    }
    if (D->Params.size() != T->Args.size()) {
      LogErrorAt(File, Line, "kind " + T->Name + " takes " + std::to_string(D->Params.size()) +
                                 " arguments, not " + std::to_string(T->Args.size()));
      return false;
    }
    return Ok;
  }

  // Attach a constant declaration to its kind as a constructor
  void constant(Module &M, const ConstDecl &C) {
    std::vector<TypeP> Args;
    TypeP Result = C.Ty;
    if (C.Ty->K == Type::Func) {
      Args.assign(C.Ty->Args.begin(), C.Ty->Args.end() - 1);
      Result = C.Ty->Args.back();
    }
    if (Result->K != Type::Con) {
      LogErrorAt(C.File, C.Line, "the type of constant " + C.Name +
                                     " must end in a kind (or in o, for a predicate)");
      return;
    }
    TypeDef *D = typeDefByName(Result->Name);
    if (!D || D->K != TypeDef::DU) {
      LogErrorAt(C.File, C.Line, (D ? "cannot add constructors to the type abbreviation "
                                    : "undefined kind ") +
                                     Result->Name);
      return;
    }
    if (D->Params.size() != Result->Args.size()) {
      LogErrorAt(C.File, C.Line, "kind " + Result->Name + " takes " +
                                     std::to_string(D->Params.size()) + " arguments");
      return;
    }
    // The result's arguments must be distinct type variables; they become the
    // kind's parameters
    std::map<int, TypeP> Sub;
    for (size_t I = 0; I < Result->Args.size(); ++I) {
      const TypeP &A = Result->Args[I];
      if (A->K != Type::Var || Sub.count(A->VarId)) {
        LogErrorAt(C.File, C.Line, "constructor " + C.Name + ": the arguments of " + Result->Name +
                                       " in its result must be distinct type variables");
        return;
      }
      Sub[A->VarId] = Type::var(D->Params[I]);
    }
    bool Ok = true;
    std::function<TypeP(const TypeP &)> Apply = [&](const TypeP &X) -> TypeP {
      if (X->K == Type::Var) {
        auto It = Sub.find(X->VarId);
        if (It == Sub.end()) {
          Ok = false;
          return X;
        }
        return It->second;
      }
      auto Y = std::make_shared<Type>(*X);
      for (auto &A : Y->Args) {
        A = Apply(A);
      }
      return Y;
    };
    auto Ct = std::make_unique<Ctor>();
    Ct->Name = C.Name;
    Ct->Owner = D;
    Ct->Index = (int)D->Ctors.size();
    for (auto &A : Args) {
      checkType(A, C.File, C.Line);
      Ct->Args.push_back(Apply(A));
      Ct->Fields.push_back("");
    }
    if (!Ok) {
      LogErrorAt(C.File, C.Line, "constructor " + C.Name +
                                     " uses a type variable that is not a parameter of its kind " +
                                     Result->Name);
      return;
    }
    CtorModule[Ct.get()] = &M;
    D->Ctors.push_back(std::move(Ct));
  }

  // The modules a module sees: itself and its accumulated modules, transitively
  std::vector<Module *> closure(Module *M) {
    std::vector<Module *> Out{M};
    for (size_t I = 0; I < Out.size(); ++I) {
      for (auto &N : Out[I]->Imports) {
        Module *X = P.find(N);
        if (X && std::find(Out.begin(), Out.end(), X) == Out.end()) {
          Out.push_back(X);
        }
      }
    }
    return Out;
  }

  bool run() {
    for (auto &M : P.Modules) {
      for (auto &T : M->Types) {
        if (TypeTable.count(T->Name)) {
          LogErrorAt(T->File, T->Line, "kind " + T->Name + " is declared in two modules");
          continue;
        }
        TypeTable[T->Name] = T.get();
      }
    }
    for (auto &M : P.Modules) {
      for (auto &C : M->Constants) {
        constant(*M, C);
      }
      for (auto &T : M->Types) {
        if (T->EquivTo) {
          checkType(T->EquivTo, T->File, T->Line);
        }
      }
      for (auto &Pd : M->Preds) {
        for (auto &A : Pd->ArgTypes) {
          checkType(A, Pd->File, Pd->Line);
        }
      }
    }
    for (auto &M : P.Modules) {
      Scope &S = Scopes[M.get()];
      S.M = M.get();
      std::vector<Module *> Seen = closure(M.get());
      for (Module *X : Seen) {
        for (auto &Pd : X->Preds) {
          if (Pd->IsFunc) {
            S.Funcs[key(Pd->Name, Pd->arity() - 1)].push_back(Pd.get());
          } else {
            S.Preds[key(Pd->Name, Pd->arity())].push_back(Pd.get());
          }
        }
        for (auto &T : X->Types) {
          S.Types[key(T->Name, T->Params.size())].push_back(T.get());
        }
      }
      for (auto &Entry : TypeTable) {
        for (auto &C : Entry.second->Ctors) {
          if (std::find(Seen.begin(), Seen.end(), CtorModule[C.get()]) != Seen.end()) {
            S.Ctors[key(C->Name, C->Args.size())].push_back(C.get());
          }
        }
      }
    }
    return ErrorCount == 0;
  }
};

} // namespace

bool resolveProgram(Program &P) { return Resolver(P).run(); }
