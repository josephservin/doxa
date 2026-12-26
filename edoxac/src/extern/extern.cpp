// The glue of extern blocks.
//
//   extern c "math.h" link "m" { func hypot  real -> real -> real. }
//
// gives a C++ file that includes math.h and defines the symbol of the
// predicate, twice: the first takes numbers as numbers and is what compiled code
// calls; the second takes terms, for calls through a variable and for -g:
//
//   extern "C" int32_t edoxa_x_m_0_n(double a1, double a2, double *a3) { ... hypot(a1, a2) ... }
//   extern "C" int32_t edoxa_x_m_0(edoxaTerm **a) { ... edoxa_x_m_0_n(...) ... }
//
// edoxac does not read the header: the C++ compiler, which links every program
// anyway, checks the call and the conversions (runtime/edoxa_extern.h). #line
// makes it report errors at the declaration in the .edoxa file.
#include "extern/extern.h"

#include "check/check.h"
#include "logger/logger.h"

#include <algorithm>
#include <cctype>

namespace {

std::string cString(const std::string &S) {
  std::string R = "\"";
  for (char C : S) {
    if (C == '"' || C == '\\') {
      R += '\\';
    }
    R += C;
  }
  return R + "\"";
}

void addNew(std::vector<std::string> &V, const std::string &S) {
  if (std::find(V.begin(), V.end(), S) == V.end()) {
    V.push_back(S);
  }
}

// How the values of a type go to C and back
struct Conversion {
  std::string As;          // the class of edoxa_extern.h that converts them
  std::string CType;       // a kind of an extern block: its C type
  const TypeDef *Kind = nullptr;
  const char *Native = "edoxaTerm *"; // as compiled code passes them
  bool owned() const { return Kind && !Kind->CFree.empty(); }
};

std::string freeClass(const TypeDef &D) { return "edoxa_free_" + D.Module + "_" + D.Name; }

Conversion conversion(const TypeP &T0) {
  TypeP T = expandType(T0);
  Conversion C;
  C.As = "edoxa_extern::AsTerm"; // a list, a variable, ...: the C code gets the term
  if (T->K != Type::Con || !T->Args.empty()) {
    return C;
  }
  if (T->Name == "int" || T->Name == "real" || T->Name == "string") {
    C.As = std::string("edoxa_extern::") + (T->Name == "int" ? "AsInt" : T->Name == "real" ? "AsReal" : "AsString");
    C.Native = T->Name == "int" ? "int64_t " : T->Name == "real" ? "double " : C.Native;
    return C;
  }
  TypeDef *D = typeDefByName(T->Name);
  if (!D || D->CType.empty()) {
    return C;
  }
  C.Kind = D;
  C.CType = D->CType;
  C.As = D->CFree.empty() ? "edoxa_extern::AsKind<" + C.CType + ">"
                          : "edoxa_extern::AsOwned<" + C.CType + ", " + freeClass(*D) + ">";
  return C;
}

bool isWord(char C) { return isalnum((unsigned char)C) || C == '_'; }

// Does Code contain the text W, and not as a part of a longer name?
bool mentions(const std::string &Code, const std::string &W) {
  for (size_t I = Code.find(W); !W.empty() && I != std::string::npos; I = Code.find(W, I + 1)) {
    if ((I == 0 || !isWord(Code[I - 1]) || !isWord(W[0])) &&
        (I + W.size() == Code.size() || !isWord(Code[I + W.size()]) || !isWord(W.back()))) {
      return true;
    }
  }
  return false;
}

// $1, $2, ... become Args[0], Args[1], ..., and ', ...)' the arguments after the
// last of them, as C passes them to a function like printf. Strings and
// characters of C stay as they are.
bool placeholders(const std::string &Code, const std::vector<std::string> &Args, std::string &Out, bool &Any,
                  std::vector<bool> &Used) {
  size_t Last = 0;
  std::vector<size_t> Dots; // places in Out
  for (size_t I = 0; I < Code.size(); ++I) {
    char C = Code[I];
    if (C == '"' || (C == '\'' && (I == 0 || !isWord(Code[I - 1])))) {
      size_t E = I + 1;
      while (E < Code.size() && Code[E] != C) {
        E += Code[E] == '\\' ? 2 : 1;
      }
      Out += Code.substr(I, E - I + 1);
      I = E;
      continue;
    }
    if (C == '.' && Code.compare(I, 3, "...") == 0) {
      size_t B = Code.find_last_not_of(" \t", I ? I - 1 : 0), E = Code.find_first_not_of(" \t", I + 3);
      if (I && B != std::string::npos && Code[B] == ',' && E != std::string::npos && Code[E] == ')') {
        Dots.push_back(Out.size());
      }
      Out += "...";
      I += 2;
      continue;
    }
    if (C != '$' || I + 1 >= Code.size() || !isdigit((unsigned char)Code[I + 1])) {
      Out += C;
      continue;
    }
    size_t K = 0;
    while (I + 1 < Code.size() && isdigit((unsigned char)Code[I + 1])) {
      K = std::min<size_t>(K * 10 + (size_t)(Code[++I] - '0'), 100000);
    }
    if (K < 1 || K > Args.size()) {
      return false;
    }
    Any = Used[K - 1] = true;
    Last = std::max(Last, K);
    Out += Args[K - 1];
  }
  if (Dots.size() == 1 && Last < Args.size()) {
    std::string Rest;
    for (size_t K = Last; K < Args.size(); ++K) {
      Rest += (K > Last ? ", " : "") + ("edoxa_extern::vararg(" + Args[K]) + ")";
      Used[K] = true;
    }
    Out.replace(Dots[0], 3, Rest);
    Any = true;
  }
  return true;
}

// Does the code only pass the string Arg to functions, or ask for its size() and
// data()? Then it needs no std::string, which would copy the bytes. In C++ the
// parameter may be anything, so that only the second counts.
bool viewed(const std::string &Code, const std::string &Arg, bool IsC) {
  IsC &= Code.find("std::") == std::string::npos;
  for (size_t I = Code.find(Arg); I != std::string::npos; I = Code.find(Arg, I + 1)) {
    size_t E = I + Arg.size();
    if (E < Code.size() && isdigit((unsigned char)Code[E])) {
      continue; // $1 in $12
    }
    if (Code.compare(E, 6, ".size(") == 0 || Code.compare(E, 6, ".data(") == 0) {
      continue;
    }
    size_t B = I ? Code.find_last_not_of(" \t", I - 1) : std::string::npos, A = Code.find_first_not_of(" \t", E);
    if (!IsC || B == std::string::npos || A == std::string::npos || (Code[B] != '(' && Code[B] != ',') ||
        (Code[A] != ')' && Code[A] != ',')) {
      return false;
    }
  }
  return true;
}

bool glue(const PredDecl &P, bool IsC, std::string &Out) {
  auto error = [&](const std::string &Msg) {
    LogErrorAt(P.File, P.Line, "extern " + P.Name + ": " + Msg);
    return false;
  };
  size_t N = P.IsFunc ? P.arity() - 1 : P.arity(); // the arguments of the C code
  std::string Types, Read, Outs, Params, Wrapped, Plain, ResultAs;
  std::string Header, Pass, Places, Unify; // the parameters of f_n; how f calls it
  bool Dollar = P.CCode.find('$') != std::string::npos;
  std::vector<std::string> Args; // what stands for them in the code
  bool Numbers = false;
  int Kept = 0;
  for (size_t I = 0; I < P.arity(); ++I) {
    std::string X = "edoxa_x" + std::to_string(I + 1), A = "edoxa_a" + std::to_string(I + 1);
    std::string Term = "edoxa_t[" + std::to_string(I) + "]", Comma = I ? ", " : "";
    auto Parameter = [&](const std::string &Native, bool In) {
      Header += Comma + Native + (In ? "" : "*") + A;
      if (In) {
        Pass += Comma + (Native == "int64_t " ? "edoxa_int_value(" + Term + ")"
                         : Native == "double " ? "edoxa_float_value(" + Term + ")" : Term);
      } else {
        Places += "  " + Native + A + "{};\n";
        Pass += Comma + "&" + A;
        Unify += " && edoxa_unify(" + Term + ", edoxa_extern::term(" + A + "))";
      }
    };
    std::string V = "edoxa_v" + std::to_string(I + 1), W = V;
    TypeP T = expandType(P.ArgTypes[I]);
    if (I < N && (T->K == Type::Pred || T->K == Type::Func)) {
      // a callback: a type without a state, and its closure for the time of the call
      if (!P.Modes[0].Args[I].In) {
        return error("a callback must be an argument in mode in");
      }
      Parameter("edoxaTerm *", true);
      std::string Name = "edoxa_cb_" + P.Foreign + "_" + std::to_string(I + 1), Ps, Res = "edoxa_extern::Goal";
      for (size_t J = 0; J < T->Args.size(); ++J) {
        Conversion C = conversion(T->Args[J]);
        if (T->K == Type::Func && J + 1 == T->Args.size()) {
          Res = C.As;
        } else {
          Ps += ", " + C.As;
        }
      }
      Types += "using " + Name + " = edoxa_extern::Callback<struct " + Name + "_tag, " + Res + Ps + ">;\n";
      Read += "  " + Name + "::Frame " + V + "(" + A + ");\n";
      Args.push_back(Name + "{}");
      continue;
    }
    Conversion C = conversion(T);
    Parameter(C.Native, P.Modes[0].Args[I].In);
    if (I == N) {
      ResultAs = C.As;
      break;
    }
    bool Frees = P.Frees[I];
    if (Frees && !C.owned()) {
      return error("the mode free is for a kind that says how it is freed (kind k = \"type *\" free \"f\".)");
    }
    if (!P.Modes[0].Args[I].In) {
      Read += "  edoxa_extern::Out<" + C.As + "> " + V + ";\n";
      Outs += " && " + V + ".give(*" + A + ", edoxa_c)";
    } else if (C.owned()) {
      Frees |= mentions(P.CCode, C.Kind->CFree);
      Read += "  " + C.CType + " " + V + " = " + C.As + "::from(" + A + ", edoxa_c" + (Frees ? ", true" : "") + ");\n";
      if (!Frees) {
        if (++Kept > 16) {
          return error("too many arguments");
        }
        Read += "  edoxa_c.keep(" + A + ");\n";
      }
    } else if (C.Kind) {
      Read += "  " + C.CType + " " + V + " = " + C.As + "::from(" + A + ", edoxa_c);\n";
    } else if (C.As == "edoxa_extern::AsInt") {
      Read += "  int64_t " + V + " = " + A + ";\n";
      W = "edoxa_extern::Int(" + V + ", edoxa_c.fn)";
      Numbers = true;
    } else if (C.As == "edoxa_extern::AsReal") {
      Read += "  double " + V + " = " + A + ";\n";
      W = "edoxa_extern::Real(" + V + ")";
      Numbers = true;
    } else if (C.As == "edoxa_extern::AsTerm") {
      Read += "  edoxa_extern::Term " + V + "{" + A + "};\n";
    } else if (Dollar ? viewed(P.CCode, "$" + std::to_string(I + 1), IsC) : IsC) {
      Read += "  edoxa_extern::View " + V + "(" + A + ", edoxa_c.fn);\n";
    } else {
      Read += "  edoxa_extern::Str " + V + " = edoxa_extern::str(" + A + ", edoxa_c.fn);\n";
    }
    std::string Sep = Params.empty() ? "" : ", ";
    Params += Sep + "const auto &" + X;
    Wrapped += Sep + W;
    Plain += Sep + V;
    Args.push_back(X);
  }
  std::string Code;
  bool Whole = false;
  std::vector<bool> Used(N);
  if (!placeholders(P.CCode, Args, Code, Whole, Used)) {
    return error("the C code names an argument that does not exist: " + P.CCode);
  }
  if (Whole) {
    for (size_t I = 0; I < N; ++I) {
      if (!Used[I]) {
        return error("the C code does not use $" + std::to_string(I + 1));
      }
    }
  } else if (N) {
    std::string List;
    for (auto &A : Args) {
      List += (List.empty() ? "" : ", ") + A;
    }
    Code += "(" + List + ")";
  } else if (Code.empty() || Code.back() != ')') {
    Code = P.IsFunc ? "edoxa_extern::valueOrCall(" + Code + ")" : Code + "()";
  }
  std::string Line = "#line " + std::to_string(P.Line) + " " + cString(P.File) + "\n";
  // (call returns by value: C++ code may give a reference to its argument.)
  // The numbers go as Int and Real, which fit the parameter or complain. Where
  // C++ cannot choose with them (overloaded functions, $1 + 1) they go plain.
  std::string F = Types + "extern \"C\" int32_t " + P.Foreign + "_n(" + Header + ") {\n" +
                  "  edoxa_extern::Call edoxa_c(" + cString(P.Name) + ");\n" + Read;
  F += "  auto edoxa_call_ = [&](" + Params + ") -> auto {\n    return " + Code + ";\n  };\n";
  auto Finish = [&](const std::string &Call) {
    std::string S = "    return edoxa_extern::guard(edoxa_c.fn, [&] {\n";
    if (P.IsFunc) {
      S += "      return " + ResultAs + "::to(" + Call + ", edoxa_c, *edoxa_a" + std::to_string(N + 1) + ");\n";
    } else {
      S += "      return edoxa_extern::succeeds([&]() -> decltype(auto) { return " + Call + "; })" + Outs + ";\n";
    }
    return S + "    });\n";
  };
  // An expression with a lambda cannot be tried out in this way (decltype)
  bool Lambda = Code.find("](") != std::string::npos;
  if (Numbers && !Lambda) {
    F += "  auto edoxa_fits_ = [&](" + Params + ") -> decltype((void)(" + Code + ")) {};\n";
    // the parameters auto & make the choice depend on a template
    F += "  return [&](auto &edoxa_call_, auto &edoxa_fits_) -> int32_t {\n"
         "    if constexpr (requires { edoxa_fits_(" + Wrapped + "); }) {\n  " + Finish("edoxa_call_(" + Wrapped + ")") +
         "    } else {\n  " + Finish("edoxa_call_(" + Plain + ")") + "    }\n  }(edoxa_call_, edoxa_fits_);\n";
  } else {
    F += Finish("edoxa_call_(" + (Lambda ? Wrapped : Plain) + ")");
  }
  F += "}\nextern \"C\" int32_t " + P.Foreign + "(edoxaTerm **edoxa_t) {\n  (void)edoxa_t;\n" + Places + "  return " +
       P.Foreign + "_n(" + Pass + ")" + Unify + ";\n}\n";
  // every line is reported as the declaration
  for (size_t I = 0, E; I < F.size(); I = E + 1) {
    E = F.find('\n', I);
    Out += Line + F.substr(I, E - I + 1);
  }
  return true;
}

// The function that frees the pointers of a kind
bool freeGlue(const TypeDef &D, std::string &Out) {
  std::string Code;
  bool Whole = false;
  std::vector<bool> Used(1);
  if (!placeholders(D.CFree, {"edoxa_p"}, Code, Whole, Used)) {
    LogErrorAt(D.File, D.Line, "kind " + D.Name + ": the code that frees it has one argument, $1");
    return false;
  }
  if (!Whole) {
    Code += "(edoxa_p)";
  }
  std::string Line = "#line " + std::to_string(D.Line) + " " + cString(D.File) + "\n";
  Out += Line + "struct " + freeClass(D) + " {\n" + Line + "  static constexpr const char *kind = " + cString(D.Name) +
         ";\n" + Line + "  static void free(" + D.CType + " edoxa_p) { (void)(" + Code + "); }\n" + Line + "};\n";
  return true;
}

} // namespace

bool externGlue(const Program &P, ExternGlue &Out) {
  std::string Includes, CIncludes, Frees, Body;
  bool Ok = true;
  for (auto &M : P.Modules) {
    if (M->Externs.empty()) {
      continue;
    }
    size_t S = M->File.rfind('/');
    std::string Dir = S == std::string::npos ? "." : M->File.substr(0, S);
    addNew(Out.IncludeDirs, Dir);
    for (auto &B : M->Externs) {
      for (auto &H : B.Headers) {
        std::string I = "#line " + std::to_string(B.Line) + " " + cString(M->File) + "\n#include \"" + H + "\"\n";
        (B.C ? CIncludes : Includes) += I;
      }
      for (auto &L : B.Libs) {
        // a name for -l, or a file beside the module
        bool IsFile = L.find('/') != std::string::npos;
        addNew(IsFile ? Out.Files : Out.Libs, IsFile && L[0] != '/' ? Dir + "/" + L : L);
      }
      for (auto &F : B.Sources) {
        addNew(Out.Files, F[0] == '/' ? F : Dir + "/" + F);
      }
    }
    for (auto &D : M->Types) {
      if (!D->CFree.empty()) {
        Ok &= freeGlue(*D, Frees);
      }
    }
    for (auto &Pd : M->Preds) {
      if (Pd->Extern >= 0) {
        Ok &= glue(*Pd, M->Externs[Pd->Extern].C, Body);
      }
    }
  }
  if (Body.empty() && Includes.empty() && CIncludes.empty()) {
    return Ok;
  }
  Out.Text = "// Written by edoxac for the extern blocks of the program\n#include <edoxa_extern.h>\n";
  if (!CIncludes.empty()) {
    // The headers of the standard library come first: in C++ they contain
    // templates, which cannot stand inside extern "C"
    for (const char *H : {"cassert", "cctype", "cerrno", "cfenv", "cfloat", "cinttypes", "climits", "clocale", "cmath",
                          "csetjmp", "csignal", "cstdarg", "cstddef", "cstdint", "cstdio", "cstdlib", "cstring",
                          "ctime", "cwchar", "cwctype"}) {
      Out.Text += std::string("#include <") + H + ">\n";
    }
  }
  Out.Text += Includes;
  if (!CIncludes.empty()) {
    Out.Text += "extern \"C\" {\n" + CIncludes + "}\n";
  }
  // Numbers that go plain must not lose anything on the way
  Out.Text += "#line 1 \"edoxa extern glue\"\n#pragma GCC diagnostic error \"-Wfloat-conversion\"\n"
              "#pragma GCC diagnostic error \"-Wformat\"\n"
              "#ifdef __clang__\n#pragma GCC diagnostic error \"-Wshorten-64-to-32\"\n#endif\n\n" + Frees + Body;
  return Ok;
}
