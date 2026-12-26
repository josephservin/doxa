// Explanations: explain G P proves G and gives the proof as a term (kind proof
// of lib/proofs.edoxa).
//
// For each predicate p that an explain reaches there is a second one, p$why,
// with one more argument, the proof; p stays as it is. From
//
//   liable X :- damaged X T, not (excused X T).
//
// comes
//
//   liable$why X W :- damaged$why X T P1, not (excused X T),
//                     W = step (liable X) "tort.edoxa:12" [P1, absent (excused X T)].
//
// This happens after flattening, where goals have no function calls inside, and
// before the analysis of modes, for which p$why is a predicate like any other.
//
// A predicate with closures among its arguments, such as every P L, gets for each
// a second one in front, which also gives the list of proofs of what it calls:
//
//   every P (X :: L) :- P X, every P L.
//   every$why P2 P (X :: L) W :- P2 X Ps, every$why P2 P L W1, ...
//
// D => G assumes for each clause of p in D one of p$why too, so that the proof of
// G says where D was used.
//
// A goal is given (not looked into) if its clauses are not those of the program: a
// predicate of the library or of C, a closure out of a term, a process, and pi.
// What builtin declares, and equations and functions, are left out. A module of
// the library names the predicates that are looked into (explain p, q.). In their
// clauses only the goals of such predicates and the closures of the program are
// shown; 'because' says the rest.
//
// The goals in a proof (kind call) are structures with the name and the
// arguments of the predicate. No constructor of the program has the type call,
// so that a program can print and compare them, but not take them apart.
//
// explain_not G R, for a goal that fails, uses two more predicates. p$try has for
// each clause of p one that says why this clause does not prove the goal; p$not
// collects them. For a body g1, ..., gn there is a predicate of levels:
//
//   level Vars D 0 1 R :- why g1 fails.      level Vars D 0 0 _.
//   level Vars D 1 1 R :- g1, why g2 fails.  level Vars D 1 0 _ :- g1.   ...
//
// (as one clause with conditions). The library finds the last level that can be
// reached, and asks there. D is the depth that is left. That not G fails is
// explained by a proof of G.
#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>
#include <deque>
#include <functional>
#include <map>
#include <set>

namespace {

struct Explainer {
  Program &Prog;
  Module *Lib;                 // proofs
  PredDecl *Explain = nullptr; // the predicate that is replaced
  PredDecl *Append = nullptr, *Parts = nullptr;
  Ctor *Step = nullptr, *Fact = nullptr, *Given = nullptr, *Absent = nullptr, *Reason = nullptr,
       *Assumed = nullptr, *Known = nullptr, *Nil = nullptr, *Cons = nullptr;
  TypeDef *CallKind = nullptr;
  std::map<PredDecl *, PredDecl *> Why; // p -> p$why
  std::map<PredDecl *, PredDecl *> Of;  // and back
  std::map<PredDecl *, PredDecl *> WhyAssumed; // the same for a clause of D => G
  std::map<std::string, PredDecl *> Wrappers;  // closures that give proofs
  // The closure parameters of a clause -> the variables with those that give proofs
  using Scope = std::map<std::string, std::string>;
  Scope Params;
  bool Quiet = false;          // in a clause of the library
  PredDecl *Current = nullptr; // whose clause it is
  std::map<const Clause *, std::pair<Scope, bool>> Made;
  // explain_not
  PredDecl *ExplainNot = nullptr, *ExplainNotTo = nullptr, *CallOf = nullptr;
  PredDecl *Dive = nullptr, *Gather = nullptr, *SomeOf = nullptr, *Furthest = nullptr;
  std::map<std::string, Ctor *> Refusals; // the constructors of refusal and attempt
  std::map<PredDecl *, std::pair<PredDecl *, PredDecl *>> Nots; // p -> p$not, p$try
  std::map<PredDecl *, PredDecl *> TryAssumed;
  std::set<PredDecl *> Tries;
  std::deque<PredDecl *> NotWork;
  std::set<PredDecl *> Opened; // of the library, by its own declaration
  std::deque<PredDecl *> Work;
  std::map<std::pair<std::string, size_t>, std::unique_ptr<Ctor>> &Names;
  std::map<PredDecl *, bool> InLibrary;
  int OfMain = 0;
  int Counter = 0;

  Explainer(Program &P, Module *Lib, std::map<std::pair<std::string, size_t>, std::unique_ptr<Ctor>> &Names)
      : Prog(P), Lib(Lib), Names(Names) {}

  // ---- terms -----------------------------------------------------------------

  static TermP make(Ctor *C, std::vector<TermP> Args, int Line) {
    TermP T = Term::app(C->Name, std::move(Args), Line);
    T->R = Term::RCtor;
    T->Ct = C;
    return T;
  }

  // The goal Name(Args) as a term
  TermP named(const std::string &Name, std::vector<TermP> Args, int Line) {
    auto &C = Names[{Name, Args.size()}];
    if (!C) {
      C = std::make_unique<Ctor>();
      C->Name = Name;
      C->Owner = CallKind;
    }
    return make(C.get(), std::move(Args), Line);
  }

  TermP fresh(int Line) { return Term::var("Why__" + std::to_string(++Counter), Line); }

  static GoalP unify(const TermP &A, const TermP &B, int Line) {
    GoalP G = Goal::make(Goal::Unify, Line);
    G->A = A;
    G->B = B;
    return G;
  }

  static GoalP conj(std::vector<GoalP> Gs, int Line) {
    if (Gs.size() == 1) {
      return Gs[0];
    }
    GoalP G = Goal::make(Gs.empty() ? Goal::True : Goal::Conj, Line);
    G->Sub = std::move(Gs);
    return G;
  }

  // ---- goals as terms --------------------------------------------------------

  // The results of the functions called in a goal, as they were written:
  // p (f X) is f(X, V), p(V) after flattening
  using Subst = std::map<std::string, TermP>;

  static TermP subst(const TermP &T, const Subst &S) {
    if (T->K == Term::Var) {
      auto It = S.find(T->Name);
      return It == S.end() ? T : It->second;
    }
    if (T->Args.empty() || S.empty()) {
      return T;
    }
    auto N = std::make_shared<Term>(*T);
    for (auto &A : N->Args) {
      A = subst(A, S);
    }
    return N;
  }

  std::vector<TermP> subst(const std::vector<TermP> &Ts, const Subst &S) {
    std::vector<TermP> Out;
    for (auto &T : Ts) {
      Out.push_back(subst(T, S));
    }
    return Out;
  }

  static bool isFunction(const GoalP &G) {
    return (G->K == Goal::Call && G->Pred && G->Pred->IsFunc) || (G->K == Goal::HOCall && G->Name == "$apply");
  }

  // Null if there is nothing to show
  TermP reflect(const GoalP &G, Subst &S) {
    int L = G->Line;
    switch (G->K) {
    case Goal::True:
    case Goal::NewVars:
      return nullptr;
    case Goal::Fail:
      return named("fail", {}, L);
    case Goal::Unify:
      return named("=", {subst(G->A, S), subst(G->B, S)}, L);
    case Goal::Call:
    case Goal::HOCall: {
      std::vector<TermP> As = subst(G->Args, S);
      if (isFunction(G)) {
        TermP V = As.back();
        As.pop_back();
        TermP F = named(G->K == Goal::Call ? G->Pred->Name : "call", As, L);
        if (V->K == Term::Var && V->Name.compare(0, 3, "V__") == 0) {
          S[V->Name] = F;
          return nullptr;
        }
        return named("=", {V, F}, L);
      }
      auto It = Of.find(G->Pred);
      if (G->K == Goal::Call && It != Of.end()) { // explain G P
        TermP P = As.back();
        As.pop_back();
        As.erase(As.begin(), As.begin() + (std::ptrdiff_t)closureArgs(It->second).size());
        return named("explain", {named(It->second->Name, As, L), P}, L);
      }
      return named(G->K == Goal::Call ? G->Pred->Name : "call", As, L);
    }
    case Goal::Conj:
    case Goal::Disj:
    case Goal::ParConj: {
      std::vector<TermP> Ts;
      for (auto &X : G->Sub) {
        if (TermP T = reflect(X, S)) {
          Ts.push_back(T);
        } else if (G->K != Goal::Conj) {
          Ts.push_back(named("true", {}, L));
        }
      }
      return chain(G->K == Goal::Conj ? "," : G->K == Goal::Disj ? ";" : "|", Ts, L);
    }
    case Goal::ITE: {
      TermP C = orTrue(reflect(G->Sub[0], S), L);
      if (G->Sub[1]->K == Goal::True && G->Sub[2]->K == Goal::Fail) {
        return named("once", {C}, L);
      }
      TermP T = named("->", {C, orTrue(reflect(G->Sub[1], S), L)}, L);
      return G->Sub[2]->K == Goal::Fail ? T : named(";", {T, orTrue(reflect(G->Sub[2], S), L)}, L);
    }
    case Goal::Not:
      return named("not", {orTrue(reflect(G->Sub[0], S), L)}, L);
    case Goal::Some:
      return reflect(G->Sub[0], S);
    case Goal::Select: {
      std::vector<TermP> Ts;
      for (auto &B : G->Branches) {
        std::vector<TermP> Bs{guard(B, S, L)};
        if (TermP T = reflect(B.Body, S)) {
          Bs.push_back(T);
        }
        Ts.push_back(chain(",", Bs, L));
      }
      return chain("+", Ts, L);
    }
    case Goal::Pi: // its constant means nothing outside
      return named("pi ...", {}, L);
    case Goal::Assume:
      return named("=>", {named("...", {}, L), orTrue(reflect(G->Sub[0], S), L)}, L);
    }
    return nullptr;
  }

  TermP reflect(const GoalP &G) {
    Subst S;
    return reflect(G, S);
  }

  TermP orTrue(const TermP &T, int Line) { return T ? T : named("true", {}, Line); }

  TermP chain(const char *Op, const std::vector<TermP> &Ts, int Line) {
    TermP T;
    for (size_t I = Ts.size(); I--;) {
      T = T ? named(Op, {Ts[I], T}, Line) : Ts[I];
    }
    return T;
  }

  TermP guard(const SelectBranch &B, const Subst &S, int L) {
    switch (B.K) {
    case SelectBranch::Recv:
      return named("?", {subst(B.Chan, S), subst(B.Msg, S)}, L);
    case SelectBranch::Send:
      return named("!", {subst(B.Chan, S), subst(B.Msg, S)}, L);
    case SelectBranch::After:
      return named("after", {subst(B.Msg, S)}, L);
    case SelectBranch::Tau:
      break;
    }
    return named("tau", {}, L);
  }

  // ---- which goals -----------------------------------------------------------

  // Does an explanation look into the clauses of P?
  bool open(PredDecl *P) {
    return P->Foreign.empty() && !P->IsFunc && !P->IsLambda && !Of.count(P) && (!InLibrary[P] || Opened.count(P));
  }

  // Goals that say nothing: equations, functions, comparisons, output. Those of
  // builtin that take a goal (solutions, spawn) do say something
  static bool silent(const GoalP &G) {
    if (isFunction(G)) {
      return true;
    }
    if (G->Pred && G->Pred->Name.size() > 4 && G->Pred->Name.compare(G->Pred->Name.size() - 4, 4, "$not") == 0) {
      return true; // explain_not
    }
    if (G->K != Goal::Call) {
      return G->K == Goal::Unify || G->K == Goal::True || G->K == Goal::Fail || G->K == Goal::NewVars;
    }
    return G->Pred->Module == "builtin" && std::none_of(G->Pred->ArgTypes.begin(), G->Pred->ArgTypes.end(),
                                                        [](const TypeP &T) { return T->K == Type::Pred; });
  }

  // Is there anything to say of G?
  static bool telling(const GoalP &G) {
    for (auto &S : G->Sub) {
      if (telling(S)) {
        return true;
      }
    }
    return G->Sub.empty() && !silent(G);
  }

  // A part of the list of proofs: a proof, or (Many) a variable for some
  struct Item {
    TermP T;
    bool Many = false;
  };

  // ---- closures --------------------------------------------------------------

  static TypeP proofType() { return Type::con("proofs.proof"); }
  static TypeP proofsType() { return Type::con(typeDefByName("list")->qualified(), {proofType()}); }

  // Those of the first N arguments of P that are predicates
  static std::vector<size_t> closureArgs(const PredDecl *P, size_t N = SIZE_MAX) {
    std::vector<size_t> Is;
    for (size_t I = 0; I < P->ArgTypes.size() && I < N; ++I) {
      if (P->ArgTypes[I]->K == Type::Pred) {
        Is.push_back(I);
      }
    }
    return Is;
  }

  static TypeP proving(const TypeP &T) {
    std::vector<TypeP> As = T->Args;
    As.push_back(proofsType());
    return Type::pred(As);
  }

  PredDecl *newPred(const PredDecl *From, const std::string &Name, std::vector<TypeP> Types) {
    auto Q = std::make_unique<PredDecl>();
    Q->Name = Name;
    Q->Module = From->Module;
    Q->ArgTypes = std::move(Types);
    Q->File = From->File;
    Q->Line = From->Line;
    PredDecl *R = Q.get();
    Prog.find(From->Module)->Preds.push_back(std::move(Q));
    return R;
  }

  static TermP closure(PredDecl *P, std::vector<TermP> Args, int Line) {
    TermP T = Term::app(P->Name, std::move(Args), Line);
    T->R = Term::RClosure;
    T->Fn = P;
    T->ProcIx = 0;
    return T;
  }

  // p$why. For an abstraction the last argument is the list of the proofs of its
  // body, for a predicate its own proof
  PredDecl *whyOf(PredDecl *P) {
    auto It = Why.find(P);
    if (It != Why.end()) {
      return It->second;
    }
    std::vector<TypeP> Ts;
    for (size_t I : closureArgs(P)) {
      Ts.push_back(proving(P->ArgTypes[I]));
    }
    Ts.insert(Ts.end(), P->ArgTypes.begin(), P->ArgTypes.end());
    Ts.push_back(P->IsLambda ? proofsType() : proofType());
    PredDecl *W = newPred(P, P->Name + "$why", std::move(Ts));
    W->IsLambda = P->IsLambda;
    W->Dynamic = P->Dynamic;
    Why[P] = W;
    Of[W] = P;
    Work.push_back(P);
    return W;
  }

  // The closures among Args, which P takes as its first arguments, as closures
  // that give proofs
  std::vector<TermP> provingArgs(const PredDecl *P, const std::vector<TermP> &Args) {
    std::vector<TermP> Out;
    for (size_t I : closureArgs(P, Args.size())) {
      Out.push_back(provingClosure(Args[I], P->ArgTypes[I]->Args.size()));
    }
    return Out;
  }

  // The closure T, which takes N arguments, with one more: the proofs
  TermP provingClosure(const TermP &T, size_t N) {
    if (T->K == Term::Var) {
      auto It = Params.find(T->Name);
      if (It != Params.end()) {
        return Term::var(It->second, T->Line);
      }
    }
    PredDecl *Fn = T->K == Term::Functor && T->R == Term::RClosure ? T->Fn : nullptr;
    std::vector<TermP> Args = Fn ? provingArgs(Fn, T->Args) : std::vector<TermP>{};
    if (Fn) {
      Args.insert(Args.end(), T->Args.begin(), T->Args.end());
    } else {
      Args.push_back(T);
    }
    return closure(Fn && Fn->IsLambda ? whyOf(Fn) : wrapper(Fn, Fn ? T->Args.size() : N), Args, T->Line);
  }

  // A predicate that calls Fn, whose first K arguments a closure holds, and gives
  // the list of its proofs; or one that calls a closure with K arguments
  PredDecl *wrapper(PredDecl *Fn, size_t K) {
    std::string Id = (Fn ? Fn->id() : "") + "$proofs" + std::to_string(K) + (Quiet ? "q" : "");
    auto It = Wrappers.find(Id);
    if (It != Wrappers.end()) {
      return It->second;
    }
    const PredDecl *From = Fn ? Fn : Explain;
    size_t N = Fn ? Fn->arity() : K + 1;
    std::vector<TypeP> Ts;
    std::vector<size_t> Cs = Fn ? closureArgs(Fn, K) : std::vector<size_t>{};
    for (size_t I : Cs) {
      Ts.push_back(proving(Fn->ArgTypes[I]));
    }
    for (size_t I = 0; I < N; ++I) {
      Ts.push_back(Fn ? Fn->ArgTypes[I] : Type::var(0));
    }
    Ts.push_back(proofsType());
    // other modules may have closures of Fn too: the name tells the wrappers apart
    PredDecl *W = newPred(From, (Fn ? Fn->Name : "call") + Id.substr(Fn ? Fn->id().size() : 0), Ts);
    Wrappers[Id] = W;

    auto C = std::make_unique<Clause>();
    C->File = From->File;
    C->Line = From->Line;
    GoalP G = Goal::make(Fn ? Goal::Call : Goal::HOCall, C->Line);
    G->Name = Fn ? Fn->Name : "call";
    G->Pred = Fn;
    for (size_t I = 0; I < N; ++I) {
      G->Args.push_back(Term::var("A__" + std::to_string(I), C->Line));
    }
    Scope Outer = std::move(Params);
    Params.clear();
    C->Head = enter(G->Args, Cs);
    C->Head.insert(C->Head.end(), G->Args.begin(), G->Args.end());
    finish(*C, [&](std::vector<Item> &Items) { return goal(G, Items); }, nullptr);
    Params = std::move(Outer);
    W->Clauses.push_back(std::move(C));
    return W;
  }

  // New variables for the closures Is of a head, which go in front of it
  std::vector<TermP> enter(const std::vector<TermP> &Head, const std::vector<size_t> &Is) {
    std::vector<TermP> Out;
    for (size_t I : Is) {
      TermP V = fresh(Head[I]->Line);
      if (Head[I]->K == Term::Var) {
        Params[Head[I]->Name] = V->Name;
      }
      Out.push_back(V);
    }
    return Out;
  }

  // The body of C, which ends with its last argument = what Whole makes of the
  // list of proofs (or that list)
  void finish(Clause &C, const std::function<GoalP(std::vector<Item> &)> &Body,
              const std::function<void(const TermP &, const TermP &, std::vector<GoalP> &)> &Whole) {
    std::vector<Item> Items;
    std::vector<GoalP> Gs{Body(Items)};
    TermP Ps = list(Items, Gs, C.Line);
    TermP V = Term::var("Why__", C.Line);
    if (Whole) {
      Whole(V, Ps, Gs);
    } else {
      Gs.push_back(unify(V, Ps, C.Line));
    }
    C.Head.push_back(V);
    C.Body = conj(std::move(Gs), C.Line);
    Made[&C] = {Params, Quiet};
  }

  // ---- D => G ----------------------------------------------------------------

  // For the clause A of p, assumed in a clause whose scope is Params, that of p$why
  AssumedClause whyAssumed(const AssumedClause &A) {
    PredDecl *L = A.Closure->Fn;
    std::vector<TermP> Held = provingArgs(L, A.Closure->Args);
    Held.insert(Held.end(), A.Closure->Args.begin(), A.Closure->Args.end());
    PredDecl *&W = WhyAssumed[L];
    size_t K = A.Closure->Args.size();
    std::vector<size_t> Of = closureArgs(A.Pred);
    if (!W) {
      const Clause &From = *L->Clauses[0];
      std::vector<TermP> Own(From.Head.begin() + (std::ptrdiff_t)K, From.Head.end());
      std::vector<TypeP> Ts;
      auto C = std::make_unique<Clause>();
      C->File = From.File;
      C->Line = From.Line;
      C->VarTypes = From.VarTypes;
      Scope Outer = std::move(Params);
      bool OuterQuiet = Quiet;
      Params.clear();
      Quiet = InLibrary[L];
      C->Head = enter(From.Head, closureArgs(L));
      C->Head.insert(C->Head.end(), From.Head.begin(), From.Head.begin() + (std::ptrdiff_t)K);
      std::vector<TermP> Mine = enter(Own, Of);
      for (size_t I = 0; I < Of.size(); ++I) { // p P ... :- ... P X ...
        const TermP &H = A.Head->Args[Of[I]];
        if (H->K == Term::Var) {
          Params[H->Name] = Mine[I]->Name;
        }
      }
      C->Head.insert(C->Head.end(), Mine.begin(), Mine.end());
      C->Head.insert(C->Head.end(), Own.begin(), Own.end());
      TermP Head = named(A.Pred->Name, Own, C->Line);
      TermP Place = place(*C);
      finish(*C, [&](std::vector<Item> &Items) { return goal(From.Body, Items); },
             [&](const TermP &V, const TermP &Ps, std::vector<GoalP> &Gs) {
               Gs.push_back(unify(V, make(Assumed, {Head, Place, Ps}, C->Line), C->Line));
             });
      Params = std::move(Outer);
      Quiet = OuterQuiet;
      for (size_t I = 0; I < C->Head.size(); ++I) {
        Ts.push_back(Type::var(0));
      }
      W = newPred(L, L->Name + "$assumed", Ts);
      W->IsLambda = true;
      W->Clauses.push_back(std::move(C));
    }
    AssumedClause B = A;
    B.Pred = Why[A.Pred];
    B.Closure = closure(W, Held, A.Closure->Line);
    B.Keys.assign(Of.size(), nullptr);
    B.Keys.insert(B.Keys.end(), A.Keys.begin(), A.Keys.end());
    B.Keys.push_back(nullptr);
    return B;
  }

  void assumptions(const GoalP &G) {
    if (G->K == Goal::Assume) {
      std::vector<AssumedClause> All;
      for (auto &A : G->Assumed) {
        if (Of.count(A.Pred) || Tries.count(A.Pred)) {
          continue; // made here before
        }
        All.push_back(A);
        if (Why.count(A.Pred)) {
          All.push_back(whyAssumed(A));
        }
        if (Nots.count(A.Pred)) {
          tryAssumed(A, All);
        }
      }
      G->Assumed = std::move(All);
    }
    for (auto &S : G->Sub) {
      assumptions(S);
    }
    for (auto &B : G->Branches) {
      assumptions(B.Body);
    }
  }

  // Wherever a clause of p is assumed and there is a p$why. The clauses made for
  // them may call for more
  void allAssumptions() {
    for (auto &M : Prog.Modules) {
      for (size_t I = 0; I < M->Preds.size(); ++I) {
        PredDecl *P = M->Preds[I].get();
        for (size_t J = 0; J < P->Clauses.size(); ++J) {
          Clause *C = P->Clauses[J].get();
          auto It = Made.find(C);
          Params = It == Made.end() ? Scope{} : It->second.first;
          Quiet = It != Made.end() && It->second.second;
          assumptions(C->Body);
        }
      }
    }
    Params.clear();
    Quiet = false;
  }

  // ---- goals with their proofs -----------------------------------------------

  // The list Items as a term. Appending what a condition gives to what follows
  // needs goals, which go to Gs
  TermP list(const std::vector<Item> &Items, std::vector<GoalP> &Gs, int Line) {
    TermP T;
    for (size_t I = Items.size(); I--;) {
      if (!Items[I].Many) {
        T = make(Cons, {Items[I].T, T ? T : make(Nil, {}, Line)}, Line);
      } else if (!T) {
        T = Items[I].T;
      } else {
        TermP V = fresh(Line);
        GoalP A = Goal::make(Goal::Call, Line);
        A->Name = Append->Name;
        A->Pred = Append;
        A->Args = {Items[I].T, T, V};
        Gs.push_back(A);
        T = V;
      }
    }
    return T ? T : make(Nil, {}, Line);
  }

  // One of several branches: it ends with V = its proofs
  GoalP branch(GoalP G, const std::vector<Item> &Items, const TermP &V, int Line) {
    std::vector<GoalP> Gs{std::move(G)};
    TermP L = list(Items, Gs, Line);
    Gs.push_back(unify(V, L, Line));
    return conj(std::move(Gs), Line);
  }

  void given(const GoalP &G, std::vector<Item> &Out) {
    if (Quiet) {
      return;
    }
    Out.push_back({make(Given, {orTrue(reflect(G), G->Line)}, G->Line)});
  }

  // G, changed so that it gives its proofs, which are added to Out
  GoalP goal(const GoalP &G, std::vector<Item> &Out) {
    if (!telling(G)) {
      return G;
    }
    int L = G->Line;
    switch (G->K) {
    case Goal::Call: {
      if (!open(G->Pred)) {
        given(G, Out);
        return G;
      }
      TermP P = fresh(L);
      GoalP C = whyCall(G, P);
      if (Quiet && G->Pred == Current && !closureArgs(Current).empty()) {
        // map P (X :: L): the proofs of P for all elements, not a step in a step
        TermP Ps = fresh(L);
        GoalP Q = Goal::make(Goal::Call, L);
        Q->Name = Parts->Name;
        Q->Pred = Parts;
        Q->Args = {P, Ps};
        Out.push_back({Ps, true});
        return conj({C, Q}, L);
      }
      Out.push_back({P});
      return C;
    }
    case Goal::HOCall: {
      const TermP &F = G->Args[0];
      if (F->K == Term::Var ? !Params.count(F->Name) : F->R != Term::RClosure) {
        given(G, Out);
        return G;
      }
      auto N = std::make_shared<Goal>(*G);
      N->Args[0] = provingClosure(F, G->Args.size() - 1);
      N->Args.push_back(fresh(L));
      Out.push_back({N->Args.back(), true});
      return N;
    }
    case Goal::Conj: {
      auto N = Goal::make(Goal::Conj, L);
      for (auto &X : G->Sub) {
        N->Sub.push_back(goal(X, Out));
      }
      return N;
    }
    case Goal::Assume: // the clauses for p$why come later: allAssumptions
    case Goal::Some: {
      auto N = std::make_shared<Goal>(*G);
      N->Sub[0] = goal(G->Sub[0], Out);
      return N;
    }
    case Goal::Not: {
      if (Quiet) {
        return G;
      }
      TermP T = orTrue(reflect(G->Sub[0]), L);
      Out.push_back({make(Absent, {T}, L)});
      return G;
    }
    case Goal::Disj: {
      auto N = Goal::make(Goal::Disj, L);
      TermP V = fresh(L);
      for (auto &X : G->Sub) {
        std::vector<Item> Items;
        GoalP B = goal(X, Items);
        N->Sub.push_back(X->K == Goal::Fail ? X : branch(B, Items, V, L));
      }
      Out.push_back({V, true});
      return N;
    }
    case Goal::ITE: {
      auto N = Goal::make(Goal::ITE, L);
      std::vector<Item> Then, Else;
      if (G->Sub[1]->K == Goal::True && G->Sub[2]->K == Goal::Fail) { // once
        N->Sub = {goal(G->Sub[0], Out), G->Sub[1], G->Sub[2]};
        return N;
      }
      TermP V = fresh(L);
      GoalP C = goal(G->Sub[0], Then);
      GoalP T = goal(G->Sub[1], Then);
      if (!Quiet && telling(G->Sub[0])) { // else holds because the condition does not
        Else.push_back({make(Absent, {orTrue(reflect(G->Sub[0]), L)}, L)});
      }
      GoalP E = goal(G->Sub[2], Else);
      N->Sub = {C, branch(T, Then, V, L), G->Sub[2]->K == Goal::Fail ? E : branch(E, Else, V, L)};
      Out.push_back({V, true});
      return N;
    }
    case Goal::Select: {
      auto N = std::make_shared<Goal>(*G);
      TermP V = fresh(L);
      for (auto &B : N->Branches) {
        std::vector<Item> Items;
        if (!Quiet) {
          Items.push_back({make(Given, {guard(B, {}, L)}, L)});
        }
        GoalP X = goal(B.Body, Items);
        B.Body = branch(X, Items, V, L);
      }
      Out.push_back({V, true});
      return N;
    }
    default:
      given(G, Out);
      return G;
    }
  }

  GoalP whyCall(const GoalP &G, const TermP &Proof) {
    auto N = std::make_shared<Goal>(*G);
    N->Pred = whyOf(G->Pred);
    N->Name = N->Pred->Name;
    N->Args = provingArgs(G->Pred, G->Args);
    N->Args.insert(N->Args.end(), G->Args.begin(), G->Args.end());
    N->Args.push_back(Proof);
    return N;
  }

  static std::string baseName(const std::string &File) {
    size_t S = File.rfind('/');
    return S == std::string::npos ? File : File.substr(S + 1);
  }

  static TermP place(const Clause &C) {
    return Term::string(baseName(C.File) + ":" + std::to_string(C.Line), C.Line);
  }

  // V = Proof, or V = reason Pieces Proof for a clause with 'because'
  void prove(const TermP &V, const TermP &Proof, const Clause &C, std::vector<GoalP> &Gs) {
    int L = C.Line;
    if (C.Reason.empty()) {
      Gs.push_back(unify(V, Proof, L));
      return;
    }
    TermP Pieces = make(Nil, {}, L);
    for (size_t I = C.Reason.size(); I--;) {
      Pieces = make(Cons, {C.Reason[I], Pieces}, L);
    }
    GoalP Said = unify(V, make(Reason, {Pieces, Proof}, L), L);
    if (C.ReasonGoals.empty()) {
      Gs.push_back(Said);
      return;
    }
    // A function in the reason that fails must not lose the solution
    GoalP G = Goal::make(Goal::ITE, L);
    G->Sub = {conj(C.ReasonGoals, L), Said, unify(V, Proof, L)};
    Gs.push_back(G);
  }

  void clauses(PredDecl *P) {
    PredDecl *W = Why[P];
    Current = P;
    Quiet = InLibrary[P];
    for (auto &C : P->Clauses) {
      auto N = std::make_unique<Clause>();
      N->File = C->File;
      N->Line = C->Line;
      N->VarTypes = C->VarTypes;
      Params.clear();
      N->Head = enter(C->Head, closureArgs(P));
      N->Head.insert(N->Head.end(), C->Head.begin(), C->Head.end());
      auto Body = [&](std::vector<Item> &Items) { return goal(C->Body, Items); };
      if (P->IsLambda) {
        finish(*N, Body, nullptr);
      } else {
        finish(*N, Body, [&](const TermP &V, const TermP &Ps, std::vector<GoalP> &Gs) {
          TermP Head = named(P->Name, C->Head, C->Line);
          if (C->Body->K == Goal::True) {
            Gs.clear();
            prove(V, make(Fact, {Head, place(*C)}, C->Line), *C, Gs);
          } else {
            prove(V, make(Step, {Head, place(*C), Ps}, C->Line), *C, Gs);
          }
        });
      }
      W->Clauses.push_back(std::move(N));
    }
    Params.clear();
    Quiet = false;
    Current = nullptr;
  }

  // ---- why a goal fails ------------------------------------------------------

  static GoalP call(PredDecl *P, std::vector<TermP> Args, int Line) {
    GoalP G = Goal::make(Goal::Call, Line);
    G->Name = P->Name;
    G->Pred = P;
    G->Args = std::move(Args);
    return G;
  }

  static GoalP ite(GoalP C, GoalP T, GoalP E, int Line) {
    GoalP G = Goal::make(Goal::ITE, Line);
    G->Sub = {std::move(C), std::move(T), std::move(E)};
    return G;
  }

  TermP refusal(const char *Name, std::vector<TermP> Args, int Line) {
    return make(Refusals.at(Name), std::move(Args), Line);
  }

  static TermP depth(int Line) { return Term::var("Depth__", Line); }

  static void goalVars(const GoalP &G, std::vector<std::string> &Out) {
    auto Add = [&](const TermP &T) {
      if (T) {
        termVars(T, Out);
      }
    };
    Add(G->A);
    Add(G->B);
    std::for_each(G->Args.begin(), G->Args.end(), Add);
    for (auto &S : G->Sub) {
      goalVars(S, Out);
    }
    for (auto &B : G->Branches) {
      Add(B.Chan);
      Add(B.Msg);
      goalVars(B.Body, Out);
    }
    for (auto &A : G->Assumed) {
      Add(A.Closure);
      std::for_each(A.Keys.begin(), A.Keys.end(), Add);
    }
  }

  static std::vector<TermP> asTerms(const std::vector<std::string> &Vs, int Line) {
    std::set<std::string> Seen;
    std::vector<TermP> Out;
    for (auto &V : Vs) {
      if (V != "Depth__" && Seen.insert(V).second) {
        Out.push_back(Term::var(V, Line));
      }
    }
    return Out;
  }

  // The goals of a body, in order
  static void sequence(const GoalP &G, std::vector<GoalP> &Out) {
    if (G->K == Goal::Conj || G->K == Goal::Some) {
      for (auto &S : G->Sub) {
        sequence(S, Out);
      }
    } else if (G->K != Goal::True) {
      Out.push_back(G);
    }
  }

  // A predicate of one clause, called through a closure
  PredDecl *helper(const PredDecl *From, const std::string &Name, std::vector<TermP> Head, GoalP Body, const Clause &C) {
    PredDecl *P = newPred(From, Name + std::to_string(++Counter), std::vector<TypeP>(Head.size(), Type::var(0)));
    P->IsLambda = true;
    auto N = std::make_unique<Clause>();
    N->File = C.File;
    N->Line = C.Line;
    N->VarTypes = C.VarTypes;
    N->Head = std::move(Head);
    N->Body = std::move(Body);
    Made[N.get()] = {{}, Quiet};
    P->Clauses.push_back(std::move(N));
    return P;
  }

  // R = why G, which has no solution, fails. One solution for each way in which the
  // goals before the one that fails can be proved
  GoalP stage(const GoalP &G, const TermP &R, Subst S, const PredDecl *P, const Clause &C) {
    std::vector<GoalP> Gs;
    sequence(G, Gs);
    int L = G->Line;
    if (Gs.empty()) {
      return Goal::make(Goal::Fail, L);
    }
    if (Gs.size() == 1) {
      return why(Gs[0], R, S, P, C);
    }
    TermP K = Term::var("Level__", L), Ask = Term::var("Ask__", L), Rl = Term::var("Why__", L);
    std::vector<GoalP> Whys;
    for (auto &X : Gs) {
      Whys.push_back(why(X, Rl, S, P, C)); // learns the functions for the goals after it
    }
    GoalP Body = conj({unify(K, Term::integer((int64_t)Gs.size(), L), L), unify(Ask, Term::integer(0, L), L)}, L);
    for (size_t I = Gs.size(); I--;) {
      GoalP Here = ite(unify(Ask, Term::integer(1, L), L), Whys[I], Goal::make(Goal::True, L), L);
      Body = ite(unify(K, Term::integer((int64_t)I, L), L), Here, conj({Gs[I], Body}, L), L);
    }
    std::vector<std::string> Vs;
    for (auto &X : Gs) {
      goalVars(X, Vs);
    }
    for (auto &X : S) {
      termVars(X.second, Vs);
    }
    std::vector<TermP> Held = asTerms(Vs, L);
    Held.push_back(depth(L));
    std::vector<TermP> Head = Held;
    Head.insert(Head.end(), {K, Ask, Rl});
    TermP Levels = closure(helper(P, P->Name + "$level", Head, Body, C), Held, L);
    TermP Last = fresh(L);
    GoalP Tell = Goal::make(Goal::HOCall, L);
    Tell->Name = "call";
    Tell->Args = {Levels, Last, Term::integer(1, L), R};
    return conj({call(Furthest, {Levels, Last}, L), Tell}, L);
  }

  // The same for one goal
  GoalP why(const GoalP &G, const TermP &R, Subst &S, const PredDecl *P, const Clause &C) {
    int L = G->Line;
    // The library's own helpers are not mentioned, but comparisons are
    auto Fails = [&](const TermP &T) {
      bool Compares = G->K == Goal::Call && G->Pred->Module == "builtin" && silent(G);
      return unify(R, Quiet && !Compares ? refusal("untold", {}, L) : refusal("fails", {orTrue(T, L)}, L), L);
    };
    switch (G->K) {
    case Goal::True:
    case Goal::NewVars:
      return Goal::make(Goal::Fail, L);
    case Goal::Conj:
    case Goal::Some:
      return stage(G, R, S, P, C);
    case Goal::Call:
      if (open(G->Pred)) {
        std::vector<TermP> As = G->Args;
        As.insert(As.end(), {depth(L), R});
        return call(notOf(G->Pred).first, As, L);
      }
      break;
    case Goal::Not: {
      if (!telling(G->Sub[0])) {
        break;
      }
      std::vector<Item> Items;
      std::vector<GoalP> Gs{goal(G->Sub[0], Items)};
      if (Items.empty()) {
        break;
      }
      TermP Ps = list(Items, Gs, L);
      GoalP Once = ite(conj(Gs, L), Goal::make(Goal::True, L), Goal::make(Goal::Fail, L), L);
      Subst T = S;
      return conj({Once, unify(R, Quiet ? refusal("contrary", {Ps}, L)
                                        : refusal("refuted", {orTrue(reflect(G->Sub[0], T), L), Ps}, L), L)}, L);
    }
    case Goal::Disj: {
      auto N = Goal::make(Goal::Disj, L);
      for (auto &X : G->Sub) {
        N->Sub.push_back(stage(X, R, S, P, C));
      }
      return N;
    }
    case Goal::ITE: {
      GoalP Else = stage(G->Sub[2]->K == Goal::Fail ? G->Sub[0] : G->Sub[2], R, S, P, C);
      return ite(G->Sub[0], stage(G->Sub[1], R, S, P, C), Else, L);
    }
    case Goal::Assume: {
      auto N = std::make_shared<Goal>(*G);
      N->Sub[0] = stage(G->Sub[0], R, S, P, C);
      return N;
    }
    default:
      break;
    }
    TermP T = reflect(G, S);
    if (!T && isFunction(G)) { // V = f X, where f X has no value
      T = S[G->Args.back()->Name];
    }
    return Fails(T);
  }

  std::pair<PredDecl *, PredDecl *> notOf(PredDecl *P) {
    auto It = Nots.find(P);
    if (It != Nots.end()) {
      return It->second;
    }
    std::vector<TypeP> Ts = P->ArgTypes;
    Ts.push_back(intType());
    Ts.push_back(Type::con("proofs.refusal"));
    PredDecl *N = newPred(P, P->Name + "$not", Ts);
    Ts.back() = Type::con("proofs.attempt");
    PredDecl *T = newPred(P, P->Name + "$try", Ts);
    T->Dynamic = P->Dynamic;
    Tries.insert(T);
    Nots[P] = {N, T};
    NotWork.push_back(P);

    int L = P->Line;
    std::vector<TermP> As;
    for (size_t I = 0; I < P->arity(); ++I) {
      As.push_back(Term::var("A__" + std::to_string(I), L));
    }
    TermP Goal = named(P->Name, As, L), R = Term::var("Why__", L), Less = fresh(L), All = fresh(L);
    auto C = std::make_unique<Clause>();
    C->File = P->File;
    C->Line = L;
    C->Head = As;
    C->Head.insert(C->Head.end(), {depth(L), R});
    std::vector<TermP> Held = As;
    Held.push_back(Less);
    C->Body = ite(call(Dive, {depth(L), Less}, L),
                  conj({call(Gather, {closure(T, Held, L), All}, L), unify(R, refusal("unproved", {Goal, All}, L), L)}, L),
                  unify(R, refusal("deeper", {Goal}, L), L), L);
    N->Clauses.push_back(std::move(C));
    return Nots[P];
  }

  // A = why the body of C, a clause of P, cannot be proved
  GoalP attempt(const GoalP &Body, const TermP &A, const PredDecl *P, const Clause &C) {
    int L = C.Line;
    TermP R = fresh(L), Pieces = make(Nil, {}, L);
    if (C.ReasonGoals.empty()) { // functions may need what the body would bind
      for (size_t I = C.Reason.size(); I--;) {
        Pieces = make(Cons, {C.Reason[I], Pieces}, L);
      }
    }
    std::vector<std::string> Vs;
    goalVars(Body, Vs);
    termVars(Pieces, Vs);
    TermP Mine = Term::var("Try__", L);
    GoalP Tell = conj({stage(Body, R, {}, P, C), unify(Mine, refusal("attempt", {place(C), Pieces, R}, L), L)}, L);
    std::vector<TermP> Held = asTerms(Vs, L);
    Held.push_back(depth(L));
    std::vector<TermP> Head = Held;
    Head.push_back(Mine);
    return call(SomeOf, {closure(helper(P, P->Name + "$attempt", Head, Tell, C), Held, L), A}, L);
  }

  void tries(PredDecl *P) {
    PredDecl *T = Nots[P].second;
    Quiet = InLibrary[P];
    Params.clear();
    for (auto &C : P->Clauses) {
      if (C->Body->K == Goal::True) {
        continue; // it matches only goals that do not fail
      }
      auto N = std::make_unique<Clause>();
      N->File = C->File;
      N->Line = C->Line;
      N->VarTypes = C->VarTypes;
      N->Head = C->Head;
      TermP A = Term::var("Try__", C->Line);
      N->Head.insert(N->Head.end(), {depth(C->Line), A});
      N->Body = attempt(C->Body, A, P, *C);
      T->Clauses.push_back(std::move(N));
    }
    Quiet = false;
  }

  // For the clause A of p, assumed by =>, one of p$try
  void tryAssumed(const AssumedClause &A, std::vector<AssumedClause> &Out) {
    PredDecl *L = A.Closure->Fn;
    const Clause &From = *L->Clauses[0];
    // the body is V1 = h1, ..., Vn = hn, B (check/flatten.cpp)
    if (From.Body->K != Goal::Conj || From.Body->Sub.size() != A.Pred->arity() + 1 ||
        From.Body->Sub.back()->K == Goal::True) {
      return;
    }
    PredDecl *&T = TryAssumed[L];
    if (!T) {
      Scope Outer = std::move(Params);
      bool OuterQuiet = Quiet;
      Params.clear();
      Quiet = InLibrary[L];
      auto C = std::make_unique<Clause>();
      C->File = From.File;
      C->Line = From.Line;
      C->VarTypes = From.VarTypes;
      C->Head = From.Head;
      TermP Mine = Term::var("Try__", C->Line);
      C->Head.insert(C->Head.end(), {depth(C->Line), Mine});
      std::vector<GoalP> Gs(From.Body->Sub.begin(), From.Body->Sub.end() - 1);
      Gs.push_back(attempt(From.Body->Sub.back(), Mine, L, From));
      C->Body = conj(Gs, C->Line);
      Params = std::move(Outer);
      Quiet = OuterQuiet;
      T = newPred(L, L->Name + "$try", std::vector<TypeP>(C->Head.size(), Type::var(0)));
      T->IsLambda = true;
      T->Clauses.push_back(std::move(C));
    }
    AssumedClause B = A;
    B.Pred = Nots[A.Pred].second;
    B.Closure = closure(T, A.Closure->Args, A.Closure->Line);
    B.Keys.insert(B.Keys.end(), {nullptr, nullptr});
    Out.push_back(B);
  }

  // ---- explain G P -----------------------------------------------------------

  bool isForm(const PredDecl *P) const { return P && (P == Explain || P == ExplainNot || P == ExplainNotTo || P == CallOf); }

  void error(const PredDecl *P, const std::string &File, int Line) {
    LogErrorAt(File, Line, std::string(P == Explain ? "explain G P" : P == ExplainNot ? "explain_not G R" : P == CallOf ? "call_of G C" : "explain_not_to N G R") +
                               ": G must be a call of a predicate, as in explain (liable X) P");
  }

  GoalP replace(const GoalP &G, const std::string &File) {
    TermP T = G->Args[G->Args.size() - 2], P = G->Args.back();
    if (T->R != Term::RClosure) {
      error(G->Pred, File, G->Line);
      return G;
    }
    // liable X is a closure; with an anonymous variable, or as a goal of more
    // than one part, it is an abstraction without parameters, whose variables
    // are those of the clause
    std::vector<GoalP> Before;
    GoalP Call;
    if (T->Fn->IsLambda) {
      GoalP B = T->Fn->Clauses[0]->Body;
      std::vector<GoalP> Gs = B->K == Goal::Conj ? B->Sub : std::vector<GoalP>{B};
      for (auto &X : Gs) {
        if (Call) {
          Call = nullptr;
          break;
        }
        if (isFunction(X)) {
          Before.push_back(X);
        } else {
          Call = X;
        }
      }
    } else {
      Call = Goal::make(Goal::Call, G->Line);
      Call->Name = T->Fn->Name;
      Call->Pred = T->Fn;
      Call->Args = T->Args;
    }
    if (!Call || Call->K != Goal::Call || isForm(Call->Pred)) {
      error(G->Pred, File, G->Line);
      return G;
    }
    if (G->Pred == CallOf) { // the goal is not proved
      Before.push_back(unify(P, reflect(Call), G->Line));
      return conj(std::move(Before), G->Line);
    }
    if (G->Pred != Explain) {
      GoalP Fails = Goal::make(Goal::Not, G->Line);
      Fails->Sub = {Call};
      Before.push_back(Fails);
      if (open(Call->Pred)) {
        std::vector<TermP> As = Call->Args;
        As.insert(As.end(), {G->Pred == ExplainNot ? Term::integer(5, G->Line) : G->Args[0], P});
        Before.push_back(call(notOf(Call->Pred).first, As, G->Line));
      } else {
        Before.push_back(unify(P, refusal("fails", {reflect(Call)}, G->Line), G->Line));
      }
      return conj(std::move(Before), G->Line);
    }
    if (open(Call->Pred)) {
      Before.push_back(whyCall(Call, P));
    } else {
      Before.push_back(Call);
      Before.push_back(unify(P, make(Given, {reflect(Call)}, G->Line), G->Line));
    }
    return conj(std::move(Before), G->Line);
  }

  void check(const TermP &T, const std::string &File, int Line) {
    if (T->R == Term::RClosure && isForm(T->Fn)) {
      error(T->Fn, File, T->Line ? T->Line : Line);
    }
    for (auto &A : T->Args) {
      check(A, File, Line);
    }
  }

  GoalP rewrite(const GoalP &G, const std::string &File) {
    if (G->K == Goal::Call && isForm(G->Pred)) {
      return replace(G, File);
    }
    for (auto &S : G->Sub) {
      S = rewrite(S, File);
    }
    for (auto &B : G->Branches) {
      B.Body = rewrite(B.Body, File);
    }
    for (auto *T : {&G->A, &G->B}) {
      if (*T) {
        check(*T, File, G->Line);
      }
    }
    for (auto &A : G->Args) {
      check(A, File, G->Line);
    }
    return G;
  }

  bool run() {
    auto Pred = [&](const char *N, size_t Arity) { return Lib->findPred(N, Arity, false); };
    Explain = Pred("explain", 2);
    Append = Pred("append_proofs", 3);
    Parts = Pred("parts", 2);
    ExplainNot = Pred("explain_not", 2);
    ExplainNotTo = Pred("explain_not_to", 3);
    CallOf = Pred("call_of", 2);
    Dive = Pred("dive", 2);
    Gather = Pred("gather", 2);
    SomeOf = Pred("some_of", 2);
    Furthest = Pred("furthest", 2);
    for (const char *K : {"refusal", "attempt"}) {
      for (auto &C : Lib->findType(K, 0)->Ctors) {
        Refusals[C->Name] = C.get();
      }
    }
    CallKind = Lib->findType("call", 0);
    for (auto &C : Lib->findType("proof", 0)->Ctors) {
      (C->Name == "step" ? Step : C->Name == "fact" ? Fact : C->Name == "given" ? Given : C->Name == "reason" ? Reason : C->Name == "assumed" ? Assumed : C->Name == "known" ? Known : Absent) = C.get();
    }
    for (auto &C : typeDefByName("list")->Ctors) {
      (C->Name == "nil" ? Nil : Cons) = C.get();
    }
    std::vector<std::pair<Module *, PredDecl *>> All;
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        All.push_back({M.get(), P.get()});
        InLibrary[P.get()] = M->IsLibrary && (OfMain != 2 || M.get() == Lib);
      }
    }
    for (auto &M : Prog.Modules) {
      for (auto &N : M->Explained) {
        size_t Before = Opened.size();
        for (auto &P : M->Preds) {
          if (P->Name == N.first && !P->IsFunc && P->Foreign.empty()) {
            Opened.insert(P.get());
          }
        }
        if (Opened.size() == Before) {
          LogErrorAt(M->File, N.second, "explain " + N.first + ": there is no such predicate in this module");
        }
      }
    }
    for (auto &P : All) {
      for (auto &C : P.second->Clauses) {
        C->Body = rewrite(C->Body, C->File);
      }
    }
    PredDecl *Main = OfMain ? Prog.Main->findPred("main", 0, false) : nullptr;
    if (Main) {
      whyOf(Main);
    }
    while ((!Work.empty() || !NotWork.empty()) && !ErrorCount) {
      while (!Work.empty()) {
        PredDecl *P = Work.front();
        Work.pop_front();
        clauses(P);
      }
      if (!NotWork.empty()) {
        PredDecl *P = NotWork.front();
        NotWork.pop_front();
        tries(P);
      }
      if (!Work.empty() || !NotWork.empty()) {
        continue;
      }
      allAssumptions();
    }
    if (Main && !Main->Clauses.empty()) { // main :- main$why P.
      Clause &C = *Main->Clauses[0];
      C.Body = Goal::make(Goal::Call, C.Line);
      C.Body->Name = Why[Main]->Name;
      C.Body->Pred = Why[Main];
      C.Body->Args = {fresh(C.Line)};
      Main->Clauses.resize(1);
    }
    return ErrorCount == 0;
  }
};

} // namespace

bool explainProgram(Program &P, int OfMain) {
  Module *Lib = P.find("proofs");
  // They live as long as the program
  static std::map<std::pair<std::string, size_t>, std::unique_ptr<Ctor>> Names;
  if (!Lib || !Lib->IsLibrary) {
    return true;
  }
  Explainer E(P, Lib, Names);
  E.OfMain = OfMain;
  return E.run();
}
