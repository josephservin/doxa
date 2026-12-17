// Internal definitions of the Doxa runtime.
#ifndef DOXART_RT_H
#define DOXART_RT_H

#include "doxart.h"

#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

enum KTag : int32_t {
  T_REF,     // a logic variable: ref is itself when unbound
  T_INT,
  T_FLOAT,
  T_STR,
  T_STRUCT,  // a constructor applied to arguments; a constant of pi has ctor -1
  T_CLOSURE, // compiled code with captured arguments
  T_CHAN,
  T_LAM,     // an abstraction found by unification: args = parameters, body
  T_APP,     // F(X1, ..., Xn), F unbound: args = F, X1, ..., Xn; ref is its
             // value once F is bound, itself before that
  T_HANDLE   // an object of the runtime (name points to it): ctor = its kind
};
enum HandleKind : int32_t { HD_PROCESS, HD_SOCKET, HD_LISTENER };

struct Channel;

// Cells are allocated only as long as their tag needs (see term.cpp).
struct KTerm {
  int32_t tag;
  int32_t arity; // struct: number of arguments; closure: total arity of the
                 // procedure; lam: parameters; app: length of args
  union {
    struct {
      int32_t ctor; // struct: constructor index (standard order)
      int32_t ncap; // closure: number of captured arguments
    };
    uint64_t serial; // T_REF: age, for the standard order and for printing
  };
  union {
    KTerm *ref;
    int64_t i; // T_INT; a channel's number; the stamp of a pi constant
    double f;
    int64_t kind; // closure: see k_closure
  };
  union {
    const char *name; // struct functor, string contents
    int64_t stamp;    // T_REF: the constants of pi it may contain are those
                      // with a stamp <= this
    Channel *chan;
  };
  KTerm **args; // the arguments, stored behind the cell itself
  KProc cps;
  KDirect direct;
};
static_assert(offsetof(KTerm, ctor) == 8 && offsetof(KTerm, ref) == 16 && offsetof(KTerm, name) == 24 &&
                  offsetof(KTerm, args) == 32 && offsetof(KTerm, cps) == 40 && T_HANDLE == 9,
              "debug/doxa_lldb.py reads terms with this layout");

KTerm *normApp(KTerm *t);

static inline KTerm *deref(KTerm *t) {
  for (;;) {
    while ((t->tag == T_REF || t->tag == T_APP) && t->ref != t) {
      t = t->ref;
    }
    if (t->tag != T_APP) {
      return t;
    }
    // F(X): evaluate it if F has been bound in the meantime
    KTerm *n = normApp(t);
    if (n == t) {
      return t;
    }
    t = n;
  }
}

// A constant introduced by pi (or by comparing two abstractions)
static inline bool isConst(const KTerm *t) { return t->tag == T_STRUCT && t->ctor == -1 && t->arity == 0; }
static inline bool isFunVal(const KTerm *t) { return t->tag == T_LAM || (t->tag == T_CLOSURE && t->kind); }

// An error of the running process: the process ends with it. In the main
// process, or before processes run, the program does.
[[noreturn]] void k_fatal(const std::string &msg);
[[noreturn]] void dieWith(const std::string &msg); // ends the program

// ---------------------------------------------------------------------------
// The heap (heap.cpp)

enum HeapKind { H_CELL, H_PTRS, H_DATA }; // terms; words that may be pointers; no pointers

const int SizeClasses = 48;

// What a running process needs to allocate without synchronisation
struct AllocCache {
  char *block = nullptr;
  uint64_t *marks = nullptr;
  uint64_t bits = 0; // free slots of the current word
  uint32_t word = 0, words = 0, size = 0;
};

struct AtomSlot {
  const char *name = nullptr;
  int32_t tag = 0;
  KTerm *atom = nullptr;
};

struct Worker {
  AllocCache cache[3][SizeClasses];
  int64_t budget = INT64_MAX; // allocations left before the process must yield
  uint64_t serial = 0;
  AtomSlot atoms[1024];
};

void *heapAlloc(HeapKind kind, size_t n);
static inline void *k_alloc(size_t n) { return heapAlloc(H_PTRS, n); }

struct Marker;
void heapMarkRoot(Marker &M, const void *p);                   // p may point anywhere
void heapMarkRange(Marker &M, const void *lo, const void *hi); // every word of [lo, hi)
void heapMark(const std::function<void(Marker &, size_t)> &markRoots);
bool heapIsLive(const void *p);                   // after marking
void heapInit(int workers);

struct HeapStats {
  uint64_t collections = 0, live = 0, peak = 0;
};
extern HeapStats Stats;
extern bool GcStress;
extern size_t HeapLimitMb; // 0: the default address range
void heapBeginMark(size_t roots, bool shared);
void heapSweep(size_t scanned);

// A vector of terms whose elements the collector sees: its storage is in the
// heap. The vector itself must live on the C stack.
template <class T> struct HeapAllocator {
  using value_type = T;
  HeapAllocator() = default;
  template <class U> HeapAllocator(const HeapAllocator<U> &) {}
  T *allocate(size_t n) { return (T *)k_alloc(n * sizeof(T)); }
  void deallocate(T *, size_t) {}
  template <class U> bool operator==(const HeapAllocator<U> &) const { return true; }
  template <class U> bool operator!=(const HeapAllocator<U> &) const { return false; }
};
using KVec = std::vector<KTerm *, HeapAllocator<KTerm *>>;

// ---------------------------------------------------------------------------
// Terms (term.cpp)

// The trail. Positions only grow, so the collector can drop the entries of
// dead variables without invalidating the marks kept in compiled code.
struct TrailEntry {
  int64_t pos;
  KTerm *var;
};
struct Trail {
  std::vector<TrailEntry> entries;
  int64_t top = 0;
  void push(KTerm *v) { entries.push_back({top++, v}); }
};
Trail &currentTrail();

void bindRaw(KTerm *v, KTerm *t); // bind and trail, without a scope check
bool isGround(KTerm *t);
// Copies t with new variables; copies made with one map share them
using VarMap = std::vector<KTerm *, HeapAllocator<KTerm *>>; // old, new, old, new, ...
KTerm *copyTerm(KTerm *t);
KTerm *copyTermWith(KTerm *t, VarMap &vars);
int compareTerms(KTerm *a, KTerm *b);
std::string showTerm(KTerm *t, bool quoteStrings = true);

KTerm *k_list(const KVec &elems);
KTerm *stringTerm(const std::string &s);
bool listToVector(KTerm *l, KVec &out);

// ---------------------------------------------------------------------------
// Scheduler (sched.cpp)

// A lock for short critical sections that do not allocate
class SpinLock {
  std::atomic<bool> held{false};

public:
  void lock();
  void unlock() { held.store(false, std::memory_order_release); }
};

Worker *currentWorker();
uint64_t nextBarrier();
void budgetExhausted();                  // the allocation budget ran out
void gcSafepoint(bool want);             // collect, or wait for a collection; a
                                         // cancelled process ends here
extern std::atomic<bool> GcWanted;
struct NoPreempt {                       // no preemption in this scope
  NoPreempt();
  ~NoPreempt();
};
// Run f, which must not touch the heap, while a collection may go on. It
// occupies a worker, so it is for calls that do not wait long.
void blockingCall(const std::function<void()> &f);
// Suspend the process until fd is ready; others run meanwhile. Returns false
// if the process has been cancelled; it must then go to a safepoint. closed:
// do not wait if it is set; whoever sets it closes fd with closeFd.
bool waitFd(int fd, bool write, std::atomic<bool> *closed);
void closeFd(int fd);
void gcRoot(void *p); // a heap object that is never collected

KTerm *newHandle(HandleKind kind, int64_t id, void *object);
KTerm *newChannel(int64_t capacity);
void closeChannel(KTerm *chan);
void takeLetter(KTerm *chan);             // drop the first buffered message
void spawnClosure(KTerm *closure);
KTerm *startProcess(KTerm *closure);          // as spawn; its handle
void watchProcess(KTerm *process, KTerm *chan); // send its outcome on chan
void cancelProcess(KTerm *process);
bool cancelPending();                    // is some running process cancelled?
[[noreturn]] void stopProcess();
[[noreturn]] void exitProgram(int code);
extern unsigned RtSeed;
extern std::vector<std::string> ProgramArgs;

// Maps and arrays (data.cpp): terms that print as their contents
bool isMap(KTerm *t);
void mapItems(KTerm *m, KVec &out); // key, value, key, value, ...
bool isArray(KTerm *t);
void arrayItems(KTerm *a, KVec &out);

// Terms as text (codec.cpp)
std::string encodeTerm(KTerm *t);
KTerm *decodeTerm(const std::string &text, const char *schema, std::string &error);

std::string &ioError();                  // of the running process
int32_t ioFail(const std::string &what); // set it; returns 0

// The tracer (tools.cpp): the open calls of a process, innermost first. A box
// is in the heap or on the C stack.
struct TraceBox {
  TraceBox *parent;
  KTraceInfo *info;
  KTerm **args;
  int64_t mark; // of the trail, when the call began
  uint64_t number;
  int64_t depth;
};
struct TraceState {
  TraceBox *top = nullptr;
  bool mute = false; // a term is being printed, which may evaluate functions
};
TraceState &traceState();     // of the running process (sched.cpp)
std::string processLabel();   // "" for main
extern bool Tracing;
bool traceOption(const std::string &option); // is it one of the tracer's?
void traceStart();
void traceClose(TraceBox *base, bool ok); // calls that end together
std::string showCall(const KTraceInfo *info, KTerm **args);

// Profiling (tools.cpp)
extern bool Profiling;
void profileStart();
void profileReport();

#endif
