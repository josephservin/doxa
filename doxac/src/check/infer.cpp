// Mode and determinism inference.
//
// K programs declare no modes and no determinism. Goals run left to right,
// as in lambdaProlog, and the compiler infers what it needs to compile them
// well:
//
//  1. Procedures. A predicate is compiled once per *call pattern*: the set
//     of its arguments that are ground when it is called. Starting from
//     main, every call creates (on demand) the procedure for its pattern;
//     closures use the generic procedure, where no argument is known to be
//     ground. Dynamic predicates (those that => may extend) are generic.
//
//  2. Groundness. For each procedure, the arguments that are ground when it
//     succeeds. A least fixpoint: it starts from "only the inputs" and grows
//     as callees are found to bind their arguments.
//
//  3. At most one solution. A greatest fixpoint: a procedure has at most one
//     solution when its clauses are mutually exclusive on some ground input
//     argument (different constructors or constants) and each clause body
//     has at most one solution. Such procedures are compiled as direct calls
//     that commit to their solution; the others deliver every solution on
//     backtracking. The analysis is conservative, so committing never loses
//     a solution.
//
// Builtins that need ground inputs (arithmetic) check them at run time and
// report an instantiation error otherwise.
#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>
#include <deque>
#include <set>

namespace {

using Pattern = std::vector<bool>;

struct Proc {
  PredDecl *P = nullptr;
  int Ix = 0;
  Pattern In;
  std::vector<bool> Out;
  bool AMO = true;
  std::vector<GoalP> Bodies;
  std::set<Proc *> Callers;
};

GoalP copyGoal(const GoalP &G) {
  auto N = std::make_shared<Goal>(*G);
  for (auto &S : N->Sub) {
    S = copyGoal(S);
  }
  for (auto &B : N->Branches) {
    B.Body = copyGoal(B.Body);
  }
  return N;
}

struct GState {
  bool Unreachable = false;
  std::set<std::string> Ground;
  std::vector<std::pair<std::string, std::vector<std::string>>> Deps;
};

class Inferer {
public:
  std::map<PredDecl *, std::map<Pattern, Proc *>> Procs;
  std::vector<std::unique_ptr<Proc>> All;
  std::deque<Proc *> Work;
  std::set<Proc *> Queued;
  std::map<const Goal *, Proc *> CallProc;
  Proc *Current = nullptr;

  void enqueue(Proc *P) {
    if (Queued.insert(P).second) {
      Work.push_back(P);
    }
  }

  Proc *get(PredDecl *P, Pattern In) {
    if (P->Dynamic || P->IsLambda) {
      In.assign(P->arity(), false); // generic
    }
    auto &M = Procs[P];
    auto It = M.find(In);
    Proc *R;
    if (It != M.end()) {
      R = It->second;
    } else {
      auto N = std::make_unique<Proc>();
      N->P = P;
      N->In = In;
      N->Out = In;
      N->Ix = (int)P->Modes.size();
      ProcMode PM;
      for (bool B : In) {
        PM.Args.push_back(Mode{B, nullptr});
      }
      PM.D = Det::Nondet;
      PM.Index = N->Ix;
      P->Modes.push_back(PM);
      for (auto &C : P->Clauses) {
        N->Bodies.push_back(copyGoal(C->Body));
      }
      R = N.get();
      M[In] = R;
      All.push_back(std::move(N));
      enqueue(R);
    }
    if (Current) {
      R->Callers.insert(Current);
    }
    return R;
  }

  // ---- groundness ------------------------------------------------------------

  static bool ground(const TermP &T, const GState &S) {
    if (T->K == Term::Var) {
      return S.Ground.count(T->Name) > 0;
    }
    for (auto &A : T->Args) {
      if (!ground(A, S)) {
        return false;
      }
    }
    return true;
  }

  void groundVar(const std::string &V, GState &S) {
    if (!S.Ground.insert(V).second) {
      return;
    }
    for (size_t I = 0; I < S.Deps.size(); ++I) {
      auto D = S.Deps[I];
      if (S.Ground.count(D.first)) {
        continue;
      }
      bool AllG = true;
      for (auto &X : D.second) {
        AllG &= S.Ground.count(X) > 0;
      }
      if (AllG) {
        groundVar(D.first, S);
      }
    }
  }

  // The variables of a term outside its abstractions. Those captured by an
  // abstraction are not bound by matching it with a ground one: the other
  // abstraction may ignore them.
  static void plainVars(const TermP &T, std::vector<std::string> &Out) {
    if (T->K == Term::Var) {
      Out.push_back(T->Name);
    } else if (T->R != Term::RClosure) {
      for (auto &A : T->Args) {
        plainVars(A, Out);
      }
    }
  }

  void makeGround(const TermP &T, GState &S) {
    std::vector<std::string> Vs;
    plainVars(T, Vs);
    for (auto &V : Vs) {
      groundVar(V, S);
    }
  }

  // Closures in a term use the generic procedure of their predicate
  void closures(const TermP &T) {
    if (T->K != Term::Functor) {
      return;
    }
    if (T->R == Term::RClosure) {
      if (T->Fn->Foreign.empty()) {
        T->ProcIx = get(T->Fn, Pattern(T->Fn->arity(), false))->Ix;
      } else {
        T->ProcIx = 0;
      }
    }
    for (auto &A : T->Args) {
      closures(A);
    }
  }

  static void meet(GState &Into, const std::vector<GState> &All) {
    std::vector<const GState *> Live;
    for (auto &B : All) {
      if (!B.Unreachable) {
        Live.push_back(&B);
      }
    }
    if (Live.empty()) {
      Into.Unreachable = true;
      return;
    }
    std::set<std::string> G = Live[0]->Ground;
    for (size_t I = 1; I < Live.size(); ++I) {
      std::set<std::string> N;
      for (auto &V : G) {
        if (Live[I]->Ground.count(V)) {
          N.insert(V);
        }
      }
      G = N;
    }
    Into.Ground = G;
    Into.Deps = Live[0]->Deps;
  }

  void walk(const GoalP &G, GState &S) {
    switch (G->K) {
    case Goal::True:
    case Goal::NewVars:
      return;
    case Goal::Fail:
      S.Unreachable = true;
      return;
    case Goal::Unify: {
      closures(G->A);
      closures(G->B);
      bool GA = ground(G->A, S), GB = ground(G->B, S);
      if (GA && !GB) {
        makeGround(G->B, S);
      } else if (GB && !GA) {
        makeGround(G->A, S);
      } else if (!GA && !GB) {
        // aliasing or a partial structure: each side becomes ground with the other
        std::vector<std::string> VA, VB;
        termVars(G->A, VA);
        termVars(G->B, VB);
        if (G->A->K == Term::Var) {
          S.Deps.push_back({G->A->Name, VB});
        }
        if (G->B->K == Term::Var) {
          S.Deps.push_back({G->B->Name, VA});
        }
      }
      return;
    }
    case Goal::Call: {
      for (auto &A : G->Args) {
        closures(A);
      }
      PredDecl *P = G->Pred;
      if (!P) {
        return;
      }
      if (!P->Foreign.empty()) {
        // the first declared mode whose inputs are ground (else the first)
        int Chosen = 0;
        for (size_t M = 0; M < P->Modes.size(); ++M) {
          bool Ok = true;
          for (size_t I = 0; I < P->Modes[M].Args.size() && Ok; ++I) {
            Ok = !P->Modes[M].Args[I].In || ground(G->Args[I], S);
          }
          if (Ok) {
            Chosen = (int)M;
            break;
          }
        }
        G->ModeIx = Chosen;
        G->CallDet = P->Modes[Chosen].D;
        for (size_t I = 0; I < G->Args.size(); ++I) {
          if (!P->Modes[Chosen].Args[I].In) {
            makeGround(G->Args[I], S);
          }
        }
        if (G->CallDet == Det::Erroneous || G->CallDet == Det::Failure) {
          S.Unreachable = true;
        }
        return;
      }
      Pattern Pat;
      for (auto &A : G->Args) {
        Pat.push_back(ground(A, S));
      }
      Proc *Callee = get(P, Pat);
      CallProc[G.get()] = Callee;
      G->ModeIx = Callee->Ix;
      for (size_t I = 0; I < G->Args.size(); ++I) {
        if (Callee->Out[I]) {
          makeGround(G->Args[I], S);
        }
      }
      return;
    }
    case Goal::HOCall: {
      for (auto &A : G->Args) {
        closures(A);
      }
      if (G->Name == "$apply") {
        bool AllIn = true;
        for (size_t I = 0; I + 1 < G->Args.size(); ++I) {
          AllIn &= ground(G->Args[I], S);
        }
        if (AllIn) {
          makeGround(G->Args.back(), S);
        }
        G->CallDet = Det::Det;
      } else {
        G->CallDet = Det::Nondet;
      }
      return;
    }
    case Goal::Conj:
    case Goal::Some:
    case Goal::ParConj:
      for (auto &Sub : G->Sub) {
        walk(Sub, S);
      }
      return;
    case Goal::Pi:
      for (auto &V : G->Vars) {
        groundVar(V, S); // a new constant
      }
      walk(G->Sub[0], S);
      return;
    case Goal::Not: {
      GState T = S;
      walk(G->Sub[0], T);
      return;
    }
    case Goal::Disj: {
      std::vector<GState> Out;
      for (auto &B : G->Sub) {
        GState T = S;
        walk(B, T);
        Out.push_back(T);
      }
      meet(S, Out);
      return;
    }
    case Goal::ITE: {
      GState T1 = S;
      walk(G->Sub[0], T1);
      walk(G->Sub[1], T1);
      GState T2 = S;
      walk(G->Sub[2], T2);
      meet(S, {T1, T2});
      return;
    }
    case Goal::Assume:
      for (auto &A : G->Assumed) {
        if (A.Closure) {
          closures(A.Closure);
        }
      }
      walk(G->Sub[0], S);
      return;
    case Goal::Select: {
      std::vector<GState> Out;
      for (auto &B : G->Branches) {
        GState T = S;
        if (B.Chan) {
          closures(B.Chan);
          closures(B.Msg);
          if (B.K == SelectBranch::Recv) {
            makeGround(B.Msg, T); // messages are ground
          }
        }
        walk(B.Body, T);
        Out.push_back(T);
      }
      meet(S, Out);
      return;
    }
    }
  }

  void analyze(Proc *P) {
    Current = P;
    PredDecl &D = *P->P;
    std::vector<bool> Out(D.arity(), true);
    for (size_t C = 0; C < D.Clauses.size(); ++C) {
      const Clause &Cl = *D.Clauses[C];
      GState S;
      for (size_t I = 0; I < Cl.Head.size(); ++I) {
        closures(Cl.Head[I]);
        if (P->In[I]) {
          makeGround(Cl.Head[I], S);
        }
      }
      walk(P->Bodies[C], S);
      if (S.Unreachable) {
        continue;
      }
      for (size_t I = 0; I < Cl.Head.size(); ++I) {
        Out[I] = Out[I] && ground(Cl.Head[I], S);
      }
    }
    for (size_t I = 0; I < Out.size(); ++I) {
      Out[I] = Out[I] || P->In[I];
    }
    if (Out != P->Out) {
      P->Out = Out;
      for (Proc *C : P->Callers) {
        enqueue(C);
      }
    }
    Current = nullptr;
  }

  // ---- at most one solution --------------------------------------------------

  static bool distinct(const TermP &A, const TermP &B) {
    if (A->K == Term::Var || B->K == Term::Var) {
      return false;
    }
    if (A->K != B->K) {
      return true;
    }
    switch (A->K) {
    case Term::Int:
      return A->I != B->I;
    case Term::Float:
      return A->F != B->F;
    case Term::String:
      return A->Name != B->Name;
    case Term::Functor:
      if (A->R == Term::RClosure || B->R == Term::RClosure) {
        return false;
      }
      return A->Name != B->Name || A->Args.size() != B->Args.size();
    default:
      return false;
    }
  }

  bool exclusive(const Clause &X, const Clause &Y, const Pattern &In) {
    for (size_t I = 0; I < In.size(); ++I) {
      if (In[I] && distinct(X.Head[I], Y.Head[I])) {
        return true;
      }
    }
    return false;
  }

  bool goalAMO(const GoalP &G) {
    switch (G->K) {
    case Goal::True:
    case Goal::NewVars:
    case Goal::Fail:
    case Goal::Unify:
    case Goal::Not:
      return true;
    case Goal::Call: {
      if (G->Pred && !G->Pred->Foreign.empty()) {
        return atMostOne(G->CallDet);
      }
      auto It = CallProc.find(G.get());
      return It != CallProc.end() && It->second->AMO;
    }
    case Goal::HOCall:
      return G->Name == "$apply";
    case Goal::Conj:
    case Goal::Some:
    case Goal::Pi:
    case Goal::ParConj:
      for (auto &S : G->Sub) {
        if (!goalAMO(S)) {
          return false;
        }
      }
      return true;
    case Goal::Disj:
      return G->Sub.size() <= 1 && (G->Sub.empty() || goalAMO(G->Sub[0]));
    case Goal::ITE:
      return goalAMO(G->Sub[1]) && goalAMO(G->Sub[2]);
    case Goal::Assume:
      return goalAMO(G->Sub[0]);
    case Goal::Select:
      for (auto &B : G->Branches) {
        if (!goalAMO(B.Body)) {
          return false;
        }
      }
      return true;
    }
    return false;
  }

  bool procAMO(Proc *P) {
    PredDecl &D = *P->P;
    if (D.Dynamic) {
      return false;
    }
    for (size_t I = 0; I < D.Clauses.size(); ++I) {
      for (size_t J = I + 1; J < D.Clauses.size(); ++J) {
        if (!exclusive(*D.Clauses[I], *D.Clauses[J], P->In)) {
          return false;
        }
      }
      if (!goalAMO(P->Bodies[I])) {
        return false;
      }
    }
    return true;
  }

  // CallDet of user calls, once the procedures' determinism is known
  void annotate(const GoalP &G) {
    if (G->K == Goal::Call) {
      auto It = CallProc.find(G.get());
      if (It != CallProc.end()) {
        G->CallDet = It->second->AMO ? Det::Semidet : Det::Nondet;
      }
    }
    for (auto &S : G->Sub) {
      annotate(S);
    }
    for (auto &B : G->Branches) {
      annotate(B.Body);
    }
  }

  bool run(Program &Prog) {
    PredDecl *Main = nullptr;
    for (auto &P : Prog.Main->Preds) {
      if (P->Name == "main" && P->arity() == 0 && !P->IsFunc) {
        Main = P.get();
      }
    }
    if (!Main) {
      LogErrorAt(Prog.Main->File, 1, "the main module must define main (type main o.)");
      return false;
    }
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        if (P->Foreign.empty()) {
          P->Modes.clear();
        }
      }
    }
    get(Main, {});
    while (!Work.empty()) {
      Proc *P = Work.front();
      Work.pop_front();
      Queued.erase(P);
      analyze(P);
    }
    for (bool Changed = true; Changed;) {
      Changed = false;
      for (auto &P : All) {
        if (P->AMO && !procAMO(P.get())) {
          P->AMO = false;
          Changed = true;
        }
      }
    }
    for (auto &P : All) {
      PredDecl &D = *P->P;
      D.Modes[P->Ix].D = P->AMO ? Det::Semidet : Det::Nondet;
      if (D.ModeBodies.size() < D.Modes.size()) {
        D.ModeBodies.resize(D.Modes.size());
      }
      D.ModeBodies[P->Ix] = P->Bodies;
    }
    for (auto &P : All) {
      for (auto &B : P->Bodies) {
        annotate(B);
      }
    }
    return ErrorCount == 0;
  }
};

} // namespace

bool inferProgram(Program &P) { return Inferer().run(P); }
