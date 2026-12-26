#include "logger/logger.h"

#include <cstdio>

int ErrorCount = 0;
bool NoWarnings = false;

void LogErrorAt(const std::string &File, int Line, const std::string &Msg) {
  ++ErrorCount;
  fprintf(stderr, "%s:%d: error: %s\n", File.c_str(), Line, Msg.c_str());
}

void LogWarningAt(const std::string &File, int Line, const std::string &Msg) {
  if (NoWarnings) {
    return;
  }
  fprintf(stderr, "%s:%d: warning: %s\n", File.c_str(), Line, Msg.c_str());
}

void LogNote(const std::string &Msg) { fprintf(stderr, "edoxac: %s\n", Msg.c_str()); }
