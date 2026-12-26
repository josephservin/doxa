// Checks: goals that the compiler runs.
//
//   check "every shop has a keeper" :- not (shop S, not (keeper S _)).
//   never "%s and %s contradict each other" [A, B] :- opposed A B.
//
// A check whose goal has no solution is an error of compilation, and so is each
// solution of a never. The front end makes a predicate of each. To run them, edoxac
// calls itself with --compile-checks: it compiles the same program with a main that
// calls these predicates (checksMain, lib/check__runner.edoxa), without optimizing. The
// first edoxac runs the result, with limits of time and memory, and reads its
// output. The checks thus run as any code does, and an endless loop or an error in
// them is not one of the compiler.
//
// The editor compiles a file as soon as it is opened, so a check must not do
// anything to the computer: it may only reach the functions of the runtime that
// compute (checksPure).
#include "check/check.h"
#include "logger/logger.h"

#include "llvm/ADT/SmallString.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/Program.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <set>
#include <sstream>

namespace {

struct Found {
  const Module *M;
  const Module::Check *C;
};

// By the names that the program prints
std::map<std::string, Found> allChecks(const Program &P) {
  std::map<std::string, Found> Out;
  for (auto &M : P.Modules) {
    if (!M->IsLibrary) {
      for (auto &C : M->Checks) {
        Out[M->Name + ":" + C.Pred] = {M.get(), &C};
      }
    }
  }
  return Out;
}

PredDecl *predOf(const Found &F) { return F.M->findPred(F.C->Pred, F.C->Never ? 1 : 0, false); }

// Functions of the runtime that only compute. Any other is refused, a new one too
bool computes(const std::string &F) {
  for (const char *Prefix : {"edoxa_int_", "edoxa_float_", "edoxa_str_", "edoxa_map_", "edoxa_array_", "edoxa_list_",
                             "edoxa_json_", "edoxa_regex_", "edoxa_csv_", "edoxa_term_", "edoxa_tm_", "edoxa_hex_"}) {
    if (F.rfind(Prefix, 0) == 0) {
      return true;
    }
  }
  static const std::set<std::string> Others = {
      "edoxa_codes_str", "edoxa_to_utf8", "edoxa_sha256", "edoxa_hmac_sha256", "edoxa_const_time_eq",
      "edoxa_io_error", "edoxa_io_fail", "edoxa_call_name", "edoxa_close", "edoxa_error", "edoxa_gc", "edoxa_solutions", "edoxa_unsorted_solutions",
      "edoxa_first_solutions", "edoxa_new_channel", "edoxa_new_buffered", "edoxa_channel_id", "edoxa_spawn",
      "edoxa_stop", "edoxa_start", "edoxa_watch", "edoxa_cancel", "edoxa_std_le", "edoxa_to_json", "edoxa_from_json",
      "edoxa_to_tm", "edoxa_from_tm", "edoxa_encode_term", "edoxa_decode_term", "edoxa_days_from_date",
      "edoxa_date_from_days", "edoxa_samples", "edoxa_random_samples"};
  return Others.count(F) != 0;
}

// What P mentions
struct Uses {
  std::vector<PredDecl *> Out;
  void term(const TermP &T) {
    if (!T) {
      return;
    }
    if (T->R == Term::RClosure && T->Fn) {
      Out.push_back(T->Fn);
    }
    for (auto &A : T->Args) {
      term(A);
    }
  }
  void goal(const GoalP &G) {
    if (!G) {
      return;
    }
    if (G->Pred) {
      Out.push_back(G->Pred);
    }
    term(G->A);
    term(G->B);
    for (auto &A : G->Args) {
      term(A);
    }
    for (auto &S : G->Sub) {
      goal(S);
    }
    for (auto &B : G->Branches) {
      term(B.Chan);
      term(B.Msg);
      goal(B.Body);
    }
    for (auto &A : G->Assumed) {
      if (A.Pred) {
        Out.push_back(A.Pred);
      }
      term(A.Closure);
    }
  }
  explicit Uses(const PredDecl *P) {
    for (auto &C : P->Clauses) {
      for (auto &H : C->Head) {
        term(H);
      }
      goal(C->Body);
    }
  }
};

std::string readFile(const std::string &Path) {
  auto B = llvm::MemoryBuffer::getFile(Path);
  return B ? (*B)->getBuffer().str() : "";
}

} // namespace

bool hasChecks(const Program &P) { return !allChecks(P).empty(); }

void checksMain(Program &P) {
  Module *Lib = P.find("check__runner");
  auto &Preds = P.Main->Preds;
  PredDecl *Main = P.Main->findPred("main", 0, false);
  if (!Main) {
    auto D = std::make_unique<PredDecl>();
    D->Name = "main";
    D->Module = P.Main->Name;
    D->File = P.Main->File;
    D->Line = 1;
    Main = D.get();
    Preds.push_back(std::move(D));
  }
  Main->Clauses.clear();
  auto C = std::make_unique<Clause>();
  C->File = P.Main->File;
  C->Line = 1;
  C->Body = Goal::make(Goal::Conj, 1);
  for (auto &M : P.Modules) { // in the order of the text
    if (M->IsLibrary) {
      continue;
    }
    for (auto &K : M->Checks) {
      PredDecl *Q = predOf({M.get(), &K});
      GoalP G = Goal::make(Goal::Call, 1);
      G->Pred = Lib->findPred(K.Never ? "check__none" : "check__true", 2, false);
      G->Name = G->Pred->Name;
      TermP T = Term::atom(Q->Name, 1);
      T->R = Term::RClosure;
      T->Fn = Q;
      G->Args = {Term::string(M->Name + ":" + K.Pred, 1), T};
      C->Body->Sub.push_back(G);
    }
  }
  Main->Clauses.push_back(std::move(C));
}

bool checksPure(const Program &P) {
  for (auto &[Id, F] : allChecks(P)) {
    std::map<PredDecl *, PredDecl *> From; // the one that uses it
    std::deque<PredDecl *> Queue{predOf(F)};
    From[Queue[0]] = nullptr;
    while (!Queue.empty()) {
      PredDecl *Q = Queue.front();
      Queue.pop_front();
      if (Q->Foreign.empty() && Q->Extern < 0) {
        for (PredDecl *U : Uses(Q).Out) {
          if (From.insert({U, Q}).second) {
            Queue.push_back(U);
          }
        }
        continue;
      }
      if (Q->Extern < 0 && computes(Q->Foreign)) {
        continue;
      }
      std::string By;
      for (PredDecl *U = From[Q]; U && From[U]; U = From[U]) {
        if (!U->IsLambda) {
          By = U->Name + (By.empty() ? "" : ", " + By);
        }
      }
      LogErrorAt(F.M->File, F.C->Line,
                 std::string(F.C->Never ? "never" : "check") + ": " + Q->Name + " cannot be used" +
                     (By.empty() ? "" : " (it is reached by way of " + By + ")") +
                     ": the compiler runs this goal, which must only compute, with no input or output, clock or C code");
      break;
    }
  }
  return ErrorCount == 0;
}

bool runChecks(const Program &P, const std::string &Edoxac, const std::string &Input,
               const std::vector<std::string> &Includes, int Seconds) {
  using namespace llvm;
  SmallString<128> Dir;
  if (sys::fs::createUniqueDirectory("edoxa-checks", Dir)) {
    LogNote("cannot make a temporary directory for the checks");
    return false;
  }
  std::string D(Dir.str()), Exe = D + "/checks", Out = D + "/out", Err = D + "/err";
  struct Cleanup {
    std::string D;
    ~Cleanup() { sys::fs::remove_directories(D); }
  } Clean{D};

  std::vector<std::string> Args{Edoxac, Input, "--compile-checks", "-O0", "-o", Exe};
  for (auto &I : Includes) {
    Args.push_back("-I");
    Args.push_back(I);
  }
  std::vector<StringRef> Refs(Args.begin(), Args.end());
  std::string Why;
  fflush(stdout);
  if (sys::ExecuteAndWait(Edoxac, Refs, std::nullopt, {}, 0, 0, &Why) != 0) {
    if (!Why.empty()) {
      LogNote("the checks could not be compiled: " + Why);
    }
    return false; // it has said why
  }
  std::vector<StringRef> Run{Exe, "--heap-mb", "2048"};
  std::optional<StringRef> Files[3] = {StringRef(""), StringRef(Out), StringRef(Err)};
  bool Failed = false;
  int St = sys::ExecuteAndWait(Exe, Run, std::nullopt, Files, (unsigned)Seconds, 0, &Why, &Failed);

  std::map<std::string, Found> Checks = allChecks(P);
  std::string Text = readFile(Out);
  std::istringstream In(Text);
  std::map<std::string, std::vector<std::string>> Solutions;
  Found Last{P.Main, nullptr};
  size_t Begun = 0;
  for (std::string Kind, Id; In >> Kind >> Id;) {
    auto It = Checks.find(Id);
    if (It == Checks.end()) {
      break;
    }
    const Found &F = It->second;
    if (Kind == "B") {
      Last = F;
      ++Begun;
    } else if (Kind == "F") {
      LogErrorAt(F.M->File, F.C->Line, "check failed: " + F.C->Text);
    } else if (Kind == "S") {
      size_t N = 0;
      In >> N;
      In.get();
      std::string S(std::min(N, Text.size()), 0);
      In.read(S.data(), (std::streamsize)S.size());
      std::vector<std::string> &Ss = Solutions[Id];
      if (Ss.size() == 10) {
        LogErrorAt(F.M->File, F.C->Line, "... and more");
      } else {
        // a solution with the same text says nothing new
        if (std::find(Ss.begin(), Ss.end(), S) == Ss.end()) {
          LogErrorAt(F.M->File, F.C->Line, S);
        }
        Ss.push_back(S);
      }
    }
  }
  if (St != 0) {
    std::string E = readFile(Err);
    while (!E.empty() && E.back() == '\n') {
      E.pop_back();
    }
    if (St == -2 && Why.find("timed out") != std::string::npos) {
      E = "it took more than " + std::to_string(Seconds) + " seconds (--check-seconds N allows more)";
    } else if (E.empty()) {
      E = Why.empty() ? "exit status " + std::to_string(St) : Why;
    }
    LogErrorAt(Last.M->File, Last.C ? Last.C->Line : 1,
               "the check stopped: " + E + (Begun < Checks.size() ? "; those after it were not run" : ""));
  }
  return ErrorCount == 0;
}
