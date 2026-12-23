// Internal definitions of the Doxa runtime.
#ifndef DOXART_RT_H
#define DOXART_RT_H

#include "doxart.h"

#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

enum doxaTag : int32_t {
  T_REF,     // a logic variable: ref is itself when unbound
  T_INT,
  T_FLOAT,
  T_STR,
  T_STRUCT,  // a constructor applied to arguments; a constant of pi has cid -1
  T_CLOSURE, // compiled code with captured arguments
  T_CHAN,
  T_LAM,     // an abstraction found by unification: args = parameters, body
  T_APP,     // F(X1, ..., Xn), F unbound: args = F, X1, ..., Xn; ref is its
             // value once F is bound, itself before that. Arity 0 or -1: the
             // term body with the substitution env (term.cpp, "Abstractions
             // as data")
  T_HANDLE   // an object of the runtime (cname points to it): cid = its kind
};
enum HandleKind : int32_t { HD_PROCESS, HD_SOCKET, HD_LISTENER };

struct Channel;
struct Env;

// Constructors: each pair of a name and an index (its place in its type, for
// the standard order) has a number, the same in the compiled program and the
// runtime. The compiler numbers those of the program from 0, and the program
// gives their names and indexes at its start (doxa_ctors); the runtime numbers
// the others when it first meets them (ctorId). Two structures are equal only
// if their numbers are.
constexpr int32_t DoxaMaxCtors = 1 << 20;
extern const char *doxaCtorName[DoxaMaxCtors];
extern int32_t doxaCtorIndex[DoxaMaxCtors];
int32_t ctorId(const char *name, int32_t index); // its number, made if new
doxaTerm *atomOf(int32_t cid);                          // the shared cell
doxaTerm *structOf(int32_t cid, int32_t arity, doxaTerm **args);
// The number of a constructor that the runtime makes, found once
#define DOXA_CTOR(name, index) ([] { static const int32_t Id = ctorId(name, index); return Id; }())

// Cells are allocated only as long as their tag needs (see term.cpp). A
// structure with arguments is a header of 16 bytes (tag, arity, the number of
// its constructor, its level: see levelOf in term.cpp) and then its arguments:
// a list cell is 32 bytes. A structure without arguments (an atom, a constant
// of pi) has the whole cell, with its stamp in i and its name in cname.
struct doxaTerm {
  int32_t tag;
  int32_t arity; // struct: number of arguments; closure: total arity of the
                 // procedure; lam: parameters; app: length of args; ref: 1
                 // if a delayed equation waits for it
  union {
    struct {
      int32_t cid; // struct: the number of its constructor, -1 for a constant
                   // of pi; handle: its kind
      union {
        int32_t ncap;   // closure: number of captured arguments
        int32_t slevel; // struct with arguments: see levelOf in term.cpp
      };
    };
    uint64_t serial; // T_REF: age, for the standard order and for printing
    Env *env;        // T_APP of arity 0 or -1
    const char *str; // T_STR: the bytes (see strLen)
  };
  union {
    doxaTerm *ref;
    int64_t i; // T_INT; a channel's number; the stamp of a pi constant;
               // T_LAM: see levelOf in term.cpp
    double f;
    int64_t kind; // closure: see doxa_closure
  };
  union {
    const char *cname; // struct without arguments: its name; handle: the object
    int64_t stamp;    // T_REF: the constants of pi it may contain are those
                      // with a stamp <= this
    Channel *chan;
    doxaTerm *body;   // T_APP of arity 0 or -1
  };
  doxaTerm **xargs; // not a struct: the arguments, stored behind the cell
  doxaProc cps;
  doxaDirect direct;

  // The arguments: behind the header of a structure, else where xargs says
  doxaTerm **args() { return tag == T_STRUCT ? (doxaTerm **)((char *)this + 16) : xargs; }
  doxaTerm *const *args() const { return tag == T_STRUCT ? (doxaTerm *const *)((const char *)this + 16) : xargs; }
  // The index of a structure's constructor in its type; a handle's kind
  int32_t ctor() const { return tag == T_STRUCT && cid >= 0 ? doxaCtorIndex[cid] : cid; }
  // The name of a structure's constructor; a handle's object
  const char *name() const { return tag == T_STRUCT && cid >= 0 ? doxaCtorName[cid] : cname; }
};
static_assert(offsetof(doxaTerm, cid) == 8 && offsetof(doxaTerm, slevel) == 12 && offsetof(doxaTerm, str) == 8 && offsetof(doxaTerm, ref) == 16 && offsetof(doxaTerm, cname) == 24 &&
                  offsetof(doxaTerm, xargs) == 32 && offsetof(doxaTerm, cps) == 40 && T_HANDLE == 9,
              "debug/doxa_lldb.py reads terms with this layout");

// A string is a cell of 16 bytes: its tag, its length in arity and a pointer
// to its bytes, which follow the cell when it was made with them and lie in
// another string when it is a slice. A string of 2^31 bytes or more has arity
// -1 and its length in i, in a cell of 24 bytes. No zero byte follows a slice.
static inline size_t strLen(const doxaTerm *t) { return t->arity >= 0 ? (size_t)t->arity : (size_t)t->i; }
static inline std::string_view strView(const doxaTerm *t) { return std::string_view(t->str, strLen(t)); }

doxaTerm *normApp(doxaTerm *t);

static inline doxaTerm *deref(doxaTerm *t) {
  for (;;) {
    while ((t->tag == T_REF || t->tag == T_APP) && t->ref != t) {
      t = t->ref;
    }
    if (t->tag != T_APP) {
      return t;
    }
    // F(X): evaluate it if F has been bound in the meantime
    doxaTerm *n = normApp(t);
    if (n == t) {
      return t;
    }
    t = n;
  }
}

// A substitution that has not been done yet
static inline bool isPending(const doxaTerm *t) { return t->tag == T_APP && t->arity <= 0 && t->ref == t; }

// A constant introduced by pi (or by comparing two abstractions)
static inline bool isConst(const doxaTerm *t) { return t->tag == T_STRUCT && t->cid == -1 && t->arity == 0; }
static inline bool isFunVal(const doxaTerm *t) { return t->tag == T_LAM || (t->tag == T_CLOSURE && t->kind); }

// An error of the running process: the process ends with it. In the main
// process, or before processes run, the program does.
[[noreturn]] void doxa_fatal(const std::string &msg);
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
  doxaTerm *atom = nullptr;
};

struct Worker {
  AllocCache cache[3][SizeClasses];
  int64_t budget = INT64_MAX; // allocations left before the process must yield
  uint64_t serial = 0;
  AtomSlot atoms[1024];
};

void *heapAlloc(HeapKind kind, size_t n);
static inline void *doxa_alloc(size_t n) { return heapAlloc(H_PTRS, n); }

struct Marker;
void heapMarkRoot(Marker &M, const void *p);                   // p may point anywhere
void heapMarkRange(Marker &M, const void *lo, const void *hi); // every word of [lo, hi)
void heapMark(const std::function<void(Marker &, size_t)> &markRoots);
bool heapIsLive(const void *p);                   // after marking
void heapInit(int workers);

struct HeapStats {
  uint64_t collections = 0, minor = 0, live = 0, peak = 0;
  double majorMs = 0, minorMs = 0; // time spent collecting
};
extern HeapStats Stats;
extern bool GcStress;
extern bool GcFull;        // every collection marks everything
extern size_t HeapLimitMb; // 0: the default address range
// Begin a collection; true if it is minor: objects that survived an earlier one
// stay marked, and only the young ones are traced, from the roots and from the
// places where old objects may point to young ones (heapRemembered, and
// heapMarkOld for the variables bound since the last collection)
bool heapBeginMark(size_t roots, bool shared);
void heapRemembered(Marker &M);          // the dirty cards and the old pointer objects
void heapMarkOld(Marker &M, const void *p); // trace p again if it is old
void heapMoreRoots(size_t roots);              // after one heapMark, before another
void heapSweep(size_t scanned);

// A vector of terms whose elements the collector sees: its storage is in the
// heap. The vector itself must live on the C stack.
template <class T> struct HeapAllocator {
  using value_type = T;
  HeapAllocator() = default;
  template <class U> HeapAllocator(const HeapAllocator<U> &) {}
  T *allocate(size_t n) { return (T *)doxa_alloc(n * sizeof(T)); }
  void deallocate(T *, size_t) {}
  template <class U> bool operator==(const HeapAllocator<U> &) const { return true; }
  template <class U> bool operator!=(const HeapAllocator<U> &) const { return false; }
};
using doxaVec = std::vector<doxaTerm *, HeapAllocator<doxaTerm *>>;

// ---------------------------------------------------------------------------
// Terms (term.cpp)

// The trail. Positions only grow, so the collector can drop the entries of
// dead variables without invalidating the marks kept in compiled code.
struct TrailEntry {
  int64_t pos;
  doxaTerm *var;
};
// An equation that unification has put off, since it is outside the pattern
// fragment (term.cpp, "Delayed equations"). In the heap.
struct Delayed {
  Delayed *next; // the one before it
  Delayed *open; // the newest one before it that was not solved at the time
  int64_t pos;   // of the trail, when it was delayed
  doxaTerm *a, *b;
  doxaTerm *solved; // a variable, bound when the equation is tried again
  int32_t n;
  doxaTerm **vars; // binding one of them may make it solvable
};
struct Trail {
  std::vector<TrailEntry> entries;
  int64_t top = 0;
  Delayed *delayed = nullptr; // the newest one
  bool wake = false;          // a variable of one of them has been bound
  size_t fresh = 0;           // entries from here on were made since the last collection
  void push(doxaTerm *v) { entries.push_back({top++, v}); }
};
Trail &currentTrail();

void bindRaw(doxaTerm *v, doxaTerm *t); // bind and trail, without a scope check
int32_t resumeDelayed();                // try the delayed equations again whose variables are bound
void joinDelayed(const Trail &child);   // take over those of a parallel conjunct
std::string unsolved(int64_t mark, bool all); // see doxa_settled; "" if there are none
bool isGround(doxaTerm *t);
// Copies t with new variables; copies made with one map share them
using VarMap = std::vector<doxaTerm *, HeapAllocator<doxaTerm *>>; // old, new, old, new, ...
doxaTerm *copyTerm(doxaTerm *t);
doxaTerm *copyTermWith(doxaTerm *t, VarMap &vars);
int compareTerms(doxaTerm *a, doxaTerm *b);
std::string showTerm(doxaTerm *t, bool quoteStrings = true);

doxaTerm *doxa_list(const doxaVec &elems);
doxaTerm *stringTerm(const std::string &s);
bool listToVector(doxaTerm *l, doxaVec &out);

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
void heapSetWorker(Worker *W);          // the worker of this thread, for the fast path of allocation
uint64_t nextBarrier();
void budgetExhausted();                  // the allocation budget ran out
void gcSafepoint(bool want);             // collect, or wait for a collection; a
                                         // cancelled process ends here
extern std::atomic<bool> GcWanted;
struct NoPreempt {                       // no preemption in this scope
  NoPreempt();
  ~NoPreempt();
};
bool inCritical();                       // is the process in such a scope?
// Run f, which must not touch the heap, while a collection may go on. It
// occupies a worker, so it is for calls that do not wait long.
void blockingCall(const std::function<void()> &f);
// Suspend the process until fd is ready; others run meanwhile. Returns false
// if the process has been cancelled; it must then go to a safepoint. closed:
// do not wait if it is set; whoever sets it closes fd with closeFd.
bool waitFd(int fd, bool write, std::atomic<bool> *closed);
void closeFd(int fd);
void gcRoot(void *p); // a heap object that is never collected

doxaTerm *newHandle(HandleKind kind, int64_t id, void *object);
doxaTerm *newChannel(int64_t capacity);
void closeChannel(doxaTerm *chan);
void takeLetter(doxaTerm *chan);             // drop the first buffered message
void spawnClosure(doxaTerm *closure);
doxaTerm *startProcess(doxaTerm *closure);          // as spawn; its handle
void watchProcess(doxaTerm *process, doxaTerm *chan); // send its outcome on chan
void cancelProcess(doxaTerm *process);
bool cancelPending();                    // is some running process cancelled?
[[noreturn]] void stopProcess();
[[noreturn]] void exitProgram(int code);
extern unsigned RtSeed;
extern std::vector<std::string> ProgramArgs;

// Maps and arrays (data.cpp): terms that print as their contents
bool isMap(doxaTerm *t);
void mapItems(doxaTerm *m, doxaVec &out); // key, value, key, value, ...
bool isArray(doxaTerm *t);
void arrayItems(doxaTerm *a, doxaVec &out);
doxaTerm *arrayOfItems(doxaVec items);
doxaTerm *stringSlice(doxaTerm *s, size_t from, size_t n); // shares the bytes of s // an array (lib/arrays.doxa) of the items

// Terms as text (codec.cpp)
std::string encodeTerm(doxaTerm *t);
doxaTerm *decodeTerm(const std::string &text, const char *schema, std::string &error);

std::string &ioError();                  // of the running process
int32_t ioFail(const std::string &what); // set it; returns 0

// The tracer (tools.cpp): the open calls of a process, innermost first. A box
// is in the heap or on the C stack.
struct TraceBox {
  TraceBox *parent;
  doxaTraceInfo *info;
  doxaTerm **args;
  int64_t mark; // of the trail, when the call began
  uint64_t number;
  int64_t depth;
  const doxaSite *site; // where it was called; null: not known
};
struct TraceState {
  TraceBox *top = nullptr;
  const doxaSite *site = nullptr; // doxa_site while the process does not run
  bool mute = false; // a term is being printed, which may evaluate functions
};
TraceState &traceState();     // of the running process (sched.cpp)
std::string processLabel();   // "" for main
extern bool Tracing;
extern bool TraceSilent; // the calls are followed for the profiler only
extern bool Debugging;   // --debug: the debugger built into the runtime (tools.cpp)
bool traceOption(const std::string &option); // is it one of the tracer's?
void traceStart();
void traceClose(TraceBox *base, bool ok); // calls that end together
std::string showCall(const doxaTraceInfo *info, doxaTerm **args);

// Profiling (tools.cpp)
extern bool Profiling;
void profileStart();
void profileThread();             // a worker thread begins
void profileReport();
bool runningTop(TraceBox **top); // the open calls of the process this thread runs; false if none (sched.cpp)

#endif
