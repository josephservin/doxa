#ifndef EDOXA_LOGGER_H
#define EDOXA_LOGGER_H

#include <string>

// Number of errors reported so far; compilation stops at phase boundaries
// when it is non-zero.
extern int ErrorCount;
// While there is one, errors are neither printed nor counted
struct Silence {
  Silence();
  ~Silence();
};
extern bool NoWarnings; // this edoxac compiles checks: the one that called it has given them

void LogErrorAt(const std::string &File, int Line, const std::string &Msg);
void LogWarningAt(const std::string &File, int Line, const std::string &Msg);
// Errors at this line say that it uses a macro
void LogMacro(const std::string &File, int Line, const std::string &Name, const std::string &MacroFile, int MacroLine);
void LogNote(const std::string &Msg);

#endif
