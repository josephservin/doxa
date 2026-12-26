// The front end: from terms to declarations, clauses, goals and agents.
//
// A Edoxa module (see edoxagrammar.md):
//
//   module m.                        accumulate lists.
//   kind  tree  type -> type.        type  node  tree A -> A -> tree A -> tree A.
//   type  append  list A -> list A -> list A -> o.
//   typeabbrev  name  string.
//   extern runtime { func + int -> int -> int = "edoxa_int_add". }
//   extern c "math.h" link "m" { func hypot  real -> real -> real. }
//   append nil L L.
//   append (X :: L1) L2 (X :: L3) :- append L1 L2 L3.
//   agent livingston : fact receives command uses case { ... }
#include "front/front.h"
#include "lexer/lexer.h"
#include "logger/logger.h"
#include "reader/reader.h"

#include <algorithm>
#include <fstream>
#include <set>
#include <sstream>

static int TypeVarCounter = 0;
int freshTypeVarId() { return ++TypeVarCounter; }

// ---------------------------------------------------------------------------
// Types

TypeP parseType(const TermP &T, std::map<std::string, int> &Vars) {
  if (T->K == Term::Var) {
    auto It = Vars.find(T->Name);
    if (It == Vars.end()) {
      It = Vars.emplace(T->Name, freshTypeVarId()).first;
    }
    return Type::var(It->second);
  }
  if (T->K != Term::Functor) {
    return nullptr;
  }
  if (T->is("->", 2)) {
    // a1 -> ... -> an -> r: a predicate when r is o, a function otherwise
    std::vector<TypeP> Args;
    TermP Cur = T;
    while (Cur->is("->", 2)) {
      TypeP A = parseType(Cur->Args[0], Vars);
      if (!A) {
        return nullptr;
      }
      Args.push_back(A);
      Cur = Cur->Args[1];
    }
    TypeP R = parseType(Cur, Vars);
    if (!R) {
      return nullptr;
    }
    if (R->K == Type::Pred && R->Args.empty()) {
      return Type::pred(Args);
    }
    Args.push_back(R);
    return Type::func(Args);
  }
  if (T->isAtom("o")) {
    return Type::pred({}); // a proposition: a goal with no arguments
  }
  std::vector<TypeP> Args;
  for (auto &A : T->Args) {
    TypeP X = parseType(A, Vars);
    if (!X) {
      return nullptr;
    }
    Args.push_back(X);
  }
  return Type::con(T->Name, Args);
}

// ---------------------------------------------------------------------------
// Goals and terms

// A connective, a process, a comparison...
bool isGoalForm(const TermP &T) {
  static const std::set<std::pair<std::string, size_t>> Forms = {
      {",", 2},  {";", 2},    {"&", 2},      {"|", 2},  {"->", 2},   {"=>", 2},  {"=", 2},    {"\\=", 2},
      {"is", 2}, {"!", 2},    {"?", 2},      {"+", 2},  {"not", 1},  {"pi", 1},  {"sigma", 1}, {"exists", 1},
      {"nu", 1}, {"once", 1}, {"forall", 2}, {"else", 2}, {"spawn", 1}, {"bang", 1}, {"after", 1},
      {"true", 0}, {"fail", 0}, {"false", 0}, {"tau", 0}};
  return T->K == Term::Functor && Forms.count({T->Name, T->Args.size()});
}

namespace {

class Converter {
public:
  std::string File;
  explicit Converter(std::string F) : File(std::move(F)) {}

  GoalP goal(const TermP &T);
  TermP term(const TermP &T);
  TermP plainTerm(const TermP &T);

  void error(int Line, const std::string &Msg) { LogErrorAt(File, Line, Msg); }

  // x\ y\ B: the parameters and the body
  static void unbind(const TermP &T, std::vector<TermP> &Params, TermP &Body) {
    Body = T;
    while (Body->is("\\", 2)) {
      Params.push_back(Body->Args[0]);
      Body = Body->Args[1];
    }
  }

  // A predicate closure whose body is the goal G
  TermP goalClosure(const TermP &G, std::vector<TermP> Params = {}) {
    auto Lam = std::make_shared<Lambda>();
    Lam->Line = G->Line;
    Lam->Params = Params;
    for (size_t I = 0; I < Params.size(); ++I) {
      Lam->Modes.push_back(Mode{true, nullptr});
    }
    Lam->Decided = true;
    Lam->IsFunc = false;
    Lam->Body = goal(G);
    auto L = Term::app("$lambda", {}, G->Line);
    L->R = Term::RLambda;
    L->Lam = Lam;
    return L;
  }

  GoalP call(const std::string &Name, std::vector<TermP> Args, int Line) {
    GoalP G = Goal::make(Goal::Call, Line);
    G->Name = Name;
    G->Args = std::move(Args);
    return G;
  }

  bool guard(const TermP &T, SelectBranch &B) {
    if (T->is("?", 2)) {
      B.K = SelectBranch::Recv;
    } else if (T->is("!", 2)) {
      B.K = SelectBranch::Send;
    } else if (T->isAtom("tau")) {
      B.K = SelectBranch::Tau;
      return true;
    } else if (T->is("after", 1)) {
      B.K = SelectBranch::After;
      B.Msg = term(T->Args[0]);
      return true;
    } else {
      return false;
    }
    B.Chan = term(T->Args[0]);
    B.Msg = term(T->Args[1]);
    return true;
  }

  // A branch of a choice: Guard, Body
  bool branch(const TermP &T, SelectBranch &B) {
    std::vector<TermP> Parts;
    flattenOp(T, ",", Parts);
    if (!guard(Parts[0], B)) {
      return false;
    }
    TermP Rest;
    for (size_t I = 1; I < Parts.size(); ++I) {
      Rest = Rest ? Term::app(",", {Rest, Parts[I]}, T->Line) : Parts[I];
    }
    B.Body = Rest ? goal(Rest) : Goal::make(Goal::True, T->Line);
    return true;
  }

  AssumedClause assumed(const TermP &T0) {
    TermP T = T0;
    while (T->is("pi", 1) && T->Args[0]->is("\\", 2)) {
      T = T->Args[0]->Args[1]; // its variables are local to the clause
    }
    AssumedClause A;
    if (T->is(":-", 2)) {
      A.Head = term(T->Args[0]);
      A.Body = goal(T->Args[1]);
    } else {
      A.Head = term(T);
      A.Body = Goal::make(Goal::True, T->Line);
    }
    if (A.Head->K != Term::Functor || A.Head->R != Term::RNone) {
      error(T->Line, "an assumed clause must have a predicate head: " + T->str());
    }
    return A;
  }
};

TermP Converter::term(const TermP &T0) {
  if (T0->K != Term::Functor || (T0->Args.empty() && !isGoalForm(T0))) {
    return plainTerm(T0);
  }
  auto T = std::make_shared<Term>(*plainTerm(T0));
  T->Raw = T0;
  return T;
}

TermP Converter::plainTerm(const TermP &T) {
  if (T->K != Term::Functor) {
    return T;
  }
  // @a: the nominal a; @a F: F at the moment a names (kind hf, module hybrid)
  if (T->is("@", 1) && T->Args[0]->isAtom()) {
    return Term::app("nom", {Term::string(T->Args[0]->Name, T->Line)}, T->Line);
  }
  if (T->is("@", 2) && T->Args[0]->isAtom()) {
    return Term::app("sat", {Term::string(T->Args[0]->Name, T->Line), term(T->Args[1])}, T->Line);
  }
  if (T->is("\\", 2)) {
    auto Lam = std::make_shared<Lambda>();
    Lam->Line = T->Line;
    TermP Body;
    unbind(T, Lam->Params, Body);
    for (size_t I = 0; I < Lam->Params.size(); ++I) {
      Lam->Modes.push_back(Mode{true, nullptr});
    }
    Lam->BodyTerm = Body;
    auto L = Term::app("$lambda", {}, T->Line);
    L->R = Term::RLambda;
    L->Lam = Lam;
    return L;
  }
  // Conditional term: ( if C then X else Y )
  if (T->is("else", 2) && T->Args[0]->is("if", 1) && T->Args[0]->Args[0]->is("then", 2)) {
    TermP CT = T->Args[0]->Args[0];
    auto Lam = std::make_shared<Lambda>();
    Lam->Line = T->Line;
    Lam->Body = goal(CT->Args[0]);
    Lam->Params = {term(CT->Args[1]), term(T->Args[1])};
    auto I = Term::app("$ite", {}, T->Line);
    I->R = Term::RIte;
    I->Lam = Lam;
    return I;
  }
  if (T->Args.empty()) {
    return T;
  }
  std::vector<TermP> Args;
  for (auto &A : T->Args) {
    Args.push_back(term(A));
  }
  return Term::app(T->Name, Args, T->Line);
}

static void flattenInto(GoalP G, Goal::Kind K, std::vector<GoalP> &Out) {
  if (G->K == K) {
    Out.insert(Out.end(), G->Sub.begin(), G->Sub.end());
  } else {
    Out.push_back(G);
  }
}

GoalP Converter::goal(const TermP &T) {
  int Line = T->Line;
  if (T->K == Term::Var) {
    GoalP G = Goal::make(Goal::HOCall, Line);
    G->Args.push_back(T);
    return G;
  }
  if (T->K != Term::Functor) {
    error(Line, "expected a goal, found " + T->str());
    return Goal::make(Goal::Fail, Line);
  }
  const std::string &N = T->Name;
  size_t A = T->Args.size();

  if (T->isAtom("true") || T->isAtom("tau")) {
    return Goal::make(Goal::True, Line);
  }
  if (T->isAtom("fail") || T->isAtom("false")) {
    return Goal::make(Goal::Fail, Line);
  }
  if ((N == "," || N == "&" || N == "|") && A == 2) {
    Goal::Kind K = N == "|" ? Goal::ParConj : Goal::Conj;
    GoalP G = Goal::make(K, Line);
    flattenInto(goal(T->Args[0]), K, G->Sub);
    flattenInto(goal(T->Args[1]), K, G->Sub);
    return G;
  }
  if (N == ";" && A == 2) {
    if (T->Args[0]->is("->", 2)) {
      GoalP G = Goal::make(Goal::ITE, Line);
      G->Sub = {goal(T->Args[0]->Args[0]), goal(T->Args[0]->Args[1]), goal(T->Args[1])};
      return G;
    }
    GoalP G = Goal::make(Goal::Disj, Line);
    flattenInto(goal(T->Args[0]), Goal::Disj, G->Sub);
    flattenInto(goal(T->Args[1]), Goal::Disj, G->Sub);
    return G;
  }
  if (N == "->" && A == 2) {
    GoalP G = Goal::make(Goal::ITE, Line);
    G->Sub = {goal(T->Args[0]), goal(T->Args[1]), Goal::make(Goal::Fail, Line)};
    return G;
  }
  if (T->is("else", 2) && T->Args[0]->is("if", 1) && T->Args[0]->Args[0]->is("then", 2)) {
    TermP CT = T->Args[0]->Args[0];
    GoalP G = Goal::make(Goal::ITE, Line);
    G->Sub = {goal(CT->Args[0]), goal(CT->Args[1]), goal(T->Args[1])};
    return G;
  }
  if (N == "not" && A == 1) {
    GoalP G = Goal::make(Goal::Not, Line);
    G->Sub.push_back(goal(T->Args[0]));
    return G;
  }
  // forall G1 G2: every solution of G1 satisfies G2
  if (N == "forall" && A == 2) {
    GoalP NB = Goal::make(Goal::Not, Line);
    NB->Sub.push_back(goal(T->Args[1]));
    GoalP C = Goal::make(Goal::Conj, Line);
    flattenInto(goal(T->Args[0]), Goal::Conj, C->Sub);
    C->Sub.push_back(NB);
    GoalP G = Goal::make(Goal::Not, Line);
    G->Sub.push_back(C);
    return G;
  }
  if (N == "once" && A == 1) {
    GoalP G = Goal::make(Goal::ITE, Line);
    G->Sub = {goal(T->Args[0]), Goal::make(Goal::True, Line), Goal::make(Goal::Fail, Line)};
    return G;
  }
  // pi x\ G, sigma x\ G, exists x\ G, nu c\ G
  if ((N == "pi" || N == "sigma" || N == "exists" || N == "nu") && A == 1) {
    if (!T->Args[0]->is("\\", 2)) {
      error(Line, N + " must be applied to an abstraction, as in " + N + " x\\ G");
      return Goal::make(Goal::Fail, Line);
    }
    std::vector<TermP> Params;
    TermP Body;
    unbind(T->Args[0], Params, Body);
    std::vector<std::string> Vars;
    for (auto &P : Params) {
      Vars.push_back(P->Name);
    }
    GoalP Inner = goal(Body);
    if (N == "nu") {
      GoalP C = Goal::make(Goal::Conj, Line);
      for (auto &P : Params) {
        C->Sub.push_back(call("new_channel", {P}, Line));
      }
      flattenInto(Inner, Goal::Conj, C->Sub);
      Inner = C;
    }
    GoalP G = Goal::make(N == "pi" ? Goal::Pi : Goal::Some, Line);
    G->Vars = Vars;
    G->Sub.push_back(Inner);
    return G;
  }
  // D => G: assume the clauses D while proving G
  if (N == "=>" && A == 2) {
    GoalP G = Goal::make(Goal::Assume, Line);
    std::vector<TermP> Ds, Ds2;
    flattenOp(T->Args[0], ",", Ds);
    for (auto &D : Ds) {
      flattenOp(D, "&", Ds2);
    }
    for (auto &D : Ds2) {
      G->Assumed.push_back(assumed(D));
    }
    G->Sub.push_back(goal(T->Args[1]));
    return G;
  }
  // Processes
  if (((N == "!" || N == "?") && A == 2) || (N == "after" && A == 1)) {
    GoalP G = Goal::make(Goal::Select, Line);
    SelectBranch B;
    guard(T, B);
    B.Body = Goal::make(Goal::True, Line);
    G->Branches.push_back(B);
    return G;
  }
  if (N == "+" && A == 2) {
    std::vector<TermP> Bs;
    flattenOp(T, "+", Bs);
    GoalP G = Goal::make(Goal::Select, Line);
    for (auto &BT : Bs) {
      SelectBranch B;
      if (!branch(BT, B)) {
        error(BT->Line, "a branch of a choice (+) must start with C ? X, C ! V, after N or tau: " + BT->str());
        continue;
      }
      G->Branches.push_back(B);
    }
    return G;
  }
  if (N == "spawn" && A == 1) {
    return call("spawn", {goalClosure(T->Args[0])}, Line);
  }
  if (N == "bang" && A == 1) {
    // bang (C ? X, P): the replicated input  !c(x).P
    std::vector<TermP> Parts;
    flattenOp(T->Args[0], ",", Parts);
    if (!Parts[0]->is("?", 2) || Parts[0]->Args[1]->K != Term::Var) {
      error(Line, "bang expects a replicated input: bang (C ? X, P)");
      return Goal::make(Goal::Fail, Line);
    }
    TermP Rest = Term::atom("true", Line);
    for (size_t I = 1; I < Parts.size(); ++I) {
      Rest = I == 1 ? Parts[I] : Term::app(",", {Rest, Parts[I]}, Line);
    }
    return call("replicate", {term(Parts[0]->Args[0]), goalClosure(Rest, {Parts[0]->Args[1]})}, Line);
  }
  if ((N == "=" || N == "is") && A == 2) {
    GoalP G = Goal::make(Goal::Unify, Line);
    G->A = term(T->Args[0]);
    G->B = term(T->Args[1]);
    return G;
  }
  if (N == "\\=" && A == 2) {
    GoalP U = Goal::make(Goal::Unify, Line);
    U->A = term(T->Args[0]);
    U->B = term(T->Args[1]);
    GoalP G = Goal::make(Goal::Not, Line);
    G->Sub.push_back(U);
    return G;
  }
  if (N == "call" && A >= 1) {
    GoalP G = Goal::make(Goal::HOCall, Line);
    for (auto &X : T->Args) {
      G->Args.push_back(term(X));
    }
    return G;
  }
  if (N == "\\") {
    error(Line, "an abstraction is not a goal: " + T->str());
    return Goal::make(Goal::Fail, Line);
  }
  std::vector<TermP> Args;
  for (auto &X : T->Args) {
    Args.push_back(term(X));
  }
  return call(N, Args, Line);
}

} // namespace

GoalP bodyGoal(const TermP &T, const std::string &File) { return Converter(File).goal(T); }
TermP bodyTerm(const TermP &T, const std::string &File) { return Converter(File).term(T); }

// ---------------------------------------------------------------------------
// Modules

namespace {

// A norm, as written: norm Id Modality Target [when Cond] [upon Delicts] [under Authorising]
struct NormItem {
  std::string Id, Modality; // obliged, permitted, forbidden
  TermP Target, Cond;       // as written (Cond may be null)
  std::vector<std::string> Under;
  std::vector<std::string> Upon; // a sanction: the norms whose breach calls for it
  long long Cost = 0;            // what breaking it costs (costing N)
  int Line = 0;
};

// The norms of a system block (or of an agent block)
struct NormSet {
  std::vector<std::pair<std::string, NormItem>> Norms;   // by identifier
  std::vector<std::pair<std::string, std::string>> Precs; // higher, lower
  std::vector<int> PrecLines;                             // where each pair is written
  std::vector<std::string> Basics;
  bool empty() const { return Norms.empty() && Precs.empty() && Basics.empty(); }
};

struct AgentSpec {
  bool IsTemplate = false;
  std::string Name;
  TermP PropType, MsgType;
  std::vector<std::string> Uses;
  int Line = 0;
  // items with their keys: later items with the same key replace earlier ones
  std::vector<std::pair<std::string, TermP>> Beliefs, Actions, Desires, Values, Intentions, Methods;
  std::vector<TermP> Prefers;  // lists of value names
  std::vector<TermP> Handlers; // on M S S1 :- Body
  // moment Name : beliefs  (nominals naming the moments of a timeline)
  std::vector<std::pair<std::string, std::vector<TermP>>> Moments;
  NormSet Norms;                 // the agent's own norms
  std::vector<std::string> Obeys; // the normative systems it is subject to
};

// system Name : PropType { basic ..., norm ..., precedence ... }
struct SystemSpec {
  std::string Name;
  TermP PropType;
  NormSet Norms;
  int Line = 0;
};

// model Name { state ..., ... in S, nominal ..., formula ... }
struct ModelState {
  std::string Name;
  std::vector<std::string> Parents, Worlds;                 // own worlds
  std::vector<std::pair<std::string, std::string>> Same, Sees, Val; // own pairs (Val: prop, world)
  int Line = 0;
};
struct ModelSpec {
  std::string Name;
  int Line = 0;
  std::vector<ModelState> States;
  std::vector<std::pair<std::string, std::string>> Nominals;
  std::vector<std::pair<std::string, TermP>> Formulas;
};

void put(std::vector<std::pair<std::string, TermP>> &Items, const std::string &Key, TermP T) {
  for (auto &I : Items) {
    if (I.first == Key) {
      I.second = T;
      return;
    }
  }
  Items.push_back({Key, T});
}

struct PendingClause {
  TermP T;
  int Line = 0;
  std::string Reason; // because Reason ReasonArgs
  TermP ReasonArgs;
  int ReasonLine = 0; // 0: none
};

class ModuleBuilder {
public:
  std::unique_ptr<Module> M;
  std::string File;
  Reader &R;
  std::vector<PendingClause> Clauses;
  std::map<std::string, AgentSpec> Templates;
  std::vector<AgentSpec> Agents;
  std::vector<SystemSpec> Systems;
  std::vector<ModelSpec> Models;
  bool HasAgents = false;
  Expander Macros;
  MacroFinder FindMacros;

  // term macros are replaced as terms are read, but a use of a macro for
  // declarations is left as it is: item() looks for it
  void expandTerms() {
    R.Ops = &Macros.Ops;
    R.Expand = [this](const TermP &T) {
      const Macro *Mc = T->K == Term::Functor ? Macros.find(T->Name) : nullptr;
      return Mc && Mc->Items ? T : Macros.term(T);
    };
  }

  static std::string fileName(const std::string &P) { return P.substr(P.rfind('/') + 1); }

  // macro name P1 ... = term.   macro name P1 ... { declarations }
  void macroItem() {
    auto Mc = std::make_shared<Macro>();
    if (!readMacro(R, *Mc)) {
      return;
    }
    if (declares(Mc->Name)) {
      error(Mc->Line, Mc->Name + " is a predicate, function or kind of this module: a macro needs another name");
      return;
    }
    std::vector<MacroP> &Ms = Macros.Table[Mc->Name];
    if (!Ms.empty() && Ms[0]->File != Mc->File) {
      error(Mc->Line, "the module already has a macro " + Mc->Name + ", from " + fileName(Ms[0]->File));
      return;
    }
    if (!Ms.empty() && Ms[0]->Items != Mc->Items) {
      error(Mc->Line, "one macro " + Mc->Name + " stands for a term and another for declarations");
      return;
    }
    auto Op = Macros.Ops.find(Mc->Name);
    if (Mc->IsOp && Op == Macros.Ops.end()) {
      Macros.Ops[Mc->Name] = Mc->Op;
    } else if (Mc->OpGiven && (Op->second.Prec != Mc->Op.Prec || Op->second.Type != Mc->Op.Type)) {
      error(Mc->Line, "the operator " + Mc->Name + " has another priority already: give it at the first macro");
      return;
    }
    Ms.push_back(Mc);
  }

  bool declares(const std::string &N) const {
    return std::any_of(M->Preds.begin(), M->Preds.end(), [&](auto &P) { return P->Name == N; }) ||
           std::any_of(M->Constants.begin(), M->Constants.end(), [&](auto &C) { return C.Name == N; }) ||
           std::any_of(M->Types.begin(), M->Types.end(), [&](auto &T) { return T->Name == N; });
  }

  void importMacros(const std::string &N, int Line) {
    const MacroTable *T = FindMacros ? FindMacros(N) : nullptr;
    if (!T) {
      return; // no such module: said later
    }
    for (auto &[Name, Ms] : *T) {
      std::vector<MacroP> &Mine = Macros.Table[Name];
      if (!Mine.empty() && Mine[0]->File != Ms[0]->File) {
        error(Line, "two of the accumulated modules have a macro " + Name + ": " + fileName(Mine[0]->File) + " and " + fileName(Ms[0]->File));
      } else {
        Mine = Ms;
        for (auto &Mc : Ms) {
          if (Mc->IsOp) {
            Macros.Ops.insert({Name, Mc->Op});
          }
        }
      }
    }
  }

  // name T1 ... { t1. t2. }: as name T1 ... [t1, t2].  What the use stands for is read next
  bool macroUse() {
    const Macro *Mc = R.cur().Kind == tok_name ? Macros.find(R.cur().Text) : nullptr;
    if (!Mc || !Mc->Items) {
      return false;
    }
    int Line = R.cur().Line;
    auto Expand = std::move(R.Expand);
    R.Expand = nullptr; // the macro sees its arguments as they are written
    TermP T = R.parseTerm(1200);
    if (T && R.isPunct("{")) {
      R.advance();
      std::vector<TermP> Parts;
      while (T && !R.isPunct("}")) {
        if (R.atEnd()) {
          error(Line, "the block of " + Mc->Name + " is not closed");
          T = nullptr;
        } else if (TermP P = R.readClause()) {
          Parts.push_back(P);
        } else {
          T = nullptr;
        }
      }
      if (T) {
        TermP L = Term::atom("nil", Line);
        for (size_t I = Parts.size(); I--;) {
          L = Term::app("::", {Parts[I], L}, Parts[I]->Line);
        }
        T = withArgs(T, {L});
        R.advance();
        if (R.cur().Kind == tok_end) {
          R.advance();
        }
      }
    } else if (T && R.cur().Kind == tok_end) {
      R.advance();
    } else {
      if (T) {
        error(R.cur().Line, "expected '.' or a block after " + Mc->Name + ", found '" + R.cur().Text + "'");
      }
      R.skipToEnd();
      T = nullptr;
    }
    R.Expand = std::move(Expand);
    std::vector<Token> Out;
    if (T && T->Name != Mc->Name) {
      error(Line, "the macro " + Mc->Name + " stands for declarations: it is an item of its own, not a part of a term");
    } else if (T && Macros.items(T, Out)) {
      R.insert(Out);
    }
    return true;
  }

  ModuleBuilder(const std::string &F, bool Lib, Reader &R) : File(F), R(R), Macros(F) {
    expandTerms();
    M = std::make_unique<Module>();
    M->File = F;
    M->IsLibrary = Lib;
  }

  void error(int Line, const std::string &Msg) { LogErrorAt(File, Line, Msg); }

  // name, name, ...  (names may be symbols: type +, - int -> int -> int.)
  std::vector<std::string> names() {
    std::vector<std::string> Out;
    for (;;) {
      if (R.cur().Kind != tok_name) {
        error(R.cur().Line, "expected a name, found '" + R.cur().Text + "'");
        return Out;
      }
      Out.push_back(R.cur().Text);
      R.advance();
      if (!R.isPunct(",")) {
        return Out;
      }
      R.advance();
    }
  }

  bool end() {
    if (R.cur().Kind != tok_end) {
      error(R.cur().Line, "expected '.' after the declaration, found '" + R.cur().Text + "'");
      R.skipToEnd();
      return false;
    }
    R.advance();
    return true;
  }

  TermP rest(int Prec = 1200) {
    TermP T = R.parseTerm(Prec);
    if (!T) {
      R.skipToEnd();
    }
    return T;
  }

  // The number of arguments of a kind: type -> type -> type
  static int kindArity(const TermP &T) {
    int N = 0;
    TermP Cur = T;
    while (Cur->is("->", 2)) {
      ++N;
      Cur = Cur->Args[1];
    }
    return Cur->isAtom("type") ? N : -1;
  }

  void kindDecl(int Line) {
    if (R.declHas("::=")) {
      compactKindDecl(Line);
      return;
    }
    std::vector<std::string> Ns = names();
    TermP K = rest();
    if (!K || !end()) {
      return;
    }
    int Arity = kindArity(K);
    if (Arity < 0) {
      error(Line, "a kind is type, type -> type, ...; found " + K->str());
      return;
    }
    for (auto &N : Ns) {
      auto T = std::make_unique<TypeDef>();
      T->Name = N;
      T->Module = M->Name;
      T->K = TypeDef::DU;
      T->Exported = true;
      T->CtorsExported = true;
      T->File = File;
      T->Line = Line;
      for (int I = 0; I < Arity; ++I) {
        T->Params.push_back(freshTypeVarId());
      }
      if (M->findType(N, Arity)) {
        error(Line, "kind " + N + " is declared twice");
        continue;
      }
      M->Types.push_back(std::move(T));
    }
  }

  // kind tree A [: type -> type] ::= leaf | node (tree A) A (tree A).
  // stands for
  //   kind tree type -> type.
  //   type leaf tree A.
  //   type node tree A -> A -> tree A -> tree A.
  void compactKindDecl(int Line) {
    TermP T = rest();
    if (!T || !end()) {
      return;
    }
    if (!T->is("::=", 2)) {
      error(Line, "expected 'kind name params ::= c1 | c2 ...'");
      return;
    }
    TermP Head = T->Args[0], KindExpr;
    if (Head->is(":", 2)) {
      KindExpr = Head->Args[1];
      Head = Head->Args[0];
    }
    if (Head->K != Term::Functor || Head->R != Term::RNone) {
      error(Line, "expected the name of the kind before '::=', found " + Head->str());
      return;
    }
    std::set<std::string> Params;
    for (auto &P : Head->Args) {
      if (!P->isVar() || !Params.insert(P->Name).second) {
        error(Line, "the parameters of kind " + Head->Name + " must be distinct type variables");
        return;
      }
    }
    int Arity = (int)Head->Args.size();
    if (KindExpr && kindArity(KindExpr) != Arity) {
      std::string Expected = "type";
      for (int I = 0; I < Arity; ++I) {
        Expected = "type -> " + Expected;
      }
      error(Line, "kind " + Head->Name + " has " + std::to_string(Arity) + " parameter" +
                      (Arity == 1 ? "" : "s") + ", so its kind is " + Expected + ", not " + KindExpr->str());
      return;
    }
    if (M->findType(Head->Name, Arity)) {
      error(Line, "kind " + Head->Name + " is declared twice");
      return;
    }
    auto D = std::make_unique<TypeDef>();
    D->Name = Head->Name;
    D->Module = M->Name;
    D->K = TypeDef::DU;
    D->Exported = true;
    D->CtorsExported = true;
    D->File = File;
    D->Line = Line;
    for (int I = 0; I < Arity; ++I) {
      D->Params.push_back(freshTypeVarId());
    }
    M->Types.push_back(std::move(D));
    // Each alternative c a1 ... an is the constant c : a1 -> ... -> an -> Head
    std::vector<TermP> Alts;
    flattenOp(T->Args[1], "|", Alts);
    for (auto &A : Alts) {
      if (A->K != Term::Functor || A->R != Term::RNone || A->Name == "call") {
        error(Line, "a constructor of " + Head->Name + " must be a name followed by argument types, found " +
                        A->str());
        continue;
      }
      TermP TyTerm = Head;
      for (size_t I = A->Args.size(); I-- > 0;) {
        TyTerm = Term::app("->", {A->Args[I], TyTerm}, Line);
      }
      std::map<std::string, int> Vars;
      TypeP Ty = parseType(TyTerm, Vars);
      if (!Ty) {
        error(Line, "bad argument types in constructor " + A->str());
        continue;
      }
      M->Constants.push_back({A->Name, Ty, File, Line});
    }
  }

  PredDecl *addPred(const std::string &N, const TypeP &Ty, int Line, const std::string &Foreign,
                    std::vector<Mode> Modes, Det D, bool HasModes) {
    auto P = std::make_unique<PredDecl>();
    P->Name = N;
    P->Module = M->Name;
    P->IsFunc = Ty->K == Type::Func;
    P->ArgTypes = Ty->Args;
    P->Exported = true;
    P->File = File;
    P->Line = Line;
    P->Foreign = Foreign;
    if (!Foreign.empty()) {
      ProcMode PM;
      if (HasModes) {
        PM.Args = Modes;
      } else {
        for (size_t I = 0; I < P->ArgTypes.size(); ++I) {
          PM.Args.push_back(Mode{!(P->IsFunc && I + 1 == P->ArgTypes.size()), nullptr});
        }
      }
      PM.D = D;
      if (PM.Args.size() != P->ArgTypes.size()) {
        error(Line, N + ": " + std::to_string(PM.Args.size()) + " modes for " +
                        std::to_string(P->ArgTypes.size()) + " arguments");
        return nullptr;
      }
      P->Modes.push_back(PM);
    }
    if (Macros.find(N)) {
      error(Line, N + " is a macro (" + fileName(Macros.find(N)->File) + "): declare it by another name");
      return nullptr;
    }
    for (auto &Q : M->Preds) {
      if (Q->Name == N && Q->IsFunc == P->IsFunc && Q->ArgTypes.size() == P->ArgTypes.size()) {
        bool Same = true;
        for (size_t I = 0; I < Q->ArgTypes.size(); ++I) {
          Same &= Q->ArgTypes[I]->str() == P->ArgTypes[I]->str();
        }
        if (Same) {
          error(Line, N + " is declared twice");
          return nullptr;
        }
      }
    }
    M->Preds.push_back(std::move(P));
    return M->Preds.back().get();
  }

  // type c1, c2 T.
  void typeDecl(int Line) {
    std::vector<std::string> Ns = names();
    TermP TT = rest();
    if (!TT || !end()) {
      return;
    }
    for (auto &N : Ns) {
      std::map<std::string, int> Vars;
      TypeP Ty = parseType(TT, Vars);
      if (!Ty) {
        error(Line, "bad type " + TT->str());
        return;
      }
      if (Ty->K == Type::Pred) {
        addPred(N, Ty, Line, "", {}, Det::Det, false);
      } else {
        M->Constants.push_back({N, Ty, File, Line});
      }
    }
  }

  // func f1, f2 T.   (T does not end in o: the last type is the result)
  void funcDecl(int Line) {
    std::vector<std::string> Ns = names();
    TermP TT = rest();
    if (!TT || !end()) {
      return;
    }
    for (auto &N : Ns) {
      std::map<std::string, int> Vars;
      TypeP Ty = parseType(TT, Vars);
      if (!Ty) {
        error(Line, "bad type " + TT->str());
        return;
      }
      if (Ty->K == Type::Pred) {
        error(Line, "the type of function " + N + " ends in o: declare a predicate with 'type' instead");
        return;
      }
      if (Ty->K != Type::Func) {
        Ty = Type::func({Ty}); // a function of no arguments
      }
      addPred(N, Ty, Line, "", {}, Det::Det, false);
    }
  }

  // ---- DCG rules ------------------------------------------------------------
  // H --> B  is  H S0 S :- B', threading the list S0 ... S through B

  int DcgCounter = 0;
  TermP dcgVar(int Line) { return Term::var("S$dcg" + std::to_string(++DcgCounter), Line); }

  static TermP withArgs(const TermP &T, std::vector<TermP> Extra) {
    std::vector<TermP> As = T->Args;
    As.insert(As.end(), Extra.begin(), Extra.end());
    return Term::app(T->Name, As, T->Line);
  }

  TermP dcgBody(const TermP &B, const TermP &S0, const TermP &S) {
    int L = B->Line;
    auto eq = [&](TermP X, TermP Y) { return Term::app("=", {X, Y}, L); };
    auto conj = [&](TermP X, TermP Y) { return Term::app(",", {X, Y}, L); };
    if (B->K == Term::Var) {
      return Term::app("call", {B, S0, S}, L);
    }
    if (B->K == Term::String) {
      error(L, "a string is not a list in Edoxa; write the terminals as a list [a, b] in a DCG rule");
      return Term::atom("fail", L);
    }
    if (B->K != Term::Functor) {
      error(L, "bad DCG body " + B->str());
      return Term::atom("fail", L);
    }
    if (B->is(",", 2)) {
      TermP S1 = dcgVar(L);
      return conj(dcgBody(B->Args[0], S0, S1), dcgBody(B->Args[1], S1, S));
    }
    if (B->is(";", 2)) {
      if (B->Args[0]->is("->", 2)) {
        TermP S1 = dcgVar(L);
        return Term::app(";", {Term::app("->", {dcgBody(B->Args[0]->Args[0], S0, S1),
                                                dcgBody(B->Args[0]->Args[1], S1, S)}, L),
                               dcgBody(B->Args[1], S0, S)}, L);
      }
      return Term::app(";", {dcgBody(B->Args[0], S0, S), dcgBody(B->Args[1], S0, S)}, L);
    }
    if (B->is("else", 2) && B->Args[0]->is("if", 1) && B->Args[0]->Args[0]->is("then", 2)) {
      TermP CT = B->Args[0]->Args[0], S1 = dcgVar(L);
      return Term::app("else", {Term::app("if", {Term::app("then", {dcgBody(CT->Args[0], S0, S1),
                                                                     dcgBody(CT->Args[1], S1, S)}, L)}, L),
                                dcgBody(B->Args[1], S0, S)}, L);
    }
    if (B->is("not", 1)) {
      return conj(Term::app("not", {dcgBody(B->Args[0], S0, dcgVar(L))}, L), eq(S0, S));
    }
    if (B->Name == "{}") { // {G}: a goal, consuming nothing
      TermP G = Term::atom("true", L);
      for (size_t I = B->Args.size(); I-- > 0;) {
        G = I + 1 == B->Args.size() ? B->Args[I] : conj(B->Args[I], G);
      }
      return conj(G, eq(S0, S));
    }
    if (B->isAtom("nil") || B->isAtom("true")) {
      return eq(S0, S);
    }
    if (B->is("::", 2)) { // terminals: S0 = t1 :: ... :: tn :: S
      std::vector<TermP> Ts;
      TermP Cur = B;
      while (Cur->is("::", 2)) {
        Ts.push_back(Cur->Args[0]);
        Cur = Cur->Args[1];
      }
      if (!Cur->isAtom("nil")) {
        error(L, "the terminals of a DCG rule must be a proper list: " + B->str());
      }
      return eq(S0, mkList(Ts, S, L));
    }
    if (B->Name == "call") {
      return withArgs(B, {S0, S});
    }
    return withArgs(B, {S0, S}); // a non-terminal
  }

  // typeabbrev name string.   typeabbrev (pairs A) (list (pair A A)).
  void typeabbrevDecl(int Line) {
    TermP T = rest();
    if (!T || !end()) {
      return;
    }
    if (T->K != Term::Functor || T->Args.empty()) {
      error(Line, "typeabbrev expects a name and a type");
      return;
    }
    TermP Body = T->Args.back();
    auto Def = std::make_unique<TypeDef>();
    Def->Name = T->Name;
    Def->Module = M->Name;
    Def->K = TypeDef::Equiv;
    Def->Exported = true;
    Def->File = File;
    Def->Line = Line;
    std::map<std::string, int> Vars;
    for (size_t I = 0; I + 1 < T->Args.size(); ++I) {
      if (!T->Args[I]->isVar()) {
        error(Line, "the parameters of a type abbreviation must be variables");
        return;
      }
      int Id = freshTypeVarId();
      Vars[T->Args[I]->Name] = Id;
      Def->Params.push_back(Id);
    }
    Def->EquivTo = parseType(Body, Vars);
    if (!Def->EquivTo) {
      error(Line, "bad type " + Body->str());
      return;
    }
    M->Types.push_back(std::move(Def));
  }

  // mode name (in, out, ...) det.
  void modeDecl(int Line) {
    Module::ModeDecl MD;
    MD.Name = R.cur().Text;
    MD.Line = Line;
    R.advance();
    R.advance(); // (
    while (!R.isPunct(")") && R.cur().Kind != tok_end && R.cur().Kind != tok_eof) {
      if (R.cur().Kind == tok_name) {
        if (R.cur().Text != "in" && R.cur().Text != "out") {
          error(Line, "mode " + MD.Name + ": expected in or out, not " + R.cur().Text);
          R.skipToEnd();
          return;
        }
        MD.In.push_back(R.cur().Text == "in");
      } else if (!R.isPunct(",")) {
        error(Line, "mode " + MD.Name + ": expected in or out");
        R.skipToEnd();
        return;
      }
      R.advance();
    }
    if (!R.isPunct(")")) {
      error(Line, "mode " + MD.Name + ": expected )");
      R.skipToEnd();
      return;
    }
    R.advance();
    if (R.cur().Kind != tok_name || !parseDet(R.cur().Text, MD.D)) {
      error(Line, "mode " + MD.Name + ": expected a determinism (det, semidet, multi, nondet, cc_multi, cc_nondet, failure, or erroneous)");
      R.skipToEnd();
      return;
    }
    R.advance();
    if (!end()) {
      return;
    }
    M->ModeDecls.push_back(MD);
  }

  bool ForeignSeen = false; // the warning is given once for a module

  // foreign [native] "symbol" name [(in, out, ...)] [det] : type.
  // native: the symbol takes numbers as numbers (see PredDecl::ForeignNative)
  // The older form of an extern runtime block
  void foreignDecl(int Line) {
    if (!ForeignSeen) {
      ForeignSeen = true;
      LogWarningAt(File, Line, "'foreign' is deprecated: declare the function in an extern block (reference, section 4)");
    }
    bool Native = false;
    if (R.cur().Kind == tok_name && R.cur().Text == "native") {
      Native = true;
      R.advance();
    }
    if (R.cur().Kind != tok_string) {
      error(Line, "foreign expects the runtime symbol as a string");
      R.skipToEnd();
      return;
    }
    std::string Sym = R.cur().Text;
    R.advance();
    if (R.cur().Kind != tok_name) {
      error(Line, "foreign expects a name");
      R.skipToEnd();
      return;
    }
    std::string N = R.cur().Text;
    R.advance();
    std::vector<Mode> Modes;
    bool HasModes = false;
    if (R.isPunct("(")) {
      HasModes = true;
      R.advance();
      while (!R.isPunct(")") && R.cur().Kind != tok_end && R.cur().Kind != tok_eof) {
        if (R.cur().Kind == tok_name) {
          Mode Md;
          Md.In = R.cur().Text != "out";
          Modes.push_back(Md);
        }
        R.advance();
      }
      R.advance();
    }
    Det D = Det::Det;
    if (R.cur().Kind == tok_name && R.cur().Text != ":") {
      if (!parseDet(R.cur().Text, D)) {
        error(Line, "unknown determinism " + R.cur().Text);
      }
      R.advance();
    }
    if (!R.isName(":")) {
      error(Line, "foreign " + N + ": expected ':' and a type");
      R.skipToEnd();
      return;
    }
    R.advance();
    TermP TT = rest();
    if (!TT || !end()) {
      return;
    }
    std::map<std::string, int> Vars;
    TypeP Ty = parseType(TT, Vars);
    if (!Ty) {
      error(Line, "bad type " + TT->str());
      return;
    }
    if (Ty->K == Type::Con || Ty->K == Type::Var) {
      Ty = Type::func({Ty}); // a constant: a function of no arguments
    }
    if (Ty->K == Type::Pred && !HasModes) {
      for (size_t I = 0; I < Ty->Args.size(); ++I) {
        Modes.push_back(Mode{true, nullptr});
      }
      HasModes = true;
    }
    PredDecl *P = addPred(N, Ty, Line, Sym, Modes, D, HasModes);
    if (P && Native) {
      if (Ty->K != Type::Func && Ty->K != Type::Pred) {
        error(Line, "foreign native " + N + ": expected a predicate or a function");
      }
      P->ForeignNative = true;
    }
  }

  // ---- extern blocks ---------------------------------------------------------
  //   extern c|cpp "header", ... [link "library", ...] [source "file", ...] {
  //     kind db = "sqlite3 *".
  //     func hypot real -> real -> real.              calls hypot
  //     func length counter -> int = "$1->length()".  $1, $2, ...: the arguments
  //     type db_open (in, out) string -> db -> o = "SQLITE_OK == sqlite3_open".
  //   }
  //   extern runtime { func + int -> int -> int = "edoxa_int_add". }
  // names functions of the runtime, int32_t f(edoxaTerm **args), without any glue
  static constexpr int Runtime = -1; // instead of the number of a block

  // The functions of the runtime with an entry f_n that takes numbers as numbers
  static bool nativeRuntime(const std::string &Sym) {
    static const std::set<std::string> S = {"edoxa_str_length", "edoxa_str_sub", "edoxa_str_index",
                                            "edoxa_str_index_from", "edoxa_str_byte"};
    return S.count(Sym);
  }

  bool strings(std::vector<std::string> &Out, const char *What) {
    for (;;) {
      if (R.cur().Kind != tok_string) {
        error(R.cur().Line, std::string("extern: expected ") + What + " as a string, found '" + R.cur().Text + "'");
        return false;
      }
      Out.push_back(R.cur().Text);
      R.advance();
      if (!R.isPunct(",")) {
        return true;
      }
      R.advance();
    }
  }

  // (in, out, free, ...)   free: an input that the C code frees
  bool externModes(std::vector<Mode> &Modes, std::vector<bool> &Frees) {
    R.advance();
    while (!R.isPunct(")")) {
      if (!R.isName("in") && !R.isName("out") && !R.isName("free")) {
        error(R.cur().Line, "expected in, out or free, found '" + R.cur().Text + "'");
        return false;
      }
      Mode Md;
      Md.In = !R.isName("out");
      Modes.push_back(Md);
      Frees.push_back(R.isName("free"));
      R.advance();
      if (R.isPunct(",")) {
        R.advance();
      }
    }
    R.advance();
    return true;
  }

  void externItem(int Block) {
    int Line = R.cur().Line;
    std::string K = R.cur().Text, Code;
    if (R.cur().Kind != tok_name || (K != "kind" && K != "type" && K != "func")) {
      error(Line, "an extern block contains kind, type and func declarations, not '" + K + "'");
      R.skipToEnd();
      return;
    }
    R.advance();
    if (K == "kind") {
      if (Block == Runtime) {
        error(Line, "a kind of the runtime has no C type: declare it outside the extern block");
        R.skipToEnd();
        return;
      }
      std::vector<std::string> Ns = names();
      if (Ns.size() != 1 || !R.isName("=") || R.peek(1).Kind != tok_string) {
        error(Line, "a kind in an extern block needs its C type: kind name = \"type *\".");
        R.skipToEnd();
        return;
      }
      R.advance();
      Code = R.cur().Text;
      R.advance();
      std::string Free;
      if (R.isName("free") && R.peek(1).Kind == tok_string) {
        R.advance();
        Free = R.cur().Text;
        R.advance();
      }
      if (!end()) {
        return;
      }
      if (M->findType(Ns[0], 0)) {
        error(Line, "kind " + Ns[0] + " is declared twice");
        return;
      }
      auto T = std::make_unique<TypeDef>();
      T->Name = Ns[0];
      T->Module = M->Name;
      T->K = TypeDef::Abstract;
      T->Exported = true;
      T->CType = Code;
      T->CFree = Free;
      T->File = File;
      T->Line = Line;
      M->Types.push_back(std::move(T));
      return;
    }
    bool HasCode = R.takeDefinition(Code);
    std::vector<std::string> Ns = names();
    if (Ns.empty()) {
      R.skipToEnd();
      return;
    }
    if (HasCode && Ns.size() > 1) {
      error(Line, "C code can be given for one name at a time");
    }
    std::vector<Mode> Modes;
    std::vector<bool> Frees;
    Det D = Det::Semidet;
    bool HasModes = R.isPunct("(") && R.peek(1).Kind == tok_name && (R.peek(1).Text == "in" || R.peek(1).Text == "out" || R.peek(1).Text == "free") &&
                    R.peek(2).Kind == tok_punct && (R.peek(2).Text == "," || R.peek(2).Text == ")");
    if (HasModes) {
      if (!externModes(Modes, Frees)) {
        R.skipToEnd();
        return;
      }
      if (K == "func") {
        error(Line, "the modes of function " + Ns[0] + " are known: only predicates (type) state them");
      }
    }
    // the determinism, unless it is a kind of that name: type p det -> o
    Det Given;
    if (R.cur().Kind == tok_name && parseDet(R.cur().Text, Given) && !(R.peek(1).Kind == tok_name && R.peek(1).Text == "->")) {
      if (K == "func") {
        error(Line, "the determinism of function " + Ns[0] + " is known: only predicates (type) state it");
      } else if (Block != Runtime && Given != Det::Det && Given != Det::Semidet) {
        error(Line, "C code gives at most one solution: " + Ns[0] + " is det or semidet");
      }
      D = Given;
      R.advance();
    }
    TermP TT = rest();
    if (!TT || !end()) {
      return;
    }
    for (auto &N : Ns) {
      std::map<std::string, int> Vars;
      TypeP Ty = parseType(TT, Vars);
      if (!Ty) {
        error(Line, "bad type " + TT->str());
        return;
      }
      if ((K == "type") != (Ty->K == Type::Pred)) {
        error(Line, K == "type" ? "the type of " + N + " must end in o; declare a function with 'func'"
                                : "the type of function " + N + " ends in o: declare a predicate with 'type' instead");
        return;
      }
      if (Ty->K == Type::Pred && !HasModes) {
        Modes.assign(Ty->Args.size(), Mode{true, nullptr});
      } else if (Ty->K != Type::Pred) {
        if (Ty->K != Type::Func) {
          Ty = Type::func({Ty});
        }
        // a pointer may be NULL, which is failure
        const TypeP &Res = Ty->Args.back();
        D = Block == Runtime || (Res->K == Type::Con && (Res->Name == "int" || Res->Name == "real")) ? Det::Det
                                                                                                    : Det::Semidet;
      }
      if (Block == Runtime) {
        std::string Sym = HasCode ? Code : N;
        if (Sym.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos) {
          error(Line, "extern runtime: " + N + " needs the name of a function of the runtime, not '" + Sym + "'");
          return;
        }
        PredDecl *P = addPred(N, Ty, Line, Sym, Modes, D, Ty->K == Type::Pred);
        if (P) {
          P->ForeignNative = nativeRuntime(Sym);
        }
        continue;
      }
      std::string Sym = "edoxa_x_" + M->Name + "_" + std::to_string(M->Preds.size());
      PredDecl *P = addPred(N, Ty, Line, Sym, Modes, D, Ty->K == Type::Pred);
      if (P) {
        P->Extern = Block;
        P->ForeignNative = true;
        P->CCode = HasCode ? Code : N;
        P->Frees = Frees;
        P->Frees.resize(P->arity());
      }
    }
  }

  void externBlock(int Line) {
    Module::ExternBlock B;
    B.Line = Line;
    if (R.isName("runtime")) {
      R.advance();
      externItems(Runtime, Line);
      return;
    }
    B.C = R.cur().Text == "c";
    R.advance();
    bool Ok = strings(B.Headers, "a header");
    while (Ok && (R.isName("link") || R.isName("source"))) {
      bool Link = R.isName("link");
      R.advance();
      Ok = strings(Link ? B.Libs : B.Sources, Link ? "a library" : "a source file");
    }
    if (Ok && !R.isPunct("{")) {
      error(R.cur().Line, "extern: expected link, source or '{', found '" + R.cur().Text + "'");
      Ok = false;
    }
    if (!Ok) {
      R.skipToEnd();
      return;
    }
    M->Externs.push_back(B);
    externItems((int)M->Externs.size() - 1, Line);
  }

  // { item ... }
  void externItems(int Block, int Line) {
    R.advance();
    while (!R.isPunct("}") && !R.atEnd()) {
      externItem(Block);
    }
    if (R.atEnd()) {
      error(Line, "the extern block that begins here has no '}'");
      return;
    }
    R.advance();
    if (R.cur().Kind == tok_end) {
      R.advance();
    }
  }

  // ---- agent blocks ----------------------------------------------------------

  // agent name : PropType [receives MsgType] [uses t1, t2] { items }
  void agentBlock(bool IsTemplate, int Line) {
    R.InAgent = true;
    TermP H = R.parseTerm(1199);
    R.InAgent = false;
    if (!H || !R.isPunct("{")) {
      error(Line, "expected an agent header: agent name : type [receives type] [uses names] {");
      R.skipToEnd();
      return;
    }
    R.advance();
    AgentSpec A;
    A.IsTemplate = IsTemplate;
    A.Line = Line;
    if (H->is("uses", 2)) {
      std::vector<TermP> Us;
      flattenOp(H->Args[1], ",", Us);
      for (auto &U : Us) {
        A.Uses.push_back(U->Name);
      }
      H = H->Args[0];
    }
    if (H->is("receives", 2)) {
      A.MsgType = H->Args[1];
      H = H->Args[0];
    }
    if (!H->is(":", 2) || !H->Args[0]->isAtom()) {
      error(Line, "expected 'name : type' in the agent header");
      A.Name = "?";
      A.PropType = Term::atom("int", Line);
    } else {
      A.Name = H->Args[0]->Name;
      A.PropType = H->Args[1];
    }
    for (auto &U : A.Uses) {
      auto It = Templates.find(U);
      if (It == Templates.end()) {
        error(Line, "unknown template " + U + " (a template must precede its use)");
        continue;
      }
      const AgentSpec &T = It->second;
      if (!A.MsgType && T.MsgType) {
        A.MsgType = T.MsgType; // the template's message type, unless the agent has its own
      }
      for (auto &X : T.Beliefs) put(A.Beliefs, X.first, X.second);
      for (auto &X : T.Actions) put(A.Actions, X.first, X.second);
      for (auto &X : T.Desires) put(A.Desires, X.first, X.second);
      for (auto &X : T.Values) put(A.Values, X.first, X.second);
      for (auto &X : T.Intentions) put(A.Intentions, X.first, X.second);
      for (auto &X : T.Methods) put(A.Methods, X.first, X.second);
      for (auto &X : T.Norms.Norms) putNorm(A.Norms, X.second);
      A.Norms.Precs.insert(A.Norms.Precs.end(), T.Norms.Precs.begin(), T.Norms.Precs.end());
      A.Norms.PrecLines.insert(A.Norms.PrecLines.end(), T.Norms.PrecLines.begin(), T.Norms.PrecLines.end());
      A.Norms.Basics.insert(A.Norms.Basics.end(), T.Norms.Basics.begin(), T.Norms.Basics.end());
      A.Moments.insert(A.Moments.end(), T.Moments.begin(), T.Moments.end());
      A.Obeys.insert(A.Obeys.end(), T.Obeys.begin(), T.Obeys.end());
      A.Prefers.insert(A.Prefers.end(), T.Prefers.begin(), T.Prefers.end());
      A.Handlers.insert(A.Handlers.end(), T.Handlers.begin(), T.Handlers.end());
    }
    bool OwnPrefers = false;
    size_t OwnHandlers = 0;
    R.InAgent = true;
    while (!R.isPunct("}") && !R.atEnd()) {
      TermP Item = R.readClause();
      if (Item) {
        agentItem(A, Item, OwnPrefers, OwnHandlers);
      }
    }
    R.InAgent = false;
    if (!R.isPunct("}")) {
      error(Line, "missing '}' at the end of the agent block");
      return;
    }
    R.advance();
    if (R.cur().Kind == tok_end) {
      R.advance();
    }
    HasAgents = true;
    if (IsTemplate) {
      Templates[A.Name] = A;
    } else {
      Agents.push_back(A);
    }
  }

  // Read the items of a block up to '}'; false if the '}' is missing
  template <class F> bool blockItems(int Line, const char *What, F Each) {
    while (!R.isPunct("}") && !R.atEnd()) {
      TermP Item = R.readClause();
      if (Item) {
        Each(Item);
      }
    }
    R.InAgent = false;
    R.InModel = false;
    if (!R.isPunct("}")) {
      error(Line, std::string("missing '}' at the end of the ") + What + " block");
      return false;
    }
    R.advance();
    if (R.cur().Kind == tok_end) {
      R.advance();
    }
    return true;
  }

  // ---- system blocks: Kelsenian normative systems (module kelsen) ------------

  // system name : PropType { basic ..., norm ..., precedence ... }
  void systemBlock(int Line) {
    R.InAgent = true;
    TermP H = R.parseTerm(1199);
    R.InAgent = false;
    if (!H || !R.isPunct("{") || !H->is(":", 2) || !H->Args[0]->isAtom()) {
      error(Line, "expected a system header: system name : type {");
      R.skipToEnd();
      return;
    }
    R.advance();
    SystemSpec S;
    S.Name = H->Args[0]->Name;
    S.PropType = H->Args[1];
    S.Line = Line;
    R.InAgent = true;
    if (blockItems(Line, "system", [&](const TermP &Item) {
          if (!normItem(S.Norms, Item)) {
            error(Item->Line, "unknown system item: " + Item->str() + " (expected basic, norm or precedence)");
          }
        })) {
      Systems.push_back(S);
    }
  }

  // name O:  lorder(Norms, Precedence, Links, BasicNorms)
  void generateSystem(const SystemSpec &S) {
    int L = S.Line;
    std::map<std::string, int> Vars;
    TypeP Prop = parseType(S.PropType, Vars);
    if (!Prop) {
      error(L, "bad proposition type " + S.PropType->str());
      return;
    }
    addPred(S.Name, Type::pred({Type::con("lorder", {Prop})}), L, "", {}, Det::Det, false);
    Clauses.push_back({Term::app(S.Name, {orderTerm(S.Norms, S.Name, L)}, L), L});
    // name_model Ks F M :- name O, kelsen_model O Ks F M.   (the system as an
    // IHL model, for the agents Ks)
    std::string Mdl = S.Name + "_model";
    addPred(Mdl,
            Type::pred({Type::con("list", {Type::con("agent", {Prop})}), Type::con("kframe"), Type::con("ihl_model")}),
            L, "", {}, Det::Det, false);
    TermP OV = Term::var("O", L), KsV = Term::var("Ks", L), FV = Term::var("F", L), MV = Term::var("M", L);
    Clauses.push_back({Term::app(":-", {Term::app(Mdl, {KsV, FV, MV}, L),
                                        Term::app(",", {Term::app(S.Name, {OV}, L),
                                                        Term::app("kelsen_model", {OV, KsV, FV, MV}, L)},
                                                  L)},
                                 L),
                       L});
  }

  // Every norm named in precedence, under or upon is declared in some block of the
  // module (or is a basic norm)
  void checkNorms() {
    std::set<std::string> Known;
    std::vector<const NormSet *> Sets;
    for (auto &S : Systems) {
      Sets.push_back(&S.Norms);
    }
    for (auto &A : Agents) {
      Sets.push_back(&A.Norms);
    }
    for (auto *S : Sets) {
      for (auto &N : S->Norms) {
        Known.insert(N.first);
      }
      Known.insert(S->Basics.begin(), S->Basics.end());
    }
    for (auto *S : Sets) {
      for (auto &N : S->Norms) {
        for (auto &U : N.second.Under) {
          if (!Known.count(U)) {
            error(N.second.Line, "norm " + N.first + " is under " + U + ", which is not a norm or basic norm");
          }
        }
        for (auto &U : N.second.Upon) {
          if (!Known.count(U) || std::find(S->Basics.begin(), S->Basics.end(), U) != S->Basics.end()) {
            error(N.second.Line, "norm " + N.first + " is upon " + U + ", which is not a norm");
          }
        }
      }
      for (size_t I = 0; I < S->Precs.size(); ++I) {
        for (auto &X : {S->Precs[I].first, S->Precs[I].second}) {
          if (!Known.count(X)) {
            error(S->PrecLines[I], "precedence names " + X + ", which is not a norm or basic norm");
          }
        }
      }
    }
  }

  // ---- model blocks: models of intuitionistic hybrid logic (module ihl) -----

  ModelState *findState(ModelSpec &Mo, const std::string &N) {
    for (auto &S : Mo.States) {
      if (S.Name == N) {
        return &S;
      }
    }
    return nullptr;
  }

  // The worlds (and pairs) of a state: its own and those of the states it
  // extends, so that everything grows along the order
  template <class T> void inherit(ModelSpec &Mo, const ModelState &S, std::vector<T> ModelState::*Field,
                                  std::vector<T> &Out) {
    for (auto &P : S.Parents) {
      if (ModelState *Q = findState(Mo, P)) {
        inherit(Mo, *Q, Field, Out);
      }
    }
    for (auto &X : S.*Field) {
      if (std::find(Out.begin(), Out.end(), X) == Out.end()) {
        Out.push_back(X);
      }
    }
  }
  std::vector<std::string> worldsOf(ModelSpec &Mo, const ModelState &S) {
    std::vector<std::string> Ws;
    inherit(Mo, S, &ModelState::Worlds, Ws);
    return Ws;
  }

  // model name { items }
  //   state s [extends s1, s2] [knows w1, w2].
  //   w1 sees w2, ... in s.      same w1, w2 in s.      holds p at w1, w2 in s.
  //   nominal a = w, ...         formula name : F.
  void modelBlock(int Line) {
    if (R.cur().Kind != tok_name) {
      error(Line, "expected a model header: model name {");
      R.skipToEnd();
      return;
    }
    ModelSpec Mo;
    Mo.Name = R.cur().Text;
    Mo.Line = Line;
    R.advance();
    if (!R.isPunct("{")) {
      error(Line, "expected '{' after model " + Mo.Name);
      R.skipToEnd();
      return;
    }
    R.advance();
    R.InModel = true;
    std::vector<std::pair<std::string, TermP>> RawFormulas;
    if (!blockItems(Line, "model", [&](const TermP &Item) { modelItem(Mo, Item, RawFormulas); })) {
      return;
    }
    std::set<std::string> Noms;
    for (auto &N : Mo.Nominals) {
      Noms.insert(N.first);
    }
    for (auto &F : RawFormulas) {
      Mo.Formulas.push_back({F.first, ihlFormula(F.second, Noms)});
    }
    Models.push_back(Mo);
  }

  void modelItem(ModelSpec &Mo, const TermP &Item, std::vector<std::pair<std::string, TermP>> &RawFormulas) {
    int L = Item->Line;
    // state s [extends ...] [knows ...]
    {
      TermP T = Item;
      std::vector<std::string> Knows;
      if (T->is("knows", 2)) {
        Knows = nameList(T->Args[1], ",");
        T = T->Args[0];
      }
      if (T->is("state", 1)) {
        ModelState S;
        S.Line = L;
        TermP X = T->Args[0];
        if (X->is("extends", 2)) {
          S.Parents = nameList(X->Args[1], ",");
          X = X->Args[0];
        }
        S.Name = nameOf(X);
        S.Worlds = Knows;
        if (findState(Mo, S.Name)) {
          error(L, "the state " + S.Name + " is declared twice");
          return;
        }
        for (auto &P : S.Parents) {
          if (!findState(Mo, P)) {
            error(L, "state " + S.Name + " extends " + P + ", which is not declared before it");
          }
        }
        Mo.States.push_back(S);
        return;
      }
    }
    // ... in s
    if (Item->is("in", 2)) {
      std::string SN = nameOf(Item->Args[1]);
      ModelState *S = findState(Mo, SN);
      if (!S) {
        error(L, "unknown state " + SN);
        return;
      }
      std::vector<std::string> Ws = worldsOf(Mo, *S);
      auto known = [&](const std::string &W) {
        if (std::find(Ws.begin(), Ws.end(), W) == Ws.end()) {
          error(L, W + " is not a world of the state " + SN);
          return false;
        }
        return true;
      };
      TermP B = Item->Args[0];
      if (B->is("same", 1)) {
        std::vector<std::string> Xs = nameList(B->Args[0], ",");
        for (size_t I = 0; I + 1 < Xs.size(); ++I) {
          if (known(Xs[I]) && known(Xs[I + 1])) {
            S->Same.push_back({Xs[I], Xs[I + 1]});
          }
        }
        return;
      }
      if (B->is("holds", 1) && B->Args[0]->is("at", 2)) {
        std::string P = nameOf(B->Args[0]->Args[0]);
        for (auto &W : nameList(B->Args[0]->Args[1], ",")) {
          if (known(W)) {
            S->Val.push_back({P, W});
          }
        }
        return;
      }
      std::vector<TermP> Xs;
      flattenOp(B, ",", Xs);
      for (auto &X : Xs) {
        if (!X->is("sees", 2)) {
          error(L, "expected 'w1 sees w2, ... in s', 'same w1, w2 in s' or 'holds p at w1, ... in s'");
          return;
        }
        std::string D = nameOf(X->Args[0]), E = nameOf(X->Args[1]);
        if (known(D) && known(E)) {
          S->Sees.push_back({D, E});
        }
      }
      return;
    }
    // nominal a = w, ...: a world of every state
    if (Item->is("nominal", 1)) {
      std::vector<TermP> Xs;
      flattenOp(Item->Args[0], ",", Xs);
      for (auto &X : Xs) {
        if (!X->is("=", 2)) {
          error(L, "expected 'nominal a = w, ...'");
          continue;
        }
        std::string A = nameOf(X->Args[0]), W = nameOf(X->Args[1]);
        for (auto &S : Mo.States) {
          std::vector<std::string> Ws = worldsOf(Mo, S);
          if (std::find(Ws.begin(), Ws.end(), W) == Ws.end()) {
            error(L, "the nominal " + A + " names " + W + ", which is not a world of the state " + S.Name);
          }
        }
        Mo.Nominals.push_back({A, W});
      }
      return;
    }
    // formula name : F
    if (Item->is(":", 2) && Item->Args[0]->is("formula", 1)) {
      RawFormulas.push_back({nameOf(Item->Args[0]->Args[0]), Item->Args[1]});
      return;
    }
    error(L, "unknown model item: " + Item->str() + " (expected state, sees, same, holds, nominal or formula)");
  }

  // A formula of IHL (kind ihf, module ihl):
  //   p   a (a declared nominal)   top   bot   F and G   F or G   F implies G
  //   not F   box F   dia F   @a F   single p (the operator Q)
  TermP ihlFormula(const TermP &T, const std::set<std::string> &Noms) {
    int L = T->Line;
    auto f = [&](const TermP &X) { return ihlFormula(X, Noms); };
    static const std::map<std::string, std::string> Bin = {{"and", "iand"}, {"or", "ior"}, {"implies", "iimp"}};
    static const std::map<std::string, std::string> Un = {{"not", "ineg"}, {"box", "ibox"}, {"dia", "idia"}};
    if (T->K == Term::Functor && T->Args.size() == 2 && Bin.count(T->Name)) {
      return Term::app(Bin.at(T->Name), {f(T->Args[0]), f(T->Args[1])}, L);
    }
    if (T->K == Term::Functor && T->Args.size() == 1 && Un.count(T->Name)) {
      return Term::app(Un.at(T->Name), {f(T->Args[0])}, L);
    }
    if (T->is("single", 1)) {
      return Term::app("isingle", {str(nameOf(T->Args[0]), L)}, L);
    }
    // @a: the nominal a;  @a F: F at the world a names
    if ((T->is("@", 1) || T->is("@", 2)) && T->Args[0]->isAtom()) {
      std::string A = T->Args[0]->Name;
      if (!Noms.count(A)) {
        error(L, A + " in @" + A + " is not a declared nominal");
      }
      if (T->Args.size() == 1) {
        return Term::app("inom", {str(A, L)}, L);
      }
      return Term::app("iat", {str(A, L), f(T->Args[1])}, L);
    }
    if (T->isAtom("top")) {
      return Term::atom("itop", L);
    }
    if (T->isAtom("bot")) {
      return Term::atom("ibot", L);
    }
    if (T->isAtom()) {
      return Term::app(Noms.count(T->Name) ? "inom" : "iprop", {str(T->Name, L)}, L);
    }
    error(L, "not a formula of intuitionistic hybrid logic: " + T->str());
    return Term::atom("itop", L);
  }

  // name M: ihl(Order, States, Assignment);  name_formula Name F
  void generateModel(ModelSpec &Mo) {
    int L = Mo.Line;
    auto pr = [&](const std::string &A, const std::string &B) {
      return Term::app("pr", {str(A, L), str(B, L)}, L);
    };
    auto prs = [&](const std::vector<std::pair<std::string, std::string>> &Xs) {
      std::vector<TermP> Out;
      for (auto &X : Xs) {
        Out.push_back(pr(X.first, X.second));
      }
      return mkList(Out, nullptr, L);
    };
    std::vector<TermP> Order, States;
    for (auto &S : Mo.States) {
      for (auto &P : S.Parents) {
        Order.push_back(pr(P, S.Name));
      }
      std::vector<std::string> Ws = worldsOf(Mo, S);
      std::vector<std::pair<std::string, std::string>> Same, Sees, Val;
      inherit(Mo, S, &ModelState::Same, Same);
      inherit(Mo, S, &ModelState::Sees, Sees);
      inherit(Mo, S, &ModelState::Val, Val);
      std::vector<TermP> WTs;
      for (auto &W : Ws) {
        WTs.push_back(str(W, L));
      }
      States.push_back(Term::app("kstate", {str(S.Name, L), mkList(WTs, nullptr, L), prs(Same), prs(Sees), prs(Val)}, L));
    }
    addPred(Mo.Name, Type::pred({Type::con("ihl_model")}), L, "", {}, Det::Det, false);
    Clauses.push_back({Term::app(Mo.Name, {Term::app("ihl", {mkList(Order, nullptr, L), mkList(States, nullptr, L),
                                                               prs(Mo.Nominals)},
                                                     L)},
                                 L),
                       L});
    std::string FN = Mo.Name + "_formula";
    addPred(FN, Type::pred({Type::con("string"), Type::con("ihf")}), L, "", {}, Det::Det, false);
    for (auto &F : Mo.Formulas) {
      Clauses.push_back({Term::app(FN, {str(F.first, L), F.second}, L), L});
    }
  }

  static TermP real(double X, int Line) { return Term::floating(X, Line); }
  static TermP str(const std::string &S, int Line) { return Term::string(S, Line); }

  std::string nameOf(const TermP &T) {
    if ((T->K == Term::Functor && T->Args.empty()) || T->K == Term::String) {
      return T->Name;
    }
    error(T->Line, "expected a name, found " + T->str());
    return "?";
  }

  double number(const TermP &T) {
    if (T->K == Term::Float) {
      return T->F;
    }
    if (T->K == Term::Int) {
      return (double)T->I;
    }
    error(T->Line, "expected a number, found " + T->str());
    return 0;
  }

  Converter Conv{""};

  // p, not p, p >= 0.5, p =< -0.5
  TermP conds(const TermP &T) {
    std::vector<TermP> Cs, Out;
    if (T) {
      flattenOp(T, ",", Cs);
    }
    for (auto &C : Cs) {
      int L = C->Line;
      if (C->is("not", 1)) {
        Out.push_back(Term::app("cond", {Conv.term(C->Args[0]), real(-1, L)}, L));
      } else if (C->is(">=", 2) || C->is("=<", 2)) {
        Out.push_back(Term::app("cond", {Conv.term(C->Args[0]), real(number(C->Args[1]), L)}, L));
      } else {
        Out.push_back(Term::app("cond", {Conv.term(C), real(1, L)}, L));
      }
    }
    return mkList(Out, nullptr, T ? T->Line : 0);
  }

  // The condition of a desire, as a goal formula (kind formula, module agents):
  //   p            lit p 1.0           p >= 0.5 / p =< -0.5   lit p x
  //   not p        lit p -1.0          not F                  neg F
  //   F, G         all_of [F, G]       F ; G                  any_of [F, G]
  //   some X\ F    check (W\ sigma X\ true_in W F)   (some instance is known)
  //   check G      check G             G : list (belief P) -> o
  int FormulaCounter = 0;
  static bool formulaOp(const TermP &T) {
    return T->is(",", 2) || T->is(";", 2) || T->is("not", 1) || T->is("some", 1) || T->is("check", 1);
  }
  TermP formula(const TermP &T) {
    int L = T ? T->Line : 0;
    if (!T) {
      return Term::app("all_of", {Term::atom("nil", L)}, L);
    }
    if (T->is(",", 2) || T->is(";", 2)) {
      std::vector<TermP> Parts, Fs;
      flattenOp(T, T->Name.c_str(), Parts);
      for (auto &P : Parts) {
        Fs.push_back(formula(P));
      }
      return Term::app(T->Name == "," ? "all_of" : "any_of", {mkList(Fs, nullptr, L)}, L);
    }
    if (T->is("not", 1)) {
      if (formulaOp(T->Args[0]) || T->Args[0]->is(">=", 2) || T->Args[0]->is("=<", 2)) {
        return Term::app("neg", {formula(T->Args[0])}, L);
      }
      return Term::app("lit", {T->Args[0], real(-1, L)}, L);
    }
    if (T->is(">=", 2) || T->is("=<", 2)) {
      return Term::app("lit", {T->Args[0], real(number(T->Args[1]), L)}, L);
    }
    if (T->is("some", 1) && T->Args[0]->is("\\", 2)) {
      TermP W = Term::var("W$f" + std::to_string(++FormulaCounter), L);
      TermP Inner = Term::app("true_in", {W, formula(T->Args[0]->Args[1])}, L);
      TermP Ex = Term::app("sigma", {Term::app("\\", {T->Args[0]->Args[0], Inner}, L)}, L);
      return Term::app("check", {Term::app("\\", {W, Ex}, L)}, L);
    }
    if (T->is("check", 1)) {
      return T;
    }
    return Term::app("lit", {T, real(1, L)}, L);
  }

  // p, not p, p = 0.5
  TermP effects(const TermP &T) {
    std::vector<TermP> Es, Out;
    if (T) {
      flattenOp(T, ",", Es);
    }
    for (auto &E : Es) {
      int L = E->Line;
      if (E->is("not", 1)) {
        Out.push_back(Term::app("effect", {Conv.term(E->Args[0]), real(-1, L)}, L));
      } else if (E->is("=", 2)) {
        Out.push_back(Term::app("effect", {Conv.term(E->Args[0]), real(number(E->Args[1]), L)}, L));
      } else {
        Out.push_back(Term::app("effect", {Conv.term(E), real(1, L)}, L));
      }
    }
    return mkList(Out, nullptr, T ? T->Line : 0);
  }

  void belief(std::vector<std::pair<std::string, TermP>> &Beliefs, const TermP &B, double Default) {
    int L = B->Line;
    TermP P = B;
    double C = Default;
    if (B->is("not", 1)) {
      P = B->Args[0];
      C = -1;
    } else if (B->is("unknown", 1)) {
      P = B->Args[0];
      C = 0;
    } else if (B->is("=", 2)) {
      P = B->Args[0];
      C = number(B->Args[1]);
    }
    put(Beliefs, P->str(), Term::app("belief", {Conv.term(P), real(C, L)}, L));
  }

  // ---- norms (system blocks and agent blocks) --------------------------------

  static void putNorm(NormSet &S, const NormItem &N) {
    for (auto &X : S.Norms) {
      if (X.first == N.Id) {
        X.second = N;
        return;
      }
    }
    S.Norms.push_back({N.Id, N});
  }

  std::vector<std::string> nameList(const TermP &T, const char *Op) {
    std::vector<TermP> Xs;
    std::vector<std::string> Out;
    flattenOp(T, Op, Xs);
    for (auto &X : Xs) {
      Out.push_back(nameOf(X));
    }
    return Out;
  }

  // basic n1, n2.   precedence n1 > n2 > n3.
  // norm Id obliges|permits|forbids Target [when Cond] [upon Delict, ...] [under Authorising, ...].
  //   Target: a formula (ought-to-be), or Who does Action (ought-to-do), with
  //   Who a name, a list of names, or anyone, and Action a name, or a formula of
  //   names in parentheses: (a ; b), (a, b), (not a). With upon, the norm is a
  //   sanction: it applies once one of the norms named has been broken.
  //   Who does A within N after C: a norm with a deadline, with an instance each
  //   time C is done (without after: from the beginning of the period; without
  //   within: to its end)
  bool normItem(NormSet &S, const TermP &Item) {
    int L = Item->Line;
    if (Item->is("basic", 1)) {
      for (auto &N : nameList(Item->Args[0], ",")) {
        if (std::find(S.Basics.begin(), S.Basics.end(), N) == S.Basics.end()) {
          S.Basics.push_back(N);
        }
      }
      return true;
    }
    if (Item->is("precedence", 1)) {
      std::vector<std::string> Ns = nameList(Item->Args[0], ">");
      if (Ns.size() < 2) {
        error(L, "precedence needs at least two norms: precedence n1 > n2");
      }
      for (size_t I = 0; I + 1 < Ns.size(); ++I) {
        S.Precs.push_back({Ns[I], Ns[I + 1]});
        S.PrecLines.push_back(L);
      }
      return true;
    }
    TermP T = Item, When, Costing;
    std::vector<std::string> Under, Upon;
    if (T->is("under", 2)) {
      Under = nameList(T->Args[1], ",");
      T = T->Args[0];
    }
    if (T->is("costing", 2)) {
      Costing = T->Args[1];
      T = T->Args[0];
    }
    if (T->is("upon", 2)) {
      Upon = nameList(T->Args[1], ",");
      T = T->Args[0];
    }
    if (T->is("when", 2)) {
      When = T->Args[1];
      T = T->Args[0];
    }
    if (!T->is("norm", 1)) {
      return false;
    }
    TermP B = T->Args[0];
    if (!(B->is("obliges", 2) || B->is("permits", 2) || B->is("forbids", 2))) {
      error(L, "a norm is 'norm Id obliges|permits|forbids Target [when Condition] [upon Norm] [costing N] "
               "[under Norm]'");
      return true;
    }
    NormItem N;
    N.Id = nameOf(B->Args[0]);
    N.Modality = B->Name == "obliges" ? "obliged" : B->Name == "permits" ? "permitted" : "forbidden";
    N.Target = B->Args[1];
    N.Cond = When;
    N.Under = Under;
    N.Upon = Upon;
    N.Line = L;
    if (Costing) {
      if (Costing->K == Term::Int && Costing->I >= 0) {
        N.Cost = Costing->I;
      } else {
        error(L, "costing takes a number, 0 or more: what breaking the norm costs, not " + Costing->str());
      }
      if (N.Modality == "permitted") {
        error(L, "a permission cannot be broken: costing goes with obliges and forbids");
      }
    }
    putNorm(S, N);
    return true;
  }

  // A formula of actions (kind formula string, module agents): lit "a" 1.0, ...
  TermP actFormula(const TermP &T) {
    int L = T->Line;
    if (T->is(",", 2) || T->is(";", 2)) {
      std::vector<TermP> Parts, Fs;
      flattenOp(T, T->Name.c_str(), Parts);
      for (auto &P : Parts) {
        Fs.push_back(actFormula(P));
      }
      return Term::app(T->Name == "," ? "all_of" : "any_of", {mkList(Fs, nullptr, L)}, L);
    }
    if (T->is("not", 1)) {
      return T->Args[0]->isAtom() ? Term::app("lit", {str(nameOf(T->Args[0]), L), real(-1, L)}, L)
                                  : Term::app("neg", {actFormula(T->Args[0])}, L);
    }
    if (!T->isAtom()) {
      error(L, "after does: the name of an action, or (a ; b), (a, b), (not a): " + T->str());
      return Term::app("all_of", {Term::atom("nil", L)}, L);
    }
    return Term::app("lit", {str(nameOf(T), L), real(1, L)}, L);
  }

  // norm(Id, System, Addressees, Modality, Target, Condition)   (module kelsen)
  TermP normTerm(const NormItem &N, const std::string &Sys) {
    int L = N.Line;
    std::vector<TermP> Addr;
    TermP Target;
    // Who does A [within N] [after C]: the deadline and the action that starts it
    TermP Does = N.Target, Trigger, Within;
    if (Does->is("after", 2)) {
      Trigger = Does->Args[1];
      Does = Does->Args[0];
      if (Trigger->is("within", 2)) { // written: does A after C within N
        Within = Trigger->Args[1];
        Trigger = Trigger->Args[0];
      }
    }
    if (Does->is("within", 2)) {
      Within = Does->Args[1];
      Does = Does->Args[0];
    }
    bool Timed = Trigger || Within;
    if (Timed && !Does->is("does", 2)) {
      error(L, "within and after are about actions: 'Who does Action within N after Action'");
      Timed = false;
    }
    if (Does->is("does", 2)) {
      TermP Who = Does->Args[0];
      if (Who->is("::", 2) || Who->isAtom()) {
        if (!(Who->isAtom() && (Who->Name == "anyone" || Who->Name == "nil"))) {
          TermP Cur = Who;
          while (Cur->is("::", 2)) {
            Addr.push_back(str(nameOf(Cur->Args[0]), L));
            Cur = Cur->Args[1];
          }
          if (Cur->isAtom() && Cur->Name != "nil") {
            Addr.push_back(str(nameOf(Cur), L));
          }
        }
      } else {
        error(L, "the addressees of a norm are a name, a list of names, or anyone: " + Who->str());
      }
      TermP Act = Does->Args[1];
      if (Timed) {
        long long Dl = 0;
        if (Within) {
          if (Within->K == Term::Int && Within->I > 0) {
            Dl = Within->I;
          } else {
            error(L, "within takes a number of actions greater than 0: " + Within->str());
          }
        }
        if (!Act->isAtom() || (Trigger && !Trigger->isAtom())) {
          error(L, "a norm with within or after is about one action, after one action, not " +
                       (!Act->isAtom() ? Act : Trigger)->str());
        } else if (N.Modality == "permitted") {
          error(L, "a permission has no deadline: within and after go with obliges and forbids");
        }
        Target = Term::app("timed", {str(Trigger && Trigger->isAtom() ? nameOf(Trigger) : "", L),
                                     str(Act->isAtom() ? nameOf(Act) : "", L), Term::integer(Dl, L)},
                           L);
      } else {
        Target = Act->isAtom() ? Term::app("to_do", {str(nameOf(Act), L)}, L)
                               : Term::app("to_act", {actFormula(Act)}, L);
      }
    } else {
      Target = Term::app("to_be", {Conv.term(formula(N.Target))}, L);
    }
    if (!N.Upon.empty()) {
      std::vector<TermP> Ds;
      for (auto &D : N.Upon) {
        Ds.push_back(str(D, L));
      }
      Target = Term::app("upon", {mkList(Ds, nullptr, L), Target}, L);
    }
    return Term::app("norm", {str(N.Id, L), str(Sys, L), mkList(Addr, nullptr, L), Term::atom(N.Modality, L),
                              Target, Conv.term(formula(N.Cond)), Term::integer(N.Cost, L)},
                     L);
  }

  // lorder(Norms, Precedence, Links, BasicNorms)   (module kelsen)
  TermP orderTerm(const NormSet &S, const std::string &Sys, int L) {
    std::vector<TermP> Ns, Ps, Ls, Bs;
    auto pr = [&](const std::string &A, const std::string &B) {
      return Term::app("pr", {str(A, L), str(B, L)}, L);
    };
    for (auto &X : S.Norms) {
      Ns.push_back(normTerm(X.second, Sys));
      for (auto &U : X.second.Under) {
        Ls.push_back(pr(U, X.first));
      }
    }
    for (auto &P : S.Precs) {
      Ps.push_back(pr(P.first, P.second));
    }
    for (auto &B : S.Basics) {
      Bs.push_back(pr(B, Sys));
    }
    return Term::app("lorder", {mkList(Ns, nullptr, L), mkList(Ps, nullptr, L), mkList(Ls, nullptr, L),
                                mkList(Bs, nullptr, L)},
                     L);
  }

  void agentItem(AgentSpec &A, const TermP &Item, bool &OwnPrefers, size_t &OwnHandlers) {
    int L = Item->Line;
    TermP Head = Item->is(":-", 2) ? Item->Args[0] : Item;
    // on Msg Self NewSelf :- Body   (the agent's own handlers come first)
    if (Head->Name == "on") {
      A.Handlers.insert(A.Handlers.begin() + OwnHandlers++, Item);
      return;
    }
    // norm ..., basic ..., precedence ...: the agent's own norms (module kelsen)
    if (normItem(A.Norms, Item)) {
      return;
    }
    // obeys s1, s2: the normative systems the agent is subject to
    if (Item->is("obeys", 1)) {
      for (auto &N : nameList(Item->Args[0], ",")) {
        A.Obeys.push_back(N);
      }
      return;
    }
    // method Task Name [pre C] steps s1, s2, ...: refines the abstract task
    // Task (module bratman)
    {
      TermP T = Item, Pre, Steps;
      if (T->is("steps", 2)) {
        Steps = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("pre", 2)) {
        Pre = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("method", 1)) {
        TermP H = T->Args[0];
        if (H->K != Term::Functor || H->Args.size() != 1 || !Steps) {
          error(L, "a method is 'method Task Name [pre Conditions] steps s1, s2, ...'");
          return;
        }
        std::string Task = H->Name, Mn = nameOf(H->Args[0]);
        std::vector<TermP> Names;
        for (auto &S : nameList(Steps, ",")) {
          Names.push_back(str(S, L));
        }
        put(A.Methods, Task + "/" + Mn,
            Term::app("method", {str(Task, L), str(Mn, L), conds(Pre), mkList(Names, nullptr, L)}, L));
        return;
      }
    }
    // moment Name [: b1, not b2, ...]: a nominal naming a moment of the
    // agent's timeline, with the beliefs that change at it (module hybrid)
    //   @Name [: b1, ...] is the same
    auto isMoment = [](const TermP &X) { return X->is("moment", 1) || (X->is("@", 1) && X->Args[0]->isAtom()); };
    if (isMoment(Item) || (Item->is(":", 2) && isMoment(Item->Args[0]))) {
      TermP Mo = Item->is(":", 2) ? Item->Args[0] : Item;
      std::string N = nameOf(Mo->Args[0]);
      for (auto &X : A.Moments) {
        if (X.first == N) {
          error(L, "the moment " + N + " is declared twice: a nominal names one moment only");
          return;
        }
      }
      std::vector<TermP> Bs;
      if (Item->is(":", 2)) {
        flattenOp(Item->Args[1], ",", Bs);
      }
      A.Moments.push_back({N, Bs});
      return;
    }
    // believe b1, not b2, b3 = 0.5, unknown b4
    if (Item->is("believe", 1)) {
      std::vector<TermP> Bs;
      flattenOp(Item->Args[0], ",", Bs);
      for (auto &B : Bs) {
        belief(A.Beliefs, B, 1);
      }
      return;
    }
    if (Item->is("unknown", 1)) {
      std::vector<TermP> Bs;
      flattenOp(Item->Args[0], ",", Bs);
      for (auto &B : Bs) {
        belief(A.Beliefs, B, 0);
      }
      return;
    }
    // action a [pre C] [post E]
    {
      TermP T = Item, Pre, Post;
      if (T->is("post", 2)) {
        Post = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("pre", 2)) {
        Pre = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("action", 1)) {
        std::string N = nameOf(T->Args[0]);
        put(A.Actions, N, Term::app("action", {str(N, L), conds(Pre), effects(Post)}, L));
        return;
      }
    }
    // desire d [when C] [worth N]   derived d when C [worth N]
    {
      TermP T = Item, When, Worth;
      if (T->is("worth", 2)) {
        Worth = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("when", 2)) {
        When = T->Args[1];
        T = T->Args[0];
      }
      if (T->is("desire", 1) || T->is("derived", 1)) {
        std::string N = nameOf(T->Args[0]);
        TermP Status = Term::atom(T->Name == "desire" ? "active" : "derived", L);
        long long V = 0;
        if (Worth) {
          if (Worth->K == Term::Int && Worth->I > 0) {
            V = Worth->I;
          } else {
            error(L, "worth takes a number greater than 0: what reaching the desire is worth, not " + Worth->str());
          }
        }
        put(A.Desires, N, Term::app("desire", {str(N, L), Conv.term(formula(When)), Status, Term::integer(V, L)}, L));
        return;
      }
    }
    // intend d [by [a1, ..., an]]: a commitment to the desire d (with a plan)
    if (Item->is("intend", 1)) {
      TermP T = Item->Args[0], Plan = Term::atom("nil", L);
      if (T->is("by", 2)) {
        std::vector<TermP> Steps;
        TermP Cur = T->Args[1];
        while (Cur->is("::", 2)) {
          Steps.push_back(str(nameOf(Cur->Args[0]), L));
          Cur = Cur->Args[1];
        }
        Plan = mkList(Steps, nullptr, L);
        T = T->Args[0];
      }
      std::string N = nameOf(T);
      put(A.Intentions, N, Term::app("intention", {str(N, L), Plan}, L));
      return;
    }
    // d promotes v [by x]   d demotes v [by x]
    if (Item->is("promotes", 2) || Item->is("demotes", 2)) {
      double X = 1;
      TermP V = Item->Args[1];
      if (V->is("by", 2)) {
        X = number(V->Args[1]);
        V = V->Args[0];
      }
      if (Item->Name == "demotes") {
        X = -X;
      }
      std::string D = nameOf(Item->Args[0]), Val = nameOf(V);
      put(A.Values, Val + "/" + D, Term::app("vlink", {str(Val, L), str(D, L), real(X, L)}, L));
      return;
    }
    // prefer v1 > v2 > ...
    if (Item->is("prefer", 1)) {
      std::vector<TermP> Vs, Names;
      flattenOp(Item->Args[0], ">", Vs);
      for (auto &V : Vs) {
        Names.push_back(str(nameOf(V), L));
      }
      if (!OwnPrefers) {
        A.Prefers.clear(); // an agent's own preferences replace its templates'
        OwnPrefers = true;
      }
      A.Prefers.push_back(mkList(Names, nullptr, L));
      return;
    }
    error(L, "unknown agent item: " + Item->str() +
                 " (expected believe, unknown, action, desire, derived, intend, promotes, demotes, prefer, method, moment, "
                 "norm, basic, precedence, obeys or on)");
  }

  // The declarations and clauses an agent block stands for
  void generate(const AgentSpec &A) {
    int L = A.Line;
    std::map<std::string, int> Vars;
    TypeP Prop = parseType(A.PropType, Vars);
    if (!Prop) {
      error(L, "bad proposition type " + A.PropType->str());
      return;
    }
    TypeP AgentT = Type::con("agent", {Prop});
    addPred(A.Name, Type::pred({AgentT}), L, "", {}, Det::Det, false);
    auto items = [&](const std::vector<std::pair<std::string, TermP>> &Xs) {
      std::vector<TermP> Out;
      for (auto &X : Xs) {
        Out.push_back(X.second);
      }
      return mkList(Out, nullptr, L);
    };
    for (auto &I : A.Intentions) {
      bool Known = false;
      for (auto &D : A.Desires) {
        Known |= D.first == I.first;
      }
      if (!Known) {
        error(L, "agent " + A.Name + " intends " + I.first + ", which is not one of its desires");
      }
    }
    TermP K = Term::app("agent", {str(A.Name, L), items(A.Beliefs), items(A.Actions), items(A.Desires),
                                  items(A.Values), mkList(A.Prefers, nullptr, L), items(A.Intentions)},
                        L);
    Clauses.push_back({Term::app(A.Name, {K}, L), L});
    auto clause = [&](const TermP &Head, const TermP &Body) {
      Clauses.push_back({Body ? Term::app(":-", {Head, Body}, L) : Head, L});
    };
    auto conj = [&](const std::vector<TermP> &Gs) {
      TermP G = Gs.back();
      for (size_t I = Gs.size() - 1; I-- > 0;) {
        G = Term::app(",", {Gs[I], G}, L);
      }
      return G;
    };
    // name_methods Ms.   name_mind M :- name K, name_methods Ms, M = mind K Ms [].
    if (!A.Methods.empty()) {
      std::string Ms = A.Name + "_methods", Mind = A.Name + "_mind";
      addPred(Ms, Type::pred({Type::con("list", {Type::con("method", {Prop})})}), L, "", {}, Det::Det, false);
      addPred(Mind, Type::pred({Type::con("mind", {Prop})}), L, "", {}, Det::Det, false);
      clause(Term::app(Ms, {items(A.Methods)}, L), nullptr);
      TermP KV = Term::var("K", L), MsV = Term::var("Ms", L), MV = Term::var("M", L);
      clause(Term::app(Mind, {MV}, L),
             conj({Term::app(A.Name, {KV}, L), Term::app(Ms, {MsV}, L),
                   Term::app("=", {MV, Term::app("mind", {KV, MsV, Term::atom("nil", L)}, L)}, L)}));
    }
    // name_timeline [moment "m1" K1, ...]: the beliefs of each moment are those
    // of the one before, changed by the moment's own
    if (!A.Moments.empty()) {
      std::string Tl = A.Name + "_timeline";
      addPred(Tl, Type::pred({Type::con("list", {Type::con("moment", {Prop})})}), L, "", {}, Det::Det, false);
      auto W = A.Beliefs;
      std::vector<TermP> Ms;
      for (auto &Mo : A.Moments) {
        for (auto &B : Mo.second) {
          belief(W, B, 1);
        }
        TermP Km = Term::app("agent", {str(A.Name, L), items(W), items(A.Actions), items(A.Desires),
                                       items(A.Values), mkList(A.Prefers, nullptr, L), items(A.Intentions)},
                             L);
        Ms.push_back(Term::app("moment", {str(Mo.first, L), Km}, L));
      }
      clause(Term::app(Tl, {mkList(Ms, nullptr, L)}, L), nullptr);
    }
    // name_order O :- s1 O1, ..., merge_orders [Own, O1, ...] O.
    if (!A.Norms.empty() || !A.Obeys.empty()) {
      std::string Ord = A.Name + "_order";
      addPred(Ord, Type::pred({Type::con("lorder", {Prop})}), L, "", {}, Det::Det, false);
      std::vector<TermP> Gs, Os{orderTerm(A.Norms, A.Name, L)};
      for (size_t I = 0; I < A.Obeys.size(); ++I) {
        TermP OV = Term::var("O" + std::to_string(I + 1), L);
        Gs.push_back(Term::app(A.Obeys[I], {OV}, L));
        Os.push_back(OV);
      }
      TermP OV = Term::var("O", L);
      Gs.push_back(Term::app("merge_orders", {mkList(Os, nullptr, L), OV}, L));
      clause(Term::app(Ord, {OV}, L), conj(Gs));
      // name_model F M :- name K, name_order O, kelsen_model O [K] F M.
      std::string Mdl = A.Name + "_model";
      addPred(Mdl, Type::pred({Type::con("kframe"), Type::con("ihl_model")}), L, "", {}, Det::Det, false);
      TermP KV = Term::var("K", L), FV = Term::var("F", L), MV = Term::var("M", L), OV2 = Term::var("O", L);
      clause(Term::app(Mdl, {FV, MV}, L),
             conj({Term::app(A.Name, {KV}, L), Term::app(Ord, {OV2}, L),
                   Term::app("kelsen_model", {OV2, mkList({KV}, nullptr, L), FV, MV}, L)}));
    }
    if (!A.MsgType) {
      if (!A.Handlers.empty()) {
        error(L, "agent " + A.Name + " has handlers (on ...) but no 'receives' type");
      }
      return;
    }
    TypeP Msg = parseType(A.MsgType, Vars);
    if (!Msg) {
      error(L, "bad message type " + A.MsgType->str());
      return;
    }
    std::string Handle = A.Name + "_handle", Start = A.Name + "_start";
    addPred(Handle, Type::pred({Msg, AgentT, AgentT}), L, "", {}, Det::Det, false);
    addPred(Start, Type::pred({Type::con("channel", {Msg})}), L, "", {}, Det::Det, false);
    for (auto &H : A.Handlers) {
      TermP Head = H->is(":-", 2) ? H->Args[0] : H;
      if (Head->Args.size() != 3) {
        error(H->Line, "a handler is 'on Message Self NewSelf :- Body'");
        continue;
      }
      TermP NewHead = Term::app(Handle, Head->Args, H->Line);
      Clauses.push_back({H->is(":-", 2) ? Term::app(":-", {NewHead, H->Args[1]}, H->Line) : NewHead,
                         H->Line});
    }
    // name_start Inbox :- name K, serve_agent name_handle K Inbox.
    TermP Inbox = Term::var("Inbox", L), KV = Term::var("K", L);
    TermP Body = Term::app(",", {Term::app(A.Name, {KV}, L),
                                 Term::app("serve_agent", {Term::atom(Handle, L), KV, Inbox}, L)},
                           L);
    Clauses.push_back({Term::app(":-", {Term::app(Start, {Inbox}, L), Body}, L), L});
  }

  // ---- items -----------------------------------------------------------------

  void item() {
    const Token &T = R.cur();
    int Line = T.Line;
    if (T.Kind == tok_name) {
      std::string K = T.Text;
      if (macroUse()) {
        return;
      }
      // (macro X :- ... stays a clause)
      if (K == "macro" && !declares(K) && !(R.peek(1).Kind == tok_name && R.peek(1).Text == ":-")) {
        R.advance();
        macroItem();
        return;
      }
      if (K == "module") {
        R.advance();
        std::vector<std::string> Ns = names();
        if (!Ns.empty()) {
          M->Name = Ns[0];
        }
        end();
        return;
      }
      if (K == "accumulate" || K == "import") {
        R.advance();
        for (auto &N : names()) {
          M->Imports.push_back(N);
          importMacros(N, Line);
        }
        end();
        return;
      }
      if (K == "kind") {
        R.advance();
        kindDecl(Line);
        return;
      }
      if (K == "type") {
        R.advance();
        typeDecl(Line);
        return;
      }
      if (K == "func") {
        R.advance();
        funcDecl(Line);
        return;
      }
      if (K == "typeabbrev") {
        R.advance();
        typeabbrevDecl(Line);
        return;
      }
      if (K == "foreign") {
        R.advance();
        foreignDecl(Line);
        return;
      }
      if (K == "extern" && R.peek(1).Kind == tok_name &&
          (((R.peek(1).Text == "c" || R.peek(1).Text == "cpp") && R.peek(2).Kind == tok_string) ||
           (R.peek(1).Text == "runtime" && R.peek(2).Kind == tok_punct && R.peek(2).Text == "{"))) {
        R.advance();
        externBlock(Line);
        return;
      }
      // mode name (in, out, ...) det.   (mode(X) :- ... stays a clause)
      if (K == "mode" && R.peek(1).Kind == tok_name && R.peek(2).Kind == tok_punct && R.peek(2).Text == "(") {
        R.advance();
        modeDecl(Line);
        return;
      }
      // explain p, q.   (explain(X) :- ... stays a clause)
      if (K == "explain" && M->IsLibrary && R.peek(1).Kind == tok_name) {
        R.advance();
        for (auto &N : names()) {
          M->Explained.push_back({N, Line});
        }
        end();
        return;
      }
      if (K == "agent" || K == "template") {
        R.advance();
        agentBlock(K == "template", Line);
        return;
      }
      // system name : type { ... }   model name { ... }   (a clause that
      // merely starts with these names has no '{')
      if ((K == "system" || K == "model") && R.declHasPunct("{")) {
        R.advance();
        if (K == "system") {
          systemBlock(Line);
        } else {
          modelBlock(Line);
        }
        return;
      }
    }
    bool Because = R.splitBecause();
    TermP C = R.readClause();
    PendingClause PC;
    if (Because) {
      PC.ReasonLine = R.cur().Line;
      PC.Reason = R.cur().Text;
      R.advance();
      PC.ReasonArgs = R.cur().Kind == tok_end ? Term::atom("nil", PC.ReasonLine) : rest();
      if (!PC.ReasonArgs || !end()) {
        return;
      }
    }
    if (C && C->K == Term::Functor && Macros.find(C->Name) && Macros.find(C->Name)->Items) { // A owes B.
      std::vector<Token> Out;
      if (Because) {
        error(PC.ReasonLine, "because: give the reason in the macro " + C->Name);
      } else if (Macros.items(C, Out)) {
        R.insert(Out);
      }
      return;
    }
    if (C && isCheck(C)) {
      if (Because) {
        error(PC.ReasonLine, "because: a check has no part in a proof");
      }
      checkItem(C);
      return;
    }
    if (C) {
      PC.T = C;
      PC.Line = C->Line;
      Clauses.push_back(PC);
    }
  }

  // check "text" :- G.   never "text" [X, ...] :- G.   A module that declares a
  // predicate check or never has clauses with such heads instead
  bool isCheck(const TermP &C) {
    const TermP &H = C->is(":-", 2) ? C->Args[0] : C;
    if (H->K != Term::Functor || (H->Name != "check" && H->Name != "never") || H->Args.empty() ||
        H->Args[0]->K != Term::String) {
      return false;
    }
    return std::none_of(M->Preds.begin(), M->Preds.end(), [&](auto &P) { return P->Name == H->Name; });
  }

  void checkItem(const TermP &C) {
    int L = C->Line;
    const TermP &H = C->is(":-", 2) ? C->Args[0] : C;
    bool Never = H->Name == "never";
    if (!C->is(":-", 2) || H->Args.size() > (Never ? 2 : 1)) {
      error(L, Never ? "write a check as never \"%s and %s contradict each other\" [X, Y] :- goal."
                     : "write a check as check \"what holds\" :- goal.");
      return;
    }
    Module::Check K{Never, H->Args[0]->Name, "", L};
    K.Pred = std::string(Never ? "never__" : "check__") + std::to_string(M->Checks.size() + 1);
    M->Checks.push_back(K);
    if (!Never) {
      addPred(K.Pred, Type::pred({}), L, "", {}, Det::Det, false);
      PendingClause PC;
      PC.T = Term::app(":-", {Term::atom(K.Pred, L), C->Args[1]}, L);
      PC.Line = L;
      Clauses.push_back(PC);
      return;
    }
    // never__1 Text :- G, Text = check__text ["...", check__shown X, ...].
    addPred(K.Pred, Type::pred({stringType()}), L, "", {}, Det::Det, false);
    std::vector<TermP> Ps;
    if (!pieces("never", K.Text, H->Args.size() > 1 ? H->Args[1] : Term::atom("nil", L), C->Args[1], L,
                [&](TermP T, bool Arg) { Ps.push_back(Arg ? Term::app("check__shown", {T}, L) : T); })) {
      return;
    }
    TermP V = Term::var("Text$", L);
    PendingClause PC;
    PC.T = Term::app(":-", {Term::app(K.Pred, {V}, L),
                            Term::app(",", {C->Args[1], Term::app("=", {V, Term::app("check__text", {mkList(Ps, nullptr, L)}, L)}, L)}, L)},
                     L);
    PC.Line = L;
    Clauses.push_back(PC);
  }

  // "%s did %s" [X, Y] as pieces: X, " did ", Y. The variables of the arguments
  // must occur in In
  template <class F>
  bool pieces(const std::string &What, const std::string &Text, const TermP &List, const TermP &In, int L, F Out) {
    std::vector<TermP> Args;
    if (!listElements(List, Args)) {
      error(L, What + ": the arguments of the text are a list, as in " + What + " \"%s is a minor\" [X]");
      return false;
    }
    std::vector<std::string> Known, Used;
    termVars(In, Known);
    for (auto &A : Args) {
      termVars(A, Used);
    }
    for (auto &V : Used) {
      if (std::find(Known.begin(), Known.end(), V) == Known.end()) {
        error(L, What + ": the variable " + (V[0] == '_' ? "_" : V) + " does not occur in the clause");
        return false;
      }
    }
    std::string Piece;
    size_t N = 0;
    auto Add = [&] {
      if (!Piece.empty()) {
        Out(Term::string(Piece, L), false);
        Piece.clear();
      }
    };
    for (size_t I = 0; I < Text.size(); ++I) {
      char Next = I + 1 < Text.size() ? Text[I + 1] : 0;
      if (Text[I] != '%') {
        Piece += Text[I];
        continue;
      }
      if (Next != 's' && Next != '%') {
        error(L, What + ": in the text, %s stands for an argument of any type and %% for a percent sign");
        return false;
      }
      ++I;
      if (Next == '%') {
        Piece += '%';
      } else if (N++ < Args.size()) {
        Add();
        Out(Args[N - 1], true);
      }
    }
    Add();
    if (N != Args.size()) {
      error(L, What + ": the text has " + std::to_string(N) + " %s, but there are " + std::to_string(Args.size()) +
                   " arguments");
      return false;
    }
    return true;
  }

  // The text of 'because' and its arguments
  void reason(const PendingClause &PC, Clause &C, Converter &Cv) {
    if (PC.ReasonLine) {
      pieces("because", PC.Reason, PC.ReasonArgs, PC.T, PC.ReasonLine,
             [&](TermP T, bool Arg) { C.Reason.push_back(Arg ? Cv.term(T) : T); });
    }
  }

  void import(const std::string &N) {
    if (M->Name != N && std::find(M->Imports.begin(), M->Imports.end(), N) == M->Imports.end()) {
      M->Imports.push_back(N);
    }
  }

  void finish() {
    Conv.File = File;
    for (auto &A : Agents) {
      generate(A);
    }
    for (auto &S : Systems) {
      generateSystem(S);
    }
    for (auto &Mo : Models) {
      generateModel(Mo);
    }
    checkNorms();
    // the library modules the blocks stand on
    if (HasAgents) {
      import("agents");
    }
    bool Norms = !Systems.empty(), Methods = false, Moments = false;
    for (auto &A : Agents) {
      Norms |= !A.Norms.empty() || !A.Obeys.empty();
      Methods |= !A.Methods.empty();
      Moments |= !A.Moments.empty();
    }
    if (Norms) {
      import("kelsen");
    }
    if (Methods) {
      import("bratman");
    }
    if (Moments) {
      import("hybrid");
    }
    if (!Models.empty()) {
      import("ihl");
    }
    if (!M->Checks.empty()) {
      import("check__runner");
    }
    for (auto &C : Clauses) {
      clause(C);
    }
  }

  void clause(const PendingClause &PC) {
    Converter Cv(File);
    TermP Head = PC.T, Body;
    if (PC.T->is("-->", 2)) {
      // DCG rule: H --> B  is  H S0 S :- B'
      TermP H = PC.T->Args[0];
      if (H->K != Term::Functor) {
        error(PC.Line, "the head of a DCG rule must be a non-terminal: " + H->str());
        return;
      }
      TermP S0 = dcgVar(PC.Line), S = dcgVar(PC.Line);
      Head = withArgs(H, {S0, S});
      Body = dcgBody(PC.T->Args[1], S0, S);
    } else if (PC.T->is(":-", 2)) {
      Head = PC.T->Args[0];
      Body = PC.T->Args[1];
    }
    // Function clause:  f A1 ... An = Result [:- Body]  is the clause
    //   f A1 ... An R :- Body, R = Result
    // (the result is computed after the body)
    if (Head->is("=", 2) && Head->Args[0]->K == Term::Functor) {
      TermP F = Head->Args[0];
      PredDecl *Fn = nullptr;
      for (auto &P : M->Preds) {
        if (P->Name == F->Name && P->IsFunc && P->arity() == F->Args.size() + 1) {
          Fn = P.get();
        }
      }
      if (!Fn) {
        error(PC.Line, "equation for undeclared function " + F->Name + "/" + std::to_string(F->Args.size()) +
                           "; declare it with: func " + F->Name + " ... -> type.");
        return;
      }
      TermP R = Term::var("Result$", PC.Line);
      TermP Def = Term::app("=", {R, Head->Args[1]}, PC.Line);
      Body = Body ? Term::app(",", {Body, Def}, PC.Line) : Def;
      auto C = std::make_unique<Clause>();
      C->File = File;
      C->Line = PC.Line;
      for (auto &A : F->Args) {
        C->Head.push_back(Cv.term(A));
      }
      C->Head.push_back(R);
      C->Body = Cv.goal(Body);
      if (PC.ReasonLine) {
        error(PC.ReasonLine, "because: an equation of a function has no part in a proof; give the reason to a predicate");
      }
      Fn->Clauses.push_back(std::move(C));
      return;
    }
    if (Head->K != Term::Functor || Head->Name == "\\" || Head->Name == "call") {
      error(PC.Line, "a clause head must be a predicate applied to arguments: " + Head->str());
      return;
    }
    std::vector<PredDecl *> Cands;
    for (auto &P : M->Preds) {
      if (P->Name == Head->Name && P->arity() == Head->Args.size() && !P->IsFunc) {
        Cands.push_back(P.get());
      }
    }
    if (Cands.empty() && Head->Name == "main" && Head->Args.empty()) {
      Cands.push_back(addPred("main", Type::pred({}), PC.Line, "", {}, Det::Det, false));
    }
    if (Cands.empty()) {
      error(PC.Line, "clause for undeclared predicate " + Head->Name + "/" +
                         std::to_string(Head->Args.size()) + "; declare it with: type " + Head->Name +
                         " ... -> o.");
      return;
    }
    if (!Cands[0]->Foreign.empty()) {
      error(PC.Line, Head->Name + " is implemented in C and cannot have clauses");
      return;
    }
    auto C = std::make_unique<Clause>();
    C->File = File;
    C->Line = PC.Line;
    for (auto &A : Head->Args) {
      C->Head.push_back(Cv.term(A));
    }
    C->Body = Body ? Cv.goal(Body) : Goal::make(Goal::True, PC.Line);
    reason(PC, *C, Cv);
    Cands[0]->Clauses.push_back(std::move(C));
  }
};

} // namespace

std::unique_ptr<Module> readModule(const std::string &Path, bool IsLibrary, const MacroFinder &Macros, bool Show) {
  std::ifstream In(Path);
  if (!In) {
    return nullptr;
  }
  std::stringstream Buf;
  Buf << In.rdbuf();
  Lexer L(Buf.str(), Path);
  Reader R(L.tokenize(), Path);
  ModuleBuilder B(Path, IsLibrary, R);
  B.FindMacros = Macros;
  B.Macros.Show = Show && !IsLibrary;
  while (!R.atEnd()) {
    B.item();
  }
  if (B.M->Name.empty()) {
    LogErrorAt(Path, 1, "missing 'module name.' declaration");
    return nullptr;
  }
  if (B.M->Name != "builtin") {
    B.M->Imports.insert(B.M->Imports.begin(), "builtin");
  }
  B.finish();
  return std::move(B.M);
}
