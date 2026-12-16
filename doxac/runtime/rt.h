// Internal definitions of the K runtime.
#ifndef DOXART_RT_H
#define DOXART_RT_H

#include "doxart.h"

#include <string>
#include <vector>

enum KTag : int32_t { T_REF, T_INT, T_FLOAT, T_STR, T_STRUCT, T_CLOSURE, T_CHAN };

struct Channel;

struct KTerm {
  int32_t tag;
  int32_t arity; // struct: number of arguments; closure: total arity of the procedure
  int32_t ctor;  // struct: constructor index (standard order)
  int32_t ncap;  // closure: number of captured arguments
  union {
    KTerm *ref; // T_REF: self when unbound
    int64_t i;
    double f;
  };
  const char *name; // struct functor, string contents
  KTerm **args;     // struct arguments, closure captured arguments
  KProc cps;
  KDirect direct;
  Channel *chan;
};

static inline KTerm *deref(KTerm *t) {
  while (t->tag == T_REF && t->ref != t) {
    t = t->ref;
  }
  return t;
}

void *k_alloc(size_t n);
[[noreturn]] void k_fatal(const std::string &msg);

// Trail of the running process
std::vector<KTerm *> &currentTrail();

bool isGround(KTerm *t);
KTerm *copyTerm(KTerm *t); // a ground copy (variables dereferenced)
int compareTerms(KTerm *a, KTerm *b);
std::string showTerm(KTerm *t, bool quoteStrings = true);

KTerm *k_list(const std::vector<KTerm *> &elems);
bool listToVector(KTerm *l, std::vector<KTerm *> &out);

// Scheduler
void initScheduler();
KTerm *newChannel();
void spawnClosure(KTerm *closure);
[[noreturn]] void stopProcess();
extern unsigned RtSeed;

#endif
