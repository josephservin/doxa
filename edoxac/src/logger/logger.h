#ifndef EDOXA_LOGGER_H
#define EDOXA_LOGGER_H

#include <string>

// Number of errors reported so far; compilation stops at phase boundaries
// when it is non-zero.
extern int ErrorCount;
extern bool NoWarnings; // this edoxac compiles checks: the one that called it has given them

void LogErrorAt(const std::string &File, int Line, const std::string &Msg);
void LogWarningAt(const std::string &File, int Line, const std::string &Msg);
void LogNote(const std::string &Msg);

#endif
