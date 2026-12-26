// The high-level data structures of the Edoxa compiler: types, constructors,
// predicates with their procedures (modes and determinism, inferred),
// clauses and goals.
#ifndef EDOXA_HLDS_H
#define EDOXA_HLDS_H

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "reader/term.h"

namespace llvm {
class Function;
}

// ---------------------------------------------------------------------------
// Types

struct Type;
using TypeP = std::shared_ptr<Type>;

struct HOInst; // higher-order instantiation: modes and determinism of a closure

struct Type {
  enum Kind { Var, Con, Pred, Func } K = Con;
  int VarId = 0;          // Var
  std::string Name;       // Con: qualified type constructor, e.g. "list.list", "int"
  std::vector<TypeP> Args; // Con arguments; Pred/Func argument types (Func: result last)

  static TypeP var(int Id);
  static TypeP con(const std::string &Name, std::vector<TypeP> Args = {});
  static TypeP pred(std::vector<TypeP> Args);
  static TypeP func(std::vector<TypeP> Args); // result last
  std::string str() const;
};

TypeP intType();
TypeP floatType();
TypeP stringType();
TypeP charType();

struct TypeDef;

struct Ctor {
  std::string Name;   // unqualified constructor name
  std::vector<TypeP> Args;
  std::vector<std::string> Fields; // field names ("" when unnamed)
  TypeDef *Owner = nullptr;
  int Index = 0;
};

struct TypeDef {
  enum Kind { DU, Equiv, Abstract, Builtin } K = DU;
  std::string Name;   // unqualified
  std::string Module;
  std::vector<int> Params; // type variable ids
  std::vector<std::unique_ptr<Ctor>> Ctors;
  TypeP EquivTo;
  bool Exported = false;
  bool CtorsExported = false; // false for abstract exports
  std::string CType; // kind k = "T *" in an extern block: the C type of its values
  std::string CFree; // ... free "f": the C code that frees them
  std::string File;
  int Line = 0;
  std::string qualified() const { return Module.empty() ? Name : Module + "." + Name; }
};

struct PredDecl;

// ---------------------------------------------------------------------------
// Modes and determinism

enum class Det { Det, Semidet, Multi, Nondet, CcMulti, CcNondet, Erroneous, Failure };

const char *detName(Det D);
bool parseDet(const std::string &S, Det &D);
// At most one solution (callable directly, without a success continuation)
bool atMostOne(Det D);
bool canFail(Det D);

struct Mode {
  bool In = true;                  // in / di / ui; false: out / uo
  std::shared_ptr<HOInst> HO;      // for higher-order arguments
};

struct HOInst {
  bool IsFunc = false;
  std::vector<Mode> Args; // for a func: the result mode is last
  Det D = Det::Det;
};

struct PredDecl;

struct ProcMode {
  std::vector<Mode> Args;
  Det D = Det::Det;
  int Index = 0;
  bool Declared = true;
  std::string Why;      // inferred nondet: why it may have several solutions (--dump)
  std::string Hint;     // ... which input arguments would tell its clauses apart
  std::string CalledBy; // ... the call that brought this mode in
  // Code: CPS entry i64 f(ptr args, ptr cont); direct entry i32 f$d(ptr args)
  llvm::Function *Cps = nullptr;
  llvm::Function *Direct = nullptr;
};

// ---------------------------------------------------------------------------
// Goals

struct Goal;
using GoalP = std::shared_ptr<Goal>;

struct SelectBranch {
  enum Kind { Recv, Send, Tau, After } K = Tau;
  TermP Chan, Msg; // After: Msg is the number of milliseconds
  GoalP Body;
};

struct Goal {
  enum Kind {
    True, Fail, Conj, Disj, ITE, Not, Some, ParConj, Unify, Call, HOCall, Select,
    Pi,    // pi x\ G: x is a new constant in G
    NewVars, // Vars become new variables here (inside the scope of a pi)
    Assume // D => G: the clauses D are assumed while proving G
  } K = True;
  int Line = 0;
  std::vector<GoalP> Sub;      // Conj, Disj, ParConj; ITE: cond, then, else; Not, Some: one
  std::vector<std::string> Vars; // Some: quantified variables
  TermP A, B;                  // Unify
  std::string Name;            // Call: name as written (possibly qualified)
  std::vector<TermP> Args;     // Call / HOCall arguments (HOCall: closure first)
  std::vector<SelectBranch> Branches; // Select
  std::vector<struct AssumedClause> Assumed; // Assume

  // Resolution (type checking) and mode analysis results
  PredDecl *Pred = nullptr;
  int ModeIx = -1;             // chosen procedure of Pred
  Det CallDet = Det::Nondet;   // determinism of this call (HOCall: from the closure inst)
  bool GroundA = false, GroundB = false; // Unify: A, B are ground before it

  static GoalP make(Kind K, int Line);
  std::string str() const;
};

// An abstraction x\ y\ Body inside a term. Whether it is a predicate
// (Body is a goal) or a function (Body is a term) is decided by its type.
struct Lambda {
  bool IsFunc = false;
  bool Decided = false;
  TermP BodyTerm;           // the body as read
  std::vector<TermP> Params; // func: result last
  std::vector<Mode> Modes;
  Det D = Det::Det;
  GoalP Body;
  int Line = 0;
  PredDecl *Lifted = nullptr; // the predicate created for it
  std::vector<std::string> Captured;
};

// ---------------------------------------------------------------------------
// Predicates, functions and clauses

// A clause assumed by D => G: Head :- Body, with Locals quantified by pi
struct AssumedClause {
  TermP Head;
  GoalP Body;
  struct PredDecl *Pred = nullptr; // the predicate it adds a clause to
  TermP Closure;                   // after flattening: the clause as a closure
  std::vector<TermP> Keys;         // and for each argument of the head what is
                                   // known of it outside the clause, or null: a
                                   // variable, a number or string, a constructor
};

struct Clause {
  std::vector<TermP> Head; // arguments (a func's result is the last)
  GoalP Body;
  std::string File;
  int Line = 0;
  std::map<std::string, TypeP> VarTypes; // after type checking
  // ... because "Art. 1: %s did it" [X]: the pieces of the text and the terms
  // between them. Only explanations use it (check/explain.cpp)
  std::vector<TermP> Reason;
  std::vector<GoalP> ReasonGoals; // after flattening: the functions it calls
};

struct Module;

struct PredDecl {
  std::string Name; // unqualified
  std::string Module;
  bool IsFunc = false;
  std::vector<TypeP> ArgTypes; // a func's result type is last
  std::vector<ProcMode> Modes;
  std::vector<std::unique_ptr<Clause>> Clauses;
  bool Exported = false;
  std::string Foreign;   // runtime symbol of a built-in
  // There is also a function Foreign_n, which takes the numbers as numbers, not
  // as terms (every extern block has it, and some functions of the runtime):
  //   int32_t f_n(in..., out...)  an int in is int64_t, a real double, any
  //   other edoxaTerm *; an out is a pointer to one of them. 1 = success.
  bool ForeignNative = false;
  int Extern = -1;      // declared in this extern block of its module
  std::string CCode;    // ... and stands for this C or C++ code
  std::vector<bool> Frees; // ... which frees these arguments
  bool IsLambda = false;
  bool FuncValue = false; // a lifted abstraction that is a function
  bool Dynamic = false; // clauses may be assumed with =>
  int IndexArg = -1;    // and are indexed by this argument (codegen)
  bool FieldGet = false, FieldSet = false;
  std::string File;
  int Line = 0;
  // Per-mode bodies after mode analysis (reordered), parallel to Clauses
  std::vector<std::vector<GoalP>> ModeBodies;

  size_t arity() const { return ArgTypes.size(); }
  std::string id() const; // module.name/arity
};

// ---------------------------------------------------------------------------
// Modules

// type c T. where T's result is not o: a constructor of a kind (attached to
// the kind's definition during name resolution)
struct ConstDecl {
  std::string Name;
  TypeP Ty;
  std::string File;
  int Line = 0;
};

struct Module {
  std::string Name;
  std::vector<ConstDecl> Constants;
  std::string File;
  std::vector<std::string> Imports;
  std::vector<std::unique_ptr<TypeDef>> Types;
  std::vector<std::unique_ptr<PredDecl>> Preds;
  // mode name (in, out, ...) det.  A promise that the compiler checks
  // against the determinism it infers.
  struct ModeDecl {
    std::string Name;
    std::vector<bool> In;
    Det D = Det::Nondet;
    int Line = 0;
  };
  std::vector<ModeDecl> ModeDecls;
  // explain p, q.  (in a module of the library) An explanation looks into the
  // clauses of these predicates. With their lines
  std::vector<std::pair<std::string, int>> Explained;
  // extern c "sqlite3.h" link "sqlite3" { ... }  (see extern/extern.h)
  struct ExternBlock {
    bool C = true; // extern c; false: extern cpp
    std::vector<std::string> Headers, Libs, Sources;
    int Line = 0;
  };
  std::vector<ExternBlock> Externs;
  // check "text" :- G.   never "%s and %s" [X, Y] :- G.   The compiler runs them
  // (check/checks.cpp)
  struct Check {
    bool Never = false;
    std::string Text; // of check
    std::string Pred; // check: o, G;  never: string -> o, the text for each solution
    int Line = 0;
  };
  std::vector<Check> Checks;
  bool IsLibrary = false;

  TypeDef *findType(const std::string &Name, size_t Arity) const;
  PredDecl *findPred(const std::string &Name, size_t Arity, bool IsFunc) const;
};

// The whole program: all modules, the main module first
struct Program {
  std::vector<std::unique_ptr<Module>> Modules;
  Module *Main = nullptr;
  Module *find(const std::string &Name) const;
};

#endif
