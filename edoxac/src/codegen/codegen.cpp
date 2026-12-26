// Code generation: from mode-checked clauses to LLVM IR.
//
// Calling convention (see runtime/edoxart.h)
//   CPS entry     i64 @proc(ptr args, ptr cont)  calls cont once per solution
//   direct entry  i32 @proc$d(ptr args)          for procedures with at most
//                                                one solution: 1 = success
// A clause runs in a frame [args, cont, variables..., barrier slots...]
// allocated on the C stack of the clause function. Goals after a call that
// may succeed more than once become continuation functions i64 (ptr frame),
// which can use the frame because they run while the clause function is
// still active (on top of it on the stack). Goals with at most one solution
// are compiled inline and branch to a failure block.
//
// Variables
//   A variable is created as a term only when something needs one: before its
//   first use it is known to be unbound, so an equation just gives it a value.
//   One of type int or real has two slots: one for its term, as the others, and
//   one for the machine number. At every point of a clause the compiler knows
//   which of them are valid (State).
//   An equation with a constructor takes the other side apart in place, if it
//   is bound, and builds a term only to bind it to a variable (match).
//
// Native entries
//   A procedure with at most one solution also gets them, if its clauses need
//   no continuation functions:
//     {i32, results..} @proc$n(args..)  takes its ground numbers as machine
//                                       numbers and returns what it computes
//     i32 @proc$b(args..)               the same, but the others are variables
//   They return 1 = success, 0 = failure, or 2 = the call that edoxa_tail has
//   recorded is still to be done; numbers are then variables (as integers).
//   A last call from one native entry to another is a jump. If the clauses have
//   different constructors for a ground argument, it selects the clause.
//
// With -g there is none of this: the debugger and the tracer see terms.
//
// With -g every clause function and continuation function has debug
// information. Their variables are described as slots of the clause frame,
// whose address each of them keeps in a variable of its own, __frame, so a
// debugger can tell which functions on the stack belong to one activation of a
// clause (see debug/edoxa_lldb.py). Procedures also tell the tracer of the
// runtime when they begin, if their predicate is switched on (--trace).
#include "codegen/codegen.h"
#include "check/check.h"
#include "logger/logger.h"

#include "llvm/Config/llvm-config.h" // LLVM_VERSION_MAJOR
#include "llvm/BinaryFormat/Dwarf.h"
#include "llvm/IR/Constants.h"
#include "llvm/IR/DIBuilder.h"
#include "llvm/IR/Verifier.h"

#include <algorithm>
#include <climits>
#include <cstdlib>
#include <functional>

llvm::LLVMContext TheContext;
llvm::IRBuilder<> Builder(TheContext);
std::unique_ptr<llvm::Module> TheModule;

namespace {

using namespace llvm;

PointerType *ptrTy() { return PointerType::getUnqual(TheContext); }
IntegerType *i64Ty() { return llvm::Type::getInt64Ty(TheContext); }
IntegerType *i32Ty() { return llvm::Type::getInt32Ty(TheContext); }
Constant *i64c(int64_t V) { return ConstantInt::get(i64Ty(), V); }
Constant *i32c(int32_t V) { return ConstantInt::get(i32Ty(), V); }

// Constructors: the number of each pair of a name and an index, from 0 in the
// order met; the program gives the runtime their names and indexes at its
// start (edoxa_ctors; runtime/rt.h)
std::map<std::pair<std::string, int>, int> CtorNums;
std::vector<std::pair<std::string, int>> CtorList;
int ctorNum(const std::string &Name, int Index) {
  auto It = CtorNums.find({Name, Index});
  if (It != CtorNums.end()) {
    return It->second;
  }
  int N = (int)CtorList.size();
  CtorNums[{Name, Index}] = N;
  CtorList.push_back({Name, Index});
  return N;
}

// Runtime functions: 'p' ptr, 'l' i64, 'i' i32, 'd' double, 'v' void
FunctionCallee rt(const std::string &Name) {
  static const std::map<std::string, std::string> Sigs = {
      {"edoxa_var", "p"}, {"edoxa_alloc_cell", "pl"}, {"edoxa_int", "pl"},           {"edoxa_float", "pd"},
      {"edoxa_string", "pp"},      {"edoxa_string_n", "ppl"},      {"edoxa_ctors", "vppi"},
      {"edoxa_closure", "pppiipi"}, {"edoxa_unify", "ipp"},        {"edoxa_mark", "l"},
      {"edoxa_undo", "vl"},        {"edoxa_settled", "il"},       {"edoxa_needed", "vp"},
      {"edoxa_barrier", "l"},        {"edoxa_ret_barrier", "lp"},
      {"edoxa_apply", "ippi"}, {"edoxa_tail", "lppi"}, {"edoxa_run", "ipp"},
      {"edoxa_call", "lppip"},     {"edoxa_call_once", "ippi"},   {"edoxa_det_failed", "vp"},
      {"edoxa_main", "iipp"},      {"edoxa_select", "iippp"},     {"edoxa_par_spawn", "pppip"},
      {"edoxa_par_join", "ip"},    {"edoxa_fresh", "p"},
      {"edoxa_ctx_get", "p"},      {"edoxa_ctx_set", "vp"},       {"edoxa_assume", "vpppii"},
      {"edoxa_assumed", "lppiip"},  {"edoxa_traceable", "vpi"},    {"edoxa_trace_call", "lpppp"},
      {"edoxa_trace_foreign", "ippp"}, {"edoxa_trace_enter", "vpp"},
      {"edoxa_run_pending", "i"},  {"edoxa_int_value", "lp"},     {"edoxa_float_value", "dp"},
      {"edoxa_deref", "pp"},       {"edoxa_idiv", "lll"},         {"edoxa_imod", "lll"},
      {"edoxa_fdiv", "ddd"},       {"edoxa_poll", "v"},
  };
  const std::string &S = Sigs.at(Name);
  auto ty = [](char C) -> llvm::Type * {
    switch (C) {
    case 'p': return ptrTy();
    case 'l': return i64Ty();
    case 'i': return i32Ty();
    case 'd': return llvm::Type::getDoubleTy(TheContext);
    default: return llvm::Type::getVoidTy(TheContext);
    }
  };
  std::vector<llvm::Type *> Ps;
  for (size_t I = 1; I < S.size(); ++I) {
    Ps.push_back(ty(S[I]));
  }
  return TheModule->getOrInsertFunction(Name, FunctionType::get(ty(S[0]), Ps, false));
}

FunctionType *cpsTy() { return FunctionType::get(i64Ty(), {ptrTy(), ptrTy()}, false); }
FunctionType *directTy() { return FunctionType::get(i32Ty(), {ptrTy()}, false); }
FunctionType *contTy() { return FunctionType::get(i64Ty(), {ptrTy()}, false); }

std::map<std::string, Constant *> Strings;
Constant *cstr(const std::string &S) {
  Constant *&C = Strings[S];
  if (!C) {
    C = Builder.CreateGlobalString(S, "str", 0, TheModule.get());
  }
  return C;
}

// A string literal as a term: a constant cell made once, outside the heap, as
// the runtime lays out a string (edoxaTerm: tag T_STR, its length in arity, a
// pointer to its bytes at offset 8; rt.h, strLen). Strings are never changed,
// and the collector leaves alone what is not in the heap.
std::map<std::string, Constant *> StringCells;
Constant *stringCell(const std::string &S) {
  Constant *&C = StringCells[S];
  if (!C) {
    llvm::Type *I32 = llvm::Type::getInt32Ty(TheContext);
    StructType *T = StructType::get(TheContext, {I32, I32, PointerType::get(TheContext, 0)});
    Constant *Init = ConstantStruct::get(T, {ConstantInt::get(I32, 3), ConstantInt::get(I32, (uint64_t)S.size()), cstr(S)});
    auto *G = new GlobalVariable(*TheModule, T, /*isConstant=*/true, GlobalValue::PrivateLinkage, Init, "strcell");
    G->setAlignment(Align(16));
    C = G;
  }
  return C;
}

// The last part of a path: the file that a debugger names
std::string baseName(const std::string &Path) {
  size_t Slash = Path.rfind('/');
  return Slash == std::string::npos ? Path : Path.substr(Slash + 1);
}

// -g: the place of a call, a constant edoxaSite { file, line }, one for each place
std::map<std::pair<std::string, int>, Constant *> Sites;
Constant *siteOf(const std::string &File, int Line) {
  Constant *&C = Sites[{File, Line}];
  if (!C) {
    StructType *T = StructType::get(TheContext, {ptrTy(), i32Ty()});
    C = new GlobalVariable(*TheModule, T, true, GlobalValue::PrivateLinkage,
                           ConstantStruct::get(T, {cstr(baseName(File)), ConstantInt::get(i32Ty(), Line)}), "site");
  }
  return C;
}
// where the runtime keeps the place of the last call (edoxart.h)
Value *siteVar() {
  return TheModule->getOrInsertGlobal("edoxa_site", ptrTy());
}

// Store T at Addr, which may be in an object that survived a collection: mark
// the card of Addr, as edoxa_remember does (edoxart.h)
void storeRemembered(IRBuilder<> &B, Value *T, Value *Addr) {
  B.CreateStore(T, Addr);
  Value *Base = B.CreateLoad(ptrTy(), TheModule->getOrInsertGlobal("edoxa_card_base", ptrTy()));
  Value *Limit = B.CreateLoad(B.getInt64Ty(), TheModule->getOrInsertGlobal("edoxa_card_limit", B.getInt64Ty()));
  Value *Cards = B.CreateLoad(ptrTy(), TheModule->getOrInsertGlobal("edoxa_cards", ptrTy()));
  Value *Off = B.CreateSub(B.CreatePtrToInt(Addr, B.getInt64Ty()), B.CreatePtrToInt(Base, B.getInt64Ty()));
  Value *Card = B.CreateGEP(B.getInt8Ty(), Cards, B.CreateLShr(Off, 9)); // EDOXA_CARD_BITS
  Value *Sink = TheModule->getOrInsertGlobal("edoxa_card_sink", B.getInt8Ty());
  B.CreateStore(B.getInt8(1), B.CreateSelect(B.CreateICmpULT(Off, Limit), Card, Sink));
}

// Debug information (edoxac -g)
struct DebugInfo {
  DIBuilder B;
  DICompileUnit *CU = nullptr;
  DISubroutineType *FnTy = nullptr;
  DIType *TermTy = nullptr, *FrameTy = nullptr;
  std::map<std::string, DIFile *> Files;
  std::map<std::string, DIType *> Types;

  DebugInfo(llvm::Module &M, const std::string &Main) : B(M) {
    M.addModuleFlag(llvm::Module::Warning, "Debug Info Version", DEBUG_METADATA_VERSION);
    M.addModuleFlag(llvm::Module::Warning, "Dwarf Version", 4);
    // Debuggers have no notion of Edoxa; the symbols and values are those of C
#if LLVM_VERSION_MAJOR >= 22
    CU = B.createCompileUnit(DISourceLanguageName(dwarf::DW_LANG_C99), file(Main), "edoxac", false, "", 0);
#else
    CU = B.createCompileUnit(dwarf::DW_LANG_C99, file(Main), "edoxac", false, "", 0);
#endif
    FnTy = B.createSubroutineType(B.getOrCreateTypeArray({}));
    DIType *Cell = B.createForwardDecl(dwarf::DW_TAG_structure_type, "edoxaTerm", CU, CU->getFile(), 0);
    TermTy = B.createPointerType(Cell, 64);
    FrameTy = B.createPointerType(nullptr, 64);
  }
  DIFile *file(const std::string &Path) {
    DIFile *&F = Files[Path];
    if (!F) {
      char Buf[PATH_MAX];
      std::string Full = realpath(Path.c_str(), Buf) ? Buf : Path;
      size_t S = Full.rfind('/');
      F = S == std::string::npos ? B.createFile(Full, ".") : B.createFile(Full.substr(S + 1), Full.substr(0, S));
    }
    return F;
  }
  // Every value is a edoxaTerm *; the type of the program is the name of a typedef
  DIType *type(const std::string &Full) {
    // Type variables are called A, B, ...
    std::string Name;
    std::vector<std::string> Vars;
    for (size_t I = 0; I < Full.size();) {
      size_t E = I + (Full[I] == '\'');
      if (E + 1 < Full.size() && Full[E] == 'T' && isdigit((unsigned char)Full[E + 1]) &&
          (E == 0 || !isalnum((unsigned char)Full[E - 1]))) {
        while (++E < Full.size() && isdigit((unsigned char)Full[E])) {
        }
        auto V = std::find(Vars.begin(), Vars.end(), Full.substr(I, E - I));
        size_t N = (size_t)(V - Vars.begin());
        if (V == Vars.end()) {
          Vars.push_back(Full.substr(I, E - I));
        }
        Name += std::string(1, (char)('A' + N % 26));
      } else {
        Name += Full[I];
        E = I + 1;
      }
      I = E;
    }
    if (Name == "int" || Name == "char") {
      Name += " (Edoxa)"; // LLDB would take it for the type of C
    }
    DIType *&T = Types[Name];
    if (!T) {
      T = B.createTypedef(TermTy, Name, CU->getFile(), 0, CU);
    }
    return T;
  }
};
std::unique_ptr<DebugInfo> Dbg;

// How the runtime may treat a closure of F (see edoxa_closure): 2 when its code
// is a single clause that only builds a term
int closureKind(const PredDecl *F) {
  if (!F->IsLambda || !F->FuncValue) {
    return F->IsFunc ? 1 : 0;
  }
  std::function<bool(const GoalP &)> Builds = [&](const GoalP &G) {
    switch (G->K) {
    case Goal::True:
    case Goal::Unify:
      return true;
    case Goal::HOCall:
      return G->Name == "$apply";
    case Goal::Conj:
      for (auto &S : G->Sub) {
        if (!Builds(S)) {
          return false;
        }
      }
      return true;
    default:
      return false;
    }
  };
  return F->Clauses.size() == 1 && Builds(F->Clauses[0]->Body) ? 2 : 1;
}

// The variables that occur in a goal
void goalVars(const GoalP &G, std::vector<std::string> &Out) {
  auto Add = [&](const TermP &T) {
    if (T) {
      termVars(T, Out);
    }
  };
  Add(G->A);
  Add(G->B);
  for (auto &A : G->Args) {
    Add(A);
  }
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
  }
}

std::string procName(const PredDecl *P, int M) { return "edoxa." + P->id() + "#" + std::to_string(M); }

// ---- numbers -------------------------------------------------------------

// The machine number that a type stands for: 'I' int, 'F' real, 0 none
char numKind(const TypeP &T) {
  if (!T || T->K != ::Type::Con || !T->Args.empty()) {
    return 0;
  }
  return T->Name == "int" ? 'I' : T->Name == "real" ? 'F' : 0;
}
// Of a kind of number, or 'T': a term
llvm::Type *numTy(char K) {
  return K == 'I' ? (llvm::Type *)i64Ty() : K == 'F' ? llvm::Type::getDoubleTy(TheContext) : (llvm::Type *)ptrTy();
}

// The native entries of a procedure
struct Native {
  std::vector<char> In;   // for each argument: its kind if it is passed as a number
  std::vector<char> Kind; // the kind of its type: 'I', 'F' or 'T'
  std::vector<int> Outs;  // the arguments that $n returns
  std::vector<bool> Out;  // the arguments that are outputs
  // $n returns the numbers among its results; $b takes every argument as a
  // term; $d takes for each output the address where to store it (destination
  // passing): a list built front to back is then one cell for each element,
  // with no variable for its tail. Only for procedures that build such terms.
  Function *N = nullptr, *B = nullptr, *D = nullptr;
};
using NativeOf = std::function<Native *(const PredDecl *, int)>;

// How often each variable occurs
using Counts = std::map<std::string, int>;
void countTerm(const TermP &T, Counts &C) {
  if (!T) {
    return;
  }
  if (T->K == Term::Var) {
    ++C[T->Name];
  }
  for (auto &A : T->Args) {
    countTerm(A, C);
  }
}
void countGoal(const GoalP &G, Counts &C) {
  countTerm(G->A, C);
  countTerm(G->B, C);
  for (auto &A : G->Args) {
    countTerm(A, C);
  }
  for (auto &S : G->Sub) {
    countGoal(S, C);
  }
  for (auto &B : G->Branches) {
    countTerm(B.Chan, C);
    countTerm(B.Msg, C);
    countGoal(B.Body, C);
  }
  for (auto &A : G->Assumed) {
    countTerm(A.Closure, C);
  }
}

// The variables that NewVars creates in a goal
void newVarsOf(const GoalP &G, std::set<std::string> &Out) {
  if (G->K == Goal::NewVars) {
    Out.insert(G->Vars.begin(), G->Vars.end());
  }
  for (auto &S : G->Sub) {
    newVarsOf(S, Out);
  }
  for (auto &B : G->Branches) {
    newVarsOf(B.Body, Out);
  }
}

// Does the program apply functions that may be unbound? If not, no equation is
// ever delayed (runtime/term.cpp, "Delayed equations").
bool MayDelay = false;

// Can an equation be delayed while G is proved?
bool canDelay(const GoalP &G) {
  static const std::set<std::string> Tests = {"edoxa_int_lt",   "edoxa_int_gt",   "edoxa_int_le",   "edoxa_int_ge",
                                              "edoxa_float_lt", "edoxa_float_gt", "edoxa_float_le", "edoxa_float_ge",
                                              "edoxa_str_lt"};
  if (!MayDelay) {
    return false;
  }
  switch (G->K) {
  case Goal::True:
  case Goal::Fail:
  case Goal::NewVars:
    return false;
  case Goal::Call:
    return !G->Pred || !Tests.count(G->Pred->Foreign);
  case Goal::Unify:
  case Goal::HOCall:
  case Goal::ParConj:
  case Goal::Select:
    return true;
  default:
    return std::any_of(G->Sub.begin(), G->Sub.end(), canDelay);
  }
}

// Must it be settled before the goal G goes on that its condition is true? Not
// if there is no alternative: if an equation turns out to have no solution, G
// fails as it should.
bool mustSettle(const GoalP &G) {
  return canDelay(G->Sub[0]) && (G->K == Goal::Not || G->Sub[2]->K != Goal::Fail);
}

bool isInlineCall(const GoalP &G) {
  if (G->K == Goal::Call) {
    return G->Pred && (!G->Pred->Foreign.empty() || atMostOne(G->CallDet));
  }
  if (G->K == Goal::HOCall) {
    return atMostOne(G->CallDet);
  }
  return false;
}

// Goals compiled without a success continuation
bool isInline(const GoalP &G) {
  switch (G->K) {
  case Goal::True:
  case Goal::Fail:
  case Goal::Unify:
  case Goal::Not:
  case Goal::NewVars:
    return true;
  case Goal::Call:
  case Goal::HOCall:
    return isInlineCall(G);
  case Goal::Conj:
  case Goal::Some:
  case Goal::Pi:
    for (auto &S : G->Sub) {
      if (!isInline(S)) {
        return false;
      }
    }
    return true;
  case Goal::ITE:
    for (auto &S : G->Sub) {
      if (Dbg || !isInline(S)) {
        return false;
      }
    }
    return true;
  case Goal::Select:
    for (auto &B : G->Branches) {
      if (Dbg || !isInline(B.Body)) {
        return false;
      }
    }
    return true;
  default:
    return false;
  }
}

void flattenConj(const GoalP &G, std::vector<GoalP> &Out) {
  if (G->K == Goal::Conj || G->K == Goal::Some) {
    for (auto &S : G->Sub) {
      flattenConj(S, Out);
    }
  } else {
    Out.push_back(G);
  }
}

bool allInline(const std::vector<GoalP> &Gs) {
  return std::all_of(Gs.begin(), Gs.end(), [](const GoalP &G) { return isInline(G); });
}

// An inline goal may still contain a negation that needs functions
bool hasDeepNot(const GoalP &G) {
  return (G->K == Goal::Not && !isInline(G->Sub[0])) ||
         std::any_of(G->Sub.begin(), G->Sub.end(), hasDeepNot) ||
         std::any_of(G->Branches.begin(), G->Branches.end(), [](const SelectBranch &B) { return hasDeepNot(B.Body); });
}

// Can G, at the end of a clause, be compiled without functions of its own?
bool isFlat(const GoalP &G) {
  if (hasDeepNot(G)) {
    return false;
  }
  std::vector<GoalP> Gs;
  flattenConj(G, Gs);
  if (Gs.empty()) {
    return true;
  }
  GoalP Last = Gs.back();
  Gs.pop_back();
  if (!allInline(Gs)) {
    return false;
  }
  if (isInline(Last)) {
    return true;
  }
  switch (Last->K) {
  case Goal::ITE:
    return isInline(Last->Sub[0]) && isFlat(Last->Sub[1]) && isFlat(Last->Sub[2]);
  case Goal::Pi:
    return isFlat(Last->Sub[0]);
  case Goal::Select:
    return std::all_of(Last->Branches.begin(), Last->Branches.end(),
                       [](const SelectBranch &B) { return isFlat(B.Body); });
  default:
    return false;
  }
}

// What happens after a goal sequence succeeds
struct Next {
  enum Kind {
    OuterK, // call the procedure's continuation
    Fn,     // call F
    Ret1,   // return 1
    Tail,   // return 1; a call in this position may become a jump (edoxa_tail)
    Native  // return 1 and the numbers; a call may become a jump
  } K = OuterK;
  Function *F = nullptr;
};

class ClauseGen {
public:
  const PredDecl &P;
  const ProcMode &PM;
  std::string Base;
  int Counter = 0;
  std::map<std::string, unsigned> Slots;
  std::map<const Goal *, unsigned> BarrierSlots;
  unsigned NSlots = 2;
  ArrayType *FrameTy = nullptr;
  Value *Frame = nullptr;
  std::function<Function *(const PredDecl *, int)> CpsOf, DirectOf, TailOf;
  NativeOf NativeFor;

  // What is known of the variables here. Term and Num: the slot is valid; a
  // number is then bound to it. Neither: the variable has not been used.
  struct Known {
    bool Term = false, Num = false;
  };
  struct State {
    std::map<std::string, Known> V;
    int Binds = 0;     // goals on the way here that may have bound variables
    bool Dead = false; // control does not get here
    // Destinations ($d): variables whose value is to be stored at an address
    // (in DestSlots) instead of being made. A variable of the head that is an
    // output of $d, or a slot left empty in a term that has just been built
    // (HoleOf: the variable of that term). Until it is filled, nothing may see
    // the term: any other use of either variable fills the slot with a new
    // variable first (fillDest).
    std::set<std::string> Dest;
    std::map<std::string, std::string> HoleOf;
  };
  State St;
  std::map<std::string, char> Nums;         // the variables that are numbers, and their kind
  std::map<std::string, unsigned> NumSlots;
  Counts Occurs;                            // in the whole clause
  // For a block that undoes bindings (failBlock): where to go instead if there
  // are none, that is if Binds is still this number
  std::map<BasicBlock *, std::pair<int, BasicBlock *>> Clean;

  // Of a native entry
  bool DestEntry = false;     // $d
  std::map<std::string, Value *> DestSlots; // of each destination: its address
  std::vector<TermP> Results; // the terms whose numbers it returns
  std::vector<char> ResultKinds;
  BasicBlock *Allocas = nullptr;
  std::set<size_t> MissingIx; // the Results that it may not know
  const Clause *Cl = nullptr;
  DISubprogram *Sub = nullptr; // of the function that is being generated

  ClauseGen(const PredDecl &P, const ProcMode &PM, std::string Base) : P(P), PM(PM), Base(std::move(Base)) {}

  // ---- frame layout ----------------------------------------------------------

  void slotVar(const std::string &V) {
    if (!Slots.count(V)) {
      Slots[V] = NSlots++;
    }
  }

  void slotTerm(const TermP &T) {
    if (T->K == Term::Var) {
      slotVar(T->Name);
    }
    for (auto &A : T->Args) {
      slotTerm(A);
    }
  }

  void slotGoal(const GoalP &G) {
    if (G->A) {
      slotTerm(G->A);
    }
    if (G->B) {
      slotTerm(G->B);
    }
    for (auto &A : G->Args) {
      slotTerm(A);
    }
    for (auto &V : G->Vars) {
      slotVar(V);
    }
    for (auto &S : G->Sub) {
      slotGoal(S);
    }
    for (auto &B : G->Branches) {
      if (B.Chan) {
        slotTerm(B.Chan);
      }
      if (B.Msg) {
        slotTerm(B.Msg);
      }
      slotGoal(B.Body);
    }    for (auto &A : G->Assumed) {
      if (A.Closure) {
        slotTerm(A.Closure);
      }
    }
  }

  void slotBarriers(const GoalP &G) {
    if (G->K == Goal::ITE || G->K == Goal::Not || G->K == Goal::Assume) {
      BarrierSlots[G.get()] = NSlots++; // and the next one: see conditionMark
      NSlots += G->K != Goal::Assume && mustSettle(G);
    }
    for (auto &S : G->Sub) {
      slotBarriers(S);
    }
    for (auto &B : G->Branches) {
      slotBarriers(B.Body);
    }
  }

  Value *slotAddr(unsigned I) { return Builder.CreateConstInBoundsGEP2_32(FrameTy, Frame, 0, I); }
  Value *loadPtrSlot(unsigned I) { return Builder.CreateLoad(ptrTy(), slotAddr(I)); }

  // ---- functions ---------------------------------------------------------------

  // A new function i64 (ptr frame); returns its failure block
  Function *newFn(const std::string &Hint) {
    Function *F = Function::Create(contTy(), Function::InternalLinkage,
                                   Base + "." + Hint + std::to_string(++Counter), TheModule.get());
    return F;
  }

  struct SavedIP {
    IRBuilderBase::InsertPoint IP;
    Value *Frame;
    DISubprogram *Sub;
    DebugLoc Loc;
    State St;
  };
  SavedIP enter(Function *F) {
    fillDests(); // a destination's address is in the function that has it
    SavedIP S{Builder.saveIP(), Frame, Sub, Builder.getCurrentDebugLocation(), St};
    unsigned Line = S.Loc ? S.Loc.getLine() : 0;
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", F));
    Frame = F->getArg(0);
    debugFunction(F, Line, " (continued)");
    at(Line);
    return S;
  }
  void leave(const SavedIP &S) {
    Builder.restoreIP(S.IP);
    Frame = S.Frame;
    Sub = S.Sub;
    St = S.St;
    Builder.SetCurrentDebugLocation(S.Loc);
  }

  // ---- debug information ---------------------------------------------------

  // What follows comes from this line
  void at(int Line) {
    if (Sub && Line > 0) {
      Builder.SetCurrentDebugLocation(DILocation::get(TheContext, Line, 0, Sub));
    }
  }

  // -g: before a call, edoxa_site points to its place in the source, a constant
  // { file, line }, which the tracer keeps with the call (runtime/tools.cpp)
  void callSite(const GoalP &G) {
    if (!Dbg || (G->K != Goal::Call && G->K != Goal::HOCall && G->K != Goal::ParConj) || G->Line <= 0 || !Cl) {
      return;
    }
    Builder.CreateStore(siteOf(Cl->File, G->Line), siteVar());
  }

  // The name in the program: not for variables that the compiler has made
  static std::string sourceName(const std::string &V) {
    std::string N = V.substr(0, V.find('$'));
    return N.empty() || N[0] == '_' || N.rfind("V__", 0) == 0 ? "" : N;
  }

  // Describe F, whose frame is in Frame, at the start of its entry block
  void debugFunction(Function *F, int Line, const char *Suffix) {
    if (!Dbg) {
      return;
    }
    Builder.SetCurrentDebugLocation(DebugLoc());
    DIFile *File = Dbg->file(Cl->File);
    Sub = Dbg->B.createFunction(File, P.Name + "/" + std::to_string(P.arity()) + Suffix, F->getName(), File, Line,
                                Dbg->FnTy, Line, DINode::FlagPrototyped,
                                DISubprogram::SPFlagDefinition | DISubprogram::SPFlagLocalToUnit);
    F->setSubprogram(Sub);
    Value *Addr = Builder.CreateAlloca(ptrTy(), nullptr, "frame.addr");
    Builder.CreateStore(Frame, Addr);
    DILocation *Loc = DILocation::get(TheContext, Line, 0, Sub);
    auto Declare = [&](const std::string &Name, DIType *T, ArrayRef<uint64_t> Expr) {
      DILocalVariable *V = Dbg->B.createAutoVariable(Sub, Name, File, Line, T, true);
      Dbg->B.insertDeclare(Addr, V, Dbg->B.createExpression(Expr), Loc, Builder.GetInsertBlock());
    };
    Declare("__frame", Dbg->FrameTy, {});
    std::set<std::string> Seen;
    for (auto &S : Slots) {
      std::string N = sourceName(S.first);
      if (N.empty() || !Seen.insert(N).second) {
        continue;
      }
      auto T = Cl->VarTypes.find(S.first);
      Declare(N, T == Cl->VarTypes.end() ? Dbg->TermTy : Dbg->type(T->second->str()),
              {dwarf::DW_OP_deref, dwarf::DW_OP_plus_uconst, 8 * (uint64_t)S.second});
    }
  }

  BasicBlock *retZeroBlock() {
    Function *F = Builder.GetInsertBlock()->getParent();
    BasicBlock *B = BasicBlock::Create(TheContext, "fail", F);
    IRBuilder<> Tmp(B);
    Tmp.CreateRet(i64c(0));
    return B;
  }

  // Compile Gs then N into a fresh function
  Function *seqFn(const std::vector<GoalP> &Gs, const Next &N, const std::string &Hint) {
    Function *F = newFn(Hint);
    SavedIP S = enter(F);
    seq(Gs, 0, N, retZeroBlock());
    leave(S);
    return F;
  }

  Next rest(const std::vector<GoalP> &Gs, size_t I, const Next &N) {
    if (I >= Gs.size()) {
      return N;
    }
    std::vector<GoalP> Tail(Gs.begin() + I, Gs.end());
    Next R;
    R.K = Next::Fn;
    R.F = seqFn(Tail, N, "k");
    return R;
  }

  // Run what follows a successful sequence; returns its status
  Value *callNext(const Next &N) {
    switch (N.K) {
    case Next::OuterK: {
      Value *K = loadPtrSlot(1);
      Value *Fn = Builder.CreateLoad(ptrTy(), K);
      Value *Env = Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_32(ptrTy(), K, 1));
      return Builder.CreateCall(contTy(), Fn, {Env});
    }
    case Next::Fn:
      return Builder.CreateCall(N.F, {Frame});
    default:
      return i64c(1);
    }
  }

  void emitNext(const Next &N) {
    if (N.K == Next::Native) {
      nativeReturn();
      return;
    }
    Builder.CreateRet(callNext(N));
  }

  // pi x\ G: x is a new constant. The variables of the clause are older.
  void freshConstants(const GoalP &G) {
    std::set<std::string> New;
    newVarsOf(G, New);
    for (auto &V : Slots) {
      if (!New.count(V.first) && unused(V.first)) {
        term(V.first);
      }
    }
    for (auto &V : G->Vars) {
      setTerm(V, Builder.CreateCall(rt("edoxa_fresh")));
    }
  }

  // ---- terms -------------------------------------------------------------------

  Value *array(const std::vector<Value *> &Vs) {
    if (Vs.empty()) {
      return ConstantPointerNull::get(ptrTy());
    }
    ArrayType *T = ArrayType::get(ptrTy(), Vs.size());
    Value *A = Allocas ? IRBuilder<>(Allocas, Allocas->begin()).CreateAlloca(T) : Builder.CreateAlloca(T);
    for (size_t I = 0; I < Vs.size(); ++I) {
      Builder.CreateStore(Vs[I], Builder.CreateConstInBoundsGEP2_32(T, A, 0, I));
    }
    return A;
  }

  // A structure with arguments, built here: one call for its memory, and the
  // fields stored in place (the layout of edoxaTerm; edoxa_struct does the same)
  // A structure with arguments: a header of 16 bytes (tag, arity, the number of
  // its constructor, its level) and then the arguments (runtime/rt.h)
  Value *makeStruct(const std::string &Name, int Tag, const std::vector<Value *> &Args) {
    const uint64_t Head = 16;
    uint64_t N = Args.size();
    Value *T = Builder.CreateCall(rt("edoxa_alloc_cell"), {Builder.getInt64(Head + 8 * N)});
    auto at = [&](uint64_t Off) { return Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), T, Off); };
    Builder.CreateStore(Builder.getInt64(4 | N << 32), T);                    // tag T_STRUCT, arity
    Builder.CreateStore(Builder.getInt64((uint32_t)ctorNum(Name, Tag)), at(8)); // its number, level 0
    for (uint64_t I = 0; I < N; ++I) {
      Builder.CreateStore(Args[I], at(Head + 8 * I));
    }
    return T;
  }

  // A constructor without arguments: a cell of the module (as a string literal)
  std::map<int, Constant *> AtomCells;
  Constant *atomCell(const std::string &Name, int Tag) {
    int Num = ctorNum(Name, Tag);
    Constant *&C = AtomCells[Num];
    if (!C) {
      llvm::Type *I32 = i32Ty(), *I64 = i64Ty(), *P = ptrTy();
      // tag, arity, cid, slevel, i, cname, xargs, cps, direct (edoxaTerm: 56 bytes)
      StructType *T = StructType::get(TheContext, {I32, I32, I32, I32, I64, P, P, P, P});
      Constant *Null = ConstantPointerNull::get(PointerType::get(TheContext, 0));
      Constant *Init = ConstantStruct::get(
          T, {i32c(4), i32c(0), i32c(Num), i32c(0), i64c(0), cstr(Name), Null, Null, Null});
      // written to like the runtime's own atoms, so not constant
      auto *G = new GlobalVariable(*TheModule, T, false, GlobalValue::PrivateLinkage, Init, "atom." + Name);
      G->setAlignment(Align(16));
      C = G;
    }
    return C;
  }

  Value *build(const TermP &T) {
    switch (T->K) {
    case Term::Var:
      return term(T->Name);
    case Term::Int:
      return makeNum(i64c(T->I), 'I');
    case Term::Float:
      return Builder.CreateCall(rt("edoxa_float"), {ConstantFP::get(llvm::Type::getDoubleTy(TheContext), T->F)});
    case Term::String:
      // made once, by length: a literal may hold zero bytes ("\0", "\x00")
      if (T->Name.size() <= (size_t)INT32_MAX) {
        return stringCell(T->Name);
      }
      return Builder.CreateCall(rt("edoxa_string_n"), {cstr(T->Name), i64c((int64_t)T->Name.size())});
    case Term::Functor:
      break;
    }
    std::vector<Value *> Args;
    for (auto &A : T->Args) {
      Args.push_back(build(A));
    }
    if (T->R == Term::RClosure) {
      const PredDecl *F = T->Fn;
      Function *Cps = CpsOf(F, T->ProcIx);
      Function *Dir = DirectOf(F, T->ProcIx);
      Value *DirV = Dir ? (Value *)Dir : (Value *)ConstantPointerNull::get(ptrTy());
      return Builder.CreateCall(rt("edoxa_closure"), {Cps, DirV, i32c((int)F->arity()),
                                                     i32c((int)Args.size()), array(Args), i32c(closureKind(F))});
    }
    if (T->R == Term::RFunc || T->R == Term::RApply || T->R == Term::RLambda) {
      LogErrorAt(P.File, T->Line, "internal error: unflattened term " + T->str());
    }
    std::string Name = T->Ct ? T->Ct->Name : T->Name;
    int Tag = T->Ct ? T->Ct->Index : 0;
    if (Args.empty()) {
      return atomCell(Name, Tag);
    }
    return makeStruct(Name, Tag, Args);
  }

  BasicBlock *newBlock(const char *Name) {
    return BasicBlock::Create(TheContext, Name, Builder.GetInsertBlock()->getParent());
  }

  // A goal fails here: where to go
  BasicBlock *failTo(BasicBlock *Fail) {
    auto It = Clean.find(Fail);
    return It != Clean.end() && St.Binds == It->second.first ? It->second.second : Fail;
  }

  void branchIf(Value *Ok, BasicBlock *Fail) {
    BasicBlock *Cont = newBlock("ok");
    Fail = failTo(Fail);
    Builder.CreateCondBr(Ok, Cont, Fail);
    Builder.SetInsertPoint(Cont);
  }

  // On the result of a call that may have bound variables
  void branchOn(Value *Ok, BasicBlock *Fail) {
    ++St.Binds;
    branchIf(Builder.CreateICmpNE(Ok, i32c(0)), Fail);
  }

  // Run F if an equation has been delayed since the program began
  template <class Fn> void ifDelayed(Fn F) {
    BasicBlock *Yes = newBlock("delayed"), *No = newBlock("none.delayed");
    Value *D = Builder.CreateLoad(i32Ty(), TheModule->getOrInsertGlobal("edoxa_delayed", i32Ty()));
    Builder.CreateCondBr(Builder.CreateICmpNE(D, i32c(0)), Yes, No);
    Builder.SetInsertPoint(Yes);
    F();
    Builder.CreateBr(No);
    Builder.SetInsertPoint(No);
  }

  // Before a condition: where the trail is, for edoxa_settled. 0 if nothing has
  // been delayed so far: then all is newer.
  Value *conditionMark() {
    BasicBlock *Before = Builder.GetInsertBlock(), *At = nullptr;
    Value *M = nullptr;
    ifDelayed([&] {
      M = Builder.CreateCall(rt("edoxa_mark"));
      At = Builder.GetInsertBlock();
    });
    PHINode *P = Builder.CreatePHI(i64Ty(), 2);
    P->addIncoming(i64c(0), Before);
    P->addIncoming(M, At);
    return P;
  }

  // After it: go to Fail if an equation delayed in it has no solution
  void settled(Value *Mark, BasicBlock *Fail) {
    ifDelayed([&] { branchOn(Builder.CreateCall(rt("edoxa_settled"), {Mark}), Fail); });
  }

  // The same in the continuation of a condition: go back to it
  void settledIn(Function *F, unsigned Slot) {
    BasicBlock *Back = BasicBlock::Create(TheContext, "unsolved", F);
    ifDelayed([&] {
      BasicBlock *Go = newBlock("settled");
      Value *Ok = Builder.CreateCall(rt("edoxa_settled"), {Builder.CreateLoad(i64Ty(), slotAddr(Slot))});
      Builder.CreateCondBr(Builder.CreateICmpNE(Ok, i32c(0)), Go, Back);
      Builder.SetInsertPoint(Go);
    });
    IRBuilder<>(Back).CreateRet(i64c(0));
  }

  void jump(BasicBlock *B) { Builder.CreateBr(failTo(B)); }

  // What follows is not reached
  void dead() {
    Builder.SetInsertPoint(newBlock("dead"));
    St.Dead = true;
  }

  // A block to go to when a goal fails from now on
  BasicBlock *failBlock(const char *Name) {
    BasicBlock *B = newBlock(Name);
    if (!Dbg) {
      Clean[B] = {St.Binds, newBlock(Name)};
    }
    return B;
  }

  // Go on at such a block, with the bindings since Mark undone
  void failed(BasicBlock *B, Value *Mark) {
    if (Dbg) {
      Builder.SetInsertPoint(B);
      Builder.CreateCall(rt("edoxa_undo"), {Mark});
      return;
    }
    BasicBlock *C = Clean.at(B).second;
    Clean.erase(B); // a new block may get the same address
    if (B->use_empty()) {
      B->eraseFromParent();
    } else {
      Builder.SetInsertPoint(B);
      Builder.CreateCall(rt("edoxa_undo"), {Mark});
      Builder.CreateBr(C);
    }
    Builder.SetInsertPoint(C);
  }
  static void dropMark(Value *Mark) {
    if (Mark->use_empty()) {
      cast<Instruction>(Mark)->eraseFromParent();
    }
  }

  // ---- numbers -----------------------------------------------------------------

  bool isNum(const std::string &V) const { return Nums.count(V) > 0; }
  bool unused(const std::string &V) {
    const Known &K = St.V[V];
    return !Dbg && !K.Term && !K.Num && !St.Dest.count(V);
  }
  bool unused(const TermP &T) { return T->K == Term::Var && unused(T->Name); }
  bool known(const TermP &T) { // its number is known here
    return T->K == Term::Int || T->K == Term::Float || (T->K == Term::Var && isNum(T->Name) && St.V[T->Name].Num);
  }
  char kindOf(const TermP &T) {
    return T->K == Term::Int ? 'I' : T->K == Term::Float ? 'F' : T->K == Term::Var && isNum(T->Name) ? Nums.at(T->Name) : 0;
  }

  // The term of a variable
  Value *term(const std::string &V) {
    if (!St.Dest.empty()) {
      if (St.Dest.count(V)) {
        fillDest(V);
      }
      fillHolesOf(V);
    }
    if (!Dbg && !St.V[V].Term) {
      Known &K = St.V[V];
      Value *T = K.Num ? makeNum(loadNum(V), Nums.at(V)) : Builder.CreateCall(rt("edoxa_var"));
      Builder.CreateStore(T, slotAddr(Slots.at(V)));
      K.Term = true;
    }
    return loadPtrSlot(Slots.at(V));
  }

  // A number as a term. The integers from -256 to 1023 are shared cells of the
  // runtime (edoxa_small_ints, 56 bytes each), taken without a call.
  Value *makeNum(Value *X, char K) {
    if (K != 'I') {
      return Builder.CreateCall(rt("edoxa_float"), {X});
    }
    if (auto *C = dyn_cast<ConstantInt>(X)) {
      int64_t V = C->getSExtValue();
      if (V >= -256 && V <= 1023) {
        return smallInt(Builder.getInt64((uint64_t)(V + 256)));
      }
      return Builder.CreateCall(rt("edoxa_int"), {X});
    }
    return Builder.CreateCall(boxInt(), {X});
  }
  // edoxa.box_int: edoxa_int, with the shared cells taken inline. A function of
  // its own, inlined by LLVM, so that no caller's block is split here.
  Function *boxInt() {
    if (Function *F = TheModule->getFunction("edoxa.box_int")) {
      return F;
    }
    Function *F = Function::Create(FunctionType::get(ptrTy(), {Builder.getInt64Ty()}, false),
                                   Function::InternalLinkage, "edoxa.box_int", TheModule.get());
    F->addFnAttr(Attribute::AlwaysInline);
    IRBuilder<> B(BasicBlock::Create(TheContext, "entry", F));
    BasicBlock *Small = BasicBlock::Create(TheContext, "small", F), *Big = BasicBlock::Create(TheContext, "big", F);
    Value *Ix = B.CreateAdd(F->getArg(0), B.getInt64(256));
    B.CreateCondBr(B.CreateICmpULE(Ix, B.getInt64(1279)), Small, Big);
    B.SetInsertPoint(Small);
    Value *Table = TheModule->getOrInsertGlobal("edoxa_small_ints", B.getInt8Ty());
    B.CreateRet(B.CreateGEP(B.getInt8Ty(), Table, B.CreateMul(Ix, B.getInt64(56))));
    B.SetInsertPoint(Big);
    B.CreateRet(B.CreateCall(rt("edoxa_int"), {F->getArg(0)}));
    return F;
  }
  Value *smallInt(Value *Ix) {
    Value *Table = TheModule->getOrInsertGlobal("edoxa_small_ints", Builder.getInt8Ty());
    return Builder.CreateGEP(Builder.getInt8Ty(), Table, Builder.CreateMul(Ix, Builder.getInt64(56)));
  }
  Value *loadNum(const std::string &V) { return Builder.CreateLoad(numTy(Nums.at(V)), slotAddr(NumSlots.at(V))); }
  void setNum(const std::string &V, Value *X) {
    Builder.CreateStore(X, slotAddr(NumSlots.at(V)));
    St.V[V].Num = true;
  }
  void setTerm(const std::string &V, Value *T) {
    Builder.CreateStore(T, slotAddr(Slots.at(V)));
    St.V[V].Term = true;
  }

  // ---- destinations ($d) ----------------------------------------------------------

  // Where the address of the destination of V is kept
  Value *destSlot(const std::string &V) {
    Value *&S = DestSlots[V];
    if (!S) {
      BasicBlock *E = Allocas ? Allocas : &Builder.GetInsertBlock()->getParent()->getEntryBlock();
      S = IRBuilder<>(E, E->begin()).CreateAlloca(ptrTy(), nullptr, "dest." + V);
    }
    return S;
  }
  Value *destAddr(const std::string &V) { return Builder.CreateLoad(ptrTy(), destSlot(V)); }
  void setDest(const std::string &V, Value *Addr, const std::string &Of = "") {
    Builder.CreateStore(Addr, destSlot(V));
    St.Dest.insert(V);
    if (!Of.empty()) {
      St.HoleOf[V] = Of;
    }
  }
  // V is no longer a destination: its value has been stored there
  void destDone(const std::string &V) {
    St.Dest.erase(V);
    St.HoleOf.erase(V);
  }

  // Store into the destination of V what is known of it: its number, or a new
  // variable, which is its term from now on
  void fillDest(const std::string &V) {
    Known K = St.V[V];
    Value *Addr = destAddr(V);
    Value *T = K.Num ? makeNum(loadNum(V), Nums.at(V)) : Builder.CreateCall(rt("edoxa_var"));
    storeRemembered(Builder, T, Addr);
    destDone(V);
    setTerm(V, T);
  }
  // Before the term of V is seen: the slots left empty in it
  void fillHolesOf(const std::string &V) {
    std::vector<std::string> Hs;
    for (auto &H : St.HoleOf) {
      if (H.second == V && St.Dest.count(H.first)) {
        Hs.push_back(H.first);
      }
    }
    for (auto &H : Hs) {
      fillDest(H);
    }
  }
  void fillDests(const std::set<std::string> &Except = {}) {
    std::vector<std::string> Ds(St.Dest.begin(), St.Dest.end());
    for (auto &V : Ds) {
      if (!Except.count(V)) {
        fillDest(V);
      }
    }
  }

  // X = Y where X is a destination: build Y and store it there. A variable that
  // is an argument of Y and has not been used becomes an empty slot of it, and
  // a destination itself, which a later goal may fill.
  bool destUnify(const TermP &X, const TermP &Y) {
    if (X->K != Term::Var || !St.Dest.count(X->Name)) {
      return false;
    }
    Counts In;
    countTerm(Y, In);
    if (In.count(X->Name) || (Y->K == Term::Var && !St.V[Y->Name].Term && !St.V[Y->Name].Num)) {
      return false; // X = f(X), or X = Y with nothing known of Y: as usual
    }
    Value *T;
    std::vector<std::pair<unsigned, std::string>> Holes;
    bool Ctor = Y->K == Term::Functor && !Y->Args.empty() && Y->R != Term::RClosure && Y->R != Term::RFunc &&
                Y->R != Term::RApply && Y->R != Term::RLambda;
    if (Ctor) {
      std::vector<Value *> Args;
      for (unsigned I = 0; I < Y->Args.size(); ++I) {
        const TermP &A = Y->Args[I];
        if (A->K == Term::Var && unused(A) && In[A->Name] == 1) {
          Holes.push_back({I, A->Name});
          Args.push_back(ConstantPointerNull::get(ptrTy()));
        } else {
          Args.push_back(build(A));
        }
      }
      std::string Name = Y->Ct ? Y->Ct->Name : Y->Name;
      int Tag = Y->Ct ? Y->Ct->Index : 0;
      T = makeStruct(Name, Tag, Args);
    } else {
      T = build(Y);
    }
    storeRemembered(Builder, T, destAddr(X->Name));
    destDone(X->Name);
    setTerm(X->Name, T);
    if (!Holes.empty()) {
      // the arguments of a structure follow its header of 16 bytes
      Value *ArgsP = Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), T, 16);
      for (auto &H : Holes) {
        setDest(H.second, Builder.CreateConstInBoundsGEP1_64(ptrTy(), ArgsP, H.first), X->Name);
      }
    }
    return true;
  }

  // The fields of edoxaTerm that are read here: see the layout in runtime/rt.h
  Value *hasTag(Value *T, char K) {
    return Builder.CreateICmpEQ(Builder.CreateLoad(i32Ty(), T), i32c(K == 'I' ? 1 : 2));
  }
  Value *payload(Value *T, char K) {
    return Builder.CreateLoad(numTy(K), Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), T, 16));
  }

  // The number of a term; an error at run time if it is not one
  Value *force(Value *T, char K) {
    BasicBlock *Fast = newBlock("num"), *Slow = newBlock("num.slow"), *Done = newBlock("num.ok");
    Builder.CreateCondBr(hasTag(T, K), Fast, Slow);
    Builder.SetInsertPoint(Fast);
    Value *X = payload(T, K);
    Builder.CreateBr(Done);
    Builder.SetInsertPoint(Slow);
    Value *Y = Builder.CreateCall(rt(K == 'I' ? "edoxa_int_value" : "edoxa_float_value"), {T});
    Builder.CreateBr(Done);
    Builder.SetInsertPoint(Done);
    PHINode *P = Builder.CreatePHI(numTy(K), 2);
    P->addIncoming(X, Fast);
    P->addIncoming(Y, Slow);
    return P;
  }

  Value *num(const TermP &T, char K) {
    if (T->K == Term::Int && K == 'I') {
      return i64c(T->I);
    }
    if (T->K == Term::Float && K == 'F') {
      return ConstantFP::get(numTy('F'), T->F);
    }
    if (T->K == Term::Var && isNum(T->Name)) {
      if (!St.V[T->Name].Num) {
        setNum(T->Name, force(term(T->Name), K));
      }
      return loadNum(T->Name);
    }
    return force(build(T), K);
  }

  // ---- taking terms apart ----------------------------------------------------------

  Value *field(Value *T, llvm::Type *Ty, int Offset) {
    return Builder.CreateLoad(Ty, Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), T, Offset));
  }
  Value *isStruct(Value *T) { return Builder.CreateICmpEQ(Builder.CreateLoad(i32Ty(), T), i32c(4)); }

  static bool isCtor(const TermP &T) {
    return T->K == Term::Functor && T->R == Term::RCtor && T->Ct;
  }
  static int functors(const TermP &T) {
    int N = T->K == Term::Functor;
    for (auto &A : T->Args) {
      N += functors(A);
    }
    return N;
  }

  // Go to Struct if the term T is bound to a constructor, else to Other. The
  // dereferenced term is the result, in both.
  std::pair<Value *, Value *> split(Value *T, BasicBlock *Struct, BasicBlock *Other) {
    BasicBlock *From = Builder.GetInsertBlock(), *Deref = newBlock("deref");
    Builder.CreateCondBr(isStruct(T), Struct, Deref);
    Builder.SetInsertPoint(Deref);
    Value *D = Builder.CreateCall(rt("edoxa_deref"), {T});
    Builder.CreateCondBr(isStruct(D), Struct, Other);
    Builder.SetInsertPoint(Struct);
    PHINode *P = Builder.CreatePHI(ptrTy(), 2);
    P->addIncoming(T, From);
    P->addIncoming(D, Deref);
    return {P, D};
  }

  // The term X = the number N. Ground: X is known to be ground, so it is a number
  void matchNum(Value *X, Value *N, char K, BasicBlock *Fail, bool IsGround = false) {
    BasicBlock *Fast = newBlock("num"), *Slow = newBlock("num.slow"), *Done = newBlock("num.ok");
    Builder.CreateCondBr(hasTag(X, K), Fast, Slow);
    Builder.SetInsertPoint(Fast);
    Value *Y = payload(X, K);
    branchIf(K == 'I' ? Builder.CreateICmpEQ(Y, N) : Builder.CreateFCmpOEQ(Y, N), Fail);
    Builder.CreateBr(Done);
    Builder.SetInsertPoint(Slow);
    if (IsGround) {
      Value *D = Builder.CreateCall(rt("edoxa_deref"), {X});
      branchIf(hasTag(D, K), Fail);
      Value *Y = payload(D, K);
      branchIf(K == 'I' ? Builder.CreateICmpEQ(Y, N) : Builder.CreateFCmpOEQ(Y, N), Fail);
    } else {
      branchOn(Builder.CreateCall(rt("edoxa_unify"), {X, makeNum(N, K)}), Fail);
    }
    Builder.CreateBr(Done);
    Builder.SetInsertPoint(Done);
  }

  // The term X = T. Ground: X is known to be ground, so it is not a variable
  void match(Value *X, const TermP &T, BasicBlock *Fail, bool IsGround = false) {
    if (Dbg) {
      branchOn(Builder.CreateCall(rt("edoxa_unify"), {X, build(T)}), Fail);
    } else if (unused(T)) {
      setTerm(T->Name, X);
    } else if (known(T)) {
      matchNum(X, num(T, kindOf(T)), kindOf(T), Fail, IsGround);
    } else if (isCtor(T) && functors(T) <= 8) { // the code for a larger one would be too long
      BasicBlock *Struct = newBlock("bound"), *Other = newBlock("unbound");
      State Before = St;
      std::vector<Arm> Arms;
      auto D = split(X, Struct, Other);
      branchIf(Builder.CreateICmpEQ(field(D.first, i32Ty(), 8), i32c(ctorNum(T->Ct->Name, T->Ct->Index))), Fail);
      if (!T->Args.empty()) {
        Value *Args = Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), D.first, 16);
        std::vector<std::pair<Value *, TermP>> Parts;
        for (size_t I = 0; I < T->Args.size(); ++I) {
          const TermP &A = T->Args[I];
          if (!unused(A) || Occurs[A->Name] > 1) { // else it occurs nowhere else
            Parts.push_back({Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_64(ptrTy(), Args, I)), A});
          }
        }
        for (auto &X : Parts) {
          match(X.first, X.second, Fail, IsGround);
        }
      }
      endArm(Arms);
      Builder.SetInsertPoint(Other);
      St = Before;
      if (IsGround) {
        Builder.CreateBr(failTo(Fail));
      } else {
        branchOn(Builder.CreateCall(rt("edoxa_unify"), {D.second, build(T)}), Fail);
        endArm(Arms);
      }
      Counts In;
      countTerm(T, In);
      join(Arms, In);
    } else {
      branchOn(Builder.CreateCall(rt("edoxa_unify"), {X, build(T)}), Fail);
    }
  }

  // T = X, a number
  void assign(const TermP &T, Value *X, char K, BasicBlock *Fail, bool IsGround = false) {
    if (known(T)) {
      Value *Y = num(T, K);
      branchIf(K == 'I' ? Builder.CreateICmpEQ(X, Y) : Builder.CreateFCmpOEQ(X, Y), Fail);
      return;
    }
    if (T->K == Term::Var && isNum(T->Name)) {
      if (!unused(T->Name)) {
        matchNum(term(T->Name), X, K, Fail, IsGround);
      }
      setNum(T->Name, X);
      return;
    }
    match(makeNum(X, K), T, Fail, true);
  }

  // An operation of runtime/builtins.cpp on numbers; false if it is another goal
  bool arithmetic(const GoalP &G, BasicBlock *Fail) {
    static const std::map<std::string, std::pair<char, const char *>> Ops = {
        {"edoxa_int_add", {'I', "+"}},    {"edoxa_int_sub", {'I', "-"}},    {"edoxa_int_mul", {'I', "*"}},
        {"edoxa_int_div", {'I', "/"}},    {"edoxa_int_mod", {'I', "%"}},    {"edoxa_int_neg", {'I', "~"}},
        {"edoxa_int_abs", {'I', "a"}},    {"edoxa_int_min", {'I', "m"}},    {"edoxa_int_max", {'I', "M"}},
        {"edoxa_int_lt", {'I', "<"}},     {"edoxa_int_gt", {'I', ">"}},     {"edoxa_int_le", {'I', "l"}},
        {"edoxa_int_ge", {'I', "g"}},     {"edoxa_float_add", {'F', "+"}},  {"edoxa_float_sub", {'F', "-"}},
        {"edoxa_float_mul", {'F', "*"}},  {"edoxa_float_div", {'F', "/"}},  {"edoxa_float_neg", {'F', "~"}},
        {"edoxa_float_abs", {'F', "a"}},  {"edoxa_float_min", {'F', "m"}},  {"edoxa_float_max", {'F', "M"}},
        {"edoxa_float_sqrt", {'F', "s"}}, {"edoxa_float_lt", {'F', "<"}},   {"edoxa_float_gt", {'F', ">"}},
        {"edoxa_float_le", {'F', "l"}},   {"edoxa_float_ge", {'F', "g"}},   {"edoxa_int_to_float", {'I', "r"}},
    };
    auto It = Dbg ? Ops.end() : Ops.find(G->Pred->Foreign);
    if (It == Ops.end()) {
      return false;
    }
    char K = It->second.first, Op = *It->second.second;
    bool Int = K == 'I';
    auto &B = Builder;
    if (Op == '/' && !known(G->Args[0])) {
      Value *D = num(G->Args[1], K); // a division by zero is reported first
      B.CreateCall(rt(Int ? "edoxa_idiv" : "edoxa_fdiv"), {Constant::getNullValue(numTy(K)), D});
    }
    Value *X = num(G->Args[0], K), *R = nullptr;
    if (Op == '~' || Op == 'a' || Op == 's' || Op == 'r') {
      switch (Op) {
      case '~': R = Int ? B.CreateNeg(X) : B.CreateFNeg(X); break;
      case 'a':
        R = Int ? B.CreateSelect(B.CreateICmpSLT(X, i64c(0)), B.CreateNeg(X), X)
                : (Value *)B.CreateUnaryIntrinsic(Intrinsic::fabs, X);
        break;
      case 's': R = B.CreateUnaryIntrinsic(Intrinsic::sqrt, X); break;
      default: R = B.CreateSIToFP(X, numTy('F')); K = 'F';
      }
      assign(G->Args[1], R, K, Fail);
      return true;
    }
    Value *Y = num(G->Args[1], K);
    auto Less = [&](Value *P, Value *Q) { return Int ? B.CreateICmpSLT(P, Q) : B.CreateFCmpOLT(P, Q); };
    auto LessEq = [&](Value *P, Value *Q) { return Int ? B.CreateICmpSLE(P, Q) : B.CreateFCmpOLE(P, Q); };
    switch (Op) {
    case '<': branchIf(Less(X, Y), Fail); return true;
    case '>': branchIf(Less(Y, X), Fail); return true;
    case 'l': branchIf(LessEq(X, Y), Fail); return true;
    case 'g': branchIf(LessEq(Y, X), Fail); return true;
    case '+': R = Int ? B.CreateAdd(X, Y) : B.CreateFAdd(X, Y); break;
    case '-': R = Int ? B.CreateSub(X, Y) : B.CreateFSub(X, Y); break;
    case '*': R = Int ? B.CreateMul(X, Y) : B.CreateFMul(X, Y); break;
    case 'm': R = B.CreateSelect(Less(Y, X), Y, X); break;
    case 'M': R = B.CreateSelect(Less(X, Y), Y, X); break;
    case '/':
      if (auto *C = dyn_cast<ConstantInt>(Y); C && C->getSExtValue() > 0) {
        R = B.CreateSDiv(X, Y);
      } else {
        R = B.CreateCall(rt(Int ? "edoxa_idiv" : "edoxa_fdiv"), {X, Y});
      }
      break;
    default:
      if (auto *C = dyn_cast<ConstantInt>(Y); C && C->getSExtValue() > 0) {
        Value *M = B.CreateSRem(X, Y);
        R = B.CreateSelect(B.CreateICmpSLT(M, i64c(0)), B.CreateAdd(M, Y), M);
      } else {
        R = B.CreateCall(rt("edoxa_imod"), {X, Y});
      }
    }
    assign(G->Args[2], R, K, Fail);
    return true;
  }

  // ---- branches that meet again --------------------------------------------------

  struct Arm {
    BasicBlock *B;
    State S;
  };
  void endArm(std::vector<Arm> &Arms) {
    if (St.Dead) {
      Builder.CreateUnreachable();
    } else {
      Arms.push_back({Builder.GetInsertBlock(), St});
    }
  }

  // Go on after the arms of G. What every arm knows is still known; a variable
  // that is needed later and for which they know different things becomes a term.
  void join(std::vector<Arm> &Arms, const GoalP &G) {
    Counts In;
    countGoal(G, In);
    join(Arms, In);
  }
  void join(std::vector<Arm> &Arms, Counts &In) {
    if (Arms.empty()) {
      dead();
      return;
    }
    State R;
    for (Arm &A : Arms) {
      R.Binds = std::max(R.Binds, A.S.Binds);
    }
    // A destination that every arm still has, of the same term, stays one;
    // where the arms differ, those that have it fill it
    std::set<std::string> AnyDest;
    for (Arm &A : Arms) {
      AnyDest.insert(A.S.Dest.begin(), A.S.Dest.end());
    }
    for (auto &V : AnyDest) {
      bool All = true;
      for (Arm &A : Arms) {
        auto H = A.S.HoleOf.find(V), H0 = Arms[0].S.HoleOf.find(V);
        All &= A.S.Dest.count(V) && (H == A.S.HoleOf.end() ? "" : H->second) ==
                                        (H0 == Arms[0].S.HoleOf.end() ? "" : H0->second);
      }
      if (All) {
        R.Dest.insert(V);
        if (Arms[0].S.HoleOf.count(V)) {
          R.HoleOf[V] = Arms[0].S.HoleOf.at(V);
        }
        continue;
      }
      for (Arm &A : Arms) {
        if (A.S.Dest.count(V)) {
          Builder.SetInsertPoint(A.B);
          St = A.S;
          fillDest(V);
          A.S = St;
        }
      }
    }
    for (auto &N : Slots) {
      if (Dbg) {
        break;
      }
      const std::string &V = N.first;
      bool Term = true, Num = true, Used = false;
      for (Arm &A : Arms) {
        Known K = A.S.V[V];
        Term &= K.Term;
        Num &= K.Num;
        Used |= K.Term || K.Num;
      }
      if (!Term && !Num && Used && Occurs[V] > In[V]) {
        for (Arm &A : Arms) {
          Builder.SetInsertPoint(A.B);
          St = A.S;
          term(V);
          A.S = St;
        }
        Term = true;
      }
      R.V[V] = {Term, Num};
    }
    BasicBlock *J = newBlock("join");
    for (Arm &A : Arms) {
      Builder.SetInsertPoint(A.B);
      Builder.CreateBr(J);
    }
    Builder.SetInsertPoint(J);
    St = R;
  }

  // Before G is compiled into functions of its own, or the goals after it:
  // the unused variables that they share must exist
  void settle(const GoalP &G, bool All) {
    Counts In;
    countGoal(G, In);
    for (auto &N : Slots) {
      int C = In[N.first];
      if (C && unused(N.first) && (All || Occurs[N.first] > C)) {
        term(N.first);
      }
    }
  }
  void makeTerms(const GoalP &G) {
    Counts In;
    countGoal(G, In);
    for (auto &V : In) {
      if (!Dbg) {
        term(V.first);
      }
    }
  }

  // ---- calls of native entries ---------------------------------------------------

  Native *nativeFor(const GoalP &G) {
    if (Dbg || G->K != Goal::Call || !G->Pred || (!G->Pred->Foreign.empty() && !G->Pred->ForeignNative) ||
        !isInline(G)) {
      return nullptr;
    }
    Native *N = NativeFor(G->Pred, G->ModeIx);
    for (size_t I = 0; N && I < G->Args.size(); ++I) {
      const TermP &A = G->Args[I];
      if (N->In[I] && !known(A) && !(A->K == Term::Var && isNum(A->Name) && !unused(A->Name))) {
        return nullptr;
      }
    }
    return N;
  }

  // Are the numbers that N needs known? (else testInputs)
  bool inputsKnown(const GoalP &G, const Native &N) {
    for (size_t I = 0; I < G->Args.size(); ++I) {
      if (N.In[I] && !known(G->Args[I])) {
        return false;
      }
    }
    return true;
  }
  void testInputs(const GoalP &G, const Native &N, BasicBlock *NotNumbers) {
    for (size_t I = 0; I < G->Args.size(); ++I) {
      const TermP &A = G->Args[I];
      if (!N.In[I] || known(A)) {
        continue;
      }
      Value *T = term(A->Name); // its slot, unless it is a destination
      BasicBlock *From = Builder.GetInsertBlock(), *Deref = newBlock("in.deref"), *Yes = newBlock("in.num");
      Builder.CreateCondBr(hasTag(T, N.In[I]), Yes, Deref);
      Builder.SetInsertPoint(Deref);
      Value *D = Builder.CreateCall(rt("edoxa_deref"), {T});
      Builder.CreateCondBr(hasTag(D, N.In[I]), Yes, NotNumbers);
      Builder.SetInsertPoint(Yes);
      PHINode *P = Builder.CreatePHI(ptrTy(), 2);
      P->addIncoming(T, From);
      P->addIncoming(D, Deref);
      setNum(A->Name, payload(P, N.In[I]));
    }
  }

  // $n can be called if its results go to variables that nothing has used
  bool canReturn(const GoalP &G, const Native &N) {
    if (!N.N) {
      return false;
    }
    Counts C;
    for (auto &A : G->Args) {
      countTerm(A, C);
    }
    for (int I : N.Outs) {
      const TermP &A = G->Args[I];
      if (!unused(A) || (N.Kind[I] != 'T' && !isNum(A->Name)) || C[A->Name] > 1) {
        return false;
      }
    }
    return true;
  }

  CallInst *nativeCall(const GoalP &G, const Native &N, bool Return) {
    std::vector<Value *> Vs;
    for (size_t I = 0; I < G->Args.size(); ++I) {
      if (Return && std::count(N.Outs.begin(), N.Outs.end(), (int)I)) {
        continue;
      }
      Vs.push_back(N.In[I] ? num(G->Args[I], N.In[I]) : build(G->Args[I]));
    }
    ++St.Binds;
    CallInst *C = Builder.CreateCall(Return ? N.N : N.B, Vs);
    C->setCallingConv(CallingConv::Tail);
    return C;
  }

  // A foreign native call whose results go to variables that nothing has used, or
  // are numbers that are known: $n, then a comparison for each known one. It
  // binds nothing, so a failure has nothing to undo, and it leaves no call to do.
  bool foreignCall(const GoalP &G, const Native &N, BasicBlock *Fail) {
    if (!G->Pred->ForeignNative || !N.N) {
      return false;
    }
    Counts C;
    for (auto &A : G->Args) {
      countTerm(A, C);
    }
    for (int I : N.Outs) {
      const TermP &A = G->Args[I];
      bool Free = unused(A) && (N.Kind[I] == 'T' || isNum(A->Name)) && C[A->Name] == 1;
      bool Known = N.Kind[I] != 'T' && known(A) && kindOf(A) == N.Kind[I];
      if (!Free && !Known) {
        return false;
      }
    }
    std::vector<Value *> Vs;
    for (size_t I = 0; I < G->Args.size(); ++I) {
      if (!std::count(N.Outs.begin(), N.Outs.end(), (int)I)) {
        Vs.push_back(N.In[I] ? num(G->Args[I], N.In[I]) : build(G->Args[I]));
      }
    }
    CallInst *Call = Builder.CreateCall(N.N, Vs);
    Call->setCallingConv(CallingConv::Tail);
    BasicBlock *Ok = newBlock("called");
    Builder.CreateCondBr(Builder.CreateICmpEQ(Builder.CreateExtractValue(Call, 0), i32c(1)), Ok, failTo(Fail));
    Builder.SetInsertPoint(Ok);
    for (size_t J = 0; J < N.Outs.size(); ++J) {
      const TermP &A = G->Args[N.Outs[J]];
      char K = N.Kind[N.Outs[J]];
      Value *R = Builder.CreateExtractValue(Call, (unsigned)J + 1);
      if (K != 'T' && known(A)) {
        Value *V = num(A, K);
        Value *Eq = K == 'F' ? Builder.CreateFCmpOEQ(R, V) : Builder.CreateICmpEQ(R, V);
        BasicBlock *Same = newBlock("same");
        Builder.CreateCondBr(Eq, Same, failTo(Fail));
        Builder.SetInsertPoint(Same);
      } else {
        K == 'T' ? setTerm(A->Name, R) : setNum(A->Name, R);
      }
    }
    return true;
  }

  // $d can be called if each output of G is a destination, or a variable that
  // nothing has used and that occurs once in G
  bool destOutputs(const GoalP &G, const Native &N, bool OnlyDest) {
    if (!N.D) {
      return false;
    }
    Counts C;
    for (auto &A : G->Args) {
      countTerm(A, C);
    }
    for (size_t I = 0; I < G->Args.size(); ++I) {
      const TermP &A = G->Args[I];
      if (!N.Out[I]) {
        continue;
      }
      if (A->K != Term::Var || C[A->Name] > 1) {
        return false;
      }
      if (!St.Dest.count(A->Name) && (OnlyDest || !unused(A))) {
        return false;
      }
    }
    return true;
  }

  // The arguments of $d: inputs as for $b, and for each output an address
  std::vector<Value *> destArgs(const GoalP &G, const Native &N, std::vector<std::pair<std::string, Value *>> &Outs) {
    std::vector<Value *> Vs;
    for (size_t I = 0; I < G->Args.size(); ++I) {
      const TermP &A = G->Args[I];
      if (N.Out[I]) {
        Value *Addr;
        if (St.Dest.count(A->Name)) {
          Addr = destAddr(A->Name);
        } else {
          BasicBlock *E = Allocas ? Allocas : &Builder.GetInsertBlock()->getParent()->getEntryBlock();
          Addr = IRBuilder<>(E, E->begin()).CreateAlloca(ptrTy(), nullptr, "out." + A->Name);
        }
        Vs.push_back(Addr);
        Outs.push_back({A->Name, Addr});
      } else {
        Vs.push_back(N.In[I] ? num(A, N.In[I]) : build(A));
      }
    }
    return Vs;
  }

  // G through $d: it stores its results where they are wanted
  bool destCall(const GoalP &G, const Native &N, BasicBlock *Fail) {
    if (canReturn(G, N) || !destOutputs(G, N, false)) {
      return false;
    }
    std::vector<std::pair<std::string, Value *>> Outs;
    std::vector<Value *> Vs = destArgs(G, N, Outs);
    ++St.Binds;
    CallInst *C = Builder.CreateCall(N.D, Vs);
    C->setCallingConv(CallingConv::Tail);
    BasicBlock *Ok = newBlock("called"), *Not = newBlock("call.not"), *Pending = newBlock("call.pending");
    Builder.CreateCondBr(Builder.CreateICmpEQ(C, i32c(1)), Ok, Not);
    Builder.SetInsertPoint(Not);
    Builder.CreateCondBr(Builder.CreateICmpEQ(C, i32c(2)), Pending, failTo(Fail));
    Builder.SetInsertPoint(Pending);
    branchOn(Builder.CreateCall(rt("edoxa_run_pending")), Fail);
    Builder.CreateBr(Ok);
    Builder.SetInsertPoint(Ok);
    for (auto &O : Outs) {
      Value *T = Builder.CreateLoad(ptrTy(), O.second);
      destDone(O.first);
      setTerm(O.first, T);
    }
    return true;
  }

  // Call N, finish what it may have left to do, and take its results
  void callNative(const GoalP &G, const Native &N, BasicBlock *Fail) {
    if (foreignCall(G, N, Fail) || destCall(G, N, Fail)) {
      return;
    }
    bool Return = canReturn(G, N);
    CallInst *C = nativeCall(G, N, Return);
    Value *Status = Return ? Builder.CreateExtractValue(C, 0) : C;
    std::vector<Value *> Rs;
    for (size_t I = 0; Return && I < N.Outs.size(); ++I) {
      Rs.push_back(Builder.CreateExtractValue(C, (unsigned)I + 1));
    }
    BasicBlock *From = Builder.GetInsertBlock();
    BasicBlock *Ok = newBlock("called"), *Not = newBlock("call.not"), *Pending = newBlock("call.pending");
    Builder.CreateCondBr(Builder.CreateICmpEQ(Status, i32c(1)), Ok, Not);
    Builder.SetInsertPoint(Not);
    Builder.CreateCondBr(Builder.CreateICmpEQ(Status, i32c(2)), Pending, failTo(Fail));
    Builder.SetInsertPoint(Pending);
    branchOn(Builder.CreateCall(rt("edoxa_run_pending")), Fail);
    std::vector<Value *> Ps;
    for (size_t I = 0; I < Rs.size(); ++I) {
      if (N.Kind[N.Outs[I]] == 'T') {
        Ps.push_back(Rs[I]);
        continue;
      }
      Value *Bits = Builder.CreateBitCast(Rs[I], i64Ty());
      Ps.push_back(force(Builder.CreateIntToPtr(Bits, ptrTy()), N.Kind[N.Outs[I]]));
    }
    BasicBlock *Last = Builder.GetInsertBlock();
    Builder.CreateBr(Ok);
    Builder.SetInsertPoint(Ok);
    std::vector<PHINode *> Phis;
    for (size_t I = 0; I < Rs.size(); ++I) {
      PHINode *P = Builder.CreatePHI(Rs[I]->getType(), 2);
      P->addIncoming(Rs[I], From);
      P->addIncoming(Ps[I], Last);
      Phis.push_back(P);
    }
    for (size_t I = 0; I < Rs.size(); ++I) {
      const std::string &V = G->Args[N.Outs[I]]->Name;
      N.Kind[N.Outs[I]] == 'T' ? setTerm(V, Phis[I]) : setNum(V, Phis[I]);
    }
  }

  void plainCall(const GoalP &G, BasicBlock *Fail) {
    Value *Args = callArgs(G, 0);
    branchOn(Builder.CreateCall(DirectOf(G->Pred, G->ModeIx), {Args}), Fail);
  }

  void inlineCall(const GoalP &G, BasicBlock *Fail) {
    Native *N = nativeFor(G);
    if (!N) {
      plainCall(G, Fail);
      return;
    }
    if (inputsKnown(G, *N)) {
      callNative(G, *N, Fail);
      return;
    }
    State Before = St;
    BasicBlock *NotNumbers = newBlock("in.terms");
    testInputs(G, *N, NotNumbers);
    std::vector<Arm> Arms;
    callNative(G, *N, Fail);
    endArm(Arms);
    Builder.SetInsertPoint(NotNumbers);
    St = Before;
    plainCall(G, Fail);
    endArm(Arms);
    join(Arms, G);
  }

  Value *recordTail(const GoalP &G) {
    Value *Args = callArgs(G, 0);
    return Builder.CreateCall(rt("edoxa_tail"), {TailOf(G->Pred, G->ModeIx), Args, i32c((int)G->Args.size())});
  }

  // G is the last goal of a procedure with a direct entry (Next::Tail)
  void lastCall(const GoalP &G) {
    Native *N = nativeFor(G);
    if (N) {
      BasicBlock *NotNumbers = nullptr;
      State Before = St;
      if (!inputsKnown(G, *N)) {
        NotNumbers = newBlock("in.terms");
        testInputs(G, *N, NotNumbers);
      }
      // what it leaves to do is left to our caller
      bool Return = canReturn(G, *N);
      CallInst *C = nativeCall(G, *N, Return);
      Builder.CreateRet(Builder.CreateZExt(Return ? Builder.CreateExtractValue(C, 0) : C, i64Ty()));
      if (!NotNumbers) {
        return;
      }
      Builder.SetInsertPoint(NotNumbers);
      St = Before;
    }
    Builder.CreateRet(recordTail(G));
  }

  // ---- native entries --------------------------------------------------------------

  llvm::Type *nativeTy() { return Builder.GetInsertBlock()->getParent()->getReturnType(); }

  void retNative(Value *Status, const std::vector<Value *> &Rs) {
    if (!nativeTy()->isStructTy()) {
      Builder.CreateRet(Status);
      return;
    }
    Value *R = Builder.CreateInsertValue(PoisonValue::get(nativeTy()), Status, 0);
    for (size_t I = 0; I < Rs.size(); ++I) {
      R = Builder.CreateInsertValue(R, Rs[I], (unsigned)I + 1);
    }
    Builder.CreateRet(R);
  }

  void missing(size_t I) {
    if (!St.Dead) {
      MissingIx.insert(I);
    }
  }

  void nativeReturn() {
    fillDests();
    std::vector<Value *> Rs;
    for (size_t I = 0; I < Results.size(); ++I) {
      if (ResultKinds[I] == 'T') {
        Rs.push_back(build(Results[I]));
      } else if (known(Results[I])) {
        Rs.push_back(num(Results[I], ResultKinds[I]));
      } else {
        missing(I);
        Rs.push_back(Constant::getNullValue(numTy(ResultKinds[I])));
      }
    }
    retNative(i32c(1), Rs);
  }

  // G is the last goal of a native entry: jump to another one if it returns
  // what we return, else leave the call to our caller
  void lastNativeCall(const GoalP &G) {
    Native *N = nativeFor(G);
    BasicBlock *NotNumbers = nullptr;
    State Before = St;
    if (N && !inputsKnown(G, *N)) {
      NotNumbers = newBlock("in.terms");
      testInputs(G, *N, NotNumbers);
    }
    auto Same = [&](const TermP &A, const TermP &B) {
      return A->K == Term::Var && B->K == Term::Var && A->Name == B->Name;
    };
    if (N && Results.empty() && destOutputs(G, *N, true)) {
      // its results go where ours go: a jump to its $d
      std::vector<std::pair<std::string, Value *>> Outs;
      std::vector<Value *> Vs = destArgs(G, *N, Outs);
      std::set<std::string> Passed;
      for (auto &O : Outs) {
        Passed.insert(O.first);
      }
      fillDests(Passed);
      CallInst *C = Builder.CreateCall(N->D, Vs);
      C->setCallingConv(CallingConv::Tail);
      C->setTailCallKind(CallInst::TCK_MustTail);
      Builder.CreateRet(C);
      if (NotNumbers) {
        Builder.SetInsertPoint(NotNumbers);
        St = Before;
        leaveCall(G, nullptr);
      }
      return;
    }
    bool Return = N && !Results.empty() && canReturn(G, *N);
    bool Jump = N && (Results.empty() || (Return && Results.size() == N->Outs.size()));
    for (size_t I = 0; Jump && I < Results.size(); ++I) {
      Jump = Same(Results[I], G->Args[N->Outs[I]]) && ResultKinds[I] == N->Kind[N->Outs[I]];
    }
    if (Jump) {
      CallInst *C = nativeCall(G, *N, Return);
      C->setTailCallKind(CallInst::TCK_MustTail);
      Builder.CreateRet(C);
    } else {
      // to return a term is not worth a call that is not a jump
      for (size_t I = 0; N && I < Results.size(); ++I) {
        if (ResultKinds[I] == 'T') {
          missing(I);
        }
      }
      leaveCall(G, Return ? N : nullptr);
    }
    if (NotNumbers) {
      Builder.SetInsertPoint(NotNumbers);
      St = Before;
      leaveCall(G, nullptr);
    }
  }

  // N: an entry that returns the numbers among its arguments
  void leaveCall(const GoalP &G, Native *N) {
    Value *Tail = recordTail(G); // its arguments fill the destinations among them
    fillDests();
    std::vector<Value *> Rs;
    for (size_t I = 0; I < Results.size(); ++I) {
      const TermP &R = Results[I];
      if (ResultKinds[I] == 'T') {
        Rs.push_back(build(R));
        continue;
      }
      bool Ok = known(R);
      for (size_t J = 0; N && !Ok && J < N->Outs.size(); ++J) {
        const TermP &A = G->Args[N->Outs[J]];
        Ok = A->K == Term::Var && R->K == Term::Var && A->Name == R->Name;
      }
      if (!Ok) {
        missing(I);
      }
      Value *Bits = Builder.CreatePtrToInt(build(R), i64Ty());
      Rs.push_back(Builder.CreateBitCast(Bits, numTy(ResultKinds[I])));
    }
    retNative(Builder.CreateTrunc(Tail, i32Ty()), Rs);
  }

  // ---- goals -------------------------------------------------------------------

  Value *callArgs(const GoalP &G, size_t From) {
    std::vector<Value *> Vs;
    for (size_t I = From; I < G->Args.size(); ++I) {
      Vs.push_back(build(G->Args[I]));
    }
    return array(Vs);
  }

  void inlineGoal(const GoalP &G, BasicBlock *Fail) {
    at(G->Line);
    callSite(G);
    switch (G->K) {
    case Goal::True:
      return;
    case Goal::Fail:
      jump(Fail);
      dead();
      return;
    case Goal::NewVars:
      for (auto &V : G->Vars) {
        if (!Dbg) {
          St.V[V] = Known();
          continue;
        }
        Builder.CreateStore(Builder.CreateCall(rt("edoxa_var")), slotAddr(Slots.at(V)));
      }
      return;
    case Goal::Unify: {
      if (!Dbg && !St.Dest.empty() && (destUnify(G->A, G->B) || destUnify(G->B, G->A))) {
        return;
      }
      if (!Dbg) {
        for (int Side = 0; Side < 2; ++Side) {
          const TermP &X = Side ? G->B : G->A, &Y = Side ? G->A : G->B;
          if (known(X) && kindOf(X)) {
            assign(Y, num(X, kindOf(X)), kindOf(X), Fail, Side ? G->GroundA : G->GroundB);
            return;
          }
        }
        for (int Side = 0; Side < 2; ++Side) {
          const TermP &X = Side ? G->B : G->A, &Y = Side ? G->A : G->B;
          Counts In;
          countTerm(Y, In);
          if (unused(X) && !In.count(X->Name)) {
            setTerm(X->Name, build(Y)); // X is Y from now on
            return;
          }
        }
        for (int Side = 0; Side < 2; ++Side) {
          const TermP &X = Side ? G->B : G->A, &Y = Side ? G->A : G->B;
          if (X->K == Term::Var) {
            match(term(X->Name), Y, Fail, Side ? G->GroundB : G->GroundA);
            return;
          }
        }
      }
      Value *A = build(G->A), *B = build(G->B);
      branchOn(Builder.CreateCall(rt("edoxa_unify"), {A, B}), Fail);
      return;
    }
    case Goal::Call:
      if (!G->Pred->Foreign.empty() && arithmetic(G, Fail)) {
        return;
      }
      inlineCall(G, Fail);
      if (!Dbg && (G->Pred->Foreign == "edoxa_error" || G->Pred->Foreign == "edoxa_exit")) {
        Builder.CreateUnreachable(); // they do not return
        dead();
      } else if (!Dbg && G->CallDet == Det::Failure) {
        jump(Fail); // it never succeeds: what follows binds nothing
        dead();
      }
      return;
    case Goal::HOCall: {
      Value *C = build(G->Args[0]);
      Value *Args = callArgs(G, 1);
      branchOn(Builder.CreateCall(rt(G->Name == "$apply" ? "edoxa_apply" : "edoxa_call_once"), {C, Args, i32c((int)G->Args.size() - 1)}), Fail);
      return;
    }
    case Goal::Conj:
    case Goal::Some:
      for (auto &S : G->Sub) {
        inlineGoal(S, Fail);
      }
      return;
    case Goal::Pi:
      freshConstants(G);
      for (auto &S : G->Sub) {
        inlineGoal(S, Fail);
      }
      return;
    case Goal::Not:
      negation(G, Fail);
      return;
    case Goal::ITE: {
      Value *Mark = Builder.CreateCall(rt("edoxa_mark"));
      Value *Begin = mustSettle(G) ? conditionMark() : nullptr;
      State Before = St;
      BasicBlock *ElseB = failBlock("else");
      std::vector<Arm> Arms;
      inlineGoal(G->Sub[0], ElseB);
      if (Begin) {
        settled(Begin, ElseB);
      }
      inlineGoal(G->Sub[1], Fail);
      endArm(Arms);
      failed(ElseB, Mark);
      dropMark(Mark);
      St = Before;
      inlineGoal(G->Sub[2], Fail);
      endArm(Arms);
      join(Arms, G);
      return;
    }
    case Goal::Select: {
      std::vector<Arm> Arms;
      State Before;
      SwitchInst *Sw = guards(G, Fail);
      Before = St;
      for (size_t I = 0; I < G->Branches.size(); ++I) {
        BasicBlock *Case = newBlock("sel");
        Sw->addCase(ConstantInt::get(i32Ty(), I), Case);
        Builder.SetInsertPoint(Case);
        St = Before;
        inlineGoal(G->Branches[I].Body, Fail);
        endArm(Arms);
      }
      join(Arms, G);
      return;
    }
    default:
      LogErrorAt(P.File, G->Line, "internal error: goal is not inline");
    }
  }

  // not G: succeeds (undoing G's bindings) when G has no solution
  void negation(const GoalP &G, BasicBlock *Fail) {
    Function *F = Builder.GetInsertBlock()->getParent();
    Value *Mark = Builder.CreateCall(rt("edoxa_mark"));
    std::vector<GoalP> Inner;
    flattenConj(G->Sub[0], Inner);
    bool AllInline = true;
    for (auto &S : Inner) {
      AllInline &= isInline(S);
    }
    Value *Begin = mustSettle(G) ? conditionMark() : nullptr;
    BasicBlock *Ok = failBlock("not.ok"), *Bad = failBlock("not.bad");
    State Before = St;
    if (AllInline) {
      for (auto &S : Inner) {
        inlineGoal(S, Ok);
      }
      if (Begin) {
        settled(Begin, Ok);
      }
      jump(Bad);
    } else {
      unsigned Slot = BarrierSlots.at(G.get());
      Value *B = Builder.CreateCall(rt("edoxa_barrier"));
      Builder.CreateStore(B, slotAddr(Slot));
      // The inner goal's success continuation returns the barrier
      if (Begin) {
        Builder.CreateStore(Begin, slotAddr(Slot + 1));
      }
      Function *NegK = newFn("negk");
      {
        SavedIP S = enter(NegK);
        if (Begin) {
          settledIn(NegK, Slot + 1);
        }
        Builder.CreateRet(Builder.CreateLoad(i64Ty(), slotAddr(Slot)));
        leave(S);
      }
      Next N;
      N.K = Next::Fn;
      N.F = NegK;
      Function *InnerF = seqFn(Inner, N, "not");
      Value *St = Builder.CreateCall(InnerF, {Frame});
      BasicBlock *Prop = BasicBlock::Create(TheContext, "not.prop", F);
      BasicBlock *Chk = BasicBlock::Create(TheContext, "not.chk", F);
      Builder.CreateCondBr(Builder.CreateICmpEQ(St, B), Bad, Chk);
      Builder.SetInsertPoint(Chk);
      Builder.CreateCondBr(Builder.CreateICmpEQ(St, i64c(0)), Ok, Prop);
      Builder.SetInsertPoint(Prop);
      Builder.CreateRet(St);
    }
    failed(Bad, Mark);
    St = Before;
    jump(Fail);
    failed(Ok, Mark);
    dropMark(Mark);
  }

  // Emit Gs[I..] followed by N in the current function. Ends with a return.
  void seq(std::vector<GoalP> Gs, size_t I, const Next &N, BasicBlock *Fail) {
    for (; I < Gs.size(); ++I) {
      const GoalP &G = Gs[I];
      at(G->Line);
      callSite(G);
      if (G->K == Goal::Conj || G->K == Goal::Some) {
        std::vector<GoalP> Expanded;
        flattenConj(G, Expanded);
        Expanded.insert(Expanded.end(), Gs.begin() + I + 1, Gs.end());
        seq(Expanded, 0, N, Fail);
        return;
      }
      bool Last = AllowTailJump && I + 1 == Gs.size() && (N.K == Next::Tail || N.K == Next::Native);
      if (Last && G->K == Goal::Call && G->Pred && isInline(G) && TailOf(G->Pred, G->ModeIx)) {
        N.K == Next::Tail ? lastCall(G) : lastNativeCall(G);
        return;
      }
      // a last call may be inside these
      if (isInline(G) && !(Last && (G->K == Goal::Pi || G->K == Goal::ITE || G->K == Goal::Select))) {
        inlineGoal(G, Fail);
        continue;
      }
      if (G->K == Goal::Pi) {
        freshConstants(G);
        std::vector<GoalP> Expanded;
        flattenConj(G->Sub[0], Expanded);
        Expanded.insert(Expanded.end(), Gs.begin() + I + 1, Gs.end());
        seq(Expanded, 0, N, Fail);
        return;
      }
      switch (G->K) {
      case Goal::Assume: {
        // D => G: push the assumed clauses for G; while the goals after the
        // implication run (outside its scope) the outer context is restored
        settle(G, true);
        Next R = rest(Gs, I + 1, N);
        unsigned Slot = BarrierSlots.at(G.get());
        Builder.CreateStore(Builder.CreateCall(rt("edoxa_ctx_get")), slotAddr(Slot));
        for (auto &A : G->Assumed) {
          Value *Clause = build(A.Closure);
          std::vector<Value *> Head;
          for (auto &T : A.Keys) {
            Head.push_back(T ? build(T) : ConstantPointerNull::get(ptrTy()));
          }
          Builder.CreateCall(rt("edoxa_assume"), {cstr(A.Pred->id()), Clause, array(Head), i32c((int)Head.size()),
                                                 i32c(A.Pred->IndexArg)});
        }
        Function *AK = newFn("assumek");
        {
          SavedIP S = enter(AK);
          Value *Inside = Builder.CreateCall(rt("edoxa_ctx_get"));
          Builder.CreateCall(rt("edoxa_ctx_set"), {loadPtrSlot(Slot)});
          Value *St = callNext(R);
          Builder.CreateCall(rt("edoxa_ctx_set"), {Inside});
          Builder.CreateRet(St);
          leave(S);
        }
        Next AN;
        AN.K = Next::Fn;
        AN.F = AK;
        std::vector<GoalP> Body;
        flattenConj(G->Sub[0], Body);
        Function *Inner = seqFn(Body, AN, "assume");
        Value *St = Builder.CreateCall(Inner, {Frame});
        Builder.CreateCall(rt("edoxa_ctx_set"), {loadPtrSlot(Slot)});
        Builder.CreateRet(St);
        return;
      }
      case Goal::Call:
      case Goal::HOCall: {
        makeTerms(G);
        Next R = rest(Gs, I + 1, N);
        // the continuation: { R.F or the outer continuation, frame }
        Value *ContFn, *ContEnv;
        if (R.K == Next::Fn) {
          ContFn = R.F;
          ContEnv = Frame;
        } else if (R.K == Next::OuterK) {
          Value *K = loadPtrSlot(1);
          ContFn = Builder.CreateLoad(ptrTy(), K);
          ContEnv = Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_32(ptrTy(), K, 1));
        } else {
          // Ret1 after a nondeterministic call: commit to the first solution
          Function *One = newFn("one");
          SavedIP S = enter(One);
          Builder.CreateRet(i64c(1));
          leave(S);
          ContFn = One;
          ContEnv = Frame;
        }
        Value *Cont = array({ContFn, ContEnv});
        Value *St;
        if (G->K == Goal::Call) {
          St = Builder.CreateCall(CpsOf(G->Pred, G->ModeIx), {callArgs(G, 0), Cont});
        } else {
          Value *C = build(G->Args[0]);
          St = Builder.CreateCall(rt("edoxa_call"), {C, callArgs(G, 1), i32c((int)G->Args.size() - 1), Cont});
        }
        Builder.CreateRet(St);
        return;
      }
      case Goal::Disj: {
        settle(G, false);
        Next R = rest(Gs, I + 1, N);
        std::vector<Function *> Bs;
        for (auto &B : G->Sub) {
          std::vector<GoalP> Body;
          flattenConj(B, Body);
          Bs.push_back(seqFn(Body, R, "or"));
        }
        Value *Mark = Builder.CreateCall(rt("edoxa_mark"));
        Function *F = Builder.GetInsertBlock()->getParent();
        for (size_t J = 0; J + 1 < Bs.size(); ++J) {
          Value *St = Builder.CreateCall(Bs[J], {Frame});
          BasicBlock *Ret = BasicBlock::Create(TheContext, "or.ret", F);
          BasicBlock *Nx = BasicBlock::Create(TheContext, "or.next", F);
          Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Nx);
          Builder.SetInsertPoint(Ret);
          Builder.CreateRet(St);
          Builder.SetInsertPoint(Nx);
          Builder.CreateCall(rt("edoxa_undo"), {Mark});
        }
        Builder.CreateRet(Builder.CreateCall(Bs.back(), {Frame}));
        return;
      }
      case Goal::ITE: {
        if (I + 1 < Gs.size() || !isInline(G->Sub[0])) {
          settle(G, !isInline(G->Sub[0]));
        }
        ite(G, rest(Gs, I + 1, N), Fail);
        return;
      }
      case Goal::Select: {
        if (I + 1 < Gs.size()) {
          settle(G, false);
        }
        select(G, rest(Gs, I + 1, N), Fail);
        return;
      }
      case Goal::ParConj: {
        makeTerms(G); // the conjuncts use the same frame
        std::vector<Value *> Handles;
        for (auto &S : G->Sub) {
          std::vector<std::string> Shared;
          goalVars(S, Shared);
          std::vector<Value *> Vs;
          for (auto &V : Shared) {
            Vs.push_back(loadPtrSlot(Slots.at(V)));
          }
          std::vector<GoalP> Body;
          flattenConj(S, Body);
          Next One;
          One.K = Next::Ret1;
          Function *PF = seqFn(Body, One, "par");
          Handles.push_back(Builder.CreateCall(rt("edoxa_par_spawn"), {PF, Frame, i32c((int)Vs.size()), array(Vs)}));
        }
        Value *Ok = nullptr; // the last join tells
        for (Value *H : Handles) {
          Ok = Builder.CreateCall(rt("edoxa_par_join"), {H});
        }
        BasicBlock *Cont = BasicBlock::Create(TheContext, "par.ok", Builder.GetInsertBlock()->getParent());
        Builder.CreateCondBr(Builder.CreateICmpNE(Ok, i32c(0)), Cont, Fail);
        Builder.SetInsertPoint(Cont);
        continue;
      }
      default:
        LogErrorAt(P.File, G->Line, "internal error: cannot compile goal " + G->str());
        Builder.CreateRet(i64c(0));
        return;
      }
    }
    emitNext(N);
  }

  void ite(const GoalP &G, const Next &R, BasicBlock *Fail) {
    Function *F = Builder.GetInsertBlock()->getParent();
    std::vector<GoalP> Cond, Then, Else;
    flattenConj(G->Sub[0], Cond);
    flattenConj(G->Sub[1], Then);
    flattenConj(G->Sub[2], Else);
    bool CondInline = true;
    for (auto &S : Cond) {
      CondInline &= isInline(S);
    }
    Value *Mark = Builder.CreateCall(rt("edoxa_mark"));
    Value *Begin = mustSettle(G) ? conditionMark() : nullptr;
    if (CondInline) {
      BasicBlock *ElseB = failBlock("else");
      State Before = St;
      for (auto &S : Cond) {
        inlineGoal(S, ElseB);
      }
      if (Begin) {
        settled(Begin, ElseB);
      }
      seq(Then, 0, R, Fail);
      Builder.SetInsertPoint(ElseB);
      St = Before;
      at(G->Line);
      failed(ElseB, Mark);
      dropMark(Mark);
      seq(Else, 0, R, Fail);
      return;
    }
    unsigned Slot = BarrierSlots.at(G.get());
    Value *B = Builder.CreateCall(rt("edoxa_barrier"));
    Builder.CreateStore(B, slotAddr(Slot));
    if (Begin) {
      Builder.CreateStore(Begin, slotAddr(Slot + 1));
    }
    Function *ThenF = seqFn(Then, R, "then");
    // On the first solution of the condition: run Then, then cut the condition
    Function *CondK = newFn("condk");
    {
      SavedIP S = enter(CondK);
      if (Begin) {
        settledIn(CondK, Slot + 1);
      }
      Value *St = Builder.CreateCall(ThenF, {Frame});
      BasicBlock *Ret = BasicBlock::Create(TheContext, "ret", CondK);
      BasicBlock *Cut = BasicBlock::Create(TheContext, "cut", CondK);
      Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Cut);
      Builder.SetInsertPoint(Ret);
      Builder.CreateRet(St);
      Builder.SetInsertPoint(Cut);
      Builder.CreateRet(Builder.CreateLoad(i64Ty(), slotAddr(Slot)));
      leave(S);
    }
    Next CN;
    CN.K = Next::Fn;
    CN.F = CondK;
    Function *CondF = seqFn(Cond, CN, "cond");
    Value *St = Builder.CreateCall(CondF, {Frame});
    BasicBlock *Committed = BasicBlock::Create(TheContext, "committed", F);
    BasicBlock *Chk = BasicBlock::Create(TheContext, "chk", F);
    BasicBlock *Prop = BasicBlock::Create(TheContext, "prop", F);
    BasicBlock *ElseB = BasicBlock::Create(TheContext, "else", F);
    Builder.CreateCondBr(Builder.CreateICmpEQ(St, B), Committed, Chk);
    Builder.SetInsertPoint(Committed);
    Builder.CreateRet(i64c(0));
    Builder.SetInsertPoint(Chk);
    Builder.CreateCondBr(Builder.CreateICmpEQ(St, i64c(0)), ElseB, Prop);
    Builder.SetInsertPoint(Prop);
    Builder.CreateRet(St);
    Builder.SetInsertPoint(ElseB);
    Builder.CreateCall(rt("edoxa_undo"), {Mark});
    seq(Else, 0, R, Fail);
  }

  // Wait for one of the guards of G: a switch whose cases are the branches
  SwitchInst *guards(const GoalP &G, BasicBlock *Fail) {
    size_t N = G->Branches.size();
    std::vector<Value *> Chans, Msgs;
    ArrayType *KT = ArrayType::get(i32Ty(), N ? N : 1);
    Value *Kinds = Allocas ? IRBuilder<>(Allocas, Allocas->begin()).CreateAlloca(KT) : Builder.CreateAlloca(KT);
    for (size_t I = 0; I < N; ++I) {
      const SelectBranch &B = G->Branches[I];
      int K = B.K == SelectBranch::Recv ? 0 : B.K == SelectBranch::Send ? 1 : B.K == SelectBranch::Tau ? 2 : 3;
      Builder.CreateStore(i32c(K), Builder.CreateConstInBoundsGEP2_32(KT, Kinds, 0, I));
      if (B.Chan) {
        Chans.push_back(build(B.Chan));
        Msgs.push_back(build(B.Msg));
      } else {
        Chans.push_back(ConstantPointerNull::get(ptrTy()));
        Msgs.push_back(B.Msg ? build(B.Msg) : ConstantPointerNull::get(ptrTy()));
      }
    }
    Value *Ix = Builder.CreateCall(rt("edoxa_select"), {i32c((int)N), Kinds, array(Chans), array(Msgs)});
    ++St.Binds;
    return Builder.CreateSwitch(Ix, failTo(Fail), N);
  }

  void select(const GoalP &G, const Next &R, BasicBlock *Fail) {
    SwitchInst *Sw = guards(G, Fail);
    State Before = St;
    for (size_t I = 0; I < G->Branches.size(); ++I) {
      BasicBlock *Case = newBlock("sel");
      Sw->addCase(ConstantInt::get(i32Ty(), I), Case);
      Builder.SetInsertPoint(Case);
      St = Before;
      std::vector<GoalP> Body;
      flattenConj(G->Branches[I].Body, Body);
      seq(Body, 0, R, Fail);
    }
  }

  // ---- the clause function -----------------------------------------------------

  // Which variables are numbers: by their type; those that the compiler has
  // made have none, so by the arguments and equations where they occur
  void findNums(const Clause &C, const GoalP &Body) {
    for (auto &V : C.VarTypes) {
      if (char K = numKind(V.second); K && Slots.count(V.first)) {
        Nums[V.first] = K;
      }
    }
    bool Changed = true;
    auto Is = [&](const TermP &T, char K) {
      if (K && T->K == Term::Var && Slots.count(T->Name) && Nums.insert({T->Name, K}).second) {
        Changed = true;
      }
    };
    std::function<void(const GoalP &)> Walk = [&](const GoalP &G) {
      if (G->K == Goal::Unify) {
        Is(G->A, kindOf(G->B));
        Is(G->B, kindOf(G->A));
      }
      if (G->K == Goal::Call && G->Pred) {
        for (size_t I = 0; I < G->Args.size(); ++I) {
          Is(G->Args[I], numKind(G->Pred->ArgTypes[I]));
        }
      }
      for (auto &S : G->Sub) {
        Walk(S);
      }
      for (auto &B : G->Branches) {
        Walk(B.Body);
      }
    };
    while (Changed) {
      Changed = false;
      Walk(Body);
    }
  }

  void layout(const Clause &C, const GoalP &Body) {
    Cl = &C;
    for (auto &H : C.Head) {
      slotTerm(H);
      countTerm(H, Occurs);
    }
    slotGoal(Body);
    slotBarriers(Body);
    countGoal(Body, Occurs);
    if (!Dbg) {
      findNums(C, Body);
      for (auto &V : Nums) {
        NumSlots[V.first] = NSlots++;
      }
    }
    FrameTy = ArrayType::get(i64Ty(), NSlots);
  }

  // Compile the clause at this point, as a part of a native entry. Args: what
  // it was given for each argument, null for those that it returns (Results)
  void nativeClause(const Clause &C, const GoalP &Body, const std::vector<Value *> &Args0, const Native &N,
                    BasicBlock *Entry, BasicBlock *Fail) {
    layout(C, Body);
    Allocas = Entry;
    Frame = IRBuilder<>(Entry, Entry->begin()).CreateAlloca(FrameTy, nullptr, "frame");
    std::vector<bool> Done(C.Head.size());
    std::vector<Value *> As = Args0;
    for (size_t I = 0; DestEntry && I < C.Head.size(); ++I) {
      const TermP &H = C.Head[I];
      if (!N.Out[I]) {
        continue;
      }
      if (unused(H)) {
        setDest(H->Name, Args0[I]); // the argument is where to store it
        Done[I] = true;
      } else { // a term in the head: a new variable is the result, as in $b
        As[I] = Builder.CreateCall(rt("edoxa_var"));
        storeRemembered(Builder, As[I], Args0[I]);
      }
    }
    const std::vector<Value *> &Args = As;
    for (size_t I = 0; I < C.Head.size(); ++I) {
      const TermP &H = C.Head[I];
      if (Done[I]) {
        continue;
      }
      if (!Args[I]) {
        Results.push_back(H);
        ResultKinds.push_back(N.Kind[I]);
        Done[I] = true;
      } else if (unused(H)) {
        N.In[I] && isNum(H->Name) ? setNum(H->Name, Args[I])
                                  : setTerm(H->Name, N.In[I] ? makeNum(Args[I], N.In[I]) : Args[I]);
        Done[I] = true;
      }
    }
    for (size_t I = 0; I < C.Head.size(); ++I) {
      if (Done[I]) {
        continue;
      }
      if (N.In[I]) {
        assign(C.Head[I], Args[I], N.In[I], Fail);
      } else {
        match(Args[I], C.Head[I], Fail, I < PM.Args.size() && PM.Args[I].In);
      }
    }
    std::vector<GoalP> Goals;
    flattenConj(Body, Goals);
    Next Nx;
    Nx.K = Next::Native;
    seq(Goals, 0, Nx, Fail);
  }

  bool AllowTailJump = true;

  // Tail: compile for the direct entry (the continuation is not used)
  Function *clause(const Clause &C, const GoalP &Body, int Index, bool Tail, bool TailJump = true) {
    AllowTailJump = TailJump;
    layout(C, Body);

    Function *F = Function::Create(cpsTy(), Function::InternalLinkage,
                                   Base + ".clause" + std::to_string(Index) + (Dbg ? ".frame" : ""), TheModule.get());
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", F));
    Frame = Builder.CreateAlloca(FrameTy, nullptr, "frame");
    Value *Args = F->getArg(0);
    Builder.CreateStore(Args, slotAddr(0));
    Builder.CreateStore(F->getArg(1), slotAddr(1));

    // Head variables that are whole arguments share the caller's term
    std::set<std::string> Direct;
    for (size_t I = 0; I < C.Head.size(); ++I) {
      const TermP &H = C.Head[I];
      if (H->K == Term::Var && !Direct.count(H->Name)) {
        Direct.insert(H->Name);
        Value *A = Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_32(ptrTy(), Args, I));
        setTerm(H->Name, A);
      }
    }
    for (auto &S : Slots) {
      if (Dbg && !Direct.count(S.first)) {
        Builder.CreateStore(Builder.CreateCall(rt("edoxa_var")), slotAddr(S.second));
      }
    }
    if (Dbg) {
      // The rest is a function of its own, so that a breakpoint on the
      // predicate stops when the variables exist
      Function *Body = Function::Create(contTy(), Function::InternalLinkage, Base + ".clause" + std::to_string(Index),
                                        TheModule.get());
      Builder.CreateRet(Builder.CreateCall(Body, {Frame}));
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", Body));
      Frame = Body->getArg(0);
      debugFunction(Body, C.Line, "");
      at(C.Line);
      // volatile: instructions that stay, for the line of the head. Two, since
      // LLDB does not report a breakpoint that it reaches by stepping over one
      for (int I = 0; I < 2; ++I) {
        Args = Builder.CreateLoad(ptrTy(), slotAddr(0), true);
      }
    }
    BasicBlock *Fail = retZeroBlock();
    std::set<std::string> Seen;
    for (size_t I = 0; I < C.Head.size(); ++I) {
      const TermP &H = C.Head[I];
      if (H->K == Term::Var && !Seen.count(H->Name)) {
        Seen.insert(H->Name);
        continue;
      }
      Value *A = Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_32(ptrTy(), Args, I));
      match(A, H, Fail, I < PM.Args.size() && PM.Args[I].In);
    }
    std::vector<GoalP> Goals;
    flattenConj(Body, Goals);
    Next N;
    N.K = Tail ? Next::Tail : Next::OuterK;
    seq(Goals, 0, N, Fail);
    Builder.SetCurrentDebugLocation(DebugLoc());
    return F;
  }
};

class Generator {
public:
  Program &Prog;
  std::map<std::pair<const PredDecl *, int>, Function *> Cps, Direct, TailFns;

  std::map<std::pair<const PredDecl *, int>, Native> Natives;
  std::map<std::pair<const PredDecl *, int>, Native> ForeignNatives; // foreign native
  std::vector<Constant *> Traced; // -g: the edoxaTraceInfo of every predicate

  explicit Generator(Program &P) : Prog(P) {}

  // ---- the tracer (edoxac -g) ------------------------------------------------

  // The description of P for the runtime (edoxaTraceInfo); null if it is not traced
  GlobalVariable *traceInfo(const PredDecl &P, bool Library) {
    if (!Dbg || P.IsLambda) {
      return nullptr;
    }
    StructType *T = StructType::get(TheContext, {i32Ty(), i32Ty(), i32Ty(), i32Ty(), ptrTy(), ptrTy(), i32Ty()});
    const std::string &File = !P.File.empty() || P.Clauses.empty() ? P.File : P.Clauses[0]->File;
    int Line = P.Line > 0 || P.Clauses.empty() ? P.Line : P.Clauses[0]->Line;
    Constant *Init = ConstantStruct::get(T, {i32c(0), i32c((int)P.arity()), i32c(P.IsFunc), i32c(Library),
                                             cstr(P.Name), cstr(baseName(File)), i32c(Line)});
    auto *G = new GlobalVariable(*TheModule, T, false, GlobalValue::InternalLinkage, Init, "trace." + P.id());
    Traced.push_back(G);
    return G;
  }

  // Go on in the first block if Info is switched on, else in the second
  void ifTraced(GlobalVariable *Info, BasicBlock *Yes, BasicBlock *No) {
    Value *On = Builder.CreateLoad(i32Ty(), Info); // its first field
    Builder.CreateCondBr(Builder.CreateICmpNE(On, i32c(0)), Yes, No);
  }

  // F calls Trace(Info, G, its arguments...) if Info is switched on, else it
  // jumps to G, which has the same type
  void traceOr(GlobalVariable *Info, Function *F, Function *G, const char *Trace) {
    BasicBlock *Yes = BasicBlock::Create(TheContext, "traced", F), *No = BasicBlock::Create(TheContext, "plain", F);
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", F, Yes));
    ifTraced(Info, Yes, No);
    std::vector<Value *> Args;
    for (Argument &A : F->args()) {
      Args.push_back(&A);
    }
    Builder.SetInsertPoint(No);
    CallInst *C = Builder.CreateCall(G, Args);
    C->setTailCallKind(CallInst::TCK_MustTail);
    Builder.CreateRet(C);
    Args.insert(Args.begin(), {Info, G});
    Builder.SetInsertPoint(Yes);
    Builder.CreateRet(Builder.CreateCall(rt(Trace), Args));
  }

  Function *cpsOf(const PredDecl *P, int M) { return Cps.at({P, M}); }
  Function *directOf(const PredDecl *P, int M) {
    auto It = Direct.find({P, M});
    return It == Direct.end() ? nullptr : It->second;
  }

  Function *tailOf(const PredDecl *P, int M) {
    auto It = TailFns.find({P, M});
    return It == TailFns.end() ? nullptr : It->second;
  }

  Function *foreign(const PredDecl &P) {
    return cast<Function>(TheModule->getOrInsertFunction(P.Foreign, directTy()).getCallee());
  }

  void declare(PredDecl &P) {
    for (auto &PM : P.Modes) {
      std::string N = procName(&P, PM.Index);
      Cps[{&P, PM.Index}] =
          Function::Create(cpsTy(), Function::InternalLinkage, N, TheModule.get());
      if (!P.Foreign.empty()) {
        Direct[{&P, PM.Index}] =
            Dbg ? Function::Create(directTy(), Function::InternalLinkage, N + "$d", TheModule.get()) : foreign(P);
      } else if (atMostOne(PM.D)) {
        Direct[{&P, PM.Index}] =
            Function::Create(directTy(), Function::InternalLinkage, N + "$d", TheModule.get());
        TailFns[{&P, PM.Index}] =
            Function::Create(contTy(), Function::InternalLinkage, N + "$t", TheModule.get());
      }
    }
  }

  // Call the clauses in order until one returns a status, and return it
  void tryClauses(const std::vector<Function *> &Clauses, Value *Args, Value *K) {
    Function *F = Builder.GetInsertBlock()->getParent();
    if (Clauses.empty()) {
      Builder.CreateRet(i64c(0));
    } else if (Clauses.size() == 1) {
      Builder.CreateRet(Builder.CreateCall(Clauses[0], {Args, K}));
    } else {
      Value *Mark = Builder.CreateCall(rt("edoxa_mark"));
      for (size_t I = 0; I + 1 < Clauses.size(); ++I) {
        Value *St = Builder.CreateCall(Clauses[I], {Args, K});
        BasicBlock *Ret = BasicBlock::Create(TheContext, "ret", F);
        BasicBlock *Nx = BasicBlock::Create(TheContext, "next", F);
        Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Nx);
        Builder.SetInsertPoint(Ret);
        Builder.CreateRet(St);
        Builder.SetInsertPoint(Nx);
        Builder.CreateCall(rt("edoxa_undo"), {Mark});
      }
      Builder.CreateRet(Builder.CreateCall(Clauses.back(), {Args, K}));
    }
  }

  // The procedure M of P has at most one solution, perhaps because its clauses
  // have different constructors for an argument that the compiler takes for
  // bound. A delayed equation may have left it unbound: that is an error, since
  // the clauses after the first that fits would not be tried.
  static void checkBound(const PredDecl &P, int M, const std::function<Value *(size_t)> &Arg) {
    std::vector<size_t> Is;
    for (size_t I = 0; MayDelay && I < P.arity(); ++I) {
      if (P.Modes[M].Args[I].In && !numKind(P.ArgTypes[I]) &&
          std::count_if(P.Clauses.begin(), P.Clauses.end(), [&](auto &C) { return C->Head[I]->K != Term::Var; }) > 1) {
        Is.push_back(I);
      }
    }
    if (Is.empty()) {
      return;
    }
    Function *F = Builder.GetInsertBlock()->getParent();
    BasicBlock *Yes = BasicBlock::Create(TheContext, "delayed", F), *No = BasicBlock::Create(TheContext, "go", F);
    Value *D = Builder.CreateLoad(i32Ty(), TheModule->getOrInsertGlobal("edoxa_delayed", i32Ty()));
    Builder.CreateCondBr(Builder.CreateICmpNE(D, i32c(0)), Yes, No);
    Builder.SetInsertPoint(Yes);
    for (size_t I : Is) {
      Builder.CreateCall(rt("edoxa_needed"), {Arg(I)});
    }
    Builder.CreateBr(No);
    Builder.SetInsertPoint(No);
  }

  // A procedure with at most one solution: its clauses return 0, 1 or a last
  // call (2), which the direct entry performs in a loop. The CPS entry calls
  // the direct one and continues once.
  void atMostOnce(PredDecl &P, ProcMode &PM, Function *C, Function *Tail, const std::vector<Function *> &Clauses,
                  GlobalVariable *Info) {
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", Tail));
    if (Info) {
      BasicBlock *Yes = BasicBlock::Create(TheContext, "traced", Tail);
      BasicBlock *Go = BasicBlock::Create(TheContext, "clauses", Tail);
      ifTraced(Info, Yes, Go);
      Builder.SetInsertPoint(Yes);
      Builder.CreateCall(rt("edoxa_trace_enter"), {Info, Tail->getArg(0)});
      Builder.CreateBr(Go);
      Builder.SetInsertPoint(Go);
    }
    checkBound(P, PM.Index, [&](size_t I) {
      return Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_64(ptrTy(), Tail->getArg(0), I));
    });
    tryClauses(Clauses, Tail->getArg(0), ConstantPointerNull::get(ptrTy()));

    Function *D = directOf(&P, PM.Index);
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", D));
    Builder.CreateRet(Builder.CreateCall(rt("edoxa_run"), {Tail, D->getArg(0)}));

    callThenContinue(C, D);
  }

  // The CPS entry C of a procedure whose direct entry is D
  void callThenContinue(Function *C, Function *D) {
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", C));
    Value *Ok = Builder.CreateCall(D, {C->getArg(0)});
    BasicBlock *Yes = BasicBlock::Create(TheContext, "yes", C);
    BasicBlock *No = BasicBlock::Create(TheContext, "no", C);
    Builder.CreateCondBr(Builder.CreateICmpNE(Ok, i32c(0)), Yes, No);
    Builder.SetInsertPoint(No);
    Builder.CreateRet(i64c(0));
    Builder.SetInsertPoint(Yes);
    Value *K = C->getArg(1);
    Value *Fn = Builder.CreateLoad(ptrTy(), K);
    Value *Env = Builder.CreateLoad(ptrTy(), Builder.CreateConstInBoundsGEP1_32(ptrTy(), K, 1));
    Builder.CreateRet(Builder.CreateCall(contTy(), Fn, {Env}));
  }

  // ---- native entries ---------------------------------------------------------

  void setFunctions(ClauseGen &G) {
    G.CpsOf = [this](const PredDecl *Q, int M) { return cpsOf(Q, M); };
    G.DirectOf = [this](const PredDecl *Q, int M) { return directOf(Q, M); };
    G.TailOf = [this](const PredDecl *Q, int M) { return tailOf(Q, M); };
    G.NativeFor = [this](const PredDecl *Q, int M) -> Native * {
      auto It = Natives.find({Q, M});
      if (It != Natives.end()) {
        return &It->second;
      }
      auto Fo = ForeignNatives.find({Q, M});
      return Fo == ForeignNatives.end() ? nullptr : &Fo->second;
    };
  }

  // The procedures that get native entries. At first every number that is not
  // given is assumed to be computed.
  void findNatives(PredDecl &P) {
    for (auto &PM : P.Modes) {
      if (Dbg || P.IsLambda || !tailOf(&P, PM.Index)) {
        continue;
      }
      const std::vector<GoalP> &Bodies = P.ModeBodies[PM.Index];
      if (Bodies.empty() || !std::all_of(Bodies.begin(), Bodies.end(), isFlat)) {
        continue;
      }
      Native N;
      for (bool Terms : {false, true}) { // the numbers first
        for (size_t I = 0; I < P.arity(); ++I) {
          char K = numKind(P.ArgTypes[I]);
          if (!Terms) {
            N.Kind.push_back(K ? K : 'T');
            N.In.push_back(PM.Args[I].In ? K : 0);
            N.Out.push_back(!PM.Args[I].In);
          }
          if ((K == 0) == Terms && !PM.Args[I].In && N.Outs.size() < 2) { // as many as fit in registers everywhere
            N.Outs.push_back((int)I);
          }
        }
      }
      std::sort(N.Outs.begin(), N.Outs.end());
      Natives[{&P, PM.Index}] = N;
    }
  }

  void declareNative(const PredDecl &P, int M, Native &N) {
    auto Make = [&](bool Return) {
      std::vector<llvm::Type *> Ps, Rs{i32Ty()};
      for (size_t I = 0; I < N.In.size(); ++I) {
        if (Return && std::count(N.Outs.begin(), N.Outs.end(), (int)I)) {
          Rs.push_back(numTy(N.Kind[I]));
        } else {
          Ps.push_back(N.In[I] ? numTy(N.In[I]) : (llvm::Type *)ptrTy());
        }
      }
      llvm::Type *R = Return ? (llvm::Type *)StructType::get(TheContext, Rs) : i32Ty();
      Function *F = Function::Create(FunctionType::get(R, Ps, false), Function::InternalLinkage,
                                     procName(&P, M) + (Return ? "$n" : "$b"), TheModule.get());
      F->setCallingConv(CallingConv::Tail);
      return F;
    };
    N.N = N.Outs.empty() ? nullptr : Make(true);
    N.B = Make(false);
    N.D = nullptr;
    if (buildsForCall(P, M)) { // the type of $b, with an address for each output
      N.D = Function::Create(N.B->getFunctionType(), Function::InternalLinkage, procName(&P, M) + "$dst", TheModule.get());
      N.D->setCallingConv(CallingConv::Tail);
    }
  }

  // Does a clause give an output a term with an argument that a call computes,
  // as in L = X :: M, p ... M? Then $d is worth it.
  static bool buildsForCall(const PredDecl &P, int M) {
    if (!P.Foreign.empty() || (size_t)M >= P.ModeBodies.size()) {
      return false;
    }
    const ProcMode &PM = P.Modes[(size_t)M];
    const std::vector<GoalP> &Bodies = P.ModeBodies[(size_t)M];
    for (size_t C = 0; C < Bodies.size(); ++C) {
      std::set<std::string> Outs, Called;
      for (size_t I = 0; I < P.arity(); ++I) {
        const TermP &H = P.Clauses[C]->Head[I];
        if (!PM.Args[I].In && H->K == Term::Var) {
          Outs.insert(H->Name);
        }
      }
      std::vector<const Goal *> Unifies;
      std::function<void(const GoalP &)> Walk = [&](const GoalP &G) {
        if (!G) {
          return;
        }
        if (G->K == Goal::Call) {
          for (auto &A : G->Args) {
            if (A->K == Term::Var) {
              Called.insert(A->Name);
            }
          }
        } else if (G->K == Goal::Unify) {
          Unifies.push_back(G.get());
        }
        for (auto &S : G->Sub) {
          Walk(S);
        }
      };
      Walk(Bodies[C]);
      for (const Goal *U : Unifies) {
        for (int Side = 0; Side < 2; ++Side) {
          const TermP &X = Side ? U->B : U->A, &Y = Side ? U->A : U->B;
          if (X->K == Term::Var && Outs.count(X->Name) && Y->K == Term::Functor) {
            for (auto &A : Y->Args) {
              if (A->K == Term::Var && Called.count(A->Name)) {
                return true;
              }
            }
          }
        }
      }
    }
    return false;
  }

  // A predicate of C that takes numbers (PredDecl::ForeignNative) gets native entries
  // that call its symbol with the suffix _n:
  //   int32_t f_n(in..., out *...)
  // where a number is a machine number and every other value a term. $n
  // returns the results, $b unifies them with its arguments. Both are inlined,
  // so a call is a call of f_n, with no term made for a number.
  // The string primitives that loops call most, inline: a string cell (tag
  // T_STR, its length in arity, its bytes at offset 8) is read here, and
  // anything else (a bound variable, not a string, a string of 2^31 bytes or
  // more) goes to the runtime function C. A function of its own, which LLVM
  // inlines, with the signature of C; nullptr for the other primitives.
  Function *inlineForeign(const std::string &Name, FunctionCallee C) {
    bool Byte = Name == "edoxa_str_byte", Length = Name == "edoxa_str_length";
    if (!Byte && !Length) {
      return nullptr;
    }
    Function *F = Function::Create(C.getFunctionType(), Function::InternalLinkage, "edoxa.inline." + Name,
                                   TheModule.get());
    F->addFnAttr(Attribute::AlwaysInline);
    BasicBlock *Entry = BasicBlock::Create(TheContext, "entry", F);
    BasicBlock *Deref = BasicBlock::Create(TheContext, "deref", F), *Check = BasicBlock::Create(TheContext, "check", F);
    BasicBlock *Fast = BasicBlock::Create(TheContext, "fast", F), *Slow = BasicBlock::Create(TheContext, "slow", F);
    IRBuilder<> B(Entry);
    B.CreateBr(Deref);
    // through bound variables (T_REF, ref at offset 16, itself when unbound)
    B.SetInsertPoint(Deref);
    PHINode *S = B.CreatePHI(ptrTy(), 2);
    S->addIncoming(F->getArg(0), Entry);
    Value *Tag = B.CreateLoad(B.getInt32Ty(), S);
    BasicBlock *Var = BasicBlock::Create(TheContext, "var", F);
    B.CreateCondBr(B.CreateICmpEQ(Tag, B.getInt32(0)), Var, Check);
    B.SetInsertPoint(Var);
    Value *Ref = B.CreateLoad(ptrTy(), B.CreateConstInBoundsGEP1_64(B.getInt8Ty(), S, 16));
    S->addIncoming(Ref, Var);
    B.CreateCondBr(B.CreateICmpEQ(Ref, S), Slow, Deref);
    B.SetInsertPoint(Check);
    Value *Len = B.CreateLoad(B.getInt32Ty(), B.CreateConstInBoundsGEP1_64(B.getInt8Ty(), S, 4));
    B.CreateCondBr(B.CreateAnd(B.CreateICmpEQ(Tag, B.getInt32(3)), B.CreateICmpSGE(Len, B.getInt32(0))), Fast,
                   Slow);
    B.SetInsertPoint(Fast);
    Value *N = B.CreateZExt(Len, B.getInt64Ty());
    if (Length) {
      B.CreateStore(N, F->getArg(1));
      B.CreateRet(B.getInt32(1));
    } else {
      BasicBlock *In = BasicBlock::Create(TheContext, "in", F), *Out = BasicBlock::Create(TheContext, "out", F);
      Value *I = F->getArg(1);
      B.CreateCondBr(B.CreateICmpULT(I, N), In, Out);
      B.SetInsertPoint(In);
      Value *Bytes = B.CreateLoad(ptrTy(), B.CreateConstInBoundsGEP1_64(B.getInt8Ty(), S, 8));
      Value *Byte = B.CreateLoad(B.getInt8Ty(), B.CreateGEP(B.getInt8Ty(), Bytes, I));
      B.CreateStore(B.CreateZExt(Byte, B.getInt64Ty()), F->getArg(2));
      B.CreateRet(B.getInt32(1));
      B.SetInsertPoint(Out);
      B.CreateRet(B.getInt32(0));
    }
    B.SetInsertPoint(Slow);
    std::vector<Value *> Args;
    for (auto &A : F->args()) {
      Args.push_back(&A);
    }
    B.CreateRet(B.CreateCall(C, Args));
    return F;
  }

  void foreignNative(PredDecl &P) {
    if (Dbg || !P.ForeignNative) {
      return;
    }
    const ProcMode &PM = P.Modes[0];
    Native N;
    std::vector<llvm::Type *> Cs;
    for (size_t I = 0; I < P.arity(); ++I) {
      char K = numKind(expandType(P.ArgTypes[I])); // as the glue of extern blocks does
      N.Kind.push_back(K ? K : 'T');
      N.In.push_back(PM.Args[I].In ? K : 0);
      N.Out.push_back(!PM.Args[I].In);
      if (!PM.Args[I].In) {
        N.Outs.push_back((int)I);
      }
      Cs.push_back(PM.Args[I].In ? numTy(N.Kind[I]) : (llvm::Type *)ptrTy());
    }
    FunctionCallee C = TheModule->getOrInsertFunction(P.Foreign + "_n", FunctionType::get(i32Ty(), Cs, false));
    if (Function *Fast = inlineForeign(P.Foreign, C)) {
      C = Fast;
    }
    declareNative(P, PM.Index, N);
    for (Function *F : {N.N, N.B}) {
      if (!F) {
        continue;
      }
      bool Return = F == N.N;
      F->addFnAttr(Attribute::AlwaysInline);
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", F));
      std::vector<Value *> Vs;
      std::vector<std::pair<int, Value *>> Outs; // argument, its slot
      auto Arg = F->arg_begin();
      for (size_t I = 0; I < P.arity(); ++I) {
        if (PM.Args[I].In) {
          Vs.push_back(&*Arg++);
          continue;
        }
        Value *Slot = Builder.CreateAlloca(numTy(N.Kind[I]));
        Vs.push_back(Slot);
        Outs.push_back({(int)I, Slot});
        if (!Return) {
          ++Arg;
        }
      }
      Value *Status = Builder.CreateCall(C, Vs);
      if (Return) {
        Value *R = Builder.CreateInsertValue(PoisonValue::get(F->getReturnType()), Status, 0);
        for (size_t J = 0; J < Outs.size(); ++J) {
          Value *V = Builder.CreateLoad(numTy(N.Kind[Outs[J].first]), Outs[J].second);
          R = Builder.CreateInsertValue(R, V, (unsigned)J + 1);
        }
        Builder.CreateRet(R);
        continue;
      }
      BasicBlock *Fail = BasicBlock::Create(TheContext, "fail", F);
      for (auto &O : Outs) {
        BasicBlock *Ok = BasicBlock::Create(TheContext, "ok", F);
        Builder.CreateCondBr(Builder.CreateICmpEQ(Status, i32c(0)), Fail, Ok);
        Builder.SetInsertPoint(Ok);
        char K = N.Kind[O.first];
        Value *V = Builder.CreateLoad(numTy(K), O.second);
        Value *T = K == 'I' ? Builder.CreateCall(rt("edoxa_int"), {V})
                 : K == 'F' ? Builder.CreateCall(rt("edoxa_float"), {V}) : V;
        Status = Builder.CreateCall(rt("edoxa_unify"), {F->getArg((unsigned)O.first), T});
      }
      Builder.CreateRet(Status);
      Builder.SetInsertPoint(Fail);
      Builder.CreateRet(i32c(0));
    }
    ForeignNatives[{&P, PM.Index}] = N;
  }

  // An argument for which every clause has another constructor, or -1
  static int selector(const PredDecl &P, const std::vector<Value *> &Args) {
    for (size_t I = 0; I < Args.size() && P.Clauses.size() > 1; ++I) {
      std::set<int> Seen;
      if (Args[I] && std::all_of(P.Clauses.begin(), P.Clauses.end(), [&](auto &C) {
            return ClauseGen::isCtor(C->Head[I]) && Seen.insert(C->Head[I]->Ct->Index).second;
          })) {
        return (int)I;
      }
    }
    return -1;
  }

  // The body of $n (Return) or $b; returns the results that it may not know
  std::set<size_t> defineNative(const PredDecl &P, int M, const Native &N, bool Return, bool Dest = false) {
    Function *F = Dest ? N.D : Return ? N.N : N.B;
    BasicBlock *Entry = BasicBlock::Create(TheContext, "entry", F);
    BasicBlock *Poll = BasicBlock::Create(TheContext, "poll", F), *Go = BasicBlock::Create(TheContext, "clauses", F);
    Builder.SetInsertPoint(Entry);
    Value *Polling = Builder.CreateLoad(i32Ty(), TheModule->getOrInsertGlobal("edoxa_polling", i32Ty()));
    Builder.CreateCondBr(Builder.CreateICmpNE(Polling, i32c(0)), Poll, Go);
    Builder.SetInsertPoint(Poll);
    Builder.CreateCall(rt("edoxa_poll"));
    Builder.CreateBr(Go);
    Builder.SetInsertPoint(Go);

    std::vector<Value *> Args;
    auto It = F->arg_begin();
    for (size_t I = 0; I < N.In.size(); ++I) {
      bool Out = Return && std::count(N.Outs.begin(), N.Outs.end(), (int)I);
      Args.push_back(Out ? nullptr : (Value *)&*It++);
    }
    checkBound(P, M, [&](size_t I) { return Args[I]; });
    std::set<size_t> Missing;
    const std::vector<GoalP> &Bodies = P.ModeBodies[M];
    size_t Count = Bodies.size();
    auto Block = [&](const Twine &Name) { return BasicBlock::Create(TheContext, Name, F); };
    std::vector<BasicBlock *> Starts;
    for (size_t I = 0; I < Count; ++I) {
      Starts.push_back(Block("clause"));
    }
    BasicBlock *None = Block("none");
    Starts.push_back(None);

    // If an argument that selects the clause is bound to a constructor, go to
    // the clause at once; when it fails, no other can succeed. Else the clauses
    // are tried in order, after undoing the bindings of the one before.
    int Index = selector(P, Args);
    auto Slot = [&](llvm::Type *T) { return IRBuilder<>(Entry, Entry->begin()).CreateAlloca(T); };
    Value *Mark = nullptr, *MarkSlot = nullptr, *Selected = nullptr, *Arg = nullptr;
    if (Index >= 0) {
      Selected = Slot(Builder.getInt1Ty());
      MarkSlot = Slot(i64Ty());
      Arg = Slot(ptrTy());
      BasicBlock *Bound = Block("select"), *Other = Block("unbound");
      auto T = ClauseGen(P, P.Modes[M], "").split(Args[Index], Bound, Other);
      Builder.SetInsertPoint(Bound);
      Builder.CreateStore(Builder.getTrue(), Selected);
      Builder.CreateStore(i64c(0), MarkSlot);
      Builder.CreateStore(T.first, Arg);
      Value *Ctor = Builder.CreateLoad(i32Ty(), Builder.CreateConstInBoundsGEP1_64(Builder.getInt8Ty(), T.first, 8));
      SwitchInst *Sw = Builder.CreateSwitch(Ctor, None, (unsigned)Count);
      for (size_t I = 0; I < Count; ++I) {
        const auto *Ct = P.Clauses[I]->Head[Index]->Ct;
        Sw->addCase(ConstantInt::get(i32Ty(), ctorNum(Ct->Name, Ct->Index)), Starts[I]);
      }
      Builder.SetInsertPoint(Other);
      Builder.CreateStore(Builder.getFalse(), Selected);
      Builder.CreateStore(Builder.CreateCall(rt("edoxa_mark")), MarkSlot);
      Builder.CreateStore(T.second, Arg);
    } else if (Count > 1) {
      Mark = Builder.CreateCall(rt("edoxa_mark"));
    }
    Builder.CreateBr(Starts[0]);
    for (size_t I = 0; I < Count; ++I) {
      Builder.SetInsertPoint(Starts[I]);
      std::vector<Value *> As = Args;
      if (Index >= 0) {
        As[Index] = Builder.CreateLoad(ptrTy(), Arg);
      }
      ClauseGen G(P, P.Modes[M], procName(&P, M));
      setFunctions(G);
      G.DestEntry = Dest;
      G.AllowTailJump = (I + 1 == Count);
      BasicBlock *Fail = G.failBlock("fail");
      G.nativeClause(*P.Clauses[I], Bodies[I], As, N, Entry, Fail);
      Missing.insert(G.MissingIx.begin(), G.MissingIx.end());
      for (BasicBlock *B : {Fail, G.Clean.at(Fail).second}) {
        if (B->use_empty()) {
          B->eraseFromParent();
          continue;
        }
        Builder.SetInsertPoint(B);
        if (I + 1 < Count) {
          if (Index >= 0) {
            BasicBlock *Next = Block("next");
            Builder.CreateCondBr(Builder.CreateLoad(Builder.getInt1Ty(), Selected), None, Next);
            Builder.SetInsertPoint(Next);
          }
          if (B == Fail) {
            Builder.CreateCall(rt("edoxa_undo"), {Index >= 0 ? Builder.CreateLoad(i64Ty(), MarkSlot) : Mark});
          }
        }
        Builder.CreateBr(Starts[I + 1]);
      }
    }
    if (Mark) {
      ClauseGen::dropMark(Mark);
    }
    Builder.SetInsertPoint(None);
    Builder.CreateRet(Constant::getNullValue(F->getReturnType()));
    // LLVM turns recursion into loops, but with a jump to another function in
    // the same one its code may be invalid (seen in LLVM 23.1)
    for (BasicBlock &B : *F) {
      for (Instruction &I : B) {
        if (auto *C = dyn_cast<CallInst>(&I); C && C->isMustTailCall() && C->getCalledFunction() != F) {
          F->addFnAttr("disable-tail-calls", "true");
        }
      }
    }
    return Missing;
  }

  // Find out which numbers each procedure computes, by compiling the $n: as
  // long as one does not know a result, it no longer returns it, and all are
  // compiled again, since they call each other
  void defineNatives() {
    for (bool Again = true; Again;) {
      Again = false;
      for (auto &E : Natives) {
        declareNative(*E.first.first, E.first.second, E.second);
      }
      std::map<std::pair<const PredDecl *, int>, std::set<size_t>> Missing;
      for (auto &E : Natives) {
        if (E.second.N) {
          auto M = defineNative(*E.first.first, E.first.second, E.second, true);
          if (!M.empty()) {
            Missing[E.first] = M;
          }
        }
      }
      if (Missing.empty()) {
        break;
      }
      Again = true;
      for (auto &E : Natives) {
        for (Function *F : {E.second.N, E.second.B, E.second.D}) {
          if (F) {
            F->dropAllReferences();
          }
        }
      }
      for (auto &E : Natives) {
        for (Function *F : {E.second.N, E.second.B, E.second.D}) {
          if (F) {
            F->eraseFromParent();
          }
        }
      }
      for (auto &M : Missing) {
        std::vector<int> &Outs = Natives[M.first].Outs;
        for (auto I = M.second.rbegin(); I != M.second.rend(); ++I) {
          Outs.erase(Outs.begin() + (std::ptrdiff_t)*I);
        }
      }
    }
    for (auto &E : Natives) {
      defineNative(*E.first.first, E.first.second, E.second, false);
      if (E.second.D) {
        defineNative(*E.first.first, E.first.second, E.second, false, true);
      }
    }
  }

  void define(PredDecl &P, bool Library) {
    GlobalVariable *Info = traceInfo(P, Library);
    for (auto &PM : P.Modes) {
      Function *C = cpsOf(&P, PM.Index);
      std::string Base = procName(&P, PM.Index);
      if (!P.Foreign.empty()) {
        if (Info) {
          traceOr(Info, directOf(&P, PM.Index), foreign(P), "edoxa_trace_foreign");
        }
        callThenContinue(C, directOf(&P, PM.Index));
        continue;
      }

      // Clauses
      Function *Tail = tailOf(&P, PM.Index);
      std::vector<Function *> Clauses;
      const std::vector<GoalP> &Bodies = P.ModeBodies[PM.Index];
      for (size_t I = 0; I < P.Clauses.size(); ++I) {
        ClauseGen G(P, PM, Base);
        setFunctions(G);
        bool TailJump = (I + 1 == P.Clauses.size());
        Clauses.push_back(G.clause(*P.Clauses[I], Bodies[I], (int)I, Tail != nullptr, TailJump));
      }
      if (Tail) {
        atMostOnce(P, PM, C, Tail, Clauses, Info);
        continue;
      }

      // CPS entry: try the assumed clauses (if the predicate is dynamic),
      // then the clauses in order
      if (Info) {
        Function *Body = Function::Create(cpsTy(), Function::InternalLinkage, Base + ".body", TheModule.get());
        traceOr(Info, C, Body, "edoxa_trace_call");
        C = Body;
      }
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", C));
      if (P.Dynamic) {
        Value *St = Builder.CreateCall(rt("edoxa_assumed"), {cstr(P.id()), C->getArg(0),
                                                            i32c((int)P.arity()), i32c(P.IndexArg), C->getArg(1)});
        BasicBlock *Ret = BasicBlock::Create(TheContext, "ret", C);
        BasicBlock *Nx = BasicBlock::Create(TheContext, "clauses", C);
        Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Nx);
        Builder.SetInsertPoint(Ret);
        Builder.CreateRet(St);
        Builder.SetInsertPoint(Nx);
      }
      tryClauses(Clauses, C->getArg(0), C->getArg(1));
    }
  }

  // The clauses assumed for a predicate are indexed by the first argument that
  // is known in most of them
  std::map<PredDecl *, std::vector<int>> KnownArgs;
  void countKeys(const GoalP &G) {
    for (auto &A : G->Assumed) {
      std::vector<int> &N = KnownArgs[A.Pred];
      N.resize(A.Keys.size());
      for (size_t I = 0; I < A.Keys.size(); ++I) {
        N[I] += A.Keys[I] != nullptr;
      }
    }
    for (auto &S : G->Sub) {
      countKeys(S);
    }
    for (auto &B : G->Branches) {
      countKeys(B.Body);
    }
  }
  void chooseIndexes() {
    for (auto &K : KnownArgs) {
      auto Best = std::max_element(K.second.begin(), K.second.end());
      if (Best != K.second.end() && *Best > 0) {
        K.first->IndexArg = (int)(Best - K.second.begin());
      }
    }
  }

  static bool appliesFunctions(const GoalP &G) {
    return (G->K == Goal::HOCall && G->Name == "$apply") ||
           std::any_of(G->Sub.begin(), G->Sub.end(), appliesFunctions) ||
           std::any_of(G->Branches.begin(), G->Branches.end(),
                       [](const SelectBranch &B) { return appliesFunctions(B.Body); });
  }

  bool run() {
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        for (auto &Bodies : P->ModeBodies) {
          MayDelay |= std::any_of(Bodies.begin(), Bodies.end(), appliesFunctions);
          std::for_each(Bodies.begin(), Bodies.end(), [this](const GoalP &G) { countKeys(G); });
        }
      }
    }
    chooseIndexes();
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        declare(*P);
      }
    }
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        findNatives(*P);
        foreignNative(*P);
      }
    }
    defineNatives();
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        define(*P, M->IsLibrary);
      }
    }
    // main: run its first solution
    PredDecl *Main = nullptr;
    for (auto &P : Prog.Main->Preds) {
      if (P->Name == "main" && P->arity() == 0 && !P->IsFunc) {
        Main = P.get();
      }
    }
    if (!Main || Main->Modes.empty()) {
      LogErrorAt(Prog.Main->File, 1, "the main module must define main (type main o.)");
      return false;
    }
    Function *MainOnce = directOf(Main, 0);
    if (!MainOnce) {
      MainOnce = Function::Create(directTy(), Function::InternalLinkage, "edoxa.main.once", TheModule.get());
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", MainOnce));
      Value *B = Builder.CreateCall(rt("edoxa_barrier"));
      Value *Slot = Builder.CreateAlloca(i64Ty());
      Builder.CreateStore(B, Slot);
      ArrayType *KT = ArrayType::get(ptrTy(), 2);
      Value *K = Builder.CreateAlloca(KT);
      Builder.CreateStore(rt("edoxa_ret_barrier").getCallee(), Builder.CreateConstInBoundsGEP2_32(KT, K, 0, 0));
      Builder.CreateStore(Slot, Builder.CreateConstInBoundsGEP2_32(KT, K, 0, 1));
      Value *St = Builder.CreateCall(cpsOf(Main, 0), {MainOnce->getArg(0), K});
      Builder.CreateRet(Builder.CreateZExt(Builder.CreateICmpEQ(St, B), i32Ty()));
    }
    Function *CMain = Function::Create(
        FunctionType::get(i32Ty(), {i32Ty(), ptrTy()}, false), Function::ExternalLinkage, "main",
        TheModule.get());
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", CMain));
    if (Dbg) {
      ArrayType *T = ArrayType::get(ptrTy(), Traced.size());
      auto *All = new GlobalVariable(*TheModule, T, true, GlobalValue::InternalLinkage, ConstantArray::get(T, Traced),
                                     "trace.all");
      Builder.CreateCall(rt("edoxa_traceable"), {All, i32c((int)Traced.size())});
    }
    Builder.CreateRet(Builder.CreateCall(rt("edoxa_main"), {CMain->getArg(0), CMain->getArg(1), MainOnce}));
    return ErrorCount == 0;
  }
};

} // namespace

bool generateProgram(Program &P, bool Debug) {
  if (Debug) {
    Dbg = std::make_unique<DebugInfo>(*TheModule, P.Main->File);
  }
  bool Ok = Generator(P).run();
  if (Function *CMain = TheModule->getFunction("main")) {
    // the constructors of the program, before anything else (runtime/rt.h)
    std::vector<Constant *> Names, Indexes;
    for (auto &C : CtorList) {
      Names.push_back(cstr(C.first));
      Indexes.push_back(i32c(C.second));
    }
    ArrayType *NT = ArrayType::get(ptrTy(), Names.size()), *IT = ArrayType::get(i32Ty(), Indexes.size());
    auto *NG = new GlobalVariable(*TheModule, NT, true, GlobalValue::PrivateLinkage, ConstantArray::get(NT, Names),
                                  "ctor.names");
    auto *IG = new GlobalVariable(*TheModule, IT, true, GlobalValue::PrivateLinkage, ConstantArray::get(IT, Indexes),
                                  "ctor.indexes");
    IRBuilder<> B(&CMain->getEntryBlock(), CMain->getEntryBlock().begin());
    B.CreateCall(rt("edoxa_ctors"), {NG, IG, i32c((int)CtorList.size())});
  }
  if (Dbg) {
    for (Function &F : *TheModule) {
      F.addFnAttr("frame-pointer", "all"); // the debugger follows them
    }
    Dbg->B.finalize();
  }
  return Ok;
}
