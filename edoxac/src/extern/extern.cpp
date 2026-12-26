// The glue of extern blocks.
//
//   extern c "math.h" link "m" { func hypot  real -> real -> real. }
//
// gives a C++ file that includes math.h and defines the symbol of the
// predicate, with the C interface of all foreign predicates:
//
//   extern "C" int32_t edoxa_x_m_0(edoxaTerm **a) { ... hypot(a1, a2) ... }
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

// The class that converts a result of type T, and the way to read an argument
bool conversion(const TypeP &T0, std::string &As, std::string &CType) {
  TypeP T = expandType(T0);
  if (T->K != Type::Con || !T->Args.empty()) {
    return false;
  }
  if (T->Name == "int" || T->Name == "real" || T->Name == "string") {
    As = T->Name == "int" ? "edoxa_extern::AsInt" : T->Name == "real" ? "edoxa_extern::AsReal" : "edoxa_extern::AsString";
    CType.clear();
    return true;
  }
  TypeDef *D = typeDefByName(T->Name);
  if (!D || D->CType.empty()) {
    return false;
  }
  CType = D->CType;
  As = "edoxa_extern::AsHandle<" + CType + ">";
  return true;
}

// $1, $2, ... become edoxa_x1, edoxa_x2, ...
bool placeholders(const std::string &Code, size_t N, std::string &Out, bool &Any, std::vector<bool> &Used) {
  for (size_t I = 0; I < Code.size(); ++I) {
    if (Code[I] != '$' || I + 1 >= Code.size() || !isdigit((unsigned char)Code[I + 1])) {
      Out += Code[I];
      continue;
    }
    size_t K = 0;
    while (I + 1 < Code.size() && isdigit((unsigned char)Code[I + 1])) {
      K = std::min<size_t>(K * 10 + (Code[++I] - '0'), 100000);
    }
    if (K < 1 || K > N) {
      return false;
    }
    Any = Used[K - 1] = true;
    Out += "edoxa_x" + std::to_string(K);
  }
  return true;
}

bool glue(const PredDecl &P, std::string &Out) {
  auto error = [&](const std::string &Msg) {
    LogErrorAt(P.File, P.Line, "extern " + P.Name + ": " + Msg);
    return false;
  };
  size_t N = P.IsFunc ? P.arity() - 1 : P.arity(); // the arguments of the C code
  std::string Read, Outs, Params, Wrapped, Plain, List, ResultAs;
  bool Numbers = false;
  for (size_t I = 0; I < P.arity(); ++I) {
    std::string As, CType, X = "edoxa_x" + std::to_string(I + 1), A = "edoxa_a[" + std::to_string(I) + "]";
    if (!conversion(P.ArgTypes[I], As, CType)) {
      return error("an argument of type " + P.ArgTypes[I]->str() +
                   " has no C type; use int, real, string or a kind with one (kind k = \"type *\".)");
    }
    if (I == N) {
      ResultAs = As;
      break;
    }
    std::string V = "edoxa_v" + std::to_string(I + 1), W = V;
    if (!P.Modes[0].Args[I].In) {
      Read += "  edoxa_extern::Out<" + As + "> " + V + ";\n";
      Outs += " && " + V + ".unify(" + A + ", edoxa_fn)";
    } else if (!CType.empty()) {
      Read += "  " + CType + " " + V + " = edoxa_extern::handle<" + CType + ">(" + A + ");\n";
    } else if (As == "edoxa_extern::AsInt") {
      Read += "  int64_t " + V + " = edoxa_int_value(" + A + ");\n";
      W = "edoxa_extern::Int(" + V + ", edoxa_fn)";
      Numbers = true;
    } else if (As == "edoxa_extern::AsReal") {
      Read += "  double " + V + " = edoxa_float_value(" + A + ");\n";
      W = "edoxa_extern::Real(" + V + ")";
      Numbers = true;
    } else {
      Read += "  edoxa_extern::Str " + V + " = edoxa_extern::str(" + A + ", edoxa_fn);\n";
    }
    std::string Sep = I ? ", " : "";
    Params += Sep + "const auto &" + X;
    Wrapped += Sep + W;
    Plain += Sep + V;
    List += Sep + X;
  }
  std::string Code;
  bool Whole = false;
  std::vector<bool> Used(N);
  if (!placeholders(P.CCode, N, Code, Whole, Used)) {
    return error("the C code names an argument that does not exist: " + P.CCode);
  }
  if (Whole) {
    for (size_t I = 0; I < N; ++I) {
      if (!Used[I]) {
        return error("the C code does not use $" + std::to_string(I + 1));
      }
    }
  } else if (N) {
    Code += "(" + List + ")";
  } else if (Code.empty() || Code.back() != ')') {
    Code = P.IsFunc ? "edoxa_extern::valueOrCall(" + Code + ")" : Code + "()";
  }
  std::string Line = "#line " + std::to_string(P.Line) + " " + cString(P.File) + "\n";
  // (call returns by value: C++ code may give a reference to its argument.)
  // The numbers go as Int and Real, which fit the parameter or complain. Where
  // C++ cannot choose with them (overloaded functions, $1 + 1) they go plain.
  std::string F = "extern \"C\" int32_t " + P.Foreign + "(edoxaTerm **edoxa_a) {\n" +
         "  (void)edoxa_a;\n  const char *edoxa_fn = " + cString(P.Name) + ";\n  (void)edoxa_fn;\n" + Read;
  F += "  auto edoxa_call_ = [&](" + Params + ") -> auto {\n    return " + Code + ";\n  };\n";
  std::string Call = "edoxa_call_(" + Plain + ")";
  auto Finish = [&](const std::string &Call) {
    std::string S = "    return edoxa_extern::guard(edoxa_fn, [&] {\n";
    if (P.IsFunc) {
      S += "      edoxaTerm *t = nullptr;\n      return " + ResultAs + "::to(" + Call + ", edoxa_fn, t) && edoxa_unify(edoxa_a[" +
           std::to_string(N) + "], t);\n";
    } else {
      S += "      return edoxa_extern::succeeds([&]() -> decltype(auto) { return " + Call + "; })" + Outs + ";\n";
    }
    return S + "    });\n";
  };
  if (Numbers) {
    F += "  auto edoxa_fits_ = [&](" + Params + ") -> decltype((void)(" + Code + ")) {};\n";
    // the parameters auto & make the choice depend on a template
    F += "  return [&](auto &edoxa_call_, auto &edoxa_fits_) -> int32_t {\n"
           "    if constexpr (requires { edoxa_fits_(" + Wrapped + "); }) {\n  " + Finish("edoxa_call_(" + Wrapped + ")") +
           "    } else {\n  " + Finish(Call) + "    }\n  }(edoxa_call_, edoxa_fits_);\n";
  } else {
    F += Finish(Call);
  }
  F += "}\n";
  // every line is reported as the declaration
  for (size_t I = 0, E; I < F.size(); I = E + 1) {
    E = F.find('\n', I);
    Out += Line + F.substr(I, E - I + 1);
  }
  return true;
}

} // namespace

bool externGlue(const Program &P, ExternGlue &Out) {
  std::string Includes, CIncludes, Body;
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
    for (auto &Pd : M->Preds) {
      if (Pd->Extern >= 0) {
        Ok &= glue(*Pd, Body);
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
              "#ifdef __clang__\n#pragma GCC diagnostic error \"-Wshorten-64-to-32\"\n#endif\n\n" + Body;
  return Ok;
}
