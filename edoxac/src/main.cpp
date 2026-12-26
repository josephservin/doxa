// edoxac -- the Edoxa compiler.
//
//   source --lexer--> tokens --reader--> terms --front end--> declarations,
//   clauses, goals --resolve/typecheck/flatten/infer--> HLDS
//   --codegen--> LLVM IR --optimizer--> object file --link + Edoxa runtime-->
//   native executable
//
// Between reading and code generation come the analyses that a logic
// language needs: names, types, modes and determinism.
#include "check/check.h"
#include "codegen/codegen.h"
#include "extern/extern.h"
#include "front/front.h"
#include "lexer/lexer.h"
#include "logger/logger.h"

#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/TargetParser/Host.h"

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#ifndef EDOXAC_CXX
#define EDOXAC_CXX "clang++"
#endif
#ifndef EDOXAC_DSYMUTIL
#define EDOXAC_DSYMUTIL "dsymutil"
#endif
#ifndef EDOXAC_MACOS_MIN
#define EDOXAC_MACOS_MIN ""
#endif

using namespace llvm;

struct Options {
  std::string Input, Output;
  std::string Cpu = "generic";
  std::string Features;
  std::vector<std::string> Includes;
  std::vector<std::string> LinkDirs;
  std::vector<std::string> LinkLibs;
  std::vector<std::string> LinkFiles;
  int ExplainMain = 0;
  int CheckSeconds = 10;                    // for check and never, together
  bool Expand = false; // show what macros make
  bool NoChecks = false, CompileChecks = false; // CompileChecks: see check/checks.cpp
  bool EmitLLVM = false, ObjectOnly = false, Run = false, Check = false, Dump = false, Debug = false;
  int OptLevel = -1; // not given: 2, or 0 with -g
  std::vector<std::string> ProgramArgs;
};

static void usage() {
  fprintf(stderr,
          "usage: edoxac [options] main.edoxa [-- program arguments]\n"
          "  (source files end in .edoxa; the former extension .k is still accepted)\n"
          "  -o <file>      name of the executable (default: main module name)\n"
          "  -I <dir>       search <dir> for imported modules\n"
          "  -L <dir>       add <dir> to the linker library search path\n"
          "  -l <lib>       link against system/C library <lib>\n"
          "  --link <file>  link an extra C/C++ source, object, or archive file\n"
          "  -march=native  optimize code generation for the host CPU and SIMD features\n"
          "  -mcpu=<cpu>    target a specific CPU model (default: generic)\n"
          "  --check        stop after semantic analysis\n"
          "  --expand       print what the macros for declarations make\n"
          "  --no-checks    do not run the checks of the program (check, never)\n"
          "  --check-seconds <n>  stop the checks after <n> seconds (default: 10)\n"
          "  --dump         print the inferred procedures\n"
          "  --emit-llvm    write LLVM IR to <out>.ll and stop\n"
          "  -c             write an object file <out>.o and stop\n"
          "  -O0 | -O2      optimization level (default -O2)\n"
          "  -g             for debug/edoxa-lldb and the option --trace (implies -O0)\n"
          "  --run          compile, link and run\n");
}

static bool parseArgs(int argc, char **argv, Options &O) {
  for (int I = 1; I < argc; ++I) {
    std::string A = argv[I];
    if (A == "-o" && I + 1 < argc) {
      O.Output = argv[++I];
    } else if (A == "-I" && I + 1 < argc) {
      O.Includes.push_back(argv[++I]);
    } else if (A == "-L" && I + 1 < argc) {
      O.LinkDirs.push_back(argv[++I]);
    } else if (A.size() > 2 && A[0] == '-' && A[1] == 'L') {
      O.LinkDirs.push_back(A.substr(2));
    } else if (A == "-l" && I + 1 < argc) {
      O.LinkLibs.push_back(argv[++I]);
    } else if (A.size() > 2 && A[0] == '-' && A[1] == 'l') {
      O.LinkLibs.push_back(A.substr(2));
    } else if (A == "--link" && I + 1 < argc) {
      O.LinkFiles.push_back(argv[++I]);
    } else if (A == "-march=native") {
      O.Cpu = sys::getHostCPUName().str();
      auto Feats = sys::getHostCPUFeatures();
      std::string FStr;
      for (const auto &KV : Feats) {
        if (!FStr.empty()) FStr += ",";
        FStr += (KV.getValue() ? "+" : "-") + KV.getKey().str();
      }
      O.Features = FStr;
    } else if (A.rfind("-mcpu=", 0) == 0) {
      O.Cpu = A.substr(6);
    } else if (A == "--emit-llvm") {
      O.EmitLLVM = true;
    } else if (A == "-c") {
      O.ObjectOnly = true;
    } else if (A == "--check") {
      O.Check = true;
    } else if (A == "--explain-main" || A == "--explain-main=all") {
      O.ExplainMain = A.back() == 'l' ? 2 : 1; // for tests/explain.sh
    } else if (A == "--expand") {
      O.Expand = true;
    } else if (A == "--no-checks") {
      O.NoChecks = true;
    } else if (A == "--check-seconds" && I + 1 < argc && atoi(argv[I + 1]) > 0) {
      O.CheckSeconds = atoi(argv[++I]);
    } else if (A == "--compile-checks") {
      O.CompileChecks = true;
    } else if (A == "--dump") {
      O.Dump = true;
    } else if (A == "-g") {
      O.Debug = true;
    } else if (A == "-O0") {
      O.OptLevel = 0;
    } else if (A == "-O2") {
      O.OptLevel = 2;
    } else if (A == "--run") {
      O.Run = true;
    } else if (A == "--") {
      for (++I; I < argc; ++I) {
        O.ProgramArgs.push_back(argv[I]);
      }
    } else if (!A.empty() && A[0] == '-') {
      fprintf(stderr, "edoxac: unknown option %s\n", A.c_str());
      return false;
    } else if (O.Input.empty()) {
      O.Input = A;
    } else {
      fprintf(stderr, "edoxac: more than one input file\n");
      return false;
    }
  }
  if (O.OptLevel < 0) {
    O.OptLevel = O.Debug ? 0 : 2;
  }
  return !O.Input.empty();
}

static bool exists(const std::string &P) {
  struct stat St;
  return stat(P.c_str(), &St) == 0;
}

static std::string dirOf(const std::string &P) {
  size_t S = P.rfind('/');
  return S == std::string::npos ? "." : P.substr(0, S);
}

// Where the runtime and the standard library are, relative to edoxac itself, so
// that the toolchain can be moved: <prefix>/bin/edoxac if it is installed,
// build/edoxac in the source directory
struct Toolchain {
  std::string Runtime, Lib;
};

static Toolchain findToolchain(const char *Argv0) {
  std::string Bin = dirOf(sys::fs::getMainExecutable(Argv0, (void *)(intptr_t)&findToolchain));
  std::string Prefix = dirOf(Bin);
  if (exists(Prefix + "/share/edoxa/lib")) {
    return {Prefix + "/lib/libedoxart.a", Prefix + "/share/edoxa/lib"};
  }
  return {Bin + "/libedoxart.a", Prefix + "/lib"};
}

// Where edoxart.h and edoxa_extern.h are
static std::string runtimeHeaders(const Toolchain &T) {
  std::string Source = dirOf(T.Runtime) + "/../runtime";
  return exists(Source + "/edoxart.h") ? Source : dirOf(T.Runtime) + "/../include/edoxa";
}

// The command in the environment variable Env, if it is set; else the one that
// was used to build edoxac, if what it names is still there (it may be another
// computer, or edoxac came in a package); else the one in PATH
static std::string commandOr(const char *Env, const std::string &Command, const char *Other) {
  if (const char *E = getenv(Env); E && *E) {
    return E;
  }
  std::istringstream Words(Command);
  for (std::string W; Words >> W;) {
    if (W[0] == '/' && !exists(W)) {
      return Other;
    }
  }
  return Command;
}

// The macros of the modules, found before the modules themselves are read: a module can
// only be read when the macros it uses are known
struct MacroLoader {
  std::vector<std::string> Dirs;
  std::map<std::string, std::unique_ptr<MacroTable>> Known;

  // .edoxa is the extension; .k is the former one and is still accepted
  std::string path(const std::string &Name, size_t *Dir = nullptr) const {
    for (size_t I = 0; I < Dirs.size(); ++I) {
      for (const char *Ext : {".edoxa", ".k"}) {
        std::string P = Dirs[I] + "/" + Name + Ext;
        if (exists(P)) {
          if (Dir) {
            *Dir = I;
          }
          return P;
        }
      }
    }
    return "";
  }

  const MacroTable *of(const std::string &Name) {
    auto It = Known.find(Name);
    if (It != Known.end()) {
      return It->second.get(); // of modules that accumulate each other: what is known so far
    }
    std::string P = path(Name);
    if (P.empty()) {
      return nullptr;
    }
    MacroTable *T = (Known[Name] = std::make_unique<MacroTable>()).get();
    std::ifstream In(P);
    std::stringstream Buf;
    Buf << In.rdbuf();
    std::vector<std::string> Imports;
    {
      Silence S; // the errors are given when the module is read
      Lexer L(Buf.str(), P);
      scanMacros(L.tokenize(), P, *T, Imports);
    }
    for (auto &I : Imports) {
      if (const MacroTable *Other = of(I)) {
        for (auto &[N, Ms] : *Other) {
          T->insert({N, Ms});
        }
      }
    }
    return T;
  }
};

// Load the main module and, transitively, every imported module
static bool loadProgram(const Options &O, const std::string &LibDir, Program &Prog) {
  std::vector<std::string> Dirs{dirOf(O.Input)};
  Dirs.insert(Dirs.end(), O.Includes.begin(), O.Includes.end());
  Dirs.push_back(LibDir);
  MacroLoader Loader{Dirs, {}};
  MacroFinder Macros = [&](const std::string &N) { return Loader.of(N); };
  std::unique_ptr<::Module> Main = readModule(O.Input, false, Macros, O.Expand);
  if (!Main) {
    if (!ErrorCount) {
      fprintf(stderr, "edoxac: cannot read %s\n", O.Input.c_str());
    }
    return false;
  }

  std::deque<std::pair<std::string, ::Module *>> Queue;
  Prog.Main = Main.get();
  for (auto &I : Main->Imports) {
    Queue.push_back({I, Main.get()});
  }
  if (O.ExplainMain) {
    Queue.push_back({"proofs", Main.get()});
  }
  Prog.Modules.push_back(std::move(Main));
  while (!Queue.empty()) {
    auto [Name, From] = Queue.front();
    Queue.pop_front();
    if (Prog.find(Name)) {
      continue;
    }
    size_t Dir = 0;
    std::string Found = Loader.path(Name, &Dir);
    bool IsLib = !Found.empty() && Dirs[Dir] == LibDir;
    if (Found.empty()) {
      LogErrorAt(From->File, 1, "cannot find module " + Name + " (looked for " + Name + ".edoxa or " + Name + ".k)");
      continue;
    }
    std::unique_ptr<::Module> M = readModule(Found, IsLib, Macros, O.Expand);
    if (!M) {
      continue;
    }
    if (M->Name != Name) {
      LogErrorAt(Found, 1, "file defines module " + M->Name + ", expected " + Name);
      continue;
    }
    for (auto &I : M->Imports) {
      Queue.push_back({I, M.get()});
    }
    Prog.Modules.push_back(std::move(M));
  }
  return ErrorCount == 0;
}

static void dump(const Program &P) {
  for (auto &M : P.Modules) {
    if (M->IsLibrary) {
      continue;
    }
    for (auto &Pd : M->Preds) {
      for (auto &PM : Pd->Modes) {
        std::string Ms;
        for (size_t I = 0; I < PM.Args.size(); ++I) {
          Ms += (I ? ", " : "") + std::string(PM.Args[I].In ? "in" : "out");
        }
        printf("%s(%s) is %s\n", Pd->id().c_str(), Ms.c_str(), detName(PM.D));
        if (!PM.Why.empty()) {
          printf("  because %s\n", PM.Why.c_str());
        }
        if (!PM.Hint.empty()) {
          printf("  hint: %s\n", PM.Hint.c_str());
        }
        if (!PM.CalledBy.empty()) {
          printf("  %s\n", PM.CalledBy.c_str());
        }
        if (Pd->ModeBodies.size() > (size_t)PM.Index) {
          for (size_t C = 0; C < Pd->Clauses.size(); ++C) {
            std::string H;
            for (size_t I = 0; I < Pd->Clauses[C]->Head.size(); ++I) {
              H += (I ? ", " : "") + Pd->Clauses[C]->Head[I]->str();
            }
            printf("  %s(%s) :- %s\n", Pd->Name.c_str(), H.c_str(),
                   Pd->ModeBodies[PM.Index][C]->str().c_str());
          }
        }
      }
    }
  }
}

static std::string quote(const std::string &S) {
  std::string R = "'";
  for (char C : S) {
    R += C == '\'' ? std::string("'\\''") : std::string(1, C);
  }
  return R + "'";
}

int main(int argc, char **argv) {
  Options O;
  if (!parseArgs(argc, argv, O)) {
    usage();
    return 2;
  }

  NoWarnings = O.CompileChecks;
  Toolchain Tools = findToolchain(argv[0]);
  for (const std::string &P : {Tools.Runtime, Tools.Lib}) {
    if (!exists(P)) {
      fprintf(stderr, "edoxac: the installation is incomplete: %s is missing\n", P.c_str());
      return 1;
    }
  }
  Program Prog;
  if (!loadProgram(O, Tools.Lib, Prog) || !resolveProgram(Prog) || !typecheckProgram(Prog) ||
      !flattenProgram(Prog)) {
    return 1;
  }
  if (O.CompileChecks) {
    checksMain(Prog);
  }
  if (!rulesProgram(Prog) || !explainProgram(Prog, O.ExplainMain) || (O.CompileChecks && !checksPure(Prog))) {
    return 1;
  }
  auto Checked = [&] {
    return O.CompileChecks || O.NoChecks || !hasChecks(Prog) ||
           runChecks(Prog, sys::fs::getMainExecutable(argv[0], (void *)(intptr_t)&findToolchain), O.Input, O.Includes,
                     O.CheckSeconds);
  };
  // a module without main cannot be compiled alone, but its checks can be run
  bool HasMain = Prog.Main->findPred("main", 0, false);
  if ((!HasMain && !Checked()) || !inferProgram(Prog) || (HasMain && !Checked())) {
    return 1;
  }
  ExternGlue Glue;
  if (!O.CompileChecks && !externGlue(Prog, Glue)) { // checks do not reach C code
    return 1;
  }
  O.LinkFiles.insert(O.LinkFiles.end(), Glue.Files.begin(), Glue.Files.end());
  O.LinkLibs.insert(O.LinkLibs.end(), Glue.Libs.begin(), Glue.Libs.end());
  if (O.Dump) {
    dump(Prog);
  }
  if (O.Check) {
    return 0;
  }
  if (O.Output.empty()) {
    O.Output = dirOf(O.Input) + "/" + Prog.Main->Name;
  }

  InitializeNativeTarget();
  InitializeNativeTargetAsmPrinter();
  InitializeNativeTargetAsmParser();
  Triple TT(sys::getDefaultTargetTriple());
  if (TT.isOSDarwin() && *EDOXAC_MACOS_MIN) {
    // Target the SDK's macOS version, which is what the system linker uses
    TT = Triple(TT.getArchName().str() + "-apple-macosx" + EDOXAC_MACOS_MIN);
  }
  std::string Err;
  const Target *T = TargetRegistry::lookupTarget(TT, Err);
  if (!T) {
    fprintf(stderr, "edoxac: %s\n", Err.c_str());
    return 1;
  }
  TargetOptions TOpts;
  std::unique_ptr<TargetMachine> TM(T->createTargetMachine(TT, O.Cpu, O.Features, TOpts, Reloc::PIC_));
  if (O.OptLevel == 0) {
    TM->setOptLevel(CodeGenOptLevel::None); // keep the instructions in the order of the source
  }

  TheModule = std::make_unique<llvm::Module>(Prog.Main->Name, TheContext);
  TheModule->setTargetTriple(TT);
  TheModule->setDataLayout(TM->createDataLayout());
  if (!generateProgram(Prog, O.Debug)) {
    return 1;
  }
  if (verifyModule(*TheModule, &errs())) {
    fprintf(stderr, "edoxac: internal error: the generated LLVM module is invalid\n");
    return 1;
  }

  if (O.OptLevel > 0) {
    LoopAnalysisManager LAM;
    FunctionAnalysisManager FAM;
    CGSCCAnalysisManager CGAM;
    ModuleAnalysisManager MAM;
    PassBuilder PB(TM.get());
    PB.registerModuleAnalyses(MAM);
    PB.registerCGSCCAnalyses(CGAM);
    PB.registerFunctionAnalyses(FAM);
    PB.registerLoopAnalyses(LAM);
    PB.crossRegisterProxies(LAM, FAM, CGAM, MAM);
    PB.buildPerModuleDefaultPipeline(OptimizationLevel::O2).run(*TheModule, MAM);
  }

  if (O.EmitLLVM) {
    std::error_code EC;
    raw_fd_ostream Out(O.Output + ".ll", EC, sys::fs::OF_None);
    TheModule->print(Out, nullptr);
    return EC ? 1 : 0;
  }

  std::string Obj = O.Output + ".o";
  {
    std::error_code EC;
    raw_fd_ostream Dest(Obj, EC, sys::fs::OF_None);
    if (EC) {
      fprintf(stderr, "edoxac: cannot write %s: %s\n", Obj.c_str(), EC.message().c_str());
      return 1;
    }
    legacy::PassManager PM;
    if (TM->addPassesToEmitFile(PM, Dest, nullptr, CodeGenFileType::ObjectFile)) {
      fprintf(stderr, "edoxac: cannot emit object files for this target\n");
      return 1;
    }
    PM.run(*TheModule);
  }
  std::string Cxx = commandOr("EDOXA_CXX", EDOXAC_CXX, "c++") +
                    // the macOS version of the object; elsewhere the linker may be gcc, which has no -target
                    (TT.isOSDarwin() ? " -target " + quote(TT.str()) : std::string());
  std::string GlueObj;
  if (!Glue.Text.empty()) {
    GlueObj = O.Output + ".extern.o";
    std::string Src = O.Output + ".extern.cpp";
    {
      std::ofstream F(Src);
      F << Glue.Text;
      if (!F.flush()) {
        fprintf(stderr, "edoxac: cannot write %s\n", Src.c_str());
        return 1;
      }
    }
    std::string Compile = Cxx + " -std=c++20 -O2 -c " + quote(Src) + " -o " + quote(GlueObj) + " -I" +
                          quote(runtimeHeaders(Tools));
    for (auto *Dirs : {&Glue.IncludeDirs, &O.Includes}) {
      for (auto &D : *Dirs) {
        Compile += " -I" + quote(D);
      }
    }
    int St = std::system(Compile.c_str());
    std::remove(Src.c_str());
    if (St != 0) {
      fprintf(stderr, "edoxac: an extern block does not agree with its C or C++ code (see above)\n");
      std::remove(Obj.c_str());
      return 1;
    }
  }
  if (O.ObjectOnly) {
    return 0;
  }
  std::string Link = Cxx + " " + quote(Obj) + (GlueObj.empty() ? "" : " " + quote(GlueObj));
  if (!O.LinkFiles.empty()) {
    // Allow C/C++ foreign files to #include <edoxart.h> directly.
    std::string IncDir = runtimeHeaders(Tools);
    if (exists(IncDir + "/edoxart.h")) {
      Link += " -I" + quote(IncDir);
    }
    for (auto &F : O.LinkFiles) {
      bool IsC = F.size() > 2 && F.substr(F.size() - 2) == ".c";
      if (IsC) {
        Link += " -x c " + quote(F) + " -x none";
      } else {
        Link += " " + quote(F);
      }
    }
  }
  Link += " " + quote(Tools.Runtime);
  for (auto &D : O.LinkDirs) {
    Link += " -L" + quote(D);
  }
  for (auto &L : O.LinkLibs) {
    Link += " -l" + quote(L);
  }
  Link += " -o " + quote(O.Output);
  if (std::system(Link.c_str()) != 0) {
    fprintf(stderr, "edoxac: link failed: %s\n", Link.c_str());
    return 1;
  }
  if (O.Debug && TT.isOSDarwin()) {
    // The linker leaves debug information in the object files: collect it, and
    // that of the runtime, in <out>.dSYM, where the debugger finds it
    std::string Collect = commandOr("EDOXA_DSYMUTIL", EDOXAC_DSYMUTIL, "dsymutil") + " " + quote(O.Output) + " -o " + quote(O.Output + ".dSYM");
    if (std::system(Collect.c_str()) != 0) {
      fprintf(stderr, "edoxac: dsymutil failed: %s\n", Collect.c_str());
      return 1;
    }
  }
  std::remove(Obj.c_str());
  if (!GlueObj.empty()) {
    std::remove(GlueObj.c_str());
  }
  if (O.Run) {
    std::string Cmd = quote(O.Output.find('/') == std::string::npos ? "./" + O.Output : O.Output);
    for (auto &A : O.ProgramArgs) {
      Cmd += " " + quote(A);
    }
    int St = std::system(Cmd.c_str());
    return WEXITSTATUS(St);
  }
  return 0;
}
