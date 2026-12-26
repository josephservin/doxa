// Semantic analysis passes of the Edoxa compiler.
#ifndef EDOXA_CHECK_H
#define EDOXA_CHECK_H

#include <map>
#include <string>
#include <vector>

#include "hlds/hlds.h"

// The names visible in a module: its own declarations and the exported
// declarations of the modules it imports (and of the builtin module).
struct Scope {
  Module *M = nullptr;
  std::map<std::string, std::vector<TypeDef *>> Types;  // "name/arity"
  std::map<std::string, std::vector<Ctor *>> Ctors;     // "name/arity"
  std::map<std::string, std::vector<PredDecl *>> Preds; // "name/arity" (preds)
  std::map<std::string, std::vector<PredDecl *>> Funcs; // "name/arity" (func arity without result)

  std::vector<PredDecl *> preds(const std::string &Name, size_t Arity) const;
  std::vector<PredDecl *> funcs(const std::string &Name, size_t Arity) const;
  std::vector<Ctor *> ctors(const std::string &Name, size_t Arity) const;
  // All predicates/functions with this name and at least MinArity arguments
  std::vector<PredDecl *> callables(const std::string &Name, size_t MinArity) const;
};

// Global table of type definitions by qualified name
TypeDef *typeDefByName(const std::string &Qualified);

// Expand equivalence types at the top of T
TypeP expandType(const TypeP &T);

const Scope &scopeOf(const Module *M);

// Passes, in order. Each returns false when errors were reported.
bool resolveProgram(Program &P);   // names, scopes, kinds and constructors
bool typecheckProgram(Program &P); // types, overloading, constructor/function resolution
bool flattenProgram(Program &P);   // function calls, lambdas -> closures
bool rulesProgram(Program &P);     // rules_of, theory_of: clauses as terms (meta.cpp)
// explain G P becomes G with its proof. Of main, for tests: 1: main is run with its
// proof; 2: which looks into the library too
bool explainProgram(Program &P, int OfMain = 0);
// check and never (checks.cpp). runChecks: compile and run them, as a program of their
// own, and report what they find. In the edoxac that compiles this program,
// checksMain makes them its main and checksPure refuses what reaches outside
bool hasChecks(const Program &P);
bool runChecks(const Program &P, const std::string &Edoxac, const std::string &Input,
               const std::vector<std::string> &Includes, int Seconds);
void checksMain(Program &P);
bool checksPure(const Program &P);
bool inferProgram(Program &P);     // procedures, groundness, determinism (no declarations needed)

#endif
