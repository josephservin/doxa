// The operator table of Edoxa. Priorities follow the Prolog convention (a lower
// number binds tighter); application by juxtaposition binds tightest of all.
// The logical operators are those of lambdaProlog (Miller & Nadathur,
// "Programming with Higher-Order Logic", ch. 2); the process operators come
// from the pi-calculus; the agent-block keywords are Edoxa's own.
#include "reader/reader.h"

#include <map>

static const std::map<std::string, OpDef> Infix = {
    // clauses and goals
    {":-", {1200, xfx}},
    {"-->", {1200, xfx}}, // DCG rule
    {"|", {1150, xfy}},   // parallel composition  P | Q
    {";", {1100, xfy}},   // disjunction
    {"->", {1050, xfy}},  // if-then-else ( C -> T ; E )
    {",", {1000, xfy}},   // conjunction
    {"&", {1000, xfy}},   // conjunction (lambdaProlog)
    {"=>", {960, xfy}},   // implication: D => G assumes D while proving G
    {"else", {1170, xfy}},
    {"then", {1150, xfx}},
    // relations
    {"=", {700, xfx}},  {"\\=", {700, xfx}}, {"==", {700, xfx}}, {"<", {700, xfx}},
    {">", {700, xfy}},  {"=<", {700, xfx}},  {">=", {700, xfx}}, {"is", {700, xfx}},
    {"!", {700, xfx}},  // send:    C ! V
    {"?", {700, xfx}},  // receive: C ? X
    // terms
    {"::", {600, xfy}},  // list construction
    {"+", {500, yfx}},   {"-", {500, yfx}},   {"^", {500, yfx}},
    {"*", {400, yfx}},   {"/", {400, yfx}},   {"div", {400, yfx}}, {"mod", {400, yfx}},
    {"::=", {1195, xfx}}, // kind tree A ::= leaf | node (tree A) A (tree A)
    {":", {1175, xfx}},   // foreign f : type, agent a : type, kind t : type ::= ...
};

// Operators only inside agent and system blocks (and their headers), so that
// the names stay free elsewhere
static const std::map<std::string, OpDef> AgentInfix = {
    {"uses", {1190, xfx}}, {"receives", {1180, xfx}},
    {"post", {1170, xfx}}, {"steps", {1170, xfx}},   {"under", {1165, xfx}},
    {"costing", {1163, xfx}}, {"worth", {1163, xfx}}, // norm ... costing 5;  desire d when f worth 18
    {"upon", {1162, xfx}}, {"pre", {1160, xfx}},  {"when", {1160, xfx}},
    {"obliges", {1110, xfx}}, {"permits", {1110, xfx}}, {"forbids", {1110, xfx}},
    {"after", {1105, xfx}}, {"within", {1100, xfx}}, // norm n obliges who does a within 2 after c
    {"promotes", {700, xfx}}, {"demotes", {700, xfx}}, {"does", {700, xfx}}, {"by", {650, xfx}},
};

bool agentInfixOp(const std::string &Name, OpDef &Out) {
  auto It = AgentInfix.find(Name);
  if (It == AgentInfix.end()) {
    return false;
  }
  Out = It->second;
  return true;
}

// The item keywords of agent and system blocks
bool agentPrefixOp(const std::string &N, OpDef &D) {
  if (N == "believe" || N == "unknown" || N == "prefer" || N == "basic" || N == "precedence" ||
      N == "obeys") {
    D = {1150, fy};
    return true;
  }
  if (N == "action" || N == "desire" || N == "derived" || N == "intend" || N == "method" || N == "moment" ||
      N == "norm") {
    D = {1155, fx};
    return true;
  }
  return false;
}

// Operators only inside model blocks (intuitionistic hybrid logic)
static const std::map<std::string, OpDef> ModelInfix = {
    {"knows", {1170, xfx}}, {"in", {1170, xfx}},  {"extends", {1140, xfx}},
    {"implies", {1120, xfy}}, {"at", {1105, xfx}}, {"or", {1100, xfy}}, {"and", {1000, xfy}},
    {"sees", {700, xfx}},
};

bool modelInfixOp(const std::string &Name, OpDef &Out) {
  auto It = ModelInfix.find(Name);
  if (It == ModelInfix.end()) {
    return false;
  }
  Out = It->second;
  return true;
}

bool modelPrefixOp(const std::string &N, OpDef &D) {
  if (N == "state" || N == "same" || N == "holds" || N == "nominal" || N == "formula") {
    D = {1155, fx};
    return true;
  }
  if (N == "box" || N == "dia" || N == "single") {
    D = {200, fy};
    return true;
  }
  return false;
}

static const std::map<std::string, OpDef> Prefix = {
    {"if", {1160, fx}},
    {"not", {900, fy}},
    {"~", {200, fy}},
    {"-", {200, fy}},
};

bool infixOp(const std::string &Name, OpDef &Out) {
  auto It = Infix.find(Name);
  if (It == Infix.end()) {
    return false;
  }
  Out = It->second;
  return true;
}

bool prefixOp(const std::string &Name, OpDef &Out) {
  auto It = Prefix.find(Name);
  if (It == Prefix.end()) {
    return false;
  }
  Out = It->second;
  return true;
}
