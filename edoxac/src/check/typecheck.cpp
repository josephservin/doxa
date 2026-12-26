// Type checking.
//
// Every predicate and function has a declared type. Clauses are checked
// against fresh rigid instances of the declaration; calls and constructors
// use fresh instances of their (polymorphic) types. A name may denote several
// constructors, functions or predicates (overloading); the checker carries a
// set of type assignments, one per consistent combination of choices, and
// requires exactly one to survive.
#include "check/check.h"
#include "front/front.h"
#include "logger/logger.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <set>

namespace {

struct Decision {
  Term::Res R = Term::RNone;
  Ctor *C = nullptr;
  PredDecl *P = nullptr;
  bool operator==(const Decision &O) const { return R == O.R && C == O.C && P == O.P; }
  bool operator!=(const Decision &O) const { return !(*this == O); }
};

struct Env {
  std::map<int, TypeP> Sub;
  std::map<std::string, TypeP> Vars;
  std::map<const Term *, Decision> Terms;
  std::map<const Goal *, PredDecl *> Calls;
  std::map<const Term *, TypeP> Reps; // $typerep terms: the type they describe
};

using Envs = std::vector<Env>;

const size_t MaxAssignments = 4096;

class Checker {
public:
  const Scope &S;
  std::string File;
  std::string LastFail;
  int LastLine = 0;
  bool Reported = false;

  explicit Checker(const Scope &S) : S(S) {}

  TypeP deref(TypeP T, const Env &E) {
    for (;;) {
      if (T->K == Type::Var) {
        auto It = E.Sub.find(T->VarId);
        if (It == E.Sub.end()) {
          return T;
        }
        T = It->second;
        continue;
      }
      if (T->K == Type::Con) {
        TypeP X = expandType(T);
        if (X != T) {
          T = X;
          continue;
        }
      }
      return T;
    }
  }

  // Fully apply the substitution (for messages and the final result)
  TypeP resolve(const TypeP &T, const Env &E) {
    TypeP D = deref(T, E);
    if (D->Args.empty()) {
      return D;
    }
    auto X = std::make_shared<Type>(*D);
    for (auto &A : X->Args) {
      A = resolve(A, E);
    }
    return X;
  }

  bool occurs(int Id, const TypeP &T, const Env &E) {
    TypeP D = deref(T, E);
    if (D->K == Type::Var) {
      return D->VarId == Id;
    }
    for (auto &A : D->Args) {
      if (occurs(Id, A, E)) {
        return true;
      }
    }
    return false;
  }

  bool unify(const TypeP &A0, const TypeP &B0, Env &E) {
    TypeP A = deref(A0, E), B = deref(B0, E);
    if (A->K == Type::Var && B->K == Type::Var && A->VarId == B->VarId) {
      return true;
    }
    if (A->K == Type::Var) {
      if (occurs(A->VarId, B, E)) {
        return false;
      }
      E.Sub[A->VarId] = B;
      return true;
    }
    if (B->K == Type::Var) {
      return unify(B, A, E);
    }
    if (A->K != B->K || A->Args.size() != B->Args.size()) {
      return false;
    }
    if (A->K == Type::Con && A->Name != B->Name) {
      return false;
    }
    for (size_t I = 0; I < A->Args.size(); ++I) {
      if (!unify(A->Args[I], B->Args[I], E)) {
        return false;
      }
    }
    return true;
  }

  // Rename the type variables of a declaration consistently
  std::vector<TypeP> instantiate(const std::vector<TypeP> &Ts, bool Rigid = false) {
    std::map<int, TypeP> Ren;
    std::function<TypeP(const TypeP &)> Go = [&](const TypeP &T) -> TypeP {
      if (T->K == Type::Var) {
        auto It = Ren.find(T->VarId);
        if (It != Ren.end()) {
          return It->second;
        }
        int Id = freshTypeVarIdForCheck();
        TypeP N = Rigid ? Type::con("'T" + std::to_string(Id)) : Type::var(Id);
        Ren[T->VarId] = N;
        return N;
      }
      if (T->Args.empty()) {
        return T;
      }
      auto X = std::make_shared<Type>(*T);
      for (auto &A : X->Args) {
        A = Go(A);
      }
      return X;
    };
    std::vector<TypeP> Out;
    for (auto &T : Ts) {
      Out.push_back(Go(T));
    }
    return Out;
  }

  std::vector<TypeP> instantiateCall(PredDecl *P, Env &, const void *, bool, int) {
    return instantiate(P->ArgTypes);
  }

  static int freshTypeVarIdForCheck();

  void fail(int Line, const std::string &Msg) {
    LastFail = Msg;
    LastLine = Line;
  }

  std::string show(const TypeP &T, const Env &E) { return resolve(T, E)->str(); }

  // ---- descriptions of types -----------------------------------------------
  //
  // An argument of type typerep A describes the type A to the runtime, which
  // checks with it the terms that it receives. If a call leaves out such an
  // argument, when it is the last one, the compiler supplies it.

  static bool wantsRep(const PredDecl *P) {
    size_t N = P->arity() - (P->IsFunc ? 1 : 0);
    return N && P->ArgTypes[N - 1]->K == Type::Con && P->ArgTypes[N - 1]->Name == "typerep";
  }

  static bool addRep(const std::vector<PredDecl *> &Ps, std::vector<TermP> &Args, int Line) {
    if (Ps.empty() || !std::all_of(Ps.begin(), Ps.end(), wantsRep)) {
      return false;
    }
    Args.push_back(Term::atom("$typerep", Line));
    return true;
  }

  // The description: for each type (the first is T itself) i, r, s, or
  // d<number of constructors>; and per constructor
  // <length>:<name><arity>,<type>,<type>...;
  // If some type has no description, Bad is that type
  std::string describe(const TypeP &T, TypeP &Bad) {
    std::vector<TypeP> Ts;
    std::map<std::string, size_t> Ids;
    std::function<std::string(const Type &)> Key = [&](const Type &X) {
      std::string K = std::to_string(X.K) + X.Name + std::to_string(X.VarId) + "(";
      for (auto &A : X.Args) {
        K += Key(*A);
      }
      return K + ")";
    };
    auto Id = [&](const TypeP &X) {
      auto R = Ids.insert({Key(*X), Ts.size()});
      if (R.second) {
        Ts.push_back(X);
      }
      return R.first->second;
    };
    Env None;
    Id(T);
    std::string Out;
    for (size_t I = 0; I < Ts.size(); ++I) {
      TypeP X = Ts[I];
      TypeDef *D = X->K == Type::Con ? typeDefByName(X->Name) : nullptr;
      if (X->K == Type::Con && (X->Name == "int" || X->Name == "real" || X->Name == "string")) {
        Out += X->Name[0];
      } else if (X->K == Type::Con && X->Name == "{}") {
        Out += "d1;2:{}" + std::to_string(X->Args.size());
        for (auto &A : X->Args) {
          Out += "," + std::to_string(Id(resolve(A, None)));
        }
        Out += ";";
      } else if (D && D->K == TypeDef::DU && !D->Ctors.empty() && Ts.size() < 1000) {
        for (size_t P = 0; P < D->Params.size(); ++P) {
          None.Sub[D->Params[P]] = X->Args[P];
        }
        Out += "d" + std::to_string(D->Ctors.size()) + ";";
        for (auto &C : D->Ctors) {
          Out += std::to_string(C->Name.size()) + ":" + C->Name + std::to_string(C->Args.size());
          for (auto &A : C->Args) {
            Out += "," + std::to_string(Id(resolve(A, None)));
          }
          Out += ";";
        }
        for (int P : D->Params) {
          None.Sub.erase(P);
        }
      } else {
        Bad = X;
        return "";
      }
    }
    return Out;
  }

  // ---- terms ---------------------------------------------------------------

  Envs args(const std::vector<TermP> &As, size_t From, const std::vector<TypeP> &Ts, Envs In) {
    for (size_t I = 0; I < Ts.size() && !In.empty(); ++I) {
      In = term(As[From + I], Ts[I], std::move(In));
    }
    return In;
  }

  // In a goal such as p _, _ is a variable of the goal, not of the clause
  static bool hasAnonymous(const TermP &T) {
    std::vector<std::string> Vs;
    termVars(T, Vs);
    return std::any_of(Vs.begin(), Vs.end(), [](const std::string &V) { return V[0] == '_'; });
  }

  Envs term(const TermP &T, const TypeP &Expected, Envs In) {
    Envs Out;
    switch (T->K) {
    case Term::Var:
      for (auto &E : In) {
        auto It = E.Vars.find(T->Name);
        if (It == E.Vars.end()) {
          E.Vars[T->Name] = Expected;
          Out.push_back(std::move(E));
        } else if (unify(It->second, Expected, E)) {
          Out.push_back(std::move(E));
        } else {
          fail(T->Line, "variable " + T->Name + " has type " + show(It->second, E) +
                            " but is expected to have type " + show(Expected, E));
        }
      }
      return Out;
    case Term::Int:
    case Term::Float:
    case Term::String: {
      TypeP L = T->K == Term::Int ? intType() : T->K == Term::Float ? floatType() : stringType();
      for (auto &E : In) {
        if (unify(L, Expected, E)) {
          Out.push_back(std::move(E));
        } else {
          fail(T->Line, T->str() + " has type " + L->str() + " but is expected to have type " +
                            show(Expected, E));
        }
      }
      return Out;
    }
    case Term::Functor:
      break;
    }

    // A goal as an argument of type o: an abstraction without parameters
    if (T->Raw && T->R == Term::RNone && !In.empty()) {
      TypeP X = deref(Expected, In[0]);
      if (X->K == Type::Pred && X->Args.empty() && (isGoalForm(T->Raw) || hasAnonymous(T->Raw))) {
        auto Lam = std::make_shared<Lambda>();
        Lam->Line = T->Line;
        Lam->Decided = true;
        Lam->Body = bodyGoal(T->Raw, File);
        T->Name = "$lambda";
        T->Args.clear();
        T->R = Term::RLambda;
        T->Lam = Lam;
      }
    }
    if (T->R == Term::RLambda) {
      return lambda(T, Expected, std::move(In));
    }
    if (T->R == Term::RIte) {
      In = goal(T->Lam->Body, std::move(In));
      In = term(T->Lam->Params[0], Expected, std::move(In));
      return term(T->Lam->Params[1], Expected, std::move(In));
    }

    if (S.ctors(T->Name, T->Args.size()).empty() && S.funcs(T->Name, T->Args.size()).empty()) {
      addRep(S.funcs(T->Name, T->Args.size() + 1), T->Args, T->Line);
    }
    size_t N = T->Args.size();
    if (T->isAtom("$typerep")) {
      for (auto &E : In) {
        TypeP V = Type::var(freshTypeVarIdForCheck());
        if (unify(Type::con("typerep", {V}), Expected, E)) {
          E.Reps[T.get()] = V;
          Out.push_back(std::move(E));
        }
      }
      return Out;
    }
    // Tuples {A, B, ...}
    if (T->Name == "{}" && N > 0) {
      for (auto &E0 : In) {
        Env E = E0;
        std::vector<TypeP> Ts;
        for (size_t I = 0; I < N; ++I) {
          Ts.push_back(Type::var(freshTypeVarIdForCheck()));
        }
        if (!unify(Type::con("{}", Ts), Expected, E)) {
          fail(T->Line, "tuple " + T->str() + " is expected to have type " + show(Expected, E));
          continue;
        }
        E.Terms[T.get()] = Decision{Term::RCtor, nullptr, nullptr};
        for (auto &R : args(T->Args, 0, Ts, {E})) {
          Out.push_back(std::move(R));
        }
      }
      return Out;
    }

    std::vector<Ctor *> Cs = S.ctors(T->Name, N);
    std::vector<PredDecl *> Fs = S.funcs(T->Name, N);
    std::vector<PredDecl *> Closures;
    for (PredDecl *P : S.callables(T->Name, N)) {
      size_t A = P->IsFunc ? P->arity() - 1 : P->arity();
      if (P->IsFunc ? A > N : A >= N) {
        Closures.push_back(P);
      }
    }
    bool Apply = T->Name == "call" && N >= 1;
    if (Cs.empty() && Fs.empty() && Closures.empty() && !Apply) {
      if (!Reported) {
        LogErrorAt(File, T->Line, "undefined symbol " + T->Name + "/" + std::to_string(N));
        Reported = true;
      }
      return {};
    }

    for (auto &E0 : In) {
      size_t Before = Out.size();
      for (Ctor *C : Cs) {
        Env E = E0;
        std::vector<TypeP> Scheme = C->Args;
        std::vector<TypeP> Params;
        for (int Id : C->Owner->Params) {
          Params.push_back(Type::var(Id));
        }
        Scheme.push_back(Type::con(C->Owner->Name, Params));
        std::vector<TypeP> Inst = instantiate(Scheme);
        if (!unify(Inst.back(), Expected, E)) {
          fail(T->Line, "constructor " + T->Name + "/" + std::to_string(N) + " has type " +
                            show(Inst.back(), E) + " but is expected to have type " +
                            show(Expected, E));
          continue;
        }
        E.Terms[T.get()] = Decision{Term::RCtor, C, nullptr};
        Inst.pop_back();
        for (auto &R : args(T->Args, 0, Inst, {E})) {
          Out.push_back(std::move(R));
        }
      }
      for (PredDecl *F : Fs) {
        Env E = E0;
        std::vector<TypeP> Inst = instantiateCall(F, E, T.get(), false, T->Line);
        if (!unify(Inst.back(), Expected, E)) {
          fail(T->Line, "function " + T->Name + "/" + std::to_string(N) + " returns " +
                            show(Inst.back(), E) + " but " + show(Expected, E) + " is expected");
          continue;
        }
        E.Terms[T.get()] = Decision{Term::RFunc, nullptr, F};
        Inst.pop_back();
        for (auto &R : args(T->Args, 0, Inst, {E})) {
          Out.push_back(std::move(R));
        }
      }
      // A closure is a fallback: it is considered only when no constructor
      // or function reading of the term fits the expected type
      for (PredDecl *P : (Out.size() > Before ? std::vector<PredDecl *>{} : Closures)) {
        Env E = E0;
        std::vector<TypeP> Inst = instantiateCall(P, E, T.get(), false, T->Line);
        std::vector<TypeP> Rest(Inst.begin() + N, Inst.end());
        TypeP CT = P->IsFunc ? Type::func(Rest) : Type::pred(Rest);
        if (!unify(CT, Expected, E)) {
          continue;
        }
        E.Terms[T.get()] = Decision{Term::RClosure, nullptr, P};
        Inst.resize(N);
        for (auto &R : args(T->Args, 0, Inst, {E})) {
          Out.push_back(std::move(R));
        }
      }
      if (Apply) {
        // F(X1, ..., Xn): F : func(T1, ..., Tn) = Expected
        Env E = E0;
        std::vector<TypeP> Ts;
        for (size_t I = 1; I < N; ++I) {
          Ts.push_back(Type::var(freshTypeVarIdForCheck()));
        }
        std::vector<TypeP> FT = Ts;
        FT.push_back(Expected);
        Envs R = term(T->Args[0], Type::func(FT), {E});
        for (auto &E1 : R) {
          E1.Terms[T.get()] = Decision{Term::RApply, nullptr, nullptr};
        }
        for (auto &E2 : args(T->Args, 1, Ts, R)) {
          Out.push_back(std::move(E2));
        }
      }
      // An overloaded symbol none of whose versions fits: name them all
      if (Out.size() == Before && Cs.size() + Fs.size() > 1) {
        std::string Vs;
        for (Ctor *C : Cs) {
          std::vector<TypeP> Sc = C->Args;
          std::vector<TypeP> Ps;
          for (int Id : C->Owner->Params) {
            Ps.push_back(Type::var(Id));
          }
          Sc.push_back(Type::con(C->Owner->Name, Ps));
          Vs += (Vs.empty() ? "" : ", ") + Type::func(Sc)->str();
        }
        for (PredDecl *F : Fs) {
          Vs += (Vs.empty() ? "" : ", ") + Type::func(F->ArgTypes)->str();
        }
        fail(T->Line, "no version of " + T->Name + " fits " + T->str() + " (its versions: " + Vs + ")");
      }
    }
    if (Out.size() > MaxAssignments) {
      if (!Reported) {
        LogErrorAt(File, T->Line, "too many possible types for " + T->str() + "; add type qualifications");
        Reported = true;
      }
      Out.resize(MaxAssignments);
    }
    return Out;
  }

  // Is the body of an abstraction a goal (a predicate) or a term (a function)?
  bool looksLikeGoal(const TermP &T) {
    static const std::set<std::string> GoalOps = {
        ",", ";", "&", "|", "->", "not", "=", "\\=", "is", "<", ">", "=<", ">=", "!", "?",
        "pi", "sigma", "exists", "nu", "true", "fail", "forall", "once", "=>", "spawn", "bang",
        "tau", "stop", "else", "if"};
    if (T->K == Term::Var) {
      return true;
    }
    if (T->K != Term::Functor) {
      return false;
    }
    if (GoalOps.count(T->Name)) {
      return true;
    }
    if (T->Name == "call") {
      return true;
    }
    return !S.preds(T->Name, T->Args.size()).empty() && S.ctors(T->Name, T->Args.size()).empty() &&
           S.funcs(T->Name, T->Args.size()).empty();
  }

  // x\ B where B may be a goal or a term
  static bool isOpenLambda(const TermP &T) { return T->R == Term::RLambda && !T->Lam->Decided; }

  void decide(Lambda &L, const TypeP &Expected, Env &E) {
    if (L.Decided) {
      return;
    }
    TypeP X = deref(Expected, E);
    bool IsPred = X->K == Type::Pred ? true : X->K == Type::Func ? false : looksLikeGoal(L.BodyTerm);
    L.Decided = true;
    L.IsFunc = !IsPred;
    if (IsPred) {
      L.Body = bodyGoal(L.BodyTerm, File);
    } else {
      L.Params.push_back(bodyTerm(L.BodyTerm, File));
      L.Modes.push_back(Mode{false, nullptr});
      L.Body = Goal::make(Goal::True, L.Line);
    }
  }

  Envs lambda(const TermP &T, const TypeP &Expected, Envs In) {
    Lambda &L = *T->Lam;
    Envs Out;
    for (auto &E0 : In) {
      Env E = E0;
      decide(L, Expected, E);
      std::vector<TypeP> Ts;
      for (size_t I = 0; I < L.Params.size(); ++I) {
        Ts.push_back(Type::var(freshTypeVarIdForCheck()));
      }
      TypeP LT = L.IsFunc ? Type::func(Ts) : Type::pred(Ts);
      if (!unify(LT, Expected, E)) {
        fail(T->Line, "lambda expression has type " + show(LT, E) + " but " + show(Expected, E) +
                          " is expected");
        continue;
      }
      E.Terms[T.get()] = Decision{Term::RLambda, nullptr, nullptr};
      Envs R = args(L.Params, 0, Ts, {E});
      R = goal(L.Body, std::move(R));
      for (auto &X : R) {
        Out.push_back(std::move(X));
      }
    }
    return Out;
  }

  // ---- goals ---------------------------------------------------------------

  // Errors are not reported here: one alternative failing inside a lambda
  // or a candidate is normal. The clause reports when the clause-wide set of
  // assignments becomes empty (see clause()).
  Envs goal(const GoalP &G, Envs In) {
    if (In.empty()) {
      return In;
    }
    Envs Out = goal1(G, std::move(In));
    if (Out.size() > MaxAssignments) {
      if (!Reported) {
        LogErrorAt(File, G->Line, "too many possible typings of " + G->str() +
                                      "; qualify overloaded names with their module");
        Reported = true;
      }
      Out.resize(MaxAssignments);
    }
    return Out;
  }

  Envs goal1(const GoalP &G, Envs In) {
    switch (G->K) {
    case Goal::True:
    case Goal::Fail:
    case Goal::NewVars:
      return In;
    case Goal::Conj:
    case Goal::ParConj:
    case Goal::Disj:
    case Goal::ITE:
    case Goal::Not:
    case Goal::Some:
    case Goal::Pi:
      // All subgoals are typed under one assignment, whatever the control flow
      for (auto &S : G->Sub) {
        In = goal(S, std::move(In));
      }
      return In;
    case Goal::Unify: {
      Envs Out;
      for (auto &E : In) {
        TypeP T = Type::var(freshTypeVarIdForCheck());
        // An equation between two abstractions is between functions:
        // predicates cannot be compared
        if (isOpenLambda(G->A) && isOpenLambda(G->B)) {
          std::vector<TypeP> Ts;
          for (size_t I = 0; I <= G->A->Lam->Params.size(); ++I) {
            Ts.push_back(Type::var(freshTypeVarIdForCheck()));
          }
          T = Type::func(Ts);
        }
        Envs R = term(G->A, T, {E});
        R = term(G->B, T, std::move(R));
        for (auto &X : R) {
          Out.push_back(std::move(X));
        }
      }
      return Out;
    }
    case Goal::Call: {
      std::vector<PredDecl *> Ps = S.preds(G->Name, G->Args.size());
      if (Ps.empty()) {
        std::vector<PredDecl *> Longer = S.preds(G->Name, G->Args.size() + 1);
        if (addRep(Longer, G->Args, G->Line)) {
          Ps = Longer;
        }
      }
      if (Ps.empty()) {
        if (!Reported) {
          std::string Msg = "undefined predicate " + G->Name + "/" + std::to_string(G->Args.size());
          if (!S.funcs(G->Name, G->Args.size() - (G->Args.empty() ? 0 : 1)).empty()) {
            Msg += " (" + G->Name + " is a function; use it in an expression)";
          }
          LogErrorAt(File, G->Line, Msg);
          Reported = true;
        }
        return {};
      }
      Envs Out;
      for (auto &E0 : In) {
        for (PredDecl *P : Ps) {
          Env E = E0;
          E.Calls[G.get()] = P;
          std::vector<TypeP> Inst = instantiateCall(P, E, G.get(), true, G->Line);
          for (auto &R : args(G->Args, 0, Inst, {E})) {
            Out.push_back(std::move(R));
          }
        }
      }
      return Out;
    }
    case Goal::HOCall: {
      Envs Out;
      for (auto &E : In) {
        std::vector<TypeP> Ts;
        for (size_t I = 1; I < G->Args.size(); ++I) {
          Ts.push_back(Type::var(freshTypeVarIdForCheck()));
        }
        Envs R = term(G->Args[0], Type::pred(Ts), {E});
        for (auto &X : args(G->Args, 1, Ts, R)) {
          Out.push_back(std::move(X));
        }
      }
      return Out;
    }
    case Goal::Assume: {
      for (auto &A : G->Assumed) {
        std::vector<PredDecl *> Ps = S.preds(A.Head->Name, A.Head->Args.size());
        if (Ps.empty()) {
          if (!Reported) {
            LogErrorAt(File, G->Line, "assumed clause for undefined predicate " + A.Head->Name + "/" +
                                          std::to_string(A.Head->Args.size()));
            Reported = true;
          }
          return {};
        }
        A.Pred = Ps[0];
        Ps[0]->Dynamic = true;
        Envs Next;
        for (auto &E : In) {
          std::vector<TypeP> Inst = instantiate(Ps[0]->ArgTypes);
          for (auto &X : args(A.Head->Args, 0, Inst, {E})) {
            Next.push_back(std::move(X));
          }
        }
        In = goal(A.Body, std::move(Next));
      }
      return goal(G->Sub[0], std::move(In));
    }
    case Goal::Select: {
      for (auto &B : G->Branches) {
        if (B.Chan) {
          Envs Next;
          for (auto &E : In) {
            TypeP T = Type::var(freshTypeVarIdForCheck());
            Envs R = term(B.Chan, Type::con("channel", {T}), {E});
            for (auto &X : term(B.Msg, T, R)) {
              Next.push_back(std::move(X));
            }
          }
          In = std::move(Next);
        } else if (B.Msg) {
          In = term(B.Msg, Type::con("int"), std::move(In));
        }
        In = goal(B.Body, std::move(In));
      }
      return In;
    }
    }
    return In;
  }

  // ---- clauses ---------------------------------------------------------------

  void clause(PredDecl &P, Clause &C) {
    File = C.File;
    Reported = false;
    LastFail.clear();
    std::vector<TypeP> HeadTypes = instantiate(P.ArgTypes, /*Rigid=*/true);
    Envs Es{Env{}};
    for (size_t I = 0; I < C.Head.size() && !Es.empty(); ++I) {
      Es = term(C.Head[I], HeadTypes[I], std::move(Es));
      if (Es.empty() && !Reported) {
        LogErrorAt(File, C.Line, "type error in argument " + std::to_string(I + 1) + " of the head of " +
                                     P.Name + ": " + LastFail);
        Reported = true;
      }
    }
    // Check the top-level conjuncts one by one to locate an error
    std::vector<GoalP> Conjuncts;
    if (C.Body->K == Goal::Conj) {
      Conjuncts = C.Body->Sub;
    } else {
      Conjuncts.push_back(C.Body);
    }
    for (auto &G : Conjuncts) {
      if (Es.empty()) {
        break;
      }
      LastFail.clear();
      Es = goal(G, std::move(Es));
      if (Es.empty() && !Reported) {
        if (LastFail.empty()) {
          LogErrorAt(File, G->Line, "type error in " + G->str());
        } else {
          LogErrorAt(File, LastLine ? LastLine : G->Line, "type error: " + LastFail);
        }
        Reported = true;
      }
    }
    for (auto &T : C.Reason) { // of any type
      Es = term(T, Type::var(freshTypeVarIdForCheck()), std::move(Es));
    }
    if (Es.empty()) {
      if (!Reported) {
        LogErrorAt(File, C.Line, "type error in clause for " + P.Name);
      }
      return;
    }
    // Prefer function calls and constructors to closures: keep only the
    // assignments that create the fewest closures
    if (Es.size() > 1) {
      auto closures = [](const Env &E) {
        int N = 0;
        for (auto &D : E.Terms) {
          N += D.second.R == Term::RClosure;
        }
        return N;
      };
      int Min = closures(Es[0]);
      for (auto &E : Es) {
        Min = std::min(Min, closures(E));
      }
      Envs Kept;
      for (auto &E : Es) {
        if (closures(E) == Min) {
          Kept.push_back(std::move(E));
        }
      }
      Es = std::move(Kept);
    }
    // All surviving assignments must make the same choices
    for (size_t I = 1; I < Es.size(); ++I) {
      for (auto &D : Es[0].Terms) {
        auto It = Es[I].Terms.find(D.first);
        if (It != Es[I].Terms.end() && It->second != D.second) {
          LogErrorAt(File, D.first->Line, "ambiguous overloading of " + D.first->Name + "/" +
                                              std::to_string(D.first->Args.size()) +
                                              "; qualify it with its module or add type information");
          return;
        }
      }
      for (auto &D : Es[0].Calls) {
        auto It = Es[I].Calls.find(D.first);
        if (It != Es[I].Calls.end() && It->second != D.second) {
          LogErrorAt(File, D.first->Line, "ambiguous call to " + D.first->Name +
                                              "; qualify it with its module");
          return;
        }
      }
    }
    Env &E = Es[0];
    for (auto &D : E.Terms) {
      Term *T = const_cast<Term *>(D.first);
      T->R = D.second.R;
      T->Ct = D.second.C;
      T->Fn = D.second.P;
    }
    std::vector<std::pair<int, std::string>> Bads; // in the order of the text, not of the addresses
    for (auto &D : E.Reps) {
      Term *T = const_cast<Term *>(D.first);
      TypeP X = resolve(D.second, E);
      TypeP Bad;
      T->K = Term::String;
      T->Name = describe(X, Bad);
      if (Bad) {
        Bads.push_back({T->Line, Bad->K == Type::Var || Bad->Name[0] == '\''
                                      ? "the type of a term to be sent or read is not known here; let the enclosing "
                                        "predicate have a last argument of type typerep A, and pass it on"
                                      : "terms of type " + X->str() + " cannot be sent or read: " + Bad->str() +
                                            " has no constructors"});
      }
    }
    std::sort(Bads.begin(), Bads.end());
    for (auto &B : Bads) {
      LogErrorAt(File, B.first, B.second);
    }
    for (auto &D : E.Calls) {
      const_cast<Goal *>(D.first)->Pred = D.second;
    }
    for (auto &V : E.Vars) {
      C.VarTypes[V.first] = resolve(V.second, E);
    }
  }
};

int Checker::freshTypeVarIdForCheck() { return freshTypeVarId(); }

} // namespace

// freshTypeVarId lives in the front end
int freshTypeVarId();

bool typecheckProgram(Program &P) {
  for (auto &M : P.Modules) {
    Checker C(scopeOf(M.get()));
    for (auto &Pd : M->Preds) {
      for (auto &Cl : Pd->Clauses) {
        C.clause(*Pd, *Cl);
      }
    }
  }
  return ErrorCount == 0;
}
