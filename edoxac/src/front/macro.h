// Macros: rules that rewrite what is written before it is given a meaning.
//
//   macro unless C G = (if C then true else G).      in a goal, a term or a type
//   macro duties Name [] { }                         declarations and clauses
//   macro duties Name [Who owes What | Ds] {
//       type Name string -> string -> o.  ...
//       duties Name Ds.
//   }
//   macro A unless C = (if C then true else A).      unless is an operator
//   macro infixl 500 A plus B = A + B.               ... with this priority
//
// Several macros of one name are tried in order, as clauses are. A pattern is
// matched with a term as it was read: a variable stands for any part, a name for
// itself. The variables of a body that are not of its pattern are new in each use, and
// its bound names cannot capture those of the arguments, since an argument goes into
// the body as a term (tok_term), not as text.
#ifndef EDOXA_MACRO_H
#define EDOXA_MACRO_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "reader/reader.h"

struct Macro {
  std::string Name;
  TermP Pattern;           // Name P1 ... Pn
  bool Items = false;      // its body is a block of declarations and clauses
  std::vector<Token> Body; // without the braces and the last end token
  std::string File;
  int Line = 0;
  bool IsOp = false; // A unless C; Name is the operator
  OpDef Op;
  bool OpGiven = false; // its priority is written
};
using MacroP = std::shared_ptr<Macro>;
using MacroTable = std::map<std::string, std::vector<MacroP>>;

// The macros of a module and of those that it accumulates; null if there is no such module
using MacroFinder = std::function<const MacroTable *(const std::string &)>;

// Reads a definition, from its name on; false after an error
bool readMacro(Reader &R, Macro &Out);

// Adds to Out the macros in Toks, and those of the modules it accumulates
void scanMacros(const std::vector<Token> &Toks, const std::string &File, MacroTable &Out, const MacroFinder &Imported);

class Expander {
public:
  Expander(std::string File) : File(std::move(File)) {}
  MacroTable Table;
  std::map<std::string, OpDef> Ops; // the operators among them
  bool Show = false; // --expand

  const Macro *find(const std::string &Name) const;
  // Replaces the uses of macros in T; a use of a macro for declarations at the top stays
  TermP term(const TermP &T);
  // The declarations that the use T stands for
  bool items(const TermP &T, std::vector<Token> &Out);

private:
  std::string File;
  int Uses = 0, Depth = 0;

  using Bindings = std::map<std::string, TermP>;
  bool match(const TermP &P, const TermP &T, Bindings &B);
  // Extra: how many arguments at the end the pattern has not, as in twice_of F x
  const Macro *choose(const TermP &T, Bindings &B, size_t &Extra);
  bool fill(const Macro &M, const Bindings &B, int Line, std::vector<Token> &Out);
  TermP inside(const TermP &T);
};

#endif
