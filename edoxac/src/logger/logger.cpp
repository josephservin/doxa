#include "logger/logger.h"

#include <cstdio>
#include <map>
#include <set>

int ErrorCount = 0;
bool NoWarnings = false;
static int Silent = 0;
Silence::Silence() { ++Silent; }
Silence::~Silence() { --Silent; }

static std::map<std::pair<std::string, int>, std::set<std::string>> MacroUses;

void LogMacro(const std::string &File, int Line, const std::string &Name, const std::string &MacroFile, int MacroLine) {
  size_t S = MacroFile.rfind('/');
  MacroUses[{File, Line}].insert(Name + ", " + (S == std::string::npos ? MacroFile : MacroFile.substr(S + 1)) + ":" +
                                 std::to_string(MacroLine));
}

static std::string macrosAt(const std::string &File, int Line) {
  auto It = MacroUses.find({File, Line});
  if (It == MacroUses.end()) {
    return "";
  }
  std::string S;
  int N = 0;
  for (auto &M : It->second) {
    if (++N > 3) {
      S += ", ...";
      break;
    }
    S += (S.empty() ? "" : "; ") + M;
  }
  return " (this line uses a macro: " + S + ")";
}

void LogErrorAt(const std::string &File, int Line, const std::string &Msg) {
  if (Silent) {
    return;
  }
  ++ErrorCount;
  fprintf(stderr, "%s:%d: error: %s%s\n", File.c_str(), Line, Msg.c_str(), macrosAt(File, Line).c_str());
}

void LogWarningAt(const std::string &File, int Line, const std::string &Msg) {
  if (NoWarnings) {
    return;
  }
  fprintf(stderr, "%s:%d: warning: %s\n", File.c_str(), Line, Msg.c_str());
}

void LogNote(const std::string &Msg) { fprintf(stderr, "edoxac: %s\n", Msg.c_str()); }
