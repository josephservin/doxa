#include "context.h"

#include <cstring>
#include <mutex>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>

#if defined(__APPLE__)
#define SYM "_edoxa_switch"
#define TYPE ""
#else
#define SYM "edoxa_switch"
#define TYPE ".type edoxa_switch, %function\n"
#endif

#if defined(__aarch64__)
// x19-x30 and d8-d15
__asm__(".text\n.p2align 4\n.globl " SYM "\n" TYPE SYM ":\n"
        "  sub sp, sp, #160\n"
        "  stp x29, x30, [sp, #0]\n"
        "  stp x19, x20, [sp, #16]\n"
        "  stp x21, x22, [sp, #32]\n"
        "  stp x23, x24, [sp, #48]\n"
        "  stp x25, x26, [sp, #64]\n"
        "  stp x27, x28, [sp, #80]\n"
        "  stp d8, d9, [sp, #96]\n"
        "  stp d10, d11, [sp, #112]\n"
        "  stp d12, d13, [sp, #128]\n"
        "  stp d14, d15, [sp, #144]\n"
        "  mov x9, sp\n"
        "  str x9, [x0]\n"
        "  mov sp, x1\n"
        "  ldp x29, x30, [sp, #0]\n"
        "  ldp x19, x20, [sp, #16]\n"
        "  ldp x21, x22, [sp, #32]\n"
        "  ldp x23, x24, [sp, #48]\n"
        "  ldp x25, x26, [sp, #64]\n"
        "  ldp x27, x28, [sp, #80]\n"
        "  ldp d8, d9, [sp, #96]\n"
        "  ldp d10, d11, [sp, #112]\n"
        "  ldp d12, d13, [sp, #128]\n"
        "  ldp d14, d15, [sp, #144]\n"
        "  add sp, sp, #160\n"
        "  ret\n");

void *newContext(char *lo, char *hi, void (*entry)()) {
  (void)lo;
  void **sp = (void **)(((uintptr_t)hi & ~(uintptr_t)15) - 160);
  memset(sp, 0, 160);
  sp[1] = (void *)entry; // x30; x29 = 0 ends the chain of frames
  return sp;
}

#elif defined(__x86_64__)
// rbx, rbp, r12-r15, and the floating-point control words
__asm__(".text\n.p2align 4\n.globl " SYM "\n" TYPE SYM ":\n"
        "  pushq %rbp\n  pushq %rbx\n  pushq %r12\n  pushq %r13\n  pushq %r14\n  pushq %r15\n"
        "  subq $8, %rsp\n  stmxcsr (%rsp)\n  fnstcw 4(%rsp)\n"
        "  movq %rsp, (%rdi)\n"
        "  movq %rsi, %rsp\n"
        "  ldmxcsr (%rsp)\n  fldcw 4(%rsp)\n  addq $8, %rsp\n"
        "  popq %r15\n  popq %r14\n  popq %r13\n  popq %r12\n  popq %rbx\n  popq %rbp\n"
        "  retq\n");

void *newContext(char *lo, char *hi, void (*entry)()) {
  (void)lo;
  // 8 words are popped. After the return into entry, rsp must be 8 below a
  // multiple of 16, as after a call
  void **sp = (void **)(((uintptr_t)hi & ~(uintptr_t)15) - 72);
  memset(sp, 0, 72);
  __asm__ volatile("stmxcsr (%0)\n fnstcw 4(%0)" : : "r"(sp) : "memory");
  sp[7] = (void *)entry;
  return sp;
}
#else
#error "the Edoxa runtime supports arm64 and x86-64"
#endif

#if !defined(__APPLE__)
__asm__(".section .note.GNU-stack,\"\",%progbits\n.text\n");
#endif

#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif

size_t guardSize() {
  static const size_t P = (size_t)sysconf(_SC_PAGESIZE);
  return P;
}

// Finished processes leave their stacks for new ones
static std::mutex PoolMu;
static std::vector<Stack> Pool;
static const size_t PoolMax = 256;

Stack allocStack(size_t size) {
  {
    std::lock_guard<std::mutex> L(PoolMu);
    if (!Pool.empty() && (size_t)(Pool.back().hi - Pool.back().lo) == size) {
      Stack s = Pool.back();
      Pool.pop_back();
      return s;
    }
  }
  void *p = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
  if (p == MAP_FAILED) {
    return {};
  }
  mprotect(p, guardSize(), PROT_NONE);
  return {(char *)p, (char *)p + size};
}

void freeStack(Stack s) {
  {
    std::lock_guard<std::mutex> L(PoolMu);
    if (Pool.size() < PoolMax && (Pool.empty() || Pool.back().hi - Pool.back().lo == s.hi - s.lo)) {
      // keep the pages near the top, which the next process needs anyway
      size_t keep = (size_t)256 << 10;
      if ((size_t)(s.hi - s.lo) > keep + guardSize()) {
        madvise(s.lo + guardSize(), (size_t)(s.hi - s.lo) - keep - guardSize(), MADV_DONTNEED);
      }
      Pool.push_back(s);
      return;
    }
  }
  munmap(s.lo, (size_t)(s.hi - s.lo));
}
