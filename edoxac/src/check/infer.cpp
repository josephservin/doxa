// Mode and determinism inference.
//
// Edoxa programs need not declare modes or determinism. Goals run left to
// right, as in lambdaProlog, and the compiler infers what it needs to compile
// them well. (A mode declaration, mode p (in, out) semidet., is only a promise:
// it is checked against what is inferred, at the end of run.)
//
//  1. Procedures. A predicate is compiled once per *call pattern*: the set
//     of its arguments that are ground when it is called. Starting from
//     main, every call creates (on demand) the procedure for its pattern;
//     closures use the generic procedure, where no argument is known to be
//     ground. Dynamic predicates (those that => may extend) are generic.
//
//  2. Groundness. For each procedure, the arguments that are ground when it
//     succeeds. A greatest fixpoint: it starts from "all of them", and what a
//     clause does not bear out is withdrawn. This is sound because a call that
//     succeeds has a finite derivation: the claim for a recursive call is
//     about a shorter one. (A least fixpoint would never find that a recursive
//     predicate such as append binds its result.) Nothing is claimed for
//     predicates that => may extend.
//
//  3. At most one solution. A greatest fixpoint: a procedure has at most one
//     solution when its clauses are mutually exclusive on some ground input
//     argument (different constructors or constants, at any depth), or call the same
//     procedure with at most one solution on the same ground inputs and test
//     its new result variable against different constructors, and each
//     clause body has at most one solution. Such procedures are compiled as direct calls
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
  bool ALO = false; // conservatively proven to have at least one solution (least fixpoint)
  // At most one solution if the closures it calls through its parameters do:
  // Reqs, each a parameter and the pattern of the arguments it is called with
  bool AMOIf = true;
  std::set<std::pair<size_t, std::vector<bool>>> Reqs, NewReqs;
  std::vector<GoalP> Bodies;
  std::set<Proc *> Callers;
  bool Shadow = false; // only analysed, to learn what a closure returns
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
  std::map<PredDecl *, std::map<Pattern, Proc *>> Shadows;
  std::vector<std::unique_ptr<Proc>> All, AllShadows;
  std::deque<Proc *> Work;
  std::set<Proc *> Queued;
  std::map<const Goal *, Proc *> CallProc;
  Proc *Current = nullptr;
  const Clause *CurClause = nullptr;
  // Calls of a closure parameter (HOCall goals), by goal: the parameter
  std::map<const Goal *, size_t> ParamCalls;
  // At a call of a procedure with Reqs, how each is met: by the procedure Sh
  // (the closure passed, in the pattern of the call), by a foreign closure,
  // by a closure parameter of the caller (then the caller has the Req), or not
  struct HOSite {
    enum Kind { ByProc, ByForeign, Inherited, Unmet } K;
    Proc *Sh = nullptr;
  };
  std::map<const Goal *, std::vector<HOSite>> HOSites;
  std::set<const Goal *> Committed; // calls already wrapped in a commit

  // V is a parameter of the current clause: a head argument by itself. (It
  // need not be ground: a closure counts as ground only if calling it binds
  // all its arguments. At the call, it is the value the caller passed.)
  int headParam(const std::string &V) const {
    if (!CurClause || !Current) {
      return -1;
    }
    for (size_t I = 0; I < CurClause->Head.size(); ++I) {
      if (CurClause->Head[I]->K == Term::Var && CurClause->Head[I]->Name == V) {
        return (int)I;
      }
    }
    return -1;
  }
  const std::set<std::string> Simple{intType()->Name, floatType()->Name, stringType()->Name, charType()->Name};

  void enqueue(Proc *P) {
    if (Queued.insert(P).second) {
      Work.push_back(P);
    }
  }

  // Shadow: for the analysis only. What such a procedure calls is also one,
  // unless it is compiled anyway.
  Proc *get(PredDecl *P, Pattern In, bool Shadow = false) {
    Shadow |= Current && Current->Shadow;
    if (Shadow && !P->Dynamic) {
      auto It = Procs.find(P);
      if (It == Procs.end() || !It->second.count(In)) {
        Proc *&R = Shadows[P][In];
        if (!R) {
          auto N = std::make_unique<Proc>();
          N->P = P;
          N->In = In;
          N->Out = Pattern(In.size(), true);
          N->Shadow = true;
          for (auto &C : P->Clauses) {
            N->Bodies.push_back(copyGoal(C->Body));
          }
          R = N.get();
          AllShadows.push_back(std::move(N));
          enqueue(R);
        }
        R->Callers.insert(Current);
        return R;
      }
    }
    if (P->Dynamic || (P->IsLambda && !Shadow)) {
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
      N->Out = P->Dynamic ? In : Pattern(In.size(), true);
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

  // ---- higher-order calls ----------------------------------------------------
  //
  // map P (X :: Xs) (Y :: Ys) :- P X Y, map P Xs Ys.  map is compiled once
  // for each mode, and its callers pass it closures with any number of
  // solutions, so it stays nondet. But in mode (in, in, out) it has at most
  // one solution if P, called with its first argument input, has: a Req of
  // map. At a call that passes a closure, the closure is analysed in that
  // pattern; if it has at most one solution, so has the call, which then
  // commits to its first solution (an implicit once) and leaves no choice
  // point. A caller that passes on a closure parameter of its own takes over
  // the Req.

  void hoSites(const GoalP &G, Proc *Callee, const GState &S) {
    auto &Sites = HOSites[G.get()];
    Sites.clear();
    for (auto &[Param, Pat] : Callee->Reqs) {
      const TermP &A = G->Args[Param];
      HOSite Site{HOSite::Unmet};
      if (A->K == Term::Functor && A->R == Term::RClosure && A->Fn) {
        PredDecl &F = *A->Fn;
        if (!F.Foreign.empty()) {
          Site.K = !F.Modes.empty() && atMostOne(F.Modes[0].D) ? HOSite::ByForeign : HOSite::Unmet;
        } else if (!F.IsFunc && !F.FuncValue && A->Args.size() + Pat.size() == F.arity()) {
          Pattern In;
          for (auto &C : A->Args) {
            In.push_back(ground(C, S));
          }
          In.insert(In.end(), Pat.begin(), Pat.end());
          Site.K = HOSite::ByProc;
          Site.Sh = get(&F, In, true);
        }
      } else if (A->K == Term::Var) {
        int I = headParam(A->Name);
        if (I >= 0) {
          Current->NewReqs.insert({(size_t)I, Pat});
          Site.K = HOSite::Inherited;
        }
      }
      Sites.push_back(Site);
    }
  }

  // ---- groundness ------------------------------------------------------------

  // A value of a type without variables or functions has none inside
  static bool closedType(const TypeP &T) {
    return T->K == Type::Con && (T->Name == "channel" || std::all_of(T->Args.begin(), T->Args.end(), closedType));
  }

  // The closure T, whose captured arguments are ground: does it make the
  // others ground when it succeeds? (The result, if it is a function.) Only
  // such a closure is called ground, so that this holds for the values of
  // ground variables too.
  bool yieldsGround(const TermP &T) {
    PredDecl &F = *T->Fn;
    size_t Params = F.arity() - (F.IsFunc || F.FuncValue);
    if (!F.Foreign.empty()) {
      return Params < F.arity() ||
             std::all_of(F.ArgTypes.begin() + (std::ptrdiff_t)T->Args.size(), F.ArgTypes.end(), closedType);
    }
    Pattern In(F.arity(), false);
    for (size_t I = 0; I < F.arity(); ++I) {
      In[I] = I < T->Args.size() || (Params < F.arity() && I < Params);
    }
    const Pattern &Out = get(&F, In, true)->Out;
    return std::all_of(Out.begin(), Out.end(), [](bool B) { return B; });
  }

  bool ground(const TermP &T, const GState &S) {
    if (T->K == Term::Var) {
      return S.Ground.count(T->Name) > 0;
    }
    for (auto &A : T->Args) {
      if (!ground(A, S)) {
        return false;
      }
    }
    return T->K != Term::Functor || T->R != Term::RClosure || yieldsGround(T);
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
    if (T->K != Term::Functor || Current->Shadow) {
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
    // Every alternative must bear out a dependency. If they say different
    // things of a variable, it is ground when what any of them needs is.
    std::set<std::string> Seen;
    std::vector<std::pair<std::string, std::vector<std::string>>> Deps;
    for (const GState *B : Live) {
      for (auto &D : B->Deps) {
        if (G.count(D.first) || !Seen.insert(D.first).second) {
          continue;
        }
        std::set<std::string> Needs;
        bool All = true;
        for (const GState *C : Live) {
          auto It = std::find_if(C->Deps.begin(), C->Deps.end(), [&](auto &E) { return E.first == D.first; });
          if (It != C->Deps.end()) {
            Needs.insert(It->second.begin(), It->second.end());
          } else {
            All &= C->Ground.count(D.first) > 0;
          }
        }
        if (All) {
          Deps.push_back({D.first, {Needs.begin(), Needs.end()}});
        }
      }
    }
    for (auto &D : Live[0]->Deps) { // and those that all have in common
      if (!G.count(D.first) && std::all_of(Live.begin(), Live.end(), [&](const GState *C) {
            return std::count(C->Deps.begin(), C->Deps.end(), D) > 0;
          })) {
        Deps.push_back(D);
      }
    }
    Into.Deps = Deps;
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
      G->GroundA = GA; // for the code (the last pass is the one that counts)
      G->GroundB = GB;
      if (GA && !GB) {
        makeGround(G->B, S);
      } else if (GB && !GA) {
        makeGround(G->A, S);
      } else if (!GA && !GB) {
        // aliasing or a partial structure: each side becomes ground with the other
        std::vector<std::string> VA, VB;
        termVars(G->A, VA);
        termVars(G->B, VB);
        auto Depend = [&](const TermP &X, const std::vector<std::string> &VX, const TermP &Y,
                          const std::vector<std::string> &VY) {
          if (X->K == Term::Var) {
            S.Deps.push_back({X->Name, VY});
            std::vector<std::string> Parts;
            plainVars(Y, Parts);
            for (auto &P : Parts) {
              if (Y->K != Term::Var) {
                S.Deps.push_back({P, VX});
              }
            }
          }
        };
        Depend(G->A, VA, G->B, VB);
        Depend(G->B, VB, G->A, VA);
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
        // A result can contain variables if an input does and the type lets it
        // pass them on (findall). A number or a string was used, so it is known.
        bool AllIn = true;
        for (size_t I = 0; I < G->Args.size(); ++I) {
          AllIn &= !P->Modes[Chosen].Args[I].In || ground(G->Args[I], S);
        }
        for (size_t I = 0; I < G->Args.size(); ++I) {
          const TypeP &T = P->ArgTypes[I];
          if (P->Modes[Chosen].Args[I].In ? T->K == Type::Con && Simple.count(T->Name) : AllIn || closedType(T)) {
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
      hoSites(G, Callee, S);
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
        if (G->Args[0]->K == Term::Var) {
          int I = headParam(G->Args[0]->Name);
          if (I >= 0) {
            Pattern Pat;
            for (size_t A = 1; A < G->Args.size(); ++A) {
              Pat.push_back(ground(G->Args[A], S));
            }
            ParamCalls[G.get()] = (size_t)I;
            Current->NewReqs.insert({(size_t)I, Pat});
          } else {
            ParamCalls.erase(G.get());
          }
        }
        if (ground(G->Args[0], S)) { // see yieldsGround
          for (auto &A : G->Args) {
            makeGround(A, S);
          }
        }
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
    P->NewReqs.clear();
    for (size_t C = 0; C < D.Clauses.size(); ++C) {
      const Clause &Cl = *D.Clauses[C];
      CurClause = &Cl;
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
      Out[I] = P->In[I] || (Out[I] && P->Out[I]);
    }
    if (Out != P->Out || P->NewReqs != P->Reqs) {
      P->Out = Out;
      P->Reqs = P->NewReqs;
      for (Proc *C : P->Callers) {
        enqueue(C);
      }
    }
    Current = nullptr;
    CurClause = nullptr;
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
      if (A->Name != B->Name || A->Args.size() != B->Args.size()) {
        return true;
      }
      // the same constructor: distinct if some arguments are (no ground value
      // matches both). Only for constructors, not for terms still to be computed.
      if ((A->R != Term::RNone && A->R != Term::RCtor) || (B->R != Term::RNone && B->R != Term::RCtor)) {
        return false;
      }
      for (size_t I = 0; I < A->Args.size(); ++I) {
        if (distinct(A->Args[I], B->Args[I])) {
          return true;
        }
      }
      return false;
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

  // ---- exclusive by the result of a call -------------------------------------
  //
  // Two clauses also exclude one another when each calls the same procedure,
  // which has at most one solution, on the same ground inputs, and tests its
  // result against different constructors:
  //
  //   val(M, S, P, D) :- kst(M, S, K), K = kstate(_, _, _, _, V), ...
  //   val(M, S, P, D) :- kst(M, S, K), K = mkstate(_, _, _, _, _, V), ...
  //
  // The same inputs give the same single result, which cannot match both. The
  // result must be a new variable at the call: kst(M, S, kstate(...)) passes the
  // pattern in, and a callee that commits (once) may then find another result.

  static bool mentions(const TermP &T, const std::string &V) {
    if (!T) {
      return false;
    }
    if (T->K == Term::Var) {
      return T->Name == V;
    }
    for (auto &A : T->Args) {
      if (mentions(A, V)) {
        return true;
      }
    }
    return false;
  }

  static bool mentions(const GoalP &G, const std::string &V) {
    if (G->K == Goal::Assume || G->K == Goal::NewVars ||
        std::find(G->Vars.begin(), G->Vars.end(), V) != G->Vars.end()) {
      return true; // conservatively
    }
    if (mentions(G->A, V) || mentions(G->B, V)) {
      return true;
    }
    for (auto &A : G->Args) {
      if (mentions(A, V)) {
        return true;
      }
    }
    for (auto &S : G->Sub) {
      if (mentions(S, V)) {
        return true;
      }
    }
    for (auto &B : G->Branches) {
      if (mentions(B.Chan, V) || mentions(B.Msg, V) || mentions(B.Body, V)) {
        return true;
      }
    }
    return false;
  }

  static std::vector<GoalP> topGoals(const GoalP &G) {
    if (G->K == Goal::Conj) {
      std::vector<GoalP> R;
      for (auto &S : G->Sub) {
        auto T = topGoals(S);
        R.insert(R.end(), T.begin(), T.end());
      }
      return R;
    }
    return {G};
  }

  // A and B, arguments of calls in the clauses X and Y, have the same ground
  // value: the same input argument of the heads, the same constant, or the same
  // constructor with equal arguments.
  static bool sameInput(const Clause &X, const TermP &A, const Clause &Y, const TermP &B, const Pattern &In) {
    if (!A || !B) {
      return false;
    }
    if (A->K == Term::Var && B->K == Term::Var) {
      for (size_t I = 0; I < In.size(); ++I) {
        if (In[I] && X.Head[I]->K == Term::Var && Y.Head[I]->K == Term::Var && X.Head[I]->Name == A->Name &&
            Y.Head[I]->Name == B->Name) {
          return true;
        }
      }
      return false;
    }
    if (A->K != B->K || A->Args.size() != B->Args.size()) {
      return false;
    }
    switch (A->K) {
    case Term::Int:
      return A->I == B->I;
    case Term::Float:
      return A->F == B->F;
    case Term::String:
      return A->Name == B->Name;
    case Term::Functor:
      if (A->Name != B->Name || A->R == Term::RClosure || B->R == Term::RClosure) {
        return false;
      }
      if (!A->Args.empty() &&
          ((A->R != Term::RNone && A->R != Term::RCtor) || (B->R != Term::RNone && B->R != Term::RCtor))) {
        return false;
      }
      for (size_t K = 0; K < A->Args.size(); ++K) {
        if (!sameInput(X, A->Args[K], Y, B->Args[K], In)) {
          return false;
        }
      }
      return true;
    default:
      return false;
    }
  }

  // In the goals Gs after the call at C, a test V = T (or T = V): T
  static TermP testOf(const std::vector<GoalP> &Gs, size_t C, const std::string &V) {
    for (size_t K = C + 1; K < Gs.size(); ++K) {
      const Goal &G = *Gs[K];
      if (G.K == Goal::Unify) {
        if (G.A->K == Term::Var && G.A->Name == V && !mentions(G.B, V)) {
          return G.B;
        }
        if (G.B->K == Term::Var && G.B->Name == V && !mentions(G.A, V)) {
          return G.A;
        }
      }
    }
    return nullptr;
  }

  // Expand variables inside T using subsequent V = U unifications (bounded depth)
  // so nested body tests (e.g. K = pair(A, _), A = true vs A = false) can be
  // compared by distinct().
  static TermP expandTests(const std::vector<GoalP> &Gs, size_t C, const TermP &T, int Depth = 4) {
    if (!T || Depth <= 0) {
      return T;
    }
    if (T->K == Term::Var && T->Name != "_") {
      if (TermP Sub = testOf(Gs, C, T->Name)) {
        return expandTests(Gs, C, Sub, Depth - 1);
      }
      return T;
    }
    if (T->K == Term::Functor && !T->Args.empty() && (T->R == Term::RNone || T->R == Term::RCtor)) {
      auto Copy = std::make_shared<Term>(*T);
      bool Changed = false;
      for (auto &Arg : Copy->Args) {
        TermP Next = expandTests(Gs, C, Arg, Depth - 1);
        if (Next.get() != Arg.get()) {
          Arg = Next;
          Changed = true;
        }
      }
      return Changed ? Copy : T;
    }
    return T;
  }

  // Is the I-th goal of Gs, in the clause Cl, a call whose arguments are each
  // an input (In of the callee) or a new variable? The new variables, by position.
  bool resultCall(const Clause &Cl, const std::vector<GoalP> &Gs, size_t I, std::vector<std::string> &New) {
    const GoalP &G = Gs[I];
    if (G->K != Goal::Call) {
      return false;
    }
    auto It = CallProc.find(G.get());
    if (It == CallProc.end() || !It->second->AMO) {
      return false;
    }
    Proc *C = It->second;
    New.assign(G->Args.size(), "");
    for (size_t A = 0; A < G->Args.size(); ++A) {
      if (C->In[A]) {
        continue;
      }
      const TermP &T = G->Args[A];
      if (T->K != Term::Var || !C->Out[A]) {
        return false;
      }
      for (auto &H : Cl.Head) {
        if (mentions(H, T->Name)) {
          return false;
        }
      }
      for (size_t K = 0; K < I; ++K) {
        if (mentions(Gs[K], T->Name)) {
          return false;
        }
      }
      for (size_t B = 0; B < A; ++B) {
        if (New[B] == T->Name) {
          return false;
        }
      }
      New[A] = T->Name;
    }
    return true;
  }

  bool bodyExclusive(Proc *P, size_t I, size_t J) {
    const Clause &X = *P->P->Clauses[I], &Y = *P->P->Clauses[J];
    auto Xs = topGoals(P->Bodies[I]), Ys = topGoals(P->Bodies[J]);
    std::vector<std::string> NX, NY;
    for (size_t A = 0; A < Xs.size(); ++A) {
      if (!resultCall(X, Xs, A, NX)) {
        continue;
      }
      for (size_t B = 0; B < Ys.size(); ++B) {
        Proc *C = CallProc.find(Xs[A].get())->second; // resultCall found it
        auto YC = CallProc.find(Ys[B].get());
        if (YC == CallProc.end() || YC->second != C || !resultCall(Y, Ys, B, NY)) {
          continue;
        }
        bool Same = true;
        for (size_t K = 0; K < C->In.size() && Same; ++K) {
          Same = !C->In[K] || sameInput(X, Xs[A]->Args[K], Y, Ys[B]->Args[K], P->In);
        }
        if (!Same) {
          continue;
        }
        for (size_t K = 0; K < C->In.size(); ++K) {
          if (C->In[K]) {
            continue;
          }
          TermP TX = expandTests(Xs, A, testOf(Xs, A, NX[K])), TY = expandTests(Ys, B, testOf(Ys, B, NY[K]));
          if (TX && TY && distinct(TX, TY)) {
            return true;
          }
        }
      }
    }
    return false;
  }

  // True if goal G1 in clause X and goal G2 in clause Y are the exact same
  // ground call (same predicate, same ground input/constant arguments).
  static bool sameGroundCall(const Clause &X, const GoalP &G1, const Clause &Y, const GoalP &G2, const Pattern &In) {
    if (!G1 || !G2 || G1->K != Goal::Call || G2->K != Goal::Call) {
      return false;
    }
    if (!G1->Pred || G1->Pred != G2->Pred || G1->Args.size() != G2->Args.size()) {
      return false;
    }
    for (size_t K = 0; K < G1->Args.size(); ++K) {
      if (!sameInput(X, G1->Args[K], Y, G2->Args[K], In)) {
        return false;
      }
    }
    return true;
  }

  // Two clauses exclude each other if one requires a ground call G and the
  // other requires not(G).
  bool guardExclusive(Proc *P, size_t I, size_t J) {
    const Clause &X = *P->P->Clauses[I], &Y = *P->P->Clauses[J];
    auto Xs = topGoals(P->Bodies[I]), Ys = topGoals(P->Bodies[J]);
    for (auto &GX : Xs) {
      for (auto &GY : Ys) {
        if (GX->K == Goal::Not && GX->Sub.size() == 1 && sameGroundCall(X, GX->Sub[0], Y, GY, P->In)) {
          return true;
        }
        if (GY->K == Goal::Not && GY->Sub.size() == 1 && sameGroundCall(X, GX, Y, GY->Sub[0], P->In)) {
          return true;
        }
      }
    }
    return false;
  }

  // The clauses I and J of P exclude one another
  bool pairExclusive(Proc *P, size_t I, size_t J) {
    return exclusive(*P->P->Clauses[I], *P->P->Clauses[J], P->In) || bodyExclusive(P, I, J) || guardExclusive(P, I, J);
  }

  // The Reqs of the procedure called by G are met at G
  bool sitesMet(const GoalP &G, bool Cond) {
    auto It = HOSites.find(G.get());
    if (It == HOSites.end()) {
      return true; // no Reqs
    }
    for (auto &Site : It->second) {
      bool Met = Site.K == HOSite::ByForeign || (Site.K == HOSite::ByProc && Site.Sh->AMO) ||
                 (Site.K == HOSite::Inherited && Cond);
      if (!Met) {
        return false;
      }
    }
    return true;
  }

  // Cond: for AMOIf, where the closure parameters count as having at most one
  // solution (their Reqs say so)
  bool goalAMO(const GoalP &G, bool Cond = false) {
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
      if (It == CallProc.end()) {
        return false;
      }
      return It->second->AMO || (It->second->AMOIf && sitesMet(G, Cond));
    }
    case Goal::HOCall:
      return G->Name == "$apply" || (Cond && ParamCalls.count(G.get()));
    case Goal::Conj:
    case Goal::Some:
    case Goal::Pi:
    case Goal::ParConj:
      for (auto &S : G->Sub) {
        if (!goalAMO(S, Cond)) {
          return false;
        }
      }
      return true;
    case Goal::Disj:
      return G->Sub.size() <= 1 && (G->Sub.empty() || goalAMO(G->Sub[0], Cond));
    case Goal::ITE:
      return goalAMO(G->Sub[1], Cond) && goalAMO(G->Sub[2], Cond);
    case Goal::Assume:
      return goalAMO(G->Sub[0], Cond);
    case Goal::Select:
      for (auto &B : G->Branches) {
        if (!goalAMO(B.Body, Cond)) {
          return false;
        }
      }
      return true;
    }
    return false;
  }

  bool procAMO(Proc *P, bool Cond = false) {
    PredDecl &D = *P->P;
    if (D.Dynamic) {
      return false;
    }
    for (size_t I = 0; I < D.Clauses.size(); ++I) {
      for (size_t J = I + 1; J < D.Clauses.size(); ++J) {
        if (!pairExclusive(P, I, J)) {
          return false;
        }
      }
      if (!goalAMO(P->Bodies[I], Cond)) {
        return false;
      }
    }
    return true;
  }

  // ---- why a procedure may have several solutions (for --dump) ---------------

  static std::string modeStr(const Pattern &In) {
    std::string S;
    for (size_t I = 0; I < In.size(); ++I) {
      S += (I ? ", " : "") + std::string(In[I] ? "in" : "out");
    }
    return S;
  }

  // The first goal in G that may have several solutions, described; "" if
  // there is none. With Skip, calls of Skip itself are passed over, so that a
  // recursive call does not hide the cause.
  std::string whyGoal(const GoalP &G, int Line, Proc *Skip) {
    if (G->Line) {
      Line = G->Line;
    }
    // What, at its line, may have several solutions, and Detail
    auto At = [&](const std::string &What, const std::string &Detail = "") {
      return What + (Line ? " at line " + std::to_string(Line) : "") + " may have several solutions" +
             (Detail.empty() ? "" : " (" + Detail + ")");
    };
    switch (G->K) {
    case Goal::Call: {
      if (goalAMO(G)) {
        return "";
      }
      if (G->Pred && !G->Pred->Foreign.empty()) {
        return At("the call " + G->str(), std::string("declared ") + detName(G->CallDet));
      }
      auto It = CallProc.find(G.get());
      if (It == CallProc.end()) {
        return At("the call " + G->str());
      }
      if (It->second == Skip) {
        return "";
      }
      Proc *C = It->second;
      std::string Detail = C->P->id() + "(" + modeStr(C->In) + ") is nondet";
      auto Sites = HOSites.find(G.get());
      if (C->AMOIf && Sites != HOSites.end()) {
        // nondet only through a closure passed to it: which one
        size_t K = 0;
        for (auto &[Param, Pat] : C->Reqs) {
          const HOSite &Site = Sites->second[K++];
          std::string Arg = "argument " + std::to_string(Param + 1);
          if (Site.K == HOSite::ByProc && !Site.Sh->AMO) {
            return At("the call " + G->str(), Detail + " with its " + Arg + ", " + Site.Sh->P->id() + "(" +
                                                   modeStr(Site.Sh->In) + "), which is nondet");
          }
          if (Site.K == HOSite::Unmet || (Site.K == HOSite::Inherited)) {
            return At("the call " + G->str(), Detail + " unless its " + Arg +
                                                   " is a closure with at most one solution, written at the call");
          }
        }
      }
      return At("the call " + G->str(), Detail);
    }
    case Goal::HOCall:
      return goalAMO(G) ? "" : At("the call of the predicate value " + G->Args[0]->str());
    case Goal::Disj:
      if (G->Sub.size() > 1) {
        return At("the disjunction (;)", "one for each branch that succeeds");
      }
      return G->Sub.empty() ? "" : whyGoal(G->Sub[0], Line, Skip);
    case Goal::Conj:
    case Goal::Some:
    case Goal::Pi:
    case Goal::ParConj:
    case Goal::Assume:
      for (auto &S : G->Sub) {
        std::string W = whyGoal(S, Line, Skip);
        if (!W.empty()) {
          return W;
        }
      }
      return "";
    case Goal::ITE:
      for (int I : {1, 2}) {
        std::string W = whyGoal(G->Sub[I], Line, Skip);
        if (!W.empty()) {
          return W;
        }
      }
      return "";
    case Goal::Select:
      for (auto &B : G->Branches) {
        std::string W = whyGoal(B.Body, Line, Skip);
        if (!W.empty()) {
          return W;
        }
      }
      return "";
    default:
      return "";
    }
  }

  bool goalALO(const GoalP &G) {
    if (!G) return false;
    switch (G->K) {
    case Goal::True:
      return true;
    case Goal::Fail:
    case Goal::Not:
    case Goal::Select:
    case Goal::ParConj:
    case Goal::HOCall:
      return false;
    case Goal::Conj:
      for (auto &S : G->Sub) {
        if (!goalALO(S)) return false;
      }
      return true;
    case Goal::Disj:
      for (auto &S : G->Sub) {
        if (goalALO(S)) return true;
      }
      return false;
    case Goal::ITE:
      // Sound: either condition is ALO and then is ALO, or both then and else are ALO.
      if (G->Sub.size() < 3) return false;
      return (goalALO(G->Sub[0]) && goalALO(G->Sub[1])) || (goalALO(G->Sub[1]) && goalALO(G->Sub[2]));
    case Goal::Some:
    case Goal::Pi:
    case Goal::NewVars:
    case Goal::Assume:
      return !G->Sub.empty() && goalALO(G->Sub[0]);
    case Goal::Unify:
      // Unifying with an unbound side (not ground before the call) succeeds.
      return !G->GroundA || !G->GroundB;
    case Goal::Call: {
      if (!G->Pred) return false;
      if (!G->Pred->Foreign.empty()) {
        auto It = std::find_if(G->Pred->Modes.begin(), G->Pred->Modes.end(),
                               [&](const ProcMode &PM) { return PM.Index == G->ModeIx; });
        if (It != G->Pred->Modes.end()) {
          return It->D == Det::Det || It->D == Det::Multi;
        }
        return false;
      }
      auto It = CallProc.find(G.get());
      return It != CallProc.end() && It->second && It->second->ALO;
    }
    }
    return false;
  }

  // Conservative: a clause is unconditional iff every input head argument is a
  // distinct bare variable (no constructor match, no repeated variable).
  bool clauseUnconditional(const Clause &C, const Pattern &In) {
    std::set<std::string> Seen;
    for (size_t I = 0; I < C.Head.size() && I < In.size(); ++I) {
      if (!In[I]) continue;
      if (!C.Head[I] || C.Head[I]->K != Term::Var) return false;
      if (C.Head[I]->Name == "_") continue;
      if (!Seen.insert(C.Head[I]->Name).second) return false;
    }
    return true;
  }

  // Sound conservative check: true iff goal G can never succeed.
  bool goalAlwaysFails(const GoalP &G) {
    if (!G) return false;
    switch (G->K) {
    case Goal::Fail:
      return true;
    case Goal::Conj:
      for (auto &S : G->Sub) {
        if (goalAlwaysFails(S)) return true;
      }
      return false;
    case Goal::Disj:
      if (G->Sub.empty()) return true;
      for (auto &S : G->Sub) {
        if (!goalAlwaysFails(S)) return false;
      }
      return true;
    case Goal::ITE:
      if (G->Sub.size() < 3) return false;
      return (goalAlwaysFails(G->Sub[0]) && goalAlwaysFails(G->Sub[2])) ||
             (goalAlwaysFails(G->Sub[1]) && goalAlwaysFails(G->Sub[2]));
    case Goal::Some:
    case Goal::Pi:
    case Goal::NewVars:
    case Goal::Assume:
      return !G->Sub.empty() && goalAlwaysFails(G->Sub[0]);
    case Goal::Call:
      if (G->Pred && !G->Pred->Foreign.empty()) {
        return G->CallDet == Det::Failure || G->CallDet == Det::Erroneous;
      }
      return false;
    default:
      return false;
    }
  }

  bool procAlwaysFails(Proc *P) {
    if (!P || !P->P || P->P->Dynamic || !P->P->Foreign.empty()) return false;
    for (size_t I = 0; I < P->Bodies.size(); ++I) {
      if (!goalAlwaysFails(P->Bodies[I])) return false;
    }
    return true;
  }

  // True if clause C matches constructor Ct unconditionally at input ArgI,
  // with all other input arguments and Ct's sub-arguments being distinct vars.
  bool clauseMatchesCtor(const Clause &C, const Pattern &In, size_t ArgI, const Ctor &Ct) {
    if (ArgI >= C.Head.size() || !C.Head[ArgI]) return false;
    std::set<std::string> Seen;
    for (size_t I = 0; I < C.Head.size() && I < In.size(); ++I) {
      if (!In[I] || I == ArgI) continue;
      if (!C.Head[I] || C.Head[I]->K != Term::Var) return false;
      if (C.Head[I]->Name != "_" && !Seen.insert(C.Head[I]->Name).second) return false;
    }
    const TermP &T = C.Head[ArgI];
    if (T->K != Term::Functor || (T->R != Term::RNone && T->R != Term::RCtor)) return false;
    std::string TName = T->Name;
    if (auto Dot = TName.rfind('.'); Dot != std::string::npos) TName = TName.substr(Dot + 1);
    std::string CName = Ct.Name;
    if (auto Dot = CName.rfind('.'); Dot != std::string::npos) CName = CName.substr(Dot + 1);
    if (TName != CName || T->Args.size() != Ct.Args.size()) return false;
    for (const auto &Sub : T->Args) {
      if (!Sub || Sub->K != Term::Var) return false;
      if (Sub->Name != "_" && !Seen.insert(Sub->Name).second) return false;
    }
    return true;
  }

  bool procALO(Proc *P) {
    if (!P || !P->P || !P->P->Foreign.empty()) return false;
    PredDecl &D = *P->P;
    for (size_t I = 0; I < D.Clauses.size() && I < P->Bodies.size(); ++I) {
      if (clauseUnconditional(*D.Clauses[I], P->In) && goalALO(P->Bodies[I])) {
        return true;
      }
    }
    // Exhaustive constructor coverage on any single input argument of a DU kind.
    for (size_t ArgI = 0; ArgI < P->In.size() && ArgI < D.ArgTypes.size(); ++ArgI) {
      if (!P->In[ArgI]) continue;
      TypeP Ty = expandType(D.ArgTypes[ArgI]);
      if (!Ty || Ty->K != Type::Con) continue;
      TypeDef *TD = typeDefByName(Ty->Name);
      if (!TD || TD->K != TypeDef::DU || TD->Ctors.empty()) continue;
      bool AllCovered = true;
      for (const auto &Ct : TD->Ctors) {
        bool Covered = false;
        for (size_t I = 0; I < D.Clauses.size() && I < P->Bodies.size(); ++I) {
          if (clauseMatchesCtor(*D.Clauses[I], P->In, ArgI, *Ct) && goalALO(P->Bodies[I])) {
            Covered = true;
            break;
          }
        }
        if (!Covered) {
          AllCovered = false;
          break;
        }
      }
      if (AllCovered) return true;
    }
    return false;
  }

  // Why the procedure P, inferred nondet, may have several solutions
  std::string whyProc(Proc *P) {
    PredDecl &D = *P->P;
    if (D.Dynamic) {
      return "=> may add clauses to it";
    }
    std::string Overlap;
    int Pairs = 0;
    for (size_t I = 0; I < D.Clauses.size(); ++I) {
      for (size_t J = I + 1; J < D.Clauses.size(); ++J) {
        if (!pairExclusive(P, I, J)) {
          if (Pairs++ == 0) {
            Overlap = "the clauses at lines " + std::to_string(D.Clauses[I]->Line) + " and " +
                      std::to_string(D.Clauses[J]->Line) + " can both match";
          }
        }
      }
    }
    if (Pairs) {
      bool AnyIn = std::find(P->In.begin(), P->In.end(), true) != P->In.end();
      Overlap += AnyIn ? ": no input argument has different constants or constructors in them"
                       : ": no argument is input, so nothing tells them apart";
      if (Pairs > 1) {
        Overlap += " (and " + std::to_string(Pairs - 1) + " more pair" + (Pairs > 2 ? "s" : "") + " of clauses)";
      }
      return Overlap;
    }
    for (Proc *Skip : {P, (Proc *)nullptr}) {
      for (size_t I = 0; I < D.Clauses.size(); ++I) {
        std::string W = whyGoal(P->Bodies[I], D.Clauses[I]->Line, Skip);
        if (!W.empty()) {
          return W;
        }
      }
    }
    return "";
  }

  // ---- which mode would tell the clauses apart (for --dump) ------------------

  // Do the clauses of D exclude one another when the arguments In are input?
  // If not, the first pair that does not, in *I and *J.
  bool allExclusive(const PredDecl &D, const Pattern &In, size_t *I = nullptr, size_t *J = nullptr) {
    for (size_t A = 0; A < D.Clauses.size(); ++A) {
      for (size_t B = A + 1; B < D.Clauses.size(); ++B) {
        if (!exclusive(*D.Clauses[A], *D.Clauses[B], In)) {
          if (I) {
            *I = A, *J = B;
          }
          return false;
        }
      }
    }
    return true;
  }

  static std::string argList(const std::vector<size_t> &S) {
    std::string R = S.size() == 1 ? "argument " : "arguments ";
    for (size_t I = 0; I < S.size(); ++I) {
      R += (I == 0 ? "" : I + 1 == S.size() ? " and " : ", ") + std::to_string(S[I] + 1);
    }
    return R;
  }

  // For P, nondet because its clauses overlap: the fewest input arguments
  // that tell the clauses apart ("" when the clauses do not overlap). Only the
  // clause heads are looked at: the bodies may still have several solutions.
  std::string hintProc(Proc *P) {
    PredDecl &D = *P->P;
    size_t N = D.arity();
    if (D.Dynamic || N == 0) {
      return "";
    }
    bool Overlap = false;
    for (size_t I = 0; I < D.Clauses.size() && !Overlap; ++I) {
      for (size_t J = I + 1; J < D.Clauses.size() && !Overlap; ++J) {
        Overlap = !pairExclusive(P, I, J);
      }
    }
    if (!Overlap) {
      return "";
    }
    size_t I = 0, J = 0;
    if (!allExclusive(D, Pattern(N, true), &I, &J)) {
      return "no mode tells apart the heads of the clauses at lines " + std::to_string(D.Clauses[I]->Line) +
             " and " + std::to_string(D.Clauses[J]->Line) +
             ": no argument has different constants or constructors in them";
    }
    // subsets of up to three arguments, smallest first, in order
    for (size_t K = 1; K <= std::min<size_t>(3, N); ++K) {
      std::vector<std::vector<size_t>> Found;
      std::vector<size_t> S(K);
      for (size_t X = 0; X < K; ++X) {
        S[X] = X;
      }
      while (true) {
        Pattern In(N, false);
        for (size_t X : S) {
          In[X] = true;
        }
        if (allExclusive(D, In)) {
          Found.push_back(S);
        }
        // the next subset of size K
        size_t X = K;
        while (X > 0 && S[X - 1] == N - K + X - 1) {
          --X;
        }
        if (X == 0) {
          break;
        }
        ++S[X - 1];
        for (size_t Y = X; Y < K; ++Y) {
          S[Y] = S[Y - 1] + 1;
        }
      }
      if (!Found.empty()) {
        std::string R = "the clauses are told apart when ";
        for (size_t F = 0; F < Found.size(); ++F) {
          R += (F == 0 ? "" : ", or ") + argList(Found[F]) + (K == 1 ? " is input" : " are input");
        }
        return R;
      }
    }
    return "the clauses are told apart only when more than three arguments are input";
  }

  // The calls in G of procedures, by callee
  void callSites(Proc *Caller, const GoalP &G, std::map<Proc *, std::vector<std::pair<Proc *, const Goal *>>> &Sites) {
    if (G->K == Goal::Call) {
      auto It = CallProc.find(G.get());
      if (It != CallProc.end()) {
        Sites[It->second].push_back({Caller, G.get()});
      }
    }
    for (auto &S : G->Sub) {
      callSites(Caller, S, Sites);
    }
    for (auto &B : G->Branches) {
      callSites(Caller, B.Body, Sites);
    }
  }

  // The first call of P from another procedure, described
  static std::string calledBy(Proc *P, const std::vector<std::pair<Proc *, const Goal *>> &Sites) {
    std::vector<std::pair<Proc *, const Goal *>> Other;
    for (auto &S : Sites) {
      if (S.first != P) {
        Other.push_back(S);
      }
    }
    if (Other.empty()) {
      return "";
    }
    auto &[Q, G] = Other.front();
    std::string R = "called in this mode by " + G->str() + (G->Line ? " at line " + std::to_string(G->Line) : "") +
                    ", in " + Q->P->id();
    if (Other.size() > 1) {
      R += " (and " + std::to_string(Other.size() - 1) + " more call" + (Other.size() > 2 ? "s" : "") + ")";
    }
    return R;
  }

  // CallDet of user calls, once the procedures' determinism is known
  void annotate(const GoalP &G) {
    if (G->K == Goal::Call) {
      auto It = CallProc.find(G.get());
      if (It != CallProc.end()) {
        Proc *C = It->second;
        G->CallDet = C->AMO ? Det::Semidet : Det::Nondet;
        if (!C->AMO && !Committed.count(G.get()) && goalAMO(G)) {
          // nondet in general, at most one solution with these closures:
          // commit to it, as once(G) = (G -> true ; fail) does
          auto Inner = std::make_shared<Goal>(*G);
          CallProc[Inner.get()] = C;
          Committed.insert(Inner.get());
          HOSites[Inner.get()] = HOSites[G.get()];
          G->K = Goal::ITE;
          G->Sub = {Inner, Goal::make(Goal::True, G->Line), Goal::make(Goal::Fail, G->Line)};
          G->Args.clear();
          G->Pred = nullptr;
          G->Name.clear();
          CallProc.erase(G.get());
        }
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
    // declared modes: each is a procedure, used or not, checked below
    struct Declared {
      const Module::ModeDecl *MD;
      Module *M;
      Proc *P;
    };
    std::vector<Declared> Decls;
    for (auto &M : Prog.Modules) {
      for (auto &MD : M->ModeDecls) {
        std::string Id = MD.Name + "/" + std::to_string(MD.In.size());
        PredDecl *P = nullptr;
        for (auto &Q : M->Preds) {
          if (Q->Name == MD.Name && Q->arity() == MD.In.size() && !Q->IsLambda) {
            P = Q.get();
          }
        }
        if (!P) {
          std::string Other;
          for (auto &Q : M->Preds) {
            if (Q->Name == MD.Name && !Q->IsLambda) {
              Other = Q->Name + "/" + std::to_string(Q->arity());
            }
          }
          LogErrorAt(M->File, MD.Line,
                     "mode " + Id + ": " +
                         (Other.empty() ? "no predicate " + Id + " is defined in this module"
                                        : Other + " has " + Other.substr(Other.rfind('/') + 1) +
                                              " arguments: give in or out for each"));
          continue;
        }
        if (!P->Foreign.empty()) {
          LogErrorAt(M->File, MD.Line, "mode " + Id + ": a predicate implemented in C states its modes where it is declared");
          continue;
        }
        // All 8 Det values are now checked: det, semidet, multi, nondet,
        // cc_multi, cc_nondet, failure, erroneous.
        Decls.push_back({&MD, M.get(), get(P, MD.In)});
      }
    }
    while (!Work.empty()) {
      Proc *P = Work.front();
      Work.pop_front();
      Queued.erase(P);
      analyze(P);
    }
    // Greatest fixpoints, together: AMO depends on AMOIf (at calls that meet
    // their Reqs), and on the AMO of the closures passed (often shadows)
    for (bool Changed = true; Changed;) {
      Changed = false;
      for (auto *L : {&All, &AllShadows}) {
        for (auto &P : *L) {
          if (P->AMOIf && !procAMO(P.get(), true)) {
            P->AMOIf = false;
            Changed = true;
          }
          if (P->AMO && !procAMO(P.get())) {
            P->AMO = false;
            Changed = true;
          }
        }
      }
    }
    // Least fixpoint for ALO (at least one solution), used by det/multi checks
    for (bool Changed = true; Changed;) {
      Changed = false;
      for (auto &P : All) {
        if (!P->ALO && procALO(P.get())) {
          P->ALO = true;
          Changed = true;
        }
      }
    }
    std::map<Proc *, std::vector<std::pair<Proc *, const Goal *>>> Sites;
    for (auto &P : All) {
      for (auto &B : P->Bodies) {
        callSites(P.get(), B, Sites);
      }
    }
    for (auto &P : All) {
      PredDecl &D = *P->P;
      D.Modes[P->Ix].D = P->AMO ? Det::Semidet : Det::Nondet;
      D.Modes[P->Ix].Why = P->AMO ? "" : whyProc(P.get());
      D.Modes[P->Ix].Hint = P->AMO ? "" : hintProc(P.get());
      if (!P->AMO) {
        D.Modes[P->Ix].CalledBy = calledBy(P.get(), Sites[P.get()]);
      }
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
    // Check declared modes against inferred AMO (at most one) and ALO (at least one):
    //   det     requires AMO && ALO
    //   semidet requires AMO
    //   multi   requires ALO
    //   nondet  accepts any determinism
    for (auto &D : Decls) {
      std::string Head = D.MD->Name + "/" + std::to_string(D.MD->In.size());
      if ((D.MD->D == Det::Semidet || D.MD->D == Det::Det) && !D.P->AMO) {
        ProcMode &PM = D.P->P->Modes[D.P->Ix];
        std::string Msg = Head + " is declared " + detName(D.MD->D) + ", but ";
        if (D.P->P->Dynamic) {
          LogErrorAt(D.M->File, D.MD->Line, Msg + "=> may add clauses to it, so it may have several solutions");
          continue;
        }
        Msg += "in mode (" + modeStr(D.MD->In) + ") it is nondet";
        if (!PM.Why.empty()) {
          Msg += ":\n  because " + PM.Why;
        }
        if (!PM.Hint.empty()) {
          Msg += "\n  hint: " + PM.Hint;
        }
        LogErrorAt(D.M->File, D.MD->Line, Msg);
      } else if ((D.MD->D == Det::Det || D.MD->D == Det::Multi || D.MD->D == Det::CcMulti) && !D.P->ALO) {
        std::string Msg = Head + " is declared " + detName(D.MD->D) + ", but in mode (" + modeStr(D.MD->In) +
                          ") it is not proven to always succeed (try semidet/nondet)";
        LogErrorAt(D.M->File, D.MD->Line, Msg);
      } else if ((D.MD->D == Det::Failure || D.MD->D == Det::Erroneous) && !procAlwaysFails(D.P)) {
        std::string Msg = Head + " is declared " + detName(D.MD->D) + ", but in mode (" + modeStr(D.MD->In) +
                          ") it is not proven to never succeed";
        LogErrorAt(D.M->File, D.MD->Line, Msg);
      }
    }
    return ErrorCount == 0;
  }
};

} // namespace

bool inferProgram(Program &P) { return Inferer().run(P); }
