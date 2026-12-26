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
// A goal is given (not looked into) if its clauses are not those of the program: a
// predicate of the library or of C, a closure, a process, D => G, pi, and a
// predicate to which some => may add clauses. What builtin declares, and
// equations and functions, are left out.
//
// The goals in a proof (kind call) are structures with the name and the
// arguments of the predicate. No constructor of the program has the type call,
// so that a program can print and compare them, but not take them apart.
#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>
#include <deque>
#include <map>

namespace {

struct Explainer {
  Program &Prog;
  Module *Lib;                 // proofs
  PredDecl *Explain = nullptr; // the predicate that is replaced
  PredDecl *Append = nullptr;
  Ctor *Step = nullptr, *Fact = nullptr, *Given = nullptr, *Absent = nullptr, *Reason = nullptr,
       *Nil = nullptr, *Cons = nullptr;
  TypeDef *CallKind = nullptr;
  std::map<PredDecl *, PredDecl *> Why; // p -> p$why
  std::map<PredDecl *, PredDecl *> Of;  // and back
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
    return P->Foreign.empty() && !P->Dynamic && !P->IsFunc && !P->IsLambda && !Of.count(P) && !InLibrary[P];
  }

  // Goals that say nothing: equations, functions, comparisons, output. Those of
  // builtin that take a goal (solutions, spawn) do say something
  static bool silent(const GoalP &G) {
    if (isFunction(G)) {
      return true;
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

  PredDecl *whyOf(PredDecl *P) {
    PredDecl *&W = Why[P];
    if (!W) {
      auto Q = std::make_unique<PredDecl>();
      Q->Name = P->Name + "$why";
      Q->Module = P->Module;
      Q->ArgTypes = P->ArgTypes;
      Q->ArgTypes.push_back(Type::con("proofs.proof"));
      Q->File = P->File;
      Q->Line = P->Line;
      W = Q.get();
      Of[W] = P;
      Prog.find(P->Module)->Preds.push_back(std::move(Q));
      Work.push_back(P);
    }
    return W;
  }

  // ---- goals with their proofs -----------------------------------------------

  // A part of the list of proofs: a proof, or (Many) a variable for some
  struct Item {
    TermP T;
    bool Many = false;
  };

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
      Out.push_back({P});
      return whyCall(G, P);
    }
    case Goal::Conj: {
      auto N = Goal::make(Goal::Conj, L);
      for (auto &X : G->Sub) {
        N->Sub.push_back(goal(X, Out));
      }
      return N;
    }
    case Goal::Some: {
      auto N = std::make_shared<Goal>(*G);
      N->Sub[0] = goal(G->Sub[0], Out);
      return N;
    }
    case Goal::Not: {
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
      if (telling(G->Sub[0])) { // else holds because the condition does not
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
        std::vector<Item> Items{{make(Given, {guard(B, {}, L)}, L)}};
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
    N->Args.push_back(Proof);
    return N;
  }

  static std::string baseName(const std::string &File) {
    size_t S = File.rfind('/');
    return S == std::string::npos ? File : File.substr(S + 1);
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
    for (auto &C : P->Clauses) {
      auto N = std::make_unique<Clause>();
      N->File = C->File;
      N->Line = C->Line;
      N->VarTypes = C->VarTypes;
      N->Head = C->Head;
      TermP V = Term::var("Why__", C->Line);
      N->Head.push_back(V);
      TermP Head = named(P->Name, C->Head, C->Line);
      TermP Place = Term::string(baseName(C->File) + ":" + std::to_string(C->Line), C->Line);
      if (C->Body->K == Goal::True) {
        std::vector<GoalP> Gs;
        prove(V, make(Fact, {Head, Place}, C->Line), *C, Gs);
        N->Body = conj(std::move(Gs), C->Line);
      } else {
        std::vector<Item> Items;
        std::vector<GoalP> Gs{goal(C->Body, Items)};
        TermP Ps = list(Items, Gs, C->Line);
        prove(V, make(Step, {Head, Place, Ps}, C->Line), *C, Gs);
        N->Body = conj(std::move(Gs), C->Line);
      }
      W->Clauses.push_back(std::move(N));
    }
  }

  // ---- explain G P -----------------------------------------------------------

  static void error(const std::string &File, int Line) {
    LogErrorAt(File, Line, "explain G P: G must be a call of a predicate, as in explain (liable X) P");
  }

  GoalP replace(const GoalP &G, const std::string &File) {
    TermP T = G->Args[0], P = G->Args[1];
    if (T->R != Term::RClosure) {
      error(File, G->Line);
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
    if (!Call || Call->K != Goal::Call || Call->Pred == Explain) {
      error(File, G->Line);
      return G;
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
    if (T->R == Term::RClosure && T->Fn == Explain) {
      error(File, T->Line ? T->Line : Line);
    }
    for (auto &A : T->Args) {
      check(A, File, Line);
    }
  }

  GoalP rewrite(const GoalP &G, const std::string &File) {
    if (G->K == Goal::Call && G->Pred == Explain) {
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
    CallKind = Lib->findType("call", 0);
    for (auto &C : Lib->findType("proof", 0)->Ctors) {
      (C->Name == "step" ? Step : C->Name == "fact" ? Fact : C->Name == "given" ? Given : C->Name == "reason" ? Reason : Absent) = C.get();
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
    for (auto &P : All) {
      for (auto &C : P.second->Clauses) {
        C->Body = rewrite(C->Body, C->File);
      }
    }
    PredDecl *Main = OfMain ? Prog.Main->findPred("main", 0, false) : nullptr;
    if (Main) {
      whyOf(Main);
    }
    while (!Work.empty() && !ErrorCount) {
      PredDecl *P = Work.front();
      Work.pop_front();
      clauses(P);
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
