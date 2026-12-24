#ifndef EDOXA_FRONT_H
#define EDOXA_FRONT_H

#include <map>
#include <memory>
#include <string>

#include "hlds/hlds.h"

// Read a Edoxa source file and build its module: kinds, type declarations,
// foreign bindings, agent blocks and clauses with their bodies converted to
// goals. Type names are resolved later (check/resolve.cpp).
std::unique_ptr<Module> readModule(const std::string &Path, bool IsLibrary);

// Parse a type expression: a -> b -> o, list A, (A -> B -> o)
TypeP parseType(const TermP &T, std::map<std::string, int> &TypeVars);
int freshTypeVarId();

// Convert the body of an abstraction to a goal (when the type checker finds
// that the abstraction is a predicate) or to a term (a function)
bool isGoalForm(const TermP &T); // a connective, a process, a comparison...
GoalP bodyGoal(const TermP &T, const std::string &File);
TermP bodyTerm(const TermP &T, const std::string &File);

#endif
