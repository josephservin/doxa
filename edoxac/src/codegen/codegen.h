#ifndef EDOXA_CODEGEN_H
#define EDOXA_CODEGEN_H

#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"

#include <memory>

#include "hlds/hlds.h"

// Per-session LLVM state container (foundation for ORC JIT / parallel module compilation).
struct CodegenSession {
  llvm::LLVMContext Context;
  llvm::IRBuilder<> Builder{Context};
  std::unique_ptr<llvm::Module> Module;
};

// The LLVM context, the IR builder and the module, shared by the whole compiler
extern llvm::LLVMContext TheContext;
extern llvm::IRBuilder<> Builder;
extern std::unique_ptr<llvm::Module> TheModule;

// Generate LLVM IR for the whole program into TheModule; with Debug, also
// source lines, predicates and variables for a debugger
bool generateProgram(Program &P, bool Debug = false);

#endif
