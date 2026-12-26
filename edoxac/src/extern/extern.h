#ifndef EDOXA_EXTERN_GLUE_H
#define EDOXA_EXTERN_GLUE_H

#include <string>
#include <vector>

#include "hlds/hlds.h"

// The C++ code between Edoxa and the C or C++ of the extern blocks, and what
// they ask to link. Text is empty if the program has none.
struct ExternGlue {
  std::string Text;
  std::vector<std::string> IncludeDirs; // the folders of the modules
  std::vector<std::string> Libs, Files;
};

// After type checking. False after an error.
bool externGlue(const Program &P, ExternGlue &Out);

#endif
