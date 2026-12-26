// Rules as data: rules_of (liable _) Rs gives the clauses of a predicate as terms
// (kind clause of lib/meta.edoxa), and theory_of also those of all that it calls.
//
// For each predicate p that is asked for there is a predicate p$rule with a
// solution for each clause of p, so that every use has new variables:
//
//   p$rule (rule "p" [X] (atom "q" [X, Y]) "file.edoxa:12" []).
//
// This happens after flattening. There a clause has no function calls inside
// terms, and an abstraction is a predicate with a name of its own and arguments
// for the variables it captures: a clause is then a simple thing, and a program
// (lib/meta.edoxa) can interpret it.
#include "check/check.h"
#include "logger/logger.h"

#include <map>
#include <set>

namespace {

struct Meta {
  Program &Prog;
  Module *Lib;
  PredDecl *RulesOf, *TheoryOf, *Gathered;
  std::map<std::string, Ctor *> Ctors; // of kinds tm, body, assumption and clause
  Ctor *Nil = nullptr, *Cons = nullptr;
  std::map<PredDecl *, PredDecl *> Rules, Theories;
  std::map<std::string, int> Named; // how many predicates have a name
  const Clause *Cur = nullptr;

  Meta(Program &P, Module *Lib) : Prog(P), Lib(Lib) {
    RulesOf = Lib->findPred("rules_of", 2, false);
    TheoryOf = Lib->findPred("theory_of", 2, false);
    Gathered = Lib->findPred("gathered", 2, false);
    for (const char *K : {"tm", "body", "assumption", "clause"}) {
      for (auto &C : Lib->findType(K, 0)->Ctors) {
        Ctors[C->Name] = C.get();
      }
    }
    for (auto &C : typeDefByName("list")->Ctors) {
      (C->Name == "nil" ? Nil : Cons) = C.get();
    }
    for (auto &M : P.Modules) {
      std::set<std::string> Here;
      for (auto &Q : M->Preds) {
        if (Here.insert(key(Q.get())).second) {
          ++Named[key(Q.get())];
        }
      }
    }
  }

  // ---- names -----------------------------------------------------------------

  static std::string key(const PredDecl *P) {
    return P->Name + "/" + std::to_string(P->arity()) + (P->IsFunc ? "=" : "");
  }

  // The name of P in rules: with its module only if another module has the same
  std::string name(const PredDecl *P) {
    return P->Module == "builtin" || Named[key(P)] < 2 ? P->Name : P->Module + "." + P->Name;
  }

  static TermP ctor(Ctor *C, std::vector<TermP> Args) {
    int Line = 0;
    TermP T = Term::app(C->Name, std::move(Args), Line);
    T->R = Term::RCtor;
    T->Ct = C;
    return T;
  }

  TermP make(const char *Name, std::vector<TermP> Args) { return ctor(Ctors.at(Name), std::move(Args)); }

  TermP list(const std::vector<TermP> &Ts) {
    TermP L = ctor(Nil, {});
    for (size_t I = Ts.size(); I--;) {
      L = ctor(Cons, {Ts[I], L});
    }
    return L;
  }

  static TermP text(const std::string &S) { return Term::string(S, 0); }

  // ---- terms and goals -------------------------------------------------------

  TermP term(const TermP &T) {
    switch (T->K) {
    case Term::Var:
      return T;
    case Term::Int:
      return make("num", {T});
    case Term::Float:
      return make("dec", {T});
    case Term::String:
      return make("txt", {T});
    case Term::Functor:
      break;
    }
    if (T->R == Term::RClosure) {
      return make("pred", {text(name(T->Fn)), terms(T->Args)});
    }
    if (T->R != Term::RCtor) {
      return make("opaque", {text(T->str())});
    }
    return make("app", {text(T->Name), terms(T->Args)});
  }

  TermP terms(const std::vector<TermP> &Ts, size_t From = 0, size_t To = SIZE_MAX) {
    std::vector<TermP> Out;
    for (size_t I = From; I < Ts.size() && I < To; ++I) {
      Out.push_back(term(Ts[I]));
    }
    return list(Out);
  }

  void conjuncts(const GoalP &G, std::vector<TermP> &Out) {
    if (G->K == Goal::Conj) {
      for (auto &S : G->Sub) {
        conjuncts(S, Out);
      }
    } else if (G->K == Goal::Some) {
      conjuncts(G->Sub[0], Out);
    } else if (G->K != Goal::True && G->K != Goal::NewVars) {
      Out.push_back(goal(G));
    }
  }

  TermP goal(const GoalP &G) {
    size_t N = G->Args.size();
    switch (G->K) {
    case Goal::True:
    case Goal::NewVars:
    case Goal::Conj:
    case Goal::Some: {
      std::vector<TermP> Gs;
      conjuncts(G, Gs);
      return Gs.size() == 1 ? Gs[0] : make("both", {list(Gs)});
    }
    case Goal::Fail:
      return make("either", {list({})});
    case Goal::Disj: {
      std::vector<TermP> Gs;
      for (auto &S : G->Sub) {
        Gs.push_back(goal(S));
      }
      return make("either", {list(Gs)});
    }
    case Goal::ITE:
      return make("cond", {goal(G->Sub[0]), goal(G->Sub[1]), goal(G->Sub[2])});
    case Goal::Not:
      return make("neg", {goal(G->Sub[0])});
    case Goal::Unify:
      return make("same", {term(G->A), term(G->B)});
    case Goal::Call:
      if (G->Pred->IsFunc) {
        return make("value", {term(G->Args[N - 1]), text(name(G->Pred)), terms(G->Args, 0, N - 1)});
      }
      return make("atom", {text(name(G->Pred)), terms(G->Args)});
    case Goal::HOCall:
      return make("apply", {term(G->Args[0]), terms(G->Args, 1)});
    case Goal::Assume: {
      std::vector<TermP> As;
      for (auto &A : G->Assumed) {
        As.push_back(make("clause_of", {text(name(A.Pred)), term(A.Closure)}));
      }
      return make("under", {list(As), goal(G->Sub[0])});
    }
    default:
      return make("unread", {text(G->str())});
    }
  }

  // ---- p$rule ----------------------------------------------------------------

  PredDecl *newPred(const PredDecl *P, const std::string &Suffix) {
    auto Q = std::make_unique<PredDecl>();
    Q->Name = P->Name + Suffix + std::to_string(P->arity()) + (P->IsFunc ? "f" : "");
    Q->Module = P->Module;
    Q->ArgTypes = {Type::con("meta.clause")};
    Q->File = P->File;
    Q->Line = P->Line;
    PredDecl *R = Q.get();
    Prog.find(P->Module)->Preds.push_back(std::move(Q));
    return R;
  }

  static std::string place(const Clause &C) {
    size_t S = C.File.rfind('/');
    return (S == std::string::npos ? C.File : C.File.substr(S + 1)) + ":" + std::to_string(C.Line);
  }

  PredDecl *rules(PredDecl *P) {
    PredDecl *&R = Rules[P];
    if (R) {
      return R;
    }
    R = newPred(P, "$rule");
    for (auto &C : P->Clauses) {
      auto N = std::make_unique<Clause>();
      N->File = C->File;
      N->Line = C->Line;
      TermP Name = text(name(P)), Body = goal(C->Body), Place = text(place(*C));
      size_t A = C->Head.size();
      // functions in a reason would need goals of their own
      TermP Said = terms(C->ReasonGoals.empty() ? C->Reason : std::vector<TermP>{});
      TermP Rule = P->IsFunc ? make("equation", {Name, terms(C->Head, 0, A - 1), term(C->Head[A - 1]), Body, Place})
                             : make("rule", {Name, terms(C->Head), Body, Place, Said});
      TermP V = Term::var("Rule__", C->Line);
      GoalP U = Goal::make(Goal::Unify, C->Line);
      U->A = V;
      U->B = Rule;
      N->Head = {V};
      N->Body = U;
      R->Clauses.push_back(std::move(N));
    }
    return R;
  }

  // ---- what P uses -----------------------------------------------------------

  using Seen = std::vector<PredDecl *>;
  void reach(PredDecl *P, Seen &Out, std::set<PredDecl *> &Done) {
    if (!P || !P->Foreign.empty() || P->Module == Lib->Name || !Done.insert(P).second) {
      return;
    }
    Out.push_back(P);
    for (auto &C : P->Clauses) {
      for (auto &H : C->Head) {
        reach(H, Out, Done);
      }
      reach(C->Body, Out, Done);
    }
  }
  void reach(const TermP &T, Seen &Out, std::set<PredDecl *> &Done) {
    if (!T) {
      return;
    }
    if (T->R == Term::RClosure) {
      reach(T->Fn, Out, Done);
    }
    for (auto &A : T->Args) {
      reach(A, Out, Done);
    }
  }
  void reach(const GoalP &G, Seen &Out, std::set<PredDecl *> &Done) {
    reach(G->Pred, Out, Done);
    reach(G->A, Out, Done);
    reach(G->B, Out, Done);
    for (auto &A : G->Args) {
      reach(A, Out, Done);
    }
    for (auto &S : G->Sub) {
      reach(S, Out, Done);
    }
    for (auto &A : G->Assumed) {
      reach(A.Pred, Out, Done);
      reach(A.Closure, Out, Done);
    }
  }

  PredDecl *theory(PredDecl *P) {
    PredDecl *&T = Theories[P];
    if (T) {
      return T;
    }
    T = newPred(P, "$theory");
    Seen All;
    std::set<PredDecl *> Done;
    reach(P, All, Done);
    for (PredDecl *Q : All) {
      auto N = std::make_unique<Clause>();
      N->File = P->File;
      N->Line = P->Line;
      TermP V = Term::var("Rule__", P->Line);
      N->Head = {V};
      N->Body = Goal::make(Goal::Call, P->Line);
      N->Body->Pred = rules(Q);
      N->Body->Name = N->Body->Pred->Name;
      N->Body->Args = {V};
      T->Clauses.push_back(std::move(N));
    }
    return T;
  }

  // ---- the goals -------------------------------------------------------------

  bool isForm(const PredDecl *P) const { return P && (P == RulesOf || P == TheoryOf); }

  void error(const PredDecl *P, int Line, const std::string &Why) {
    LogErrorAt(Cur->File, Line ? Line : Cur->Line, P->Name + " (p _) Rs: " + Why);
  }

  // The predicate that liable _ calls, or null
  static PredDecl *called(const TermP &T) {
    if (T->R != Term::RClosure) {
      return nullptr;
    }
    if (!T->Fn->IsLambda) {
      return T->Fn;
    }
    GoalP G = T->Fn->Clauses[0]->Body;
    while ((G->K == Goal::Conj || G->K == Goal::Some) && G->Sub.size() == 1) {
      G = G->Sub[0];
    }
    return G->K == Goal::Call ? G->Pred : nullptr;
  }

  void rewrite(const GoalP &G) {
    if (G->K == Goal::Call && isForm(G->Pred)) {
      PredDecl *P = called(G->Args[0]);
      if (!P || isForm(P)) {
        error(G->Pred, G->Line, "p must be a predicate, written out with its arguments");
        return;
      }
      if (!P->Foreign.empty()) {
        error(G->Pred, G->Line, P->Name + " is not written in Edoxa: it has no clauses");
        return;
      }
      PredDecl *R = G->Pred == RulesOf ? rules(P) : theory(P);
      TermP C = Term::app(R->Name, {}, G->Line);
      C->R = Term::RClosure;
      C->Fn = R;
      G->Pred = Gathered;
      G->Name = Gathered->Name;
      G->Args = {C, G->Args[1]};
      return;
    }
    for (auto &S : G->Sub) {
      rewrite(S);
    }
    for (auto &B : G->Branches) {
      rewrite(B.Body);
    }
    for (auto &A : G->Args) {
      check(A, G->Line);
    }
  }

  void check(const TermP &T, int Line) {
    if (T->R == Term::RClosure && isForm(T->Fn)) {
      error(T->Fn, Line, "it must be called where it is written");
    }
    for (auto &A : T->Args) {
      check(A, Line);
    }
  }

  bool run() {
    std::vector<PredDecl *> All;
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        All.push_back(P.get());
      }
    }
    for (PredDecl *P : All) {
      for (auto &C : P->Clauses) {
        Cur = C.get();
        rewrite(C->Body);
      }
    }
    return ErrorCount == 0;
  }
};

} // namespace

bool rulesProgram(Program &P) {
  Module *Lib = P.find("meta");
  return !Lib || !Lib->IsLibrary || Meta(P, Lib).run();
}
