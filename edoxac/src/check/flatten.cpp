// Flattening: function calls and
// higher-order applications inside terms become separate calls with a result
// variable, and lambda expressions are lifted to predicates whose closures
// capture the lambda's non-local variables.
#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>

namespace {

void countVars(const TermP &T, std::map<std::string, int> &C);
extern bool SkipLambdas;

void countGoal(const GoalP &G, std::map<std::string, int> &C) {
  if (G->A) {
    countVars(G->A, C);
  }
  if (G->B) {
    countVars(G->B, C);
  }
  for (auto &A : G->Args) {
    countVars(A, C);
  }
  for (auto &S : G->Sub) {
    countGoal(S, C);
  }
  for (auto &A : G->Assumed) {
    // an assumed clause is a lambda: skipped like one
    if (!SkipLambdas) {
      countVars(A.Head, C);
      countGoal(A.Body, C);
    }
  }
  for (auto &B : G->Branches) {
    if (B.Chan) {
      countVars(B.Chan, C);
    }
    if (B.Msg) {
      countVars(B.Msg, C);
    }
    countGoal(B.Body, C);
  }
  for (auto &V : G->Vars) {
    ++C[V];
  }
}

// When SkipLambdas is set, variables inside lambda expressions are not
// counted: a variable is a non-local of a lambda only if it occurs outside
// every lambda of the clause.
bool SkipLambdas = false; // defined here, declared above

void countVars(const TermP &T, std::map<std::string, int> &C) {
  if (T->K == Term::Var) {
    ++C[T->Name];
    return;
  }
  if (T->R == Term::RLambda && SkipLambdas && T->Lam->IsFunc) {
    // x\ t is a term: its free variables belong to the clause
    std::map<std::string, int> Inside;
    for (auto &P : T->Lam->Params) {
      countVars(P, Inside);
    }
    for (size_t I = 0; I + 1 < T->Lam->Params.size(); ++I) {
      std::vector<std::string> Vs;
      termVars(T->Lam->Params[I], Vs);
      for (auto &V : Vs) {
        Inside.erase(V);
      }
    }
    for (auto &V : Inside) {
      C[V.first] += V.second;
    }
    return;
  }
  if ((T->R == Term::RLambda && !SkipLambdas) || T->R == Term::RIte) {
    for (auto &P : T->Lam->Params) {
      countVars(P, C);
    }
    countGoal(T->Lam->Body, C);
  }
  for (auto &A : T->Args) {
    countVars(A, C);
  }
}

class Flattener {
public:
  Module &M;
  PredDecl *Cur = nullptr;
  Clause *CurClause = nullptr;
  std::map<std::string, int> ClauseCounts;
  std::vector<std::unique_ptr<PredDecl>> Lifted;
  int VarCounter = 0;
  int LambdaCounter = 0;

  explicit Flattener(Module &M) : M(M) {}

  TermP freshVar(int Line) { return Term::var("V__" + std::to_string(++VarCounter), Line); }

  GoalP call(PredDecl *P, std::vector<TermP> Args, int Line) {
    GoalP G = Goal::make(Goal::Call, Line);
    G->Name = P->Name;
    G->Pred = P;
    G->Args = std::move(Args);
    return G;
  }

  // Extract function calls, applications and lambdas from T into Pre
  TermP ext(const TermP &T, std::vector<GoalP> &Pre) {
    if (T->K != Term::Functor) {
      return T;
    }
    if (T->R == Term::RLambda) {
      return lift(T);
    }
    if (T->R == Term::RIte) {
      // ( if C then X else Y ): V where (C -> V = X ; V = Y)
      TermP V = freshVar(T->Line);
      GoalP I = Goal::make(Goal::ITE, T->Line);
      I->Sub.push_back(goal(T->Lam->Body));
      for (int K = 0; K < 2; ++K) {
        std::vector<GoalP> Branch;
        TermP X = ext(T->Lam->Params[K], Branch);
        GoalP U = Goal::make(Goal::Unify, T->Line);
        U->A = V;
        U->B = X;
        I->Sub.push_back(conj(Branch, U));
      }
      Pre.push_back(I);
      return V;
    }
    std::vector<TermP> Args;
    for (auto &A : T->Args) {
      Args.push_back(ext(A, Pre));
    }
    if (T->R == Term::RFunc) {
      TermP V = freshVar(T->Line);
      Args.push_back(V);
      Pre.push_back(call(T->Fn, Args, T->Line));
      return V;
    }
    if (T->R == Term::RApply) {
      TermP V = freshVar(T->Line);
      GoalP G = Goal::make(Goal::HOCall, T->Line);
      G->Args = Args;
      G->Args.push_back(V);
      G->Name = "$apply";
      Pre.push_back(G);
      return V;
    }
    auto N = std::make_shared<Term>(*T);
    N->Args = Args;
    return N;
  }

  // Lift a lambda expression to a predicate; return the closure term
  TermP lift(const TermP &T) {
    Lambda &L = *T->Lam;
    std::map<std::string, int> Inside;
    SkipLambdas = false;
    countVars(T, Inside);
    // The parameters' variables are local to the lambda; a function's result
    // is an expression, whose variables may be non-locals
    std::set<std::string> Params;
    for (size_t I = 0; I < L.Params.size(); ++I) {
      if (L.IsFunc && I + 1 == L.Params.size()) {
        continue;
      }
      std::vector<std::string> Vs;
      termVars(L.Params[I], Vs);
      Params.insert(Vs.begin(), Vs.end());
    }
    std::vector<std::string> Captured;
    for (auto &V : Inside) {
      if (ClauseCounts.count(V.first) && !Params.count(V.first)) {
        Captured.push_back(V.first);
      }
    }

    auto P = std::make_unique<PredDecl>();
    P->Name = Cur->Name + "__lambda" + std::to_string(++LambdaCounter);
    P->Module = M.Name;
    P->IsLambda = true;
    P->FuncValue = L.IsFunc;
    P->IsFunc = false; // a lifted func is called as a predicate: result last
    P->File = CurClause->File;
    P->Line = L.Line;
    ProcMode PM;
    PM.D = L.D;
    for (auto &C : Captured) {
      auto It = CurClause->VarTypes.find(C);
      P->ArgTypes.push_back(It != CurClause->VarTypes.end() ? It->second : Type::var(0));
      PM.Args.push_back(Mode{true, nullptr});
    }
    for (size_t I = 0; I < L.Params.size(); ++I) {
      P->ArgTypes.push_back(Type::var(0));
      PM.Args.push_back(L.Modes[I]);
    }
    P->Modes.push_back(PM);
    auto Cl = std::make_unique<Clause>();
    Cl->File = CurClause->File;
    Cl->Line = L.Line;
    for (auto &C : Captured) {
      Cl->Head.push_back(Term::var(C, L.Line));
    }
    for (auto &Pa : L.Params) {
      Cl->Head.push_back(Pa);
    }
    Cl->Body = L.Body;
    Cl->VarTypes = CurClause->VarTypes;
    P->Clauses.push_back(std::move(Cl));
    L.Lifted = P.get();
    L.Captured = Captured;

    auto C = Term::app(P->Name, {}, T->Line);
    C->R = Term::RClosure;
    C->Fn = P.get();
    C->ProcIx = 0;
    for (auto &V : Captured) {
      C->Args.push_back(Term::var(V, T->Line));
    }
    Lifted.push_back(std::move(P));
    return C;
  }

  int PiDepth = 0;
  GoalP newVars(const std::vector<std::string> &Vs, GoalP G) {
    if (Vs.empty()) {
      return G;
    }
    GoalP N = Goal::make(Goal::NewVars, G->Line);
    N->Vars = Vs;
    return conj({N}, G);
  }

  static bool hasFunc(const TermP &T) {
    if (T->K != Term::Functor || T->R == Term::RLambda) {
      return false;
    }
    if (T->R == Term::RFunc || T->R == Term::RApply || T->R == Term::RIte) {
      return true;
    }
    for (auto &A : T->Args) {
      if (hasFunc(A)) {
        return true;
      }
    }
    return false;
  }

  GoalP conj(std::vector<GoalP> Pre, GoalP G) {
    if (Pre.empty()) {
      return G;
    }
    GoalP C = Goal::make(Goal::Conj, G->Line);
    C->Sub = std::move(Pre);
    C->Sub.push_back(G);
    return C;
  }

  GoalP goal(const GoalP &G) {
    switch (G->K) {
    case Goal::True:
    case Goal::Fail:
    case Goal::NewVars:
      return G;
    case Goal::Conj:
    case Goal::Disj:
    case Goal::ITE:
    case Goal::Not:
    case Goal::ParConj: {
      auto N = std::make_shared<Goal>(*G);
      for (auto &S : N->Sub) {
        S = goal(S);
      }
      return N;
    }
    case Goal::Some: {
      auto N = std::make_shared<Goal>(*G);
      N->Sub[0] = goal(N->Sub[0]);
      if (PiDepth) {
        N->Sub[0] = newVars(G->Vars, N->Sub[0]);
      }
      return N;
    }
    case Goal::Pi: {
      // Variables made by flattening may hold the new constant, so they are
      // created inside its scope
      auto N = std::make_shared<Goal>(*G);
      int From = VarCounter;
      ++PiDepth;
      N->Sub[0] = goal(N->Sub[0]);
      --PiDepth;
      std::vector<std::string> Vs;
      for (int I = From + 1; I <= VarCounter; ++I) {
        Vs.push_back("V__" + std::to_string(I));
      }
      N->Sub[0] = newVars(Vs, N->Sub[0]);
      return N;
    }
    case Goal::Unify: {
      std::vector<GoalP> Pre;
      // X = f(Args) with f a function: call f(Args', X) directly
      for (int Side = 0; Side < 2; ++Side) {
        TermP V = Side ? G->B : G->A, F = Side ? G->A : G->B;
        if (V->K == Term::Var && F->K == Term::Functor && F->R == Term::RFunc) {
          std::vector<TermP> Args;
          for (auto &A : F->Args) {
            Args.push_back(ext(A, Pre));
          }
          Args.push_back(V);
          return conj(Pre, call(F->Fn, Args, G->Line));
        }
      }
      auto N = std::make_shared<Goal>(*G);
      N->A = ext(G->A, Pre);
      N->B = ext(G->B, Pre);
      return conj(Pre, N);
    }
    case Goal::Call:
    case Goal::HOCall: {
      std::vector<GoalP> Pre;
      auto N = std::make_shared<Goal>(*G);
      for (auto &A : N->Args) {
        A = ext(A, Pre);
      }
      return conj(Pre, N);
    }
    case Goal::Assume: {
      // Each assumed clause  H :- B  becomes a predicate closure
      //   V1\ ... Vn\ (V1 = h1, ..., Vn = hn, B)
      // which a call to the assumed predicate applies to its arguments
      auto N = std::make_shared<Goal>(*G);
      for (auto &A : N->Assumed) {
        auto Lam = std::make_shared<Lambda>();
        Lam->Line = G->Line;
        Lam->Decided = true;
        GoalP Body = Goal::make(Goal::Conj, G->Line);
        for (auto &H : A.Head->Args) {
          TermP V = freshVar(G->Line);
          Lam->Params.push_back(V);
          Lam->Modes.push_back(Mode{true, nullptr});
          GoalP U = Goal::make(Goal::Unify, G->Line);
          U->A = V;
          U->B = H;
          Body->Sub.push_back(U);
        }
        Body->Sub.push_back(A.Body);
        Lam->Body = Body;
        auto L = Term::app("$lambda", {}, G->Line);
        L->R = Term::RLambda;
        L->Lam = Lam;
        // Flattening the lifted clause may change the head: look at it now
        std::vector<TermP> Keys;
        for (auto &H : A.Head->Args) {
          bool Ctor = H->K == Term::Functor && H->R == Term::RCtor && H->Ct;
          Keys.push_back(H->K == Term::Functor && !Ctor ? nullptr : H);
          if (Ctor && !H->Args.empty()) { // its arguments do not matter
            Keys.back() = std::make_shared<Term>(*H);
            Keys.back()->Args.clear();
          }
        }
        A.Closure = lift(L);
        for (auto &T : Keys) { // a variable of the clause itself
          if (T && T->K == Term::Var && !std::count(Lam->Captured.begin(), Lam->Captured.end(), T->Name)) {
            T = nullptr;
          }
        }
        A.Keys = Keys;
      }
      N->Sub[0] = goal(N->Sub[0]);
      return N;
    }
    case Goal::Select: {
      auto N = std::make_shared<Goal>(*G);
      std::vector<GoalP> Pre;
      for (auto &B : N->Branches) {
        if (B.Chan) {
          B.Chan = ext(B.Chan, Pre);
          // A received message is bound after the guard fires: unify afterwards
          if (B.K == SelectBranch::Recv && B.Msg->K != Term::Var) {
            TermP V = freshVar(G->Line);
            GoalP U = Goal::make(Goal::Unify, G->Line);
            U->A = V;
            U->B = B.Msg;
            B.Msg = V;
            B.Body = conj({goal(U)}, B.Body);
          } else {
            B.Msg = ext(B.Msg, Pre);
          }
        } else if (B.Msg) {
          B.Msg = ext(B.Msg, Pre);
        }
        B.Body = goal(B.Body);
      }
      return conj(Pre, N);
    }
    }
    return G;
  }

  void clause(PredDecl &P, Clause &C) {
    Cur = &P;
    CurClause = &C;
    ClauseCounts.clear();
    SkipLambdas = true;
    for (auto &H : C.Head) {
      countVars(H, ClauseCounts);
    }
    countGoal(C.Body, ClauseCounts);
    for (auto &T : C.Reason) {
      countVars(T, ClauseCounts);
    }
    SkipLambdas = false;
    // Head arguments containing function calls or lambdas become variables
    std::vector<GoalP> Pre;
    for (auto &H : C.Head) {
      if (hasFunc(H)) {
        TermP V = freshVar(C.Line);
        GoalP U = Goal::make(Goal::Unify, C.Line);
        U->A = V;
        U->B = H;
        Pre.push_back(goal(U));
        H = V;
      } else {
        std::vector<GoalP> Tmp;
        H = ext(H, Tmp);
      }
    }
    GoalP Body = goal(C.Body);
    if (!Pre.empty()) {
      GoalP Cj = Goal::make(Goal::Conj, C.Line);
      Cj->Sub = Pre;
      Cj->Sub.push_back(Body);
      Body = Cj;
    }
    C.Body = Body;
    for (auto &T : C.Reason) {
      T = ext(T, C.ReasonGoals);
    }
  }

  void run() {
    for (size_t I = 0; I < M.Preds.size(); ++I) {
      PredDecl &P = *M.Preds[I];
      for (auto &C : P.Clauses) {
        clause(P, *C);
      }
      // Lifted lambdas are flattened in turn (they may contain lambdas)
      for (auto &L : Lifted) {
        M.Preds.push_back(std::move(L));
      }
      Lifted.clear();
    }
  }
};

} // namespace

bool flattenProgram(Program &P) {
  for (auto &M : P.Modules) {
    Flattener(*M).run();
  }
  return ErrorCount == 0;
}
