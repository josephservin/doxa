// Code generation: from mode-checked clauses to LLVM IR.
//
// Calling convention (see runtime/doxart.h)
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
// With -g every clause function and continuation function has debug
// information. Their variables are described as slots of the clause frame,
// whose address each of them keeps in a variable of its own, __frame, so a
// debugger can tell which functions on the stack belong to one activation of a
// clause (see debug/doxa_lldb.py). Procedures also tell the tracer of the
// runtime when they begin, if their predicate is switched on (--trace).
#include "codegen/codegen.h"
#include "check/check.h"
#include "logger/logger.h"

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

// Runtime functions: 'p' ptr, 'l' i64, 'i' i32, 'd' double, 'v' void
FunctionCallee rt(const std::string &Name) {
  static const std::map<std::string, std::string> Sigs = {
      {"k_var", "p"},          {"k_int", "pl"},           {"k_float", "pd"},
      {"k_string", "pp"},      {"k_atom", "ppi"},         {"k_struct", "ppiip"},
      {"k_closure", "pppiipi"}, {"k_unify", "ipp"},        {"k_mark", "l"},
      {"k_undo", "vl"},        {"k_barrier", "l"},        {"k_ret_barrier", "lp"},
      {"k_apply", "ippi"}, {"k_tail", "lppi"}, {"k_run", "ipp"},
      {"k_call", "lppip"},     {"k_call_once", "ippi"},   {"k_det_failed", "vp"},
      {"k_main", "iipp"},      {"k_select", "iippp"},     {"k_par_spawn", "pppip"},
      {"k_par_join", "ip"},    {"k_fresh", "p"},
      {"k_ctx_get", "p"},      {"k_ctx_set", "vp"},       {"k_assume", "vpp"},
      {"k_assumed", "lppip"},  {"k_traceable", "vpi"},    {"k_trace_call", "lpppp"},
      {"k_trace_foreign", "ippp"}, {"k_trace_enter", "vpp"},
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

// Debug information (doxac -g)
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
    // Debuggers have no notion of Doxa; the symbols and values are those of C
    CU = B.createCompileUnit(DISourceLanguageName(dwarf::DW_LANG_C99), file(Main), "doxac", false, "", 0);
    FnTy = B.createSubroutineType(B.getOrCreateTypeArray({}));
    DIType *Cell = B.createForwardDecl(dwarf::DW_TAG_structure_type, "KTerm", CU, CU->getFile(), 0);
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
  // Every value is a KTerm *; the type of the program is the name of a typedef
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
      Name += " (Doxa)"; // LLDB would take it for the type of C
    }
    DIType *&T = Types[Name];
    if (!T) {
      T = B.createTypedef(TermTy, Name, CU->getFile(), 0, CU);
    }
    return T;
  }
};
std::unique_ptr<DebugInfo> Dbg;

// How the runtime may treat a closure of F (see k_closure): 2 when its code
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

std::string procName(const PredDecl *P, int M) { return "k." + P->id() + "#" + std::to_string(M); }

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

// What happens after a goal sequence succeeds
struct Next {
  enum Kind {
    OuterK, // call the procedure's continuation
    Fn,     // call F
    Ret1,   // return 1
    Tail    // return 1; a call in this position may become a jump (k_tail)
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
      BarrierSlots[G.get()] = NSlots++;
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
  };
  SavedIP enter(Function *F) {
    SavedIP S{Builder.saveIP(), Frame, Sub, Builder.getCurrentDebugLocation()};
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
    Builder.SetCurrentDebugLocation(S.Loc);
  }

  // ---- debug information ---------------------------------------------------

  // What follows comes from this line
  void at(int Line) {
    if (Sub && Line > 0) {
      Builder.SetCurrentDebugLocation(DILocation::get(TheContext, Line, 0, Sub));
    }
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
    case Next::Ret1:
    case Next::Tail:
      return i64c(1);
    }
    return i64c(0);
  }

  void emitNext(const Next &N) { Builder.CreateRet(callNext(N)); }

  // pi x\ G: x is a new constant
  void freshConstants(const GoalP &G) {
    for (auto &V : G->Vars) {
      Builder.CreateStore(Builder.CreateCall(rt("k_fresh")), slotAddr(Slots.at(V)));
    }
  }

  // ---- terms -------------------------------------------------------------------

  Value *array(const std::vector<Value *> &Vs) {
    if (Vs.empty()) {
      return ConstantPointerNull::get(ptrTy());
    }
    ArrayType *T = ArrayType::get(ptrTy(), Vs.size());
    Value *A = Builder.CreateAlloca(T);
    for (size_t I = 0; I < Vs.size(); ++I) {
      Builder.CreateStore(Vs[I], Builder.CreateConstInBoundsGEP2_32(T, A, 0, I));
    }
    return A;
  }

  Value *build(const TermP &T) {
    switch (T->K) {
    case Term::Var:
      return loadPtrSlot(Slots.at(T->Name));
    case Term::Int:
      return Builder.CreateCall(rt("k_int"), {i64c(T->I)});
    case Term::Float:
      return Builder.CreateCall(rt("k_float"), {ConstantFP::get(llvm::Type::getDoubleTy(TheContext), T->F)});
    case Term::String:
      return Builder.CreateCall(rt("k_string"), {cstr(T->Name)});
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
      return Builder.CreateCall(rt("k_closure"), {Cps, DirV, i32c((int)F->arity()),
                                                  i32c((int)Args.size()), array(Args), i32c(closureKind(F))});
    }
    if (T->R == Term::RFunc || T->R == Term::RApply || T->R == Term::RLambda) {
      LogErrorAt(P.File, T->Line, "internal error: unflattened term " + T->str());
    }
    std::string Name = T->Ct ? T->Ct->Name : T->Name;
    int Tag = T->Ct ? T->Ct->Index : 0;
    if (Args.empty()) {
      return Builder.CreateCall(rt("k_atom"), {cstr(Name), i32c(Tag)});
    }
    return Builder.CreateCall(rt("k_struct"), {cstr(Name), i32c(Tag), i32c((int)Args.size()), array(Args)});
  }

  void branchOn(Value *Ok, BasicBlock *Fail) {
    Function *F = Builder.GetInsertBlock()->getParent();
    BasicBlock *Cont = BasicBlock::Create(TheContext, "ok", F);
    Builder.CreateCondBr(Builder.CreateICmpNE(Ok, i32c(0)), Cont, Fail);
    Builder.SetInsertPoint(Cont);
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
    switch (G->K) {
    case Goal::True:
      return;
    case Goal::Fail: {
      Builder.CreateBr(Fail);
      Function *F = Builder.GetInsertBlock()->getParent();
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "dead", F));
      return;
    }
    case Goal::NewVars:
      for (auto &V : G->Vars) {
        Builder.CreateStore(Builder.CreateCall(rt("k_var")), slotAddr(Slots.at(V)));
      }
      return;
    case Goal::Unify: {
      Value *A = build(G->A), *B = build(G->B);
      branchOn(Builder.CreateCall(rt("k_unify"), {A, B}), Fail);
      return;
    }
    case Goal::Call: {
      Value *Args = callArgs(G, 0);
      Function *D = DirectOf(G->Pred, G->ModeIx);
      branchOn(Builder.CreateCall(D, {Args}), Fail);
      return;
    }
    case Goal::HOCall: {
      Value *C = build(G->Args[0]);
      Value *Args = callArgs(G, 1);
      branchOn(Builder.CreateCall(rt(G->Name == "$apply" ? "k_apply" : "k_call_once"), {C, Args, i32c((int)G->Args.size() - 1)}), Fail);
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
    default:
      LogErrorAt(P.File, G->Line, "internal error: goal is not inline");
    }
  }

  // not G: succeeds (undoing G's bindings) when G has no solution
  void negation(const GoalP &G, BasicBlock *Fail) {
    Function *F = Builder.GetInsertBlock()->getParent();
    Value *Mark = Builder.CreateCall(rt("k_mark"));
    std::vector<GoalP> Inner;
    flattenConj(G->Sub[0], Inner);
    bool AllInline = true;
    for (auto &S : Inner) {
      AllInline &= isInline(S);
    }
    BasicBlock *Ok = BasicBlock::Create(TheContext, "not.ok", F);
    BasicBlock *Bad = BasicBlock::Create(TheContext, "not.bad", F);
    if (AllInline) {
      for (auto &S : Inner) {
        inlineGoal(S, Ok);
      }
      Builder.CreateBr(Bad);
    } else {
      unsigned Slot = BarrierSlots.at(G.get());
      Value *B = Builder.CreateCall(rt("k_barrier"));
      Builder.CreateStore(B, slotAddr(Slot));
      // The inner goal's success continuation returns the barrier
      Function *NegK = newFn("negk");
      {
        SavedIP S = enter(NegK);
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
    Builder.SetInsertPoint(Bad);
    Builder.CreateCall(rt("k_undo"), {Mark});
    Builder.CreateBr(Fail);
    Builder.SetInsertPoint(Ok);
    Builder.CreateCall(rt("k_undo"), {Mark});
  }

  // Emit Gs[I..] followed by N in the current function. Ends with a return.
  void seq(std::vector<GoalP> Gs, size_t I, const Next &N, BasicBlock *Fail) {
    for (; I < Gs.size(); ++I) {
      const GoalP &G = Gs[I];
      at(G->Line);
      if (G->K == Goal::Conj || G->K == Goal::Some) {
        std::vector<GoalP> Expanded;
        flattenConj(G, Expanded);
        Expanded.insert(Expanded.end(), Gs.begin() + I + 1, Gs.end());
        seq(Expanded, 0, N, Fail);
        return;
      }
      if (N.K == Next::Tail && I + 1 == Gs.size() && G->K == Goal::Call && G->Pred && isInline(G)) {
        if (Function *T = TailOf(G->Pred, G->ModeIx)) {
          Value *Args = callArgs(G, 0);
          Builder.CreateRet(Builder.CreateCall(rt("k_tail"), {T, Args, i32c((int)G->Args.size())}));
          return;
        }
      }
      if (isInline(G) && !(N.K == Next::Tail && I + 1 == Gs.size() && G->K == Goal::Pi)) {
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
        Next R = rest(Gs, I + 1, N);
        unsigned Slot = BarrierSlots.at(G.get());
        Builder.CreateStore(Builder.CreateCall(rt("k_ctx_get")), slotAddr(Slot));
        for (auto &A : G->Assumed) {
          Builder.CreateCall(rt("k_assume"), {cstr(A.Pred->id()), build(A.Closure)});
        }
        Function *AK = newFn("assumek");
        {
          SavedIP S = enter(AK);
          Value *Inside = Builder.CreateCall(rt("k_ctx_get"));
          Builder.CreateCall(rt("k_ctx_set"), {loadPtrSlot(Slot)});
          Value *St = callNext(R);
          Builder.CreateCall(rt("k_ctx_set"), {Inside});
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
        Builder.CreateCall(rt("k_ctx_set"), {loadPtrSlot(Slot)});
        Builder.CreateRet(St);
        return;
      }
      case Goal::Call:
      case Goal::HOCall: {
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
          St = Builder.CreateCall(rt("k_call"), {C, callArgs(G, 1), i32c((int)G->Args.size() - 1), Cont});
        }
        Builder.CreateRet(St);
        return;
      }
      case Goal::Disj: {
        Next R = rest(Gs, I + 1, N);
        std::vector<Function *> Bs;
        for (auto &B : G->Sub) {
          std::vector<GoalP> Body;
          flattenConj(B, Body);
          Bs.push_back(seqFn(Body, R, "or"));
        }
        Value *Mark = Builder.CreateCall(rt("k_mark"));
        Function *F = Builder.GetInsertBlock()->getParent();
        for (size_t J = 0; J + 1 < Bs.size(); ++J) {
          Value *St = Builder.CreateCall(Bs[J], {Frame});
          BasicBlock *Ret = BasicBlock::Create(TheContext, "or.ret", F);
          BasicBlock *Nx = BasicBlock::Create(TheContext, "or.next", F);
          Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Nx);
          Builder.SetInsertPoint(Ret);
          Builder.CreateRet(St);
          Builder.SetInsertPoint(Nx);
          Builder.CreateCall(rt("k_undo"), {Mark});
        }
        Builder.CreateRet(Builder.CreateCall(Bs.back(), {Frame}));
        return;
      }
      case Goal::ITE: {
        ite(G, rest(Gs, I + 1, N), Fail);
        return;
      }
      case Goal::Select: {
        select(G, rest(Gs, I + 1, N), Fail);
        return;
      }
      case Goal::ParConj: {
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
          Handles.push_back(Builder.CreateCall(rt("k_par_spawn"), {PF, Frame, i32c((int)Vs.size()), array(Vs)}));
        }
        Value *Ok = nullptr; // the last join tells
        for (Value *H : Handles) {
          Ok = Builder.CreateCall(rt("k_par_join"), {H});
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
    Value *Mark = Builder.CreateCall(rt("k_mark"));
    if (CondInline) {
      BasicBlock *ElseB = BasicBlock::Create(TheContext, "else", F);
      for (auto &S : Cond) {
        inlineGoal(S, ElseB);
      }
      seq(Then, 0, R, Fail);
      Builder.SetInsertPoint(ElseB);
      at(G->Line);
      Builder.CreateCall(rt("k_undo"), {Mark});
      seq(Else, 0, R, Fail);
      return;
    }
    unsigned Slot = BarrierSlots.at(G.get());
    Value *B = Builder.CreateCall(rt("k_barrier"));
    Builder.CreateStore(B, slotAddr(Slot));
    Function *ThenF = seqFn(Then, R, "then");
    // On the first solution of the condition: run Then, then cut the condition
    Function *CondK = newFn("condk");
    {
      SavedIP S = enter(CondK);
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
    Builder.CreateCall(rt("k_undo"), {Mark});
    seq(Else, 0, R, Fail);
  }

  void select(const GoalP &G, const Next &R, BasicBlock *Fail) {
    Function *F = Builder.GetInsertBlock()->getParent();
    size_t N = G->Branches.size();
    std::vector<Value *> Chans, Msgs;
    ArrayType *KT = ArrayType::get(i32Ty(), N ? N : 1);
    Value *Kinds = Builder.CreateAlloca(KT);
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
    Value *Ix = Builder.CreateCall(rt("k_select"), {i32c((int)N), Kinds, array(Chans), array(Msgs)});
    BasicBlock *Default = BasicBlock::Create(TheContext, "sel.none", F);
    SwitchInst *Sw = Builder.CreateSwitch(Ix, Default, N);
    for (size_t I = 0; I < N; ++I) {
      BasicBlock *Case = BasicBlock::Create(TheContext, "sel", F);
      Sw->addCase(ConstantInt::get(i32Ty(), I), Case);
      Builder.SetInsertPoint(Case);
      std::vector<GoalP> Body;
      flattenConj(G->Branches[I].Body, Body);
      seq(Body, 0, R, Fail);
    }
    Builder.SetInsertPoint(Default);
    Builder.CreateRet(i64c(0));
  }

  // ---- the clause function -----------------------------------------------------

  // Tail: compile for the direct entry (the continuation is not used)
  Function *clause(const Clause &C, const GoalP &Body, int Index, bool Tail) {
    for (auto &H : C.Head) {
      slotTerm(H);
    }
    slotGoal(Body);
    slotBarriers(Body);
    FrameTy = ArrayType::get(i64Ty(), NSlots);

    Function *F = Function::Create(cpsTy(), Function::InternalLinkage,
                                   Base + ".clause" + std::to_string(Index) + (Dbg ? ".frame" : ""), TheModule.get());
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", F));
    Cl = &C;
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
        Builder.CreateStore(A, slotAddr(Slots[H->Name]));
      }
    }
    for (auto &S : Slots) {
      if (!Direct.count(S.first)) {
        Builder.CreateStore(Builder.CreateCall(rt("k_var")), slotAddr(S.second));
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
      branchOn(Builder.CreateCall(rt("k_unify"), {A, build(H)}), Fail);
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

  std::vector<Constant *> Traced; // -g: the KTraceInfo of every predicate

  explicit Generator(Program &P) : Prog(P) {}

  // ---- the tracer (doxac -g) ------------------------------------------------

  // The description of P for the runtime (KTraceInfo); null if it is not traced
  GlobalVariable *traceInfo(const PredDecl &P, bool Library) {
    if (!Dbg || P.IsLambda) {
      return nullptr;
    }
    StructType *T = StructType::get(TheContext, {i32Ty(), i32Ty(), i32Ty(), i32Ty(), ptrTy()});
    Constant *Init = ConstantStruct::get(
        T, {i32c(0), i32c((int)P.arity()), i32c(P.IsFunc), i32c(Library), cstr(P.Name)});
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
      Value *Mark = Builder.CreateCall(rt("k_mark"));
      for (size_t I = 0; I + 1 < Clauses.size(); ++I) {
        Value *St = Builder.CreateCall(Clauses[I], {Args, K});
        BasicBlock *Ret = BasicBlock::Create(TheContext, "ret", F);
        BasicBlock *Nx = BasicBlock::Create(TheContext, "next", F);
        Builder.CreateCondBr(Builder.CreateICmpNE(St, i64c(0)), Ret, Nx);
        Builder.SetInsertPoint(Ret);
        Builder.CreateRet(St);
        Builder.SetInsertPoint(Nx);
        Builder.CreateCall(rt("k_undo"), {Mark});
      }
      Builder.CreateRet(Builder.CreateCall(Clauses.back(), {Args, K}));
    }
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
      Builder.CreateCall(rt("k_trace_enter"), {Info, Tail->getArg(0)});
      Builder.CreateBr(Go);
      Builder.SetInsertPoint(Go);
    }
    tryClauses(Clauses, Tail->getArg(0), ConstantPointerNull::get(ptrTy()));

    Function *D = directOf(&P, PM.Index);
    Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", D));
    Builder.CreateRet(Builder.CreateCall(rt("k_run"), {Tail, D->getArg(0)}));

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

  void define(PredDecl &P, bool Library) {
    GlobalVariable *Info = traceInfo(P, Library);
    for (auto &PM : P.Modes) {
      Function *C = cpsOf(&P, PM.Index);
      std::string Base = procName(&P, PM.Index);
      if (!P.Foreign.empty()) {
        if (Info) {
          traceOr(Info, directOf(&P, PM.Index), foreign(P), "k_trace_foreign");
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
        G.CpsOf = [this](const PredDecl *Q, int M) { return cpsOf(Q, M); };
        G.DirectOf = [this](const PredDecl *Q, int M) { return directOf(Q, M); };
        G.TailOf = [this](const PredDecl *Q, int M) { return tailOf(Q, M); };
        Clauses.push_back(G.clause(*P.Clauses[I], Bodies[I], (int)I, Tail != nullptr));
      }
      if (Tail) {
        atMostOnce(P, PM, C, Tail, Clauses, Info);
        continue;
      }

      // CPS entry: try the assumed clauses (if the predicate is dynamic),
      // then the clauses in order
      if (Info) {
        Function *Body = Function::Create(cpsTy(), Function::InternalLinkage, Base + ".body", TheModule.get());
        traceOr(Info, C, Body, "k_trace_call");
        C = Body;
      }
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", C));
      if (P.Dynamic) {
        Value *St = Builder.CreateCall(rt("k_assumed"), {cstr(P.id()), C->getArg(0),
                                                         i32c((int)P.arity()), C->getArg(1)});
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

  bool run() {
    for (auto &M : Prog.Modules) {
      for (auto &P : M->Preds) {
        declare(*P);
      }
    }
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
      MainOnce = Function::Create(directTy(), Function::InternalLinkage, "k.main.once", TheModule.get());
      Builder.SetInsertPoint(BasicBlock::Create(TheContext, "entry", MainOnce));
      Value *B = Builder.CreateCall(rt("k_barrier"));
      Value *Slot = Builder.CreateAlloca(i64Ty());
      Builder.CreateStore(B, Slot);
      ArrayType *KT = ArrayType::get(ptrTy(), 2);
      Value *K = Builder.CreateAlloca(KT);
      Builder.CreateStore(rt("k_ret_barrier").getCallee(), Builder.CreateConstInBoundsGEP2_32(KT, K, 0, 0));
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
      Builder.CreateCall(rt("k_traceable"), {All, i32c((int)Traced.size())});
    }
    Builder.CreateRet(Builder.CreateCall(rt("k_main"), {CMain->getArg(0), CMain->getArg(1), MainOnce}));
    return ErrorCount == 0;
  }
};

} // namespace

bool generateProgram(Program &P, bool Debug) {
  if (Debug) {
    Dbg = std::make_unique<DebugInfo>(*TheModule, P.Main->File);
  }
  bool Ok = Generator(P).run();
  if (Dbg) {
    for (Function &F : *TheModule) {
      F.addFnAttr("frame-pointer", "all"); // the debugger follows them
    }
    Dbg->B.finalize();
  }
  return Ok;
}
