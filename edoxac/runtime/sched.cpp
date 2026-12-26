// Processes and channels: the pi-calculus layer of the Edoxa runtime.
//
// A process (the main program, a spawned closure, a parallel conjunct) is a
// coroutine with its own C stack and trail, so it can backtrack while others
// are suspended. Worker threads run the processes that are ready:
//
//   default        one worker. Control passes when the running process blocks
//                  or ends, or after it has made 1000000 steps (allocations and
//                  calls), in FIFO order: no process can starve the others.
//                  Deterministic, since steps are, but for clocks and networks.
//   --quantum N    after N steps. 0: only when the process blocks or ends.
//   --workers N    N worker threads, each with a queue of ready processes; an
//                  idle worker takes from the others. Not deterministic.
//
// Processes that may share logic variables (the conjuncts of P | Q) belong to
// one group, and at most one process of a group runs at a time. Spawned
// processes get a copy of their terms and a group of their own; so does a
// conjunct whose shared variables are all ground.
//
// Communication is synchronous (rendezvous), as in the pi-calculus:
//   x<v>.P | x(y).Q  -->  P | Q{v/y}
// select offers several prefixes at once and commits to one (guarded choice).
// A channel may have a buffer, and may be closed.
//
// How a process waits. Its Wait record says WAITING while anybody may wake it:
// a partner on a channel, a timer, the poller, a child that ends, a
// cancellation. Whoever changes WAITING to CLAIMED wakes it, alone. The
// process holds its parkLock from before it can be found until its stack is
// no longer in use, so it cannot be resumed too early.

#include "context.h"
#include "rt.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <poll.h>
#include <random>
#include <sched.h>
#include <sys/mman.h>
#include <thread>
#include <unistd.h>
#include <unordered_map>

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define EDOXA_TSAN 1
extern "C" void *__tsan_get_current_fiber(void);
extern "C" void *__tsan_create_fiber(unsigned flags);
extern "C" void __tsan_destroy_fiber(void *fiber);
extern "C" void __tsan_switch_to_fiber(void *fiber, unsigned flags);
#endif
#endif

unsigned RtSeed = 0;
std::vector<std::string> ProgramArgs;
std::atomic<bool> GcWanted{false};

void SpinLock::lock() {
  for (int i = 0; held.exchange(true, std::memory_order_acquire); ++i) {
    while (held.load(std::memory_order_relaxed)) {
      if (++i > 100) {
        sched_yield();
      }
    }
  }
}

using Guard = std::lock_guard<SpinLock>;

// An assumed clause (D => G), see "Assumptions"
struct CtxNode {
  const char *pred;
  edoxaTerm *clause; // a closure, to be called with the arguments of the goal
  CtxNode *next;    // all clauses, newest first
  CtxNode *same;    // the next older clause with the same hash
  uint32_t hash;    // of the predicate and the key of its index argument
  uint32_t number;  // how many clauses are older
  int32_t keys;     // how many arguments have a key
  int32_t depth;
  CtxNode *links[]; // links[i]: the newest clause whose hash agrees with this
                    // one in the bits below i, but not in bit i. The keys follow.
  uint32_t *key() { return (uint32_t *)(links + depth); }
};

struct Proc;

struct Group {
  SpinLock lock;
  Proc *owner = nullptr; // the one that is queued or runs
  std::deque<Proc *> pending;
  int members = 0;
};

enum class Outcome { Finished, Failed, Cancelled };

struct Watcher {
  edoxaTerm *chan;
  Watcher *next;
};

// What a process handle refers to. It is also a scope for cancellation, which
// contains the processes spawned by the process. Lives in the heap.
struct ProcInfo {
  ProcInfo *parent;
  SpinLock lock;
  bool ended;
  std::atomic<bool> cancelled;
  edoxaTerm *outcome;
  Watcher *watchers;
};

enum WaitState { IDLE, WAITING, CLAIMED };
const int RETRY = -2; // fired: look at the channels again (one was closed)

struct Offer;

struct Proc {
  int64_t id = 0;
  Proc *prev = nullptr, *next = nullptr; // all processes
  Trail trail;
  // what to run
  edoxaTerm *closure = nullptr;
  int64_t (*fn)(void *) = nullptr;
  void *frame = nullptr;
  edoxaDirect mainProc = nullptr;
  // the clauses assumed with =>, newest first
  CtxNode *ctx = nullptr;
  // a pending last call (edoxa_tail)
  edoxaTailFn tailFn = nullptr;
  edoxaTerm **tailArgs = nullptr;
  TraceState trace;
  uint64_t barrier = 1000;
  // scheduling
  Stack stack;
  char *sp = nullptr; // the stack in use is [sp, stack.hi), when it waits
  void *fiber = nullptr;
  SpinLock parkLock;
  Group *group = nullptr;
  bool counted = true; // in Busy
  bool dontWait = false; // between beginWait and endWait: it has been cancelled
  int noPreempt = 0;
  int pinned = 0; // in a callback from C
  edoxaCallback *callbacks = nullptr; // the closures that C may call (extern.cpp)
  uint64_t serial = 0; // main: its variables are numbered from 1 on any worker
  unsigned turn = 0; // rotates the choice between enabled branches
  // waiting
  std::atomic<int> state{IDLE};
  int fired = -1;
  edoxaTerm *received = nullptr;
  Offer *offers = nullptr;
  int numOffers = 0;
  // ending
  ProcInfo *scope = nullptr; // the innermost handle it belongs to
  ProcInfo *info = nullptr;  // its own handle
  std::atomic<bool> cancelled{false};
  bool counting = false; // in CancelPending
  bool ending = false;
  bool isError = false;
  Outcome outcome = Outcome::Finished;
  std::string reason;
  std::string ioError = "no error";
  // parallel conjuncts
  Proc *parent = nullptr;
  SpinLock joinLock; // the fields below, and done and outcome of the children
  bool done = false;
  Proc *joining = nullptr;
  bool childFailed = false;
  std::string childError;
  std::vector<Proc *> children;
};

struct Channel;

// An offer to communicate. While its process waits it stands in the queue of
// its channel; a message in a buffer is an offer without a process.
struct Offer {
  Proc *owner;
  Channel *chan;
  int kind; // 0 receive, 1 send, 2 tau, 3 after
  int index;
  bool queued;
  edoxaTerm *msg;
  Offer *prev, *next;
};

struct Queue {
  Offer *first, *last;
};

struct Channel {
  SpinLock lock;
  bool closed;
  int64_t capacity, buffered;
  Queue q[2]; // 0 receivers, 1 senders (buffered messages come first)
};

// A worker thread
enum class After { Nothing, Yield, End };
struct Machine : Worker {
  Proc *current = nullptr;
  void *schedSp = nullptr; // the stack of its scheduling loop
  void *fiber = nullptr;
  After after = After::Nothing; // what to do when the process has left its stack
  SpinLock lock;
  std::deque<Proc *> ready;
};

static std::vector<Machine *> Machines;
static thread_local Machine *Here = nullptr;

// A process may continue on another thread after it waited, so the address of
// Here must be computed afresh: these two must not be inlined
__attribute__((noinline)) static Machine *machine() {
  __asm__ volatile("");
  return Here;
}
__attribute__((noinline)) static Proc *self() {
  __asm__ volatile("");
  return Here ? Here->current : nullptr;
}

static int64_t Quantum = 1000000; // 0: no preemption
static bool TakeTurns = false;   // the enabled branches of a choice, with --quantum
static int NumWorkers = 1;
static bool ReportBlocked = false, ReportGc = false;
static size_t ProcStack = (size_t)64 << 20;
static size_t MainStack = (size_t)1024 << 20;
static std::mutex RngMu;
static std::mt19937 Rng;

static std::mutex ProcsMu; // the list of processes
static Proc *Procs = nullptr;
static int64_t ProcCounter = 0;

// Processes that run, are ready, or will be woken by the clock or the poller.
// When it reaches 0, nothing can happen any more.
static std::atomic<int64_t> Busy{0};
static std::atomic<bool> MainDone{false};
static std::atomic<bool> Unwatched{false}; // a process failed and nobody watched it

// Processes with a handle that failed before anybody watched them. Whoever has
// the handle may still do so; the failure is reported when nobody has it any
// more (the collector finds out), or when the program ends.
struct Failure {
  ProcInfo *info; // not a root
  int64_t id;
  std::string reason;
};
static SpinLock FailuresLock; // taken after the lock of a ProcInfo
static std::vector<Failure> Failures;
static std::atomic<int> CancelPending{0}; // cancelled processes that still run

Worker *currentWorker() { return Here; }
std::string &ioError() { return self()->ioError; }
uint64_t nextBarrier() { return ++self()->barrier; }
Trail &currentTrail() { return self()->trail; }

// ---------------------------------------------------------------------------
// The end of the program, and errors

static void reportBlocked() {
  std::lock_guard<std::mutex> L(ProcsMu);
  for (Proc *P = Procs; P; P = P->next) {
    if (P->state != WAITING) {
      continue;
    }
    std::string s = P->mainProc ? "main" : "process " + std::to_string(P->id);
    s += " is blocked";
    const char *sep = ": ";
    for (int i = 0; i < P->numOffers; ++i) {
      const Offer &O = P->offers[i];
      if (O.chan) {
        s += sep + std::string(O.kind ? "sends " + showTerm(O.msg) : "receives");
        sep = ", or ";
      }
    }
    if (P->joining) {
      s += ": waits for a parallel conjunct";
    }
    fprintf(stderr, "%s\n", s.c_str());
  }
}

static void reportFailure(int64_t id, const std::string &reason) {
  Unwatched = true;
  fflush(stdout);
  fprintf(stderr, "Edoxa runtime error in process %lld: %s\n", (long long)id, reason.c_str());
}

// Report the failures that nobody can learn of any more: all of them when the
// program ends, or those whose handle the collector has not marked
static void reportFailures(bool all) {
  std::vector<Failure> lost;
  {
    Guard G(FailuresLock);
    auto keep = std::stable_partition(Failures.begin(), Failures.end(),
                                      [&](const Failure &F) { return !all && heapIsLive(F.info); });
    lost.assign(std::make_move_iterator(keep), std::make_move_iterator(Failures.end()));
    Failures.erase(keep, Failures.end());
  }
  for (const Failure &F : lost) {
    reportFailure(F.id, F.reason);
  }
}

static bool Dying = false;     // the program ends with an error
static bool AllStopped = false; // no process runs any more

[[noreturn]] void exitProgram(int code) {
  static std::mutex Once;
  Once.lock(); // the first one ends the program
  reportFailures(true);
  // C may have more to do, such as writing what a FILE holds; but not under the
  // feet of other workers, or of C code that waits for a callback
  if (!Dying && (AllStopped || NumWorkers == 1) && !(self() && self()->callbacks)) {
    externFreeEverything();
  }
  fflush(stdout);
  if (Profiling) {
    profileReport();
  }
  if (ReportGc) {
    fprintf(stderr, "gc: %llu collections (%llu minor), %.1f MB live at the last one, %.1f MB at most, %.0f ms (%.0f in minor ones)\n",
            (unsigned long long)Stats.collections, (unsigned long long)Stats.minor, Stats.live / 1048576.0, Stats.peak / 1048576.0,
            Stats.majorMs + Stats.minorMs, Stats.minorMs);
  }
  fflush(stderr);
  _exit(code);
}

[[noreturn]] void dieWith(const std::string &msg) {
  Dying = true;
  reportFailures(true); // first: they may be the cause
  fflush(stdout);
  fprintf(stderr, "Edoxa runtime error: %s\n", msg.c_str());
  exitProgram(1);
}

// Nothing is ready and nothing will be
[[noreturn]] static void quiescent() {
  if (ReportBlocked) {
    fflush(stdout);
    reportBlocked();
  }
  if (MainDone) {
    reportFailures(true);
    AllStopped = true;
    exitProgram(Unwatched ? 1 : 0);
  }
  dieWith("deadlock: every process is blocked");
}

[[noreturn]] static void endProcess(Outcome o, const std::string &reason, bool isError);

[[noreturn]] void edoxa_fatal(const std::string &msg) {
  Proc *P = self();
  if (!P || P->mainProc || P->ending) {
    dieWith(msg);
  }
  endProcess(Outcome::Failed, msg, true);
}

static void checkCancelled() {
  Proc *P = self();
  if (P->cancelled && !P->ending) {
    endProcess(Outcome::Cancelled, "", false);
  }
}

// ---------------------------------------------------------------------------
// Assumptions: D => G adds the clauses D for the duration of G. The context is
// persistent, so saving and restoring it is a pointer copy.
//
// It is a list and an index at the same time. A clause is indexed by its
// predicate and the key of one argument, which the compiler chooses for each
// predicate: a number that stands for its outermost constructor, constant or
// value. Two terms with different keys do not unify; the key 0 is that of a term
// that may unify with anything. The index is a hash trie with one node for each
// clause: the newest is the root, and adding a clause allocates only its own
// node. The keys of the other arguments serve to skip clauses that do not match.

extern "C" void *edoxa_ctx_get(void) { return self()->ctx; }
extern "C" void edoxa_ctx_set(void *c) { self()->ctx = (CtxNode *)c; }

static const int32_t MaxKeys = 8; // later arguments are not looked at

static uint32_t mix(uint64_t x) {
  x = (x ^ (x >> 32)) * 0x9e3779b97f4a7c15u;
  x = (x ^ (x >> 29)) * 0xbf58476d1ce4e5b9u;
  return (uint32_t)(x >> 32);
}

// Functions are not evaluated here: unification does that, if it gets there
static uint32_t keyOf(edoxaTerm *t) {
  while (t && (t->tag == T_REF || t->tag == T_APP) && (t->ref != t || isPending(t))) {
    t = isPending(t) ? normApp(t) : t->ref;
  }
  uint64_t h;
  switch (t ? t->tag : T_REF) {
  case T_INT:
    h = (uint64_t)t->i;
    break;
  case T_FLOAT: {
    double f = t->f == 0 ? 0 : t->f; // 0.0 = -0.0
    memcpy(&h, &f, sizeof h);
    break;
  }
  case T_STR:
    h = 5381;
    for (size_t i = 0, n = strLen(t); i < 64 && i < n; ++i) {
      h = h * 33 + (unsigned char)t->str[i];
    }
    break;
  case T_STRUCT: // the arguments of a type have constructors of one type
    h = isConst(t) ? ~(uint64_t)t->i : (uint64_t)t->ctor();
    break;
  case T_CHAN:
  case T_HANDLE:
    h = (uint64_t)(uintptr_t)t->name();
    break;
  default: // a variable, an application, a function or predicate
    return 0;
  }
  return mix(h) | 1;
}

static uint32_t hashOf(const char *pred, uint32_t key) { return mix((uint64_t)(uintptr_t)pred * 31 + key); }

static CtxNode *addClause(CtxNode *root, const char *pred, edoxaTerm *clause, uint32_t hash, const uint32_t *keys,
                          int32_t n) {
  // Go down to where the clause belongs, and link what branches off
  CtxNode *links[32], *t = root;
  int32_t i = 0, depth = 0;
  while (t && t->hash != hash) {
    int32_t bit = __builtin_ctz(t->hash ^ hash);
    for (; i < bit; ++i) {
      links[i] = i < t->depth ? t->links[i] : nullptr;
    }
    links[i++] = t;
    depth = i;
    t = bit < t->depth ? t->links[bit] : nullptr;
  }
  for (; t && i < t->depth; ++i) {
    links[i] = t->links[i];
    depth = i + 1;
  }
  CtxNode *N = (CtxNode *)edoxa_alloc(sizeof(CtxNode) + sizeof(CtxNode *) * depth + sizeof(uint32_t) * n);
  N->pred = pred;
  N->clause = clause;
  N->next = root;
  N->same = t;
  N->hash = hash;
  N->number = root ? root->number + 1 : 0;
  N->keys = n;
  N->depth = depth;
  for (int32_t j = 0; j < depth; ++j) {
    N->links[j] = links[j];
  }
  for (int32_t j = 0; j < n; ++j) {
    N->key()[j] = keys[j];
  }
  return N;
}

static CtxNode *findClause(CtxNode *t, uint32_t hash) {
  while (t && t->hash != hash) {
    int32_t bit = __builtin_ctz(t->hash ^ hash);
    t = bit < t->depth ? t->links[bit] : nullptr;
  }
  return t;
}

extern "C" void edoxa_assume(const char *pred, edoxaTerm *clause, edoxaTerm **head, int32_t n, int32_t index) {
  uint32_t keys[MaxKeys];
  n = std::min(n, MaxKeys);
  for (int32_t i = 0; i < n; ++i) {
    keys[i] = keyOf(head[i]);
  }
  Proc *P = self();
  P->ctx = addClause(P->ctx, pred, clause, hashOf(pred, index >= 0 && index < n ? keys[index] : 0), keys, n);
}

// Try the assumed clauses for pred, newest first
extern "C" int64_t edoxa_assumed(const char *pred, edoxaTerm **args, int32_t n, int32_t index, edoxaCont *k) {
  CtxNode *root = self()->ctx;
  if (!root) {
    return 0;
  }
  uint32_t keys[MaxKeys];
  int32_t m = std::min(n, MaxKeys);
  for (int32_t i = 0; i < m; ++i) {
    keys[i] = keyOf(args[i]);
  }
  // The clauses with the key of the goal and those with the key 0, or all
  bool indexed = index >= 0 && index < m;
  bool all = indexed && !keys[index];
  CtxNode *a = all ? root : findClause(root, hashOf(pred, 0));
  CtxNode *b = indexed && !all ? findClause(root, hashOf(pred, keys[index])) : nullptr;
  while (a || b) {
    CtxNode *N;
    if (!b || (a && a->number > b->number)) {
      N = a;
      a = all ? a->next : a->same;
    } else {
      N = b;
      b = b->same;
    }
    bool match = N->pred == pred;
    for (int32_t i = 0; i < N->keys && match; ++i) {
      uint32_t c = N->key()[i];
      match = !c || !keys[i] || c == keys[i];
    }
    if (!match) {
      continue;
    }
    int64_t mark = edoxa_mark();
    int64_t st = edoxa_call(N->clause, args, n, k);
    if (st) {
      return st;
    }
    edoxa_undo(mark);
  }
  return 0;
}

static bool ctxGround() {
  for (CtxNode *N = self()->ctx; N; N = N->next) {
    if (!isGround(N->clause)) {
      return false;
    }
  }
  return true;
}

// The context for a process with variables of its own
static CtxNode *copyCtx() {
  VarMap vars;
  std::vector<void *, HeapAllocator<void *>> nodes; // a clause, its copy, ...
  for (CtxNode *N = self()->ctx; N; N = N->next) {
    nodes.push_back(N);
    nodes.push_back(copyTermWith(N->clause, vars));
  }
  CtxNode *C = nullptr;
  for (size_t i = nodes.size(); i; i -= 2) {
    CtxNode *N = (CtxNode *)nodes[i - 2];
    C = addClause(C, N->pred, (edoxaTerm *)nodes[i - 1], N->hash, N->key(), N->keys);
  }
  return C;
}

// ---------------------------------------------------------------------------
// Last calls

extern "C" int64_t edoxa_tail(edoxaTailFn fn, edoxaTerm **args, int32_t n) {
  edoxaTerm **a = (edoxaTerm **)edoxa_alloc(sizeof(edoxaTerm *) * (n ? n : 1));
  for (int32_t i = 0; i < n; ++i) {
    a[i] = args[i];
  }
  Proc *P = self();
  P->tailFn = fn;
  P->tailArgs = a;
  return 2;
}

extern "C" int32_t edoxa_run_pending(void) {
  Proc *P = self();
  return edoxa_run(P->tailFn, P->tailArgs);
}

extern "C" int32_t edoxa_polling = 0;

// Change Busy; returns its value. With one worker, nothing can happen while a
// process computes if the others wait for it. (The poller only wakes processes
// that are counted, so there edoxa_polling is written by the worker alone.)
static int64_t countBusy(int64_t d) {
  int64_t n = Busy += d;
  if (NumWorkers == 1) {
    edoxa_polling = Quantum && n > 1;
  }
  return n;
}

extern "C" void edoxa_poll(void) {
  if (--currentWorker()->budget < 0) {
    budgetExhausted();
  }
  if (GcWanted.load(std::memory_order_relaxed) || cancelPending()) {
    gcSafepoint(false);
  }
}

extern "C" int32_t edoxa_run(edoxaTailFn fn, edoxaTerm **args) {
  TraceBox *base = Tracing ? self()->trace.top : nullptr;
  int64_t r = fn(args);
  while (r == 2) {
    if (edoxa_polling) {
      edoxa_poll();
    }
    Proc *P = self();
    fn = P->tailFn;
    args = P->tailArgs;
    if (TraceSilent) {
      traceClose(base, true); // what made the last call has ended, so the boxes need not pile up
    }
    r = fn(args);
  }
  if (Tracing) {
    traceClose(base, r != 0);
  }
  return r != 0;
}

TraceState &traceState() { return self()->trace; }

// In a signal handler (the profiler)
bool runningTop(TraceBox **top) {
  Machine *M = Here;
  Proc *P = M ? M->current : nullptr;
  if (!P) {
    return false;
  }
  *top = P->trace.top;
  return true;
}
std::string processLabel() {
  Proc *P = self();
  return P->mainProc ? "" : "process " + std::to_string(P->id) + ": ";
}

// ---------------------------------------------------------------------------
// Queues of ready processes

static std::mutex IdleMu;
static std::condition_variable IdleCv;
static std::atomic<int> Queued{0}, Sleepers{0};

static void pushReady(Proc *P) {
  Machine *M = machine();
  M = M ? M : Machines[0]; // from the poller
  {
    Guard G(M->lock);
    M->ready.push_back(P);
  }
  ++Queued;
  if (Sleepers > 0) {
    std::lock_guard<std::mutex> L(IdleMu);
    IdleCv.notify_one();
  }
}

// Leaves the last `leave` processes there
static Proc *popReady(Machine *M, size_t leave = 0) {
  Guard G(M->lock);
  if (M->ready.size() <= leave) {
    return nullptr;
  }
  Proc *P = M->ready.front();
  M->ready.pop_front();
  --Queued;
  return P;
}

// With one worker, one process runs at a time anyway
static void queueProc(Proc *P) {
  if (NumWorkers > 1) {
    Guard G(P->group->lock);
    if (P->group->owner) {
      P->group->pending.push_back(P);
      return;
    }
    P->group->owner = P;
  }
  pushReady(P);
}

// The process does not run any more: let another one of its group run
static void releaseGroup(Group *G) {
  if (NumWorkers == 1) {
    return;
  }
  Proc *Next = nullptr;
  {
    Guard L(G->lock);
    if (!G->pending.empty()) {
      Next = G->pending.front();
      G->pending.pop_front();
    }
    G->owner = Next;
  }
  if (Next) {
    pushReady(Next);
  }
}

// Wake a process that the caller has claimed
static void makeReady(Proc *P) {
  if (!P->counted) {
    P->counted = true;
    countBusy(1);
  }
  queueProc(P);
}

static bool claim(Proc *P) {
  int w = WAITING;
  return P->state.compare_exchange_strong(w, CLAIMED);
}

// Leave the running process; the scheduling loop then performs `after`.
// Returns when the process is resumed, perhaps on another thread.
static void leave(Proc *P, After after) {
  Machine *M = machine();
  M->after = after;
#ifdef EDOXA_TSAN
  __tsan_switch_to_fiber(M->fiber, 0);
#endif
  edoxa_switch((void **)&P->sp, M->schedSp);
}

// To wait: beginWait, make the process known to those who may wake it, endWait
// external: the clock or the poller will wake it, so the program is still busy.
// Returns true if no other process can run any more.
//
// A process that is cancelled before it is WAITING is not woken by cancelOne,
// so it must see that itself (unless it waits although it is cancelled). It
// does so before it leaves Busy: otherwise Busy could reach 0 when the process
// that cancelled it ends, and the program would be taken for a deadlock.
static bool beginWait(Proc *P, bool external, bool evenCancelled = false) {
  P->parkLock.lock();
  P->fired = -1;
  if (!external) {
    P->counted = false;
  }
  P->state = WAITING; // from here on others may claim it
  if (!evenCancelled && P->cancelled && claim(P)) {
    P->counted = true;
    P->dontWait = true;
    return false;
  }
  return !external && countBusy(-1) == 0;
}

static void endWait(Proc *P) {
  if (P->dontWait) {
    P->dontWait = false;
    P->parkLock.unlock();
  } else {
    leave(P, After::Nothing);
  }
  P->state = IDLE;
}

// ---------------------------------------------------------------------------
// Preemption

NoPreempt::NoPreempt() { ++self()->noPreempt; }
NoPreempt::~NoPreempt() { --self()->noPreempt; }
bool inCritical() { return self()->noPreempt > 0; }
void pinProcess(int d) { self()->pinned += d; }
edoxaCallback **callbackFrames() {
  Proc *P = self();
  return P ? &P->callbacks : nullptr;
}

void budgetExhausted() {
  Proc *P = self();
  if (P->noPreempt || P->ending) {
    return; // at the first allocation after the critical section
  }
  if (P->pinned) {
    machine()->budget = Quantum ? Quantum : INT64_MAX;
    return;
  }
  bool other = Queued > 0;
  if (!other && NumWorkers > 1) {
    Guard G(P->group->lock);
    other = !P->group->pending.empty();
  }
  if (!other) {
    machine()->budget = Quantum ? Quantum : INT64_MAX;
    return;
  }
  P->parkLock.lock();
  leave(P, After::Yield);
}

// ---------------------------------------------------------------------------
// Collection: one worker collects while every other one waits

static std::mutex GcMu;
static std::condition_variable GcCv;      // the collection is over, or there is work to share
static std::condition_variable GcStopped; // Running is 1, or the helpers have finished
static int Running = 0; // workers that may touch the heap
static int Waiting = 0; // workers that wait in gcSafepoint and can help the collector

// Work that the collector shares with them: Work(0), ..., Work(WorkItems - 1)
static const std::function<void(size_t)> *Work = nullptr;
static size_t WorkItems = 0;
static std::atomic<size_t> NextItem{0};
static uint64_t WorkRound = 0;
static int Helping = 0;

// f is the value of Work when GcMu was held: Work is cleared while the last
// items are still being worked on
static void doWork(const std::function<void(size_t)> &f) {
  for (size_t i; (i = NextItem.fetch_add(1)) < WorkItems;) {
    f(i);
  }
}

// Every other process is stopped; L holds GcMu
static void shareWork(std::unique_lock<std::mutex> &L, size_t items, const std::function<void(size_t)> &f) {
  Work = &f;
  WorkItems = items;
  NextItem = 0;
  ++WorkRound;
  L.unlock();
  GcCv.notify_all();
  doWork(f);
  L.lock();
  Work = nullptr; // whoever wakes up now is too late
  GcStopped.wait(L, [] { return Helping == 0; });
}

// Wait for the end of a collection, and help with it
static void waitForCollection(std::unique_lock<std::mutex> &L) {
  uint64_t done = WorkRound;
  --Running;
  ++Waiting;
  if (Running == 1) {
    GcStopped.notify_one();
  }
  while (GcWanted) {
    if (Work && WorkRound != done) {
      done = WorkRound;
      ++Helping;
      const std::function<void(size_t)> &f = *Work;
      L.unlock();
      doWork(f);
      L.lock();
      if (--Helping == 0) {
        GcStopped.notify_one();
      }
    } else {
      GcCv.wait(L);
    }
  }
  --Waiting;
  ++Running;
}

static std::mutex RootsMu;
static std::vector<void *> Roots;
// Variables that processes which have ended bound since the last collection:
// they may be old, and point to young terms (RootsMu)
static std::vector<edoxaTerm *> Orphans;

void gcRoot(void *p) {
  std::lock_guard<std::mutex> L(RootsMu);
  Roots.push_back(p);
}

// A variable that is reachable only from a trail needs no undoing. What is
// left was all there at this collection.
static void pruneTrail(Proc *P) {
  auto &E = P->trail.entries;
  E.erase(std::remove_if(E.begin(), E.end(), [](const TrailEntry &T) { return !heapIsLive(T.var); }), E.end());
  P->trail.fresh = E.size();
  if (E.capacity() > 1024 && E.size() < E.capacity() / 4) {
    E.shrink_to_fit();
  }
}

static void collect(std::unique_lock<std::mutex> &L) {
  auto Start = std::chrono::steady_clock::now();
  std::vector<Proc *> All;
  size_t Scanned = 0;
  bool Minor = false;
  for (Proc *P = Procs; P; P = P->next) {
    All.push_back(P);
    Scanned += P->sp ? (size_t)(P->stack.hi - P->sp) : 0;
  }
  auto markRoots = [&](Marker &M, size_t i) {
    if (i == All.size()) {
      for (void *R : Roots) {
        heapMarkRoot(M, R);
      }
      return;
    }
    Proc *P = All[i];
    for (void *R : {(void *)P->closure, (void *)P->ctx, (void *)P->tailArgs, (void *)P->trace.top, (void *)P->received,
                    (void *)P->offers, (void *)P->scope, (void *)P->info, (void *)P->trail.delayed}) {
      heapMarkRoot(M, R);
    }
    if (P->sp) {
      heapMarkRange(M, P->sp, P->stack.hi);
    }
  };
  // As much as was live the last time is probably live now
  const size_t MuchToMark = (size_t)1 << 20;
  bool Share = Waiting && (GcStress || Stats.live + Scanned > MuchToMark);
  Minor = heapBeginMark(All.size() + 1, Share);
  auto markAll = [&](const std::function<void(Marker &, size_t)> &f) {
    if (Share) {
      shareWork(L, (size_t)Waiting + 1, [&](size_t) { heapMark(f); });
    } else {
      heapMark(f);
    }
  };
  if (Minor) {
    // First what old objects may point to, while all that is marked is old:
    // the variables bound since the last collection, and the rest that the
    // heap remembers. Then the roots, as in a major collection.
    markAll([&](Marker &M, size_t i) {
      if (i < All.size()) {
        auto &E = All[i]->trail.entries;
        for (size_t j = All[i]->trail.fresh; j < E.size(); ++j) {
          heapMarkOld(M, E[j].var);
        }
        return;
      }
      for (edoxaTerm *V : Orphans) {
        heapMarkOld(M, V);
      }
      heapRemembered(M);
    });
    heapMoreRoots(All.size() + 1);
  }
  markAll(markRoots);
  // The trails have an entry for nearly every variable bound since the last
  // collection: with little live data, this is most of the work
  const size_t WorthSharing = 4096;
  std::vector<Proc *> Trails;
  size_t Entries = 0;
  for (Proc *P : All) {
    if (!P->trail.entries.empty()) {
      Trails.push_back(P);
      Entries += P->trail.entries.size();
    }
  }
  if (Waiting && Trails.size() > 1 && Entries > WorthSharing) {
    shareWork(L, Trails.size(), [&](size_t i) { pruneTrail(Trails[i]); });
  } else {
    std::for_each(Trails.begin(), Trails.end(), pruneTrail);
  }
  Orphans.clear();
  reportFailures(false);
  externSweep();
  for (Machine *M : Machines) {
    for (auto &K : M->cache) {
      std::fill(std::begin(K), std::end(K), AllocCache());
    }
  }
  heapSweep(Scanned);
  double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Start).count();
  (Minor ? Stats.minorMs : Stats.majorMs) += Ms;
}

// Call f with the registers spilled to the C stack, where the collector can
// see them, and the extent of the stack recorded
__attribute__((noinline)) static void recordStack(const std::function<void()> &f) {
  self()->sp = (char *)__builtin_frame_address(0);
  f();
}
__attribute__((noinline)) static void withStack(const std::function<void()> &f) {
  __builtin_unwind_init();
  recordStack(f);
  __asm__ volatile("" ::: "memory"); // not a tail call
}

// This worker does not touch the heap for a while
static void leaveHeap() {
  std::lock_guard<std::mutex> L(GcMu);
  if (--Running == 1) {
    GcStopped.notify_one();
  }
}
static void enterHeap() {
  std::unique_lock<std::mutex> L(GcMu);
  GcCv.wait(L, [] { return !GcWanted; });
  ++Running;
}

void gcSafepoint(bool want) {
  checkCancelled();
  if (!want && !GcWanted) {
    return;
  }
  withStack([&] {
    std::unique_lock<std::mutex> L(GcMu);
    if (GcWanted) {
      waitForCollection(L);
      return;
    }
    GcWanted = true;
    GcStopped.wait(L, [] { return Running == 1; });
    collect(L);
    GcWanted = false;
    GcCv.notify_all();
  });
  if (!self()->callbacks && !inCritical()) {
    externFreeDead();
  }
}

void blockingCall(const std::function<void()> &f) {
  withStack([&] {
    leaveHeap();
    f();
    enterHeap();
  });
}

// ---------------------------------------------------------------------------
// The clock and the poller: a thread that wakes processes when their time has
// come or their file descriptor is ready. Started when it is first needed.

using Clock = std::chrono::steady_clock;

struct FdWait {
  Proc *proc;
  int fd;
  bool write;
};

static std::mutex PollMu;
static std::map<std::pair<Clock::time_point, uint64_t>, std::pair<Proc *, int>> Timers;
static std::map<uint64_t, FdWait> FdWaits;
static uint64_t WaitCounter = 0;
static int WakePipe[2];
static std::vector<int> Polled;      // what the poller is waiting for now
static uint64_t PollRounds = 0;      // how often it has returned
static std::condition_variable PollCv;

static void poller() {
  std::vector<pollfd> fds;
  std::vector<uint64_t> ids;
  std::vector<Proc *> woken;
  std::unique_lock<std::mutex> L(PollMu);
  for (;;) {
    fds.assign(1, {WakePipe[0], POLLIN, 0});
    ids.assign(1, 0);
    Polled.clear();
    for (auto &W : FdWaits) {
      Polled.push_back(W.second.fd);
      fds.push_back({W.second.fd, (short)(W.second.write ? POLLOUT : POLLIN), 0});
      ids.push_back(W.first);
    }
    int timeout = -1;
    if (!Timers.empty()) {
      auto d = std::chrono::ceil<std::chrono::milliseconds>(Timers.begin()->first.first - Clock::now()).count();
      timeout = (int)std::min<int64_t>(std::max<int64_t>(d, 0), 1 << 30);
    }
    L.unlock();
    int n = poll(fds.data(), (nfds_t)fds.size(), timeout);
    if (n > 0 && fds[0].revents) {
      char buf[256];
      while (read(WakePipe[0], buf, sizeof buf) == (ssize_t)sizeof buf) {
      }
    }
    L.lock();
    Polled.clear();
    ++PollRounds;
    PollCv.notify_all();
    for (size_t i = 1; n > 0 && i < fds.size(); ++i) {
      auto It = fds[i].revents ? FdWaits.find(ids[i]) : FdWaits.end();
      if (It != FdWaits.end()) {
        if (claim(It->second.proc)) {
          woken.push_back(It->second.proc);
        }
        FdWaits.erase(It);
      }
    }
    for (auto now = Clock::now(); !Timers.empty() && Timers.begin()->first.first <= now;) {
      auto [P, index] = Timers.begin()->second;
      Timers.erase(Timers.begin());
      if (claim(P)) {
        P->fired = index;
        woken.push_back(P);
      }
    }
    for (Proc *P : woken) {
      makeReady(P);
    }
    woken.clear();
  }
}

// PollMu held
static void wakePoller() {
  static bool Started = false;
  if (!Started) {
    Started = true;
    if (pipe(WakePipe)) {
      dieWith("cannot create a pipe");
    }
    for (int fd : WakePipe) {
      fcntl(fd, F_SETFL, O_NONBLOCK);
      fcntl(fd, F_SETFD, FD_CLOEXEC);
    }
    std::thread(poller).detach();
  }
  if (write(WakePipe[1], "", 1) < 0) {
    // the pipe is full: the poller will wake up
  }
}

using TimerKey = std::pair<Clock::time_point, uint64_t>;

static TimerKey addTimer(Proc *P, Clock::time_point at, int index) {
  std::lock_guard<std::mutex> L(PollMu);
  TimerKey K{at, ++WaitCounter};
  Timers[K] = {P, index};
  if (Timers.begin()->first == K) {
    wakePoller();
  }
  return K;
}

bool waitFd(int fd, bool write, std::atomic<bool> *closed) {
  Proc *P = self();
  if (P->cancelled) {
    return false;
  }
  pollfd now{fd, (short)(write ? POLLOUT : POLLIN), 0};
  if (poll(&now, 1, 0) != 0) {
    return true; // ready, or an error that the operation will report
  }
  beginWait(P, true);
  uint64_t id;
  {
    std::lock_guard<std::mutex> L(PollMu);
    id = ++WaitCounter;
    if (closed && *closed && claim(P)) {
      P->parkLock.unlock();
      P->state = IDLE;
      return true;
    }
    FdWaits[id] = {P, fd, write};
    wakePoller();
  }
  endWait(P);
  std::lock_guard<std::mutex> L(PollMu);
  FdWaits.erase(id);
  return !P->cancelled;
}

// Close fd, which no process will use any more; those that wait for it are
// woken. The poller must have let go of it: on macOS close() may otherwise wait
// for poll() to return, which can be never.
void closeFd(int fd) {
  std::vector<Proc *> woken;
  std::unique_lock<std::mutex> L(PollMu);
  for (auto It = FdWaits.begin(); It != FdWaits.end();) {
    if (It->second.fd != fd) {
      ++It;
      continue;
    }
    if (claim(It->second.proc)) {
      woken.push_back(It->second.proc);
    }
    It = FdWaits.erase(It);
  }
  for (Proc *P : woken) {
    makeReady(P);
  }
  if (std::find(Polled.begin(), Polled.end(), fd) != Polled.end()) {
    uint64_t round = PollRounds;
    wakePoller();
    PollCv.wait(L, [&] { return PollRounds != round; });
  }
  L.unlock();
  close(fd);
}

// ---------------------------------------------------------------------------
// Processes

// The running process has succeeded: no delayed equation may be open. Those of a
// parallel conjunct pass to its parent.
static bool endSettled() {
  if (!edoxa_delayed || self()->parent) {
    return true;
  }
  if (!resumeDelayed()) {
    return false;
  }
  std::string s = unsolved(0, false);
  if (!s.empty()) {
    edoxa_fatal("equations outside the higher-order pattern fragment are still open at the end:" + s);
  }
  return true;
}

static void procEntry() {
  Proc *P = self();
  checkCancelled();
  bool ok;
  if (P->mainProc) {
    ok = P->mainProc(nullptr) && endSettled();
    if (!ok) {
      dieWith("main failed");
    }
  } else if (P->closure) {
    ok = edoxa_call_once(P->closure, nullptr, 0) && endSettled();
  } else {
    ok = P->fn(P->frame) != 0;
  }
  if (ok) {
    endProcess(Outcome::Finished, "", false);
  }
  endProcess(Outcome::Failed, "the process failed", false);
}

static bool scopeCancelled(ProcInfo *I) {
  for (; I; I = I->parent) {
    if (I->cancelled) {
      return true;
    }
  }
  return false;
}

// ProcsMu or the joinLock of its parent held, so that P exists
static void cancelOne(Proc *P) {
  if (P->cancelled.exchange(true)) {
    return;
  }
  ++CancelPending;
  P->counting = true;
  if (claim(P)) {
    makeReady(P);
  }
}

static Proc *newProc(size_t stackSize, Group *group) {
  Proc *P = new Proc;
  P->stack = allocStack(stackSize);
  if (!P->stack.lo) {
    delete P;
    edoxa_fatal("cannot create a process: no address space for its stack (see --stack-mb)");
  }
  P->sp = (char *)newContext(P->stack.lo, P->stack.hi, procEntry);
#ifdef EDOXA_TSAN
  P->fiber = __tsan_create_fiber(0);
#endif
  P->group = group ? group : new Group;
  P->trace.site = edoxa_site; // it begins where it was started
  Guard G(P->group->lock);
  ++P->group->members;
  return P;
}

static void launch(Proc *P) {
  countBusy(1);
  {
    std::lock_guard<std::mutex> L(ProcsMu);
    P->id = ++ProcCounter;
    P->next = Procs;
    if (Procs) {
      Procs->prev = P;
    }
    Procs = P;
    if (scopeCancelled(P->scope)) {
      cancelOne(P);
    }
  }
  queueProc(P);
}

static void removeProc(Proc *P) {
  {
    std::lock_guard<std::mutex> L(ProcsMu);
    (P->prev ? P->prev->next : Procs) = P->next;
    if (P->next) {
      P->next->prev = P->prev;
    }
  }
  bool last;
  {
    Guard G(P->group->lock);
    last = --P->group->members == 0;
  }
  if (P->counting) {
    --CancelPending;
  }
  if (P->trail.fresh < P->trail.entries.size()) {
    std::lock_guard<std::mutex> L(RootsMu);
    for (size_t j = P->trail.fresh; j < P->trail.entries.size(); ++j) {
      Orphans.push_back(P->trail.entries[j].var);
    }
  }
  if (last) {
    delete P->group;
  }
  delete P;
}

// A process with a copy of its closure: it must not see this one undo
// bindings by backtracking
static Proc *closureProc(edoxaTerm *closure) {
  if (!isGround(closure)) {
    edoxa_fatal("a new process cannot share the unbound variables of its goal: " + showTerm(closure));
  }
  closure = copyTerm(closure);
  CtxNode *Ctx = ctxGround() && NumWorkers == 1 ? self()->ctx : copyCtx();
  Proc *P = newProc(ProcStack, nullptr);
  P->closure = closure;
  P->ctx = Ctx;
  P->scope = self()->scope;
  return P;
}

void spawnClosure(edoxaTerm *closure) { launch(closureProc(closure)); }

edoxaTerm *startProcess(edoxaTerm *closure) {
  ProcInfo *I = (ProcInfo *)edoxa_alloc(sizeof(ProcInfo)); // all zero
  I->parent = self()->scope;
  static std::atomic<int64_t> Counter{0};
  edoxaTerm *H = newHandle(HD_PROCESS, ++Counter, I);
  Proc *P = closureProc(closure);
  P->scope = P->info = I;
  launch(P);
  return H;
}

extern "C" void *edoxa_par_spawn(int64_t (*fn)(void *), void *frame, int32_t n, edoxaTerm **shared) {
  bool Own = NumWorkers > 1 && ctxGround();
  for (int32_t i = 0; i < n && Own; ++i) {
    Own = isGround(shared[i]);
  }
  Proc *Me = self();
  Proc *P = newProc(ProcStack, Own ? nullptr : Me->group);
  P->fn = fn;
  P->frame = frame;
  P->ctx = Me->ctx;
  P->trace.top = Me->trace.top;
  P->scope = Me->scope;
  P->parent = Me;
  {
    Guard G(Me->joinLock);
    Me->children.push_back(P);
    if (Me->childFailed) {
      cancelOne(P);
    }
  }
  launch(P);
  return P;
}

// Wait for a conjunct, and tell the others to stop if this process has been
// cancelled. They use its stack, so it must wait for them in any case.
static void joinChild(Proc *P) {
  Proc *Me = self();
  for (;;) {
    Me->joinLock.lock();
    if (P->done) {
      Me->joining = nullptr;
      Me->children.erase(std::find(Me->children.begin(), Me->children.end(), P));
      Me->joinLock.unlock();
      break;
    }
    if (Me->cancelled) {
      for (Proc *C : Me->children) {
        cancelOne(C);
      }
    }
    bool told = Me->cancelled;
    Me->joining = P;
    bool last = beginWait(Me, false, told);
    Me->joinLock.unlock();
    if (last) {
      quiescent();
    }
    endWait(Me);
  }
  // Its bindings are now this process's to undo
  for (TrailEntry &E : P->trail.entries) {
    Me->trail.push(E.var);
  }
  if (P->trail.delayed && P->outcome == Outcome::Finished) {
    joinDelayed(P->trail);
  }
  removeProc(P);
}

// The last join returns whether all the conjuncts succeeded
extern "C" int32_t edoxa_par_join(void *handle) {
  joinChild((Proc *)handle);
  Proc *Me = self();
  if (!Me->children.empty()) {
    return 1;
  }
  checkCancelled();
  bool ok = !Me->childFailed;
  Me->childFailed = false;
  if (!Me->childError.empty()) {
    std::string error;
    error.swap(Me->childError);
    edoxa_fatal(error);
  }
  // also its own: the conjuncts may have bound their variables
  Me->trail.wake |= Me->trail.delayed != nullptr;
  return ok && (!edoxa_delayed || resumeDelayed());
}

static void sendLetter(edoxaTerm *chan, edoxaTerm *msg);

// The running process ends. What is left on its stack is simply dropped.
[[noreturn]] static void endProcess(Outcome o, const std::string &reason, bool isError) {
  Proc *P = self();
  P->ending = true;
  P->outcome = o;
  P->reason = reason;
  P->isError = isError;
  while (!P->children.empty()) {
    {
      Guard G(P->joinLock);
      for (Proc *C : P->children) {
        cancelOne(C);
      }
    }
    joinChild(P->children.back());
  }
  if (ProcInfo *I = P->info) {
    edoxaTerm *t;
    if (o == Outcome::Failed) {
      edoxaTerm *m = edoxa_string(reason.c_str());
      t = structOf(EDOXA_CTOR("failed", 1), 1, &m);
    } else {
      t = edoxa_atom(o == Outcome::Finished ? "finished" : "cancelled", o == Outcome::Finished ? 0 : 2);
    }
    Watcher *W;
    {
      Guard G(I->lock);
      I->outcome = t;
      I->ended = true;
      W = I->watchers;
      I->watchers = nullptr;
      if (o == Outcome::Failed && !W) {
        Guard F(FailuresLock);
        Failures.push_back({I, P->id, reason});
      }
    }
    for (; W; W = W->next) {
      sendLetter(W->chan, t);
    }
  } else if (o == Outcome::Failed && !P->parent) {
    reportFailure(P->id, reason); // spawned: it cannot be watched
  }
  leave(P, After::End);
  __builtin_unreachable();
}

// On the stack of the scheduling loop, after the last process ran
static void finishProc(Proc *P) {
  if (P->mainProc) {
    MainDone = true;
    fflush(stdout);
  }
#ifdef EDOXA_TSAN
  __tsan_destroy_fiber(P->fiber);
#endif
  // the collector reads the stack of every process in the list
  P->sp = nullptr;
  freeStack(P->stack);
  P->closure = nullptr;
  P->ctx = nullptr;
  P->tailArgs = nullptr;
  P->trace.top = nullptr;
  if (!P->parent) {
    P->trail.delayed = nullptr;
  }
  P->offers = nullptr;
  P->received = nullptr;
  releaseGroup(P->group);
  if (Proc *Parent = P->parent) {
    bool wake;
    {
      Guard G(Parent->joinLock);
      if (P->outcome == Outcome::Failed) {
        // the conjunction fails: the others are not needed
        Parent->childFailed = true;
        if (P->isError && Parent->childError.empty()) {
          Parent->childError = P->reason;
        }
        for (Proc *C : Parent->children) {
          if (C != P && !C->done) {
            cancelOne(C);
          }
        }
      }
      P->done = true; // the parent may delete it as soon as the lock is free
      wake = Parent->joining == P && claim(Parent);
    }
    if (wake) {
      makeReady(Parent);
    }
  } else {
    removeProc(P);
  }
  if (countBusy(-1) == 0) {
    quiescent();
  }
}

[[noreturn]] void stopProcess() { endProcess(Outcome::Finished, "", false); }

edoxaTerm *newHandle(HandleKind kind, int64_t id, void *object) {
  edoxaTerm *t = (edoxaTerm *)heapAlloc(H_CELL, offsetof(edoxaTerm, xargs));
  memset(t, 0, offsetof(edoxaTerm, xargs));
  t->tag = T_HANDLE;
  t->cid = kind;
  t->i = id;
  t->cname = (const char *)object;
  return t;
}

static ProcInfo *infoOf(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_HANDLE || t->ctor() != HD_PROCESS) {
    edoxa_fatal("not a process: " + showTerm(t));
  }
  return (ProcInfo *)t->name();
}

void watchProcess(edoxaTerm *process, edoxaTerm *chan) {
  ProcInfo *I = infoOf(process);
  Watcher *W = (Watcher *)edoxa_alloc(sizeof(Watcher));
  W->chan = deref(chan);
  bool ended;
  {
    Guard G(I->lock);
    ended = I->ended;
    if (!ended) {
      Watcher **At = &I->watchers;
      while (*At) {
        At = &(*At)->next;
      }
      *At = W;
    } else {
      Guard F(FailuresLock);
      Failures.erase(std::remove_if(Failures.begin(), Failures.end(), [&](const Failure &X) { return X.info == I; }),
                     Failures.end());
    }
  }
  if (ended) {
    sendLetter(W->chan, I->outcome);
  }
}

void cancelProcess(edoxaTerm *process) {
  ProcInfo *I = infoOf(process);
  I->cancelled = true;
  {
    std::lock_guard<std::mutex> L(ProcsMu);
    for (Proc *P = Procs; P; P = P->next) {
      for (ProcInfo *S = P->scope; S; S = S->parent) {
        if (S == I) {
          cancelOne(P);
          break;
        }
      }
    }
  }
  checkCancelled();
}

bool cancelPending() { return CancelPending.load(std::memory_order_relaxed) > 0; }

// ---------------------------------------------------------------------------
// The scheduling loop of a worker

static Proc *nextProc(Machine *M) {
  for (int tries = 0;; ++tries) {
    if (GcWanted) {
      leaveHeap();
      enterHeap();
    }
    if (Proc *P = popReady(M)) {
      return P;
    }
    if (NumWorkers > 1) {
      static std::atomic<unsigned> Start{0};
      // The only ready process of a worker that is busy communicating will
      // run there at once: take it only if it is still there after a while
      unsigned s = Start.fetch_add(1, std::memory_order_relaxed);
      for (int i = 0; i < NumWorkers; ++i) {
        if (Proc *P = popReady(Machines[(s + (unsigned)i) % (unsigned)NumWorkers], tries < 20)) {
          return P;
        }
      }
      if (tries <= 20) {
        sched_yield();
        continue;
      }
    }
    leaveHeap();
    {
      std::unique_lock<std::mutex> L(IdleMu);
      ++Sleepers;
      IdleCv.wait(L, [] { return Queued > 0; });
      --Sleepers;
    }
    enterHeap();
    tries = 0;
  }
}

static void installOverflowHandler();

static void workerLoop(Machine *M) {
  Here = M;
  heapSetWorker(M);
  installOverflowHandler();
  if (Profiling) {
    profileThread();
  }
#ifdef EDOXA_TSAN
  M->fiber = __tsan_get_current_fiber();
#endif
  enterHeap();
  for (;;) {
    Proc *P = nextProc(M);
    P->parkLock.lock(); // wait until it has left its stack
    P->parkLock.unlock();
    M->budget = Quantum ? Quantum : INT64_MAX;
    M->current = P;
    bool main = P->mainProc;
    if (main) {
      std::swap(M->serial, P->serial);
    }
#ifdef EDOXA_TSAN
    __tsan_switch_to_fiber(P->fiber, 0);
#endif
    edoxa_site = P->trace.site; // a single variable: kept by each process
    edoxa_switch(&M->schedSp, P->sp);
    P->trace.site = edoxa_site;
    M->current = nullptr;
    if (main) {
      std::swap(M->serial, P->serial);
    }
    Group *G = P->group;
    switch (M->after) {
    case After::Nothing:
      P->parkLock.unlock(); // it may be resumed, and end, from here on
      if (NumWorkers > 1) {
        releaseGroup(G);
      }
      break;
    case After::Yield:
      P->parkLock.unlock();
      releaseGroup(G);
      queueProc(P);
      break;
    case After::End:
      finishProc(P);
      break;
    }
  }
}

// A process that runs out of stack touches the guard page below it
static void onFault(int sig, siginfo_t *info, void *) {
  Machine *M = Here;
  Proc *P = M ? M->current : nullptr;
  char *a = (char *)info->si_addr;
  if (P && a >= P->stack.lo && a < P->stack.lo + guardSize() + 65536) {
    static const char Msg[] = "Edoxa runtime error: stack overflow: the recursion is too deep (--stack-mb sets the "
                              "stack of a process)\n";
    if (write(2, Msg, sizeof Msg - 1) < 0) {
    }
    _exit(1);
  }
  signal(sig, SIG_DFL); // the fault happens again
}

static void installOverflowHandler() {
  stack_t S{};
  S.ss_size = 65536;
  S.ss_sp = malloc(S.ss_size);
  sigaltstack(&S, nullptr);
  struct sigaction A {};
  A.sa_sigaction = onFault;
  A.sa_flags = SA_SIGINFO | SA_ONSTACK;
  sigaction(SIGSEGV, &A, nullptr);
  sigaction(SIGBUS, &A, nullptr);
}

// ---------------------------------------------------------------------------
// Channels and guarded choice

edoxaTerm *newChannel(int64_t capacity) {
  static std::atomic<int64_t> Counter{0};
  Channel *C = (Channel *)edoxa_alloc(sizeof(Channel)); // all zero: open, empty
  C->capacity = capacity;
  edoxaTerm *t = (edoxaTerm *)heapAlloc(H_CELL, offsetof(edoxaTerm, xargs));
  memset(t, 0, offsetof(edoxaTerm, xargs));
  t->tag = T_CHAN;
  t->chan = C;
  t->i = ++Counter;
  return t;
}

static Channel *chanOf(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_CHAN) {
    edoxa_fatal("select/send/receive on a value that is not a channel");
  }
  return t->chan;
}

// The lock of the channel is held in the functions below

static void enqueue(Offer *O) {
  Queue &Q = O->chan->q[O->kind];
  O->next = nullptr;
  O->prev = Q.last;
  (Q.last ? Q.last->next : Q.first) = O;
  Q.last = O;
  O->queued = true;
}

static void dequeue(Offer *O) {
  Queue &Q = O->chan->q[O->kind];
  (O->prev ? O->prev->next : Q.first) = O->next;
  (O->next ? O->next->prev : Q.last) = O->prev;
  O->prev = O->next = nullptr;
  O->queued = false;
}

// The first offer whose process still waits, or a buffered message
static Offer *firstLive(Queue &Q) {
  while (Offer *O = Q.first) {
    if (!O->owner || O->owner->state == WAITING) {
      return O;
    }
    dequeue(O); // another offer of its choice fired
  }
  return nullptr;
}

// Take the message of the offer O. Woken processes are added to wake.
static bool take(Channel *C, Offer *O, edoxaTerm *&msg, std::vector<Proc *> &wake) {
  if (O->owner) {
    if (!claim(O->owner)) {
      return false;
    }
    O->owner->fired = O->index;
    wake.push_back(O->owner);
    msg = O->msg;
    dequeue(O);
    return true;
  }
  msg = O->msg;
  dequeue(O);
  --C->buffered;
  // there is room for the message of a process that waits to send
  for (Offer *S = C->q[1].first; S && C->buffered < C->capacity;) {
    Offer *Next = S->next;
    if (S->owner) {
      if (claim(S->owner)) {
        S->owner->fired = S->index;
        wake.push_back(S->owner);
        S->owner = nullptr; // now it is a buffered message
        ++C->buffered;
      } else {
        dequeue(S);
      }
    }
    S = Next;
  }
  return true;
}

// Give msg to the first receiver that waits
static bool give(Channel *C, edoxaTerm *msg, std::vector<Proc *> &wake) {
  while (Offer *O = firstLive(C->q[0])) {
    if (claim(O->owner)) {
      O->owner->fired = O->index;
      O->owner->received = msg;
      wake.push_back(O->owner);
      dequeue(O);
      return true;
    }
  }
  return false;
}

static void wakeAll(const std::vector<Proc *> &wake) {
  for (Proc *P : wake) {
    makeReady(P);
  }
}

// Send without waiting, whatever the capacity
static void sendLetter(edoxaTerm *chan, edoxaTerm *msg) {
  Channel *C = chanOf(chan);
  Offer *O = (Offer *)edoxa_alloc(sizeof(Offer));
  O->chan = C;
  O->kind = 1;
  O->msg = msg;
  std::vector<Proc *> wake;
  {
    Guard G(C->lock);
    if (!C->closed && !give(C, msg, wake)) {
      enqueue(O);
      ++C->buffered;
    }
  }
  wakeAll(wake);
}

void takeLetter(edoxaTerm *chan) {
  Channel *C = chanOf(chan);
  std::vector<Proc *> wake;
  edoxaTerm *msg;
  {
    Guard G(C->lock);
    while (Offer *O = firstLive(C->q[1])) {
      if (take(C, O, msg, wake)) {
        break;
      }
    }
  }
  wakeAll(wake);
}

void closeChannel(edoxaTerm *chan) {
  Channel *C = chanOf(chan);
  std::vector<Proc *> wake;
  {
    Guard G(C->lock);
    C->closed = true;
    for (Queue &Q : C->q) {
      for (Offer *O = Q.first; O;) {
        Offer *Next = O->next;
        if (O->owner) {
          if (claim(O->owner)) {
            O->owner->fired = RETRY;
            wake.push_back(O->owner);
          }
          dequeue(O);
        }
        O = Next;
      }
    }
  }
  wakeAll(wake);
}

// kinds: 0 receive, 1 send, 2 tau, 3 after (msgs[i]: milliseconds). Returns the
// branch that fired, or -1 if every branch receives on a channel that is
// closed and empty.
extern "C" int32_t edoxa_select(int32_t n, int32_t *kinds, edoxaTerm **chans, edoxaTerm **msgs) {
  checkCancelled();
  Proc *P = self();
  Offer *Os = (Offer *)edoxa_alloc(sizeof(Offer) * (size_t)(n ? n : 1));
  std::vector<Channel *> locks;
  int timer = -1;
  int64_t ms = 0;
  for (int32_t i = 0; i < n; ++i) {
    Os[i].kind = kinds[i];
    Os[i].index = i;
    if (kinds[i] < 2) {
      Os[i].chan = chanOf(chans[i]);
      locks.push_back(Os[i].chan);
    }
    if (kinds[i] == 1) {
      if (!isGround(msgs[i])) {
        edoxa_fatal("a message sent on a channel must be ground");
      }
      edoxaTerm *m = copyTerm(msgs[i]);
      Os[i].msg = m;
    }
    if (kinds[i] == 3) {
      edoxaTerm *t = deref(msgs[i]);
      if (t->tag != T_INT) {
        edoxa_fatal("after needs a number of milliseconds, found " + showTerm(t));
      }
      if (timer < 0 || t->i < ms) {
        timer = i;
        ms = t->i;
      }
    }
  }
  Clock::time_point deadline;
  if (timer >= 0) {
    deadline = Clock::now() + std::chrono::milliseconds(std::min<int64_t>(ms, (int64_t)1 << 40));
  }
  std::sort(locks.begin(), locks.end());
  locks.erase(std::unique(locks.begin(), locks.end()), locks.end());
  auto lockAll = [&] {
    for (Channel *C : locks) {
      C->lock.lock();
    }
  };
  auto unlockAll = [&] {
    for (Channel *C : locks) {
      C->lock.unlock();
    }
  };

  std::vector<int> enabled;
  std::vector<Proc *> wake;
  int Fired = -1;
  edoxaTerm *Received = nullptr;
  bool expired = timer >= 0 && ms <= 0;
  while (Fired < 0) {
    checkCancelled();
    lockAll();
    for (;;) {
      // Branches that can fire now; a channel's partners are served in order
      enabled.clear();
      bool hope = n == 0 || timer >= 0, sendsToClosed = false;
      for (int32_t i = 0; i < n; ++i) {
        Channel *C = Os[i].chan;
        if (kinds[i] == 2) {
          enabled.push_back(i);
        } else if (kinds[i] == 0) {
          hope |= !C->closed;
          if (firstLive(C->q[1])) {
            enabled.push_back(i);
          }
        } else if (kinds[i] == 1) {
          hope = true;
          sendsToClosed |= C->closed;
          if (firstLive(C->q[0]) || C->buffered < C->capacity) {
            enabled.push_back(i);
          }
        }
      }
      if (sendsToClosed) {
        unlockAll();
        edoxa_fatal("send on a closed channel");
      }
      if (enabled.empty()) {
        if (!hope) {
          unlockAll();
          return -1;
        }
        break;
      }
      size_t pick = 0;
      if (RtSeed) {
        std::lock_guard<std::mutex> L(RngMu);
        pick = Rng() % enabled.size();
      } else if (TakeTurns) {
        pick = P->turn++ % enabled.size();
      }
      int i = enabled[pick];
      Channel *C = Os[i].chan;
      bool ok = true;
      if (kinds[i] == 0) {
        Offer *O = firstLive(C->q[1]);
        ok = O && take(C, O, Received, wake);
      } else if (kinds[i] == 1 && !give(C, Os[i].msg, wake)) {
        ok = C->buffered < C->capacity;
        if (ok) {
          // before the processes that wait to send there are none: the buffer
          // has room
          enqueue(&Os[i]);
          ++C->buffered;
        }
      }
      if (ok) {
        Fired = i;
        break;
      }
    }
    if (Fired >= 0) {
      unlockAll();
      wakeAll(wake);
      break;
    }
    if (expired) {
      unlockAll();
      Fired = timer;
      break;
    }

    // Offer every branch and wait (n = 0: the inactive process)
    P->offers = Os;
    P->numOffers = n;
    bool last = beginWait(P, timer >= 0);
    for (int32_t i = 0; i < n; ++i) {
      if (kinds[i] == 1 || (kinds[i] == 0 && !Os[i].chan->closed)) {
        Os[i].owner = P;
        enqueue(&Os[i]);
      }
    }
    unlockAll();
    TimerKey key;
    if (timer >= 0) {
      key = addTimer(P, deadline, timer);
    }
    if (last && !P->cancelled) {
      quiescent();
    }
    endWait(P);
    if (timer >= 0) {
      std::lock_guard<std::mutex> L(PollMu);
      Timers.erase(key);
    }
    lockAll();
    for (int32_t i = 0; i < n; ++i) {
      if (Os[i].owner == P) { // not a buffered message
        if (Os[i].queued) {
          dequeue(&Os[i]);
        }
        Os[i].owner = nullptr;
      }
    }
    unlockAll();
    P->offers = nullptr;
    P->numOffers = 0;
    checkCancelled();
    Fired = P->fired;
    Received = P->received;
    P->received = nullptr;
  }
  if (kinds[Fired] == 0) {
    // A private name may leave the scope of its pi through a channel: the
    // variable is bound whatever its stamp
    edoxaTerm *m = deref(msgs[Fired]);
    if (m->tag == T_REF) {
      bindRaw(m, Received);
    } else if (!edoxa_unify(m, Received)) {
      edoxa_fatal("received message does not match");
    }
  }
  return Fired;
}

// ---------------------------------------------------------------------------
// Program start-up

static void runtimeUsage(const char *Bad) {
  fprintf(stderr,
          "bad runtime option %s\n"
          "options of every Edoxa program (the others, and those after --, go to the program):\n"
          "  --seed N          choose among enabled branches at random\n"
          "  --quantum N       preempt a process after N steps (default 1000000; 0: never)\n"
          "  --workers N       run up to N processes in parallel\n"
          "  --heap-mb N       limit the heap\n"
          "  --stack-mb N      the stack of a process (default 64; main: at least 1024)\n"
          "  --gc-stats        report collections at the end\n"
          "  --gc-full         mark everything at every collection (no minor ones)\n"
          "  --report-blocked  report the processes that are blocked at the end\n"
          "  --trace           report calls, exits, redos and failures of the program's\n"
          "                    predicates (programs compiled with -g)\n"
          "  --trace=p,q/2     only of these predicates, which may be in the library\n"
          "  --trace-all       of all predicates\n"
          "  --debug           stop at those events and read commands from the terminal\n"
          "  --debug=FILE      read the commands from FILE\n"
          "  --profile         report where the time went and the calls of each predicate\n"
          "                    (programs compiled with -g)\n",
          Bad);
  exit(2);
}

extern "C" int edoxa_main(int argc, char **argv, edoxaDirect main_proc) {
  for (int i = 1; i < argc; ++i) {
    std::string A = argv[i];
    auto number = [&]() -> long long {
      char *End = nullptr;
      long long V = i + 1 < argc ? strtoll(argv[i + 1], &End, 10) : -1;
      if (V < 0 || !End || *End || End == argv[i + 1]) {
        runtimeUsage(A.c_str());
      }
      ++i;
      return V;
    };
    if (A == "--seed") {
      RtSeed = (unsigned)number();
    } else if (A == "--quantum") {
      Quantum = number();
      TakeTurns = Quantum > 0;
    } else if (A == "--workers") {
      NumWorkers = (int)std::min<long long>(std::max<long long>(number(), 1), 1024);
    } else if (A == "--heap-mb") {
      HeapLimitMb = (size_t)number();
    } else if (A == "--stack-mb") {
      ProcStack = (size_t)std::max<long long>(number(), 1) << 20;
    } else if (A == "--gc-stats") {
      ReportGc = true;
    } else if (A == "--report-blocked") {
      ReportBlocked = true;
    } else if (A == "--profile") {
      Profiling = true;
    } else if (A == "--gc-stress") {
      GcStress = true; // for testing the collector
    } else if (A == "--gc-full") {
      GcFull = true; // no minor collections
    } else if (traceOption(A)) {
    } else if (A == "--") {
      ProgramArgs.insert(ProgramArgs.end(), argv + i + 1, argv + argc);
      break;
    } else {
      ProgramArgs.push_back(A);
    }
  }
  if (const char *S = getenv("EDOXA_STACK_MB")) {
    ProcStack = (size_t)std::max(atol(S), 1L) << 20;
  }
  MainStack = std::max(MainStack, ProcStack);
  if (RtSeed) {
    Rng.seed(RtSeed);
  }
  if (Debugging) {
    NumWorkers = 1; // see "The debugger" in tools.cpp
  }
  traceStart();
  setvbuf(stdout, nullptr, getenv("EDOXA_LINE_BUFFERED") ? _IOLBF : _IOFBF, 1 << 16); // set by debug/edoxa_lldb.py
  signal(SIGPIPE, SIG_IGN); // a write to a closed connection fails instead
  heapInit(NumWorkers);
  edoxa_polling = NumWorkers > 1; // else see countAlive
  for (int i = 0; i < NumWorkers; ++i) {
    Machine *M = new Machine;
    M->serial = NumWorkers == 1 ? 0 : (uint64_t)(i + 1) << 48;
    Machines.push_back(M);
  }
  Proc *P = newProc(MainStack, nullptr);
  P->mainProc = main_proc;
  launch(P);
  if (Profiling) {
    profileStart();
  }
  for (int i = 1; i < NumWorkers; ++i) {
    std::thread(workerLoop, Machines[i]).detach();
  }
  workerLoop(Machines[0]);
  return 0;
}
