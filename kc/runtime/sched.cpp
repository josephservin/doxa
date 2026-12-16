// Processes and channels: the pi-calculus layer of the K runtime.
//
// Every process (the main program, a spawned closure, a parallel conjunct)
// is a thread with its own C stack and trail, so a process can backtrack
// internally while others are suspended. Scheduling is cooperative: exactly
// one process runs at a time and control passes only when the running
// process blocks or ends, in FIFO order. Execution is therefore
// deterministic (a seed makes the choice among enabled branches random).
//
// Communication is synchronous (rendezvous), as in the pi-calculus:
//   x<v>.P | x(y).Q  -->  P | Q{v/y}
// select offers several prefixes at once and commits to one (guarded choice).

#include "rt.h"

#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <pthread.h>
#include <random>
#include <csetjmp>

unsigned RtSeed = 0;

struct Choice;

// An assumed clause (D => G): a closure for the predicate key
struct CtxNode {
  const char *key;
  KTerm *clause;
  CtxNode *next;
};

struct Proc {
  int id;
  std::condition_variable cv;
  std::vector<KTerm *> trail;
  bool done = false;
  std::vector<Proc *> joiners;
  // what to run
  KTerm *closure = nullptr;
  int64_t (*fn)(void *) = nullptr;
  void *frame = nullptr;
  KDirect mainProc = nullptr;
  // set when a select this process waits on fires
  Choice *waiting = nullptr;
  // the clauses assumed with =>, newest first
  CtxNode *ctx = nullptr;
  jmp_buf stopped;
};

struct Offer {
  Proc *proc;
  Choice *choice;
  int kind; // 0 receive, 1 send
  int index;
  KTerm *msg;
};

struct Choice {
  bool done = false;
  int fired = -1;
  KTerm *received = nullptr;
};

struct Channel {
  int id;
  std::deque<Offer *> senders, receivers;
};

static std::mutex Mu;
static std::condition_variable FinishCv;
static bool Finished = false;
static int ExitCode = 0;
static Proc *Current = nullptr;
static std::deque<Proc *> Ready;
static bool MainDone = false;
static int ProcCounter = 0;
static std::mt19937 Rng;
static size_t ProcStack = 64u << 20;
static size_t MainStack = 1024u << 20;

static thread_local Proc *Self = nullptr;
static std::vector<KTerm *> BootTrail;
static CtxNode *BootCtx = nullptr;

static CtxNode *&ctxRef() { return Self ? Self->ctx : BootCtx; }

// ---------------------------------------------------------------------------
// Assumptions: D => G adds the clauses D for the duration of G. The context is
// a persistent list, so saving and restoring it is a pointer copy.

extern "C" void *k_ctx_get(void) { return ctxRef(); }
extern "C" void k_ctx_set(void *c) { ctxRef() = (CtxNode *)c; }

extern "C" void k_assume(const char *key, KTerm *clause) {
  CtxNode *N = (CtxNode *)k_alloc(sizeof(CtxNode));
  N->key = key;
  N->clause = clause;
  N->next = ctxRef();
  ctxRef() = N;
}

// Try the assumed clauses for key, newest first
extern "C" int64_t k_assumed(const char *key, KTerm **args, int32_t n, KCont *k) {
  for (CtxNode *N = ctxRef(); N; N = N->next) {
    if (strcmp(N->key, key)) {
      continue;
    }
    int64_t mark = k_mark();
    int64_t st = k_call(N->clause, args, n, k);
    if (st) {
      return st;
    }
    k_undo(mark);
  }
  return 0;
}

// pi x\ G: a new constant, a term equal only to itself
extern "C" KTerm *k_fresh(void) {
  static int Counter = 0;
  char buf[32];
  snprintf(buf, sizeof buf, "c%d", ++Counter);
  return k_atom(strdup(buf), -1);
}

std::vector<KTerm *> &currentTrail() { return Self ? Self->trail : BootTrail; }

// ---------------------------------------------------------------------------
// Baton passing (called with Mu held)

static void finish(int code) {
  Finished = true;
  ExitCode = code;
  FinishCv.notify_all();
}

// Give control to the next ready process, or end the program
static void dispatchNext(std::unique_lock<std::mutex> &L) {
  if (!Ready.empty()) {
    Current = Ready.front();
    Ready.pop_front();
    Current->cv.notify_one();
    return;
  }
  Current = nullptr;
  if (MainDone) {
    finish(0);
  } else {
    fflush(stdout);
    fprintf(stderr, "Doxa runtime error: deadlock: every process is blocked\n");
    finish(1);
  }
}

// Wait until this process is scheduled again
static void waitTurn(std::unique_lock<std::mutex> &L) {
  Self->cv.wait(L, [] { return Current == Self || Finished; });
  if (Finished && Current != Self) {
    // the program is over; park this thread forever
    for (;;) {
      Self->cv.wait(L);
    }
  }
}

static void block(std::unique_lock<std::mutex> &L) {
  dispatchNext(L);
  waitTurn(L);
}

static void makeReady(Proc *P) { Ready.push_back(P); }

// ---------------------------------------------------------------------------
// Process threads

static void *procMain(void *arg) {
  Proc *P = (Proc *)arg;
  Self = P;
  {
    std::unique_lock<std::mutex> L(Mu);
    waitTurn(L);
  }
  bool ok = true;
  if (setjmp(P->stopped)) {
    ok = true; // the process called stop
  } else if (P->mainProc) {
    ok = P->mainProc(nullptr);
    if (!ok) {
      k_fatal("main failed");
    }
  } else if (P->closure) {
    ok = k_call_once(P->closure, nullptr, 0);
    if (!ok) {
      k_fatal("a spawned process failed");
    }
  } else if (P->fn) {
    ok = P->fn(P->frame) != 0;
    if (!ok) {
      k_fatal("a parallel conjunct failed");
    }
  }
  std::unique_lock<std::mutex> L(Mu);
  P->done = true;
  if (P->mainProc) {
    MainDone = true;
    fflush(stdout);
  }
  for (Proc *J : P->joiners) {
    makeReady(J);
  }
  dispatchNext(L);
  // This thread ends; its process is finished
  return nullptr;
}

static Proc *newProc(size_t stack) {
  Proc *P = new Proc;
  P->id = ++ProcCounter;
  pthread_attr_t A;
  pthread_attr_init(&A);
  pthread_attr_setstacksize(&A, stack);
  pthread_attr_setdetachstate(&A, PTHREAD_CREATE_DETACHED);
  pthread_t T;
  if (pthread_create(&T, &A, procMain, P)) {
    k_fatal("cannot create a process thread");
  }
  pthread_attr_destroy(&A);
  return P;
}

void spawnClosure(KTerm *closure) {
  closure = deref(closure);
  if (!isGround(closure)) {
    k_fatal("spawn: the process closure captures unbound variables");
  }
  std::unique_lock<std::mutex> L(Mu);
  Proc *P = newProc(ProcStack);
  P->closure = closure;
  P->ctx = ctxRef();
  makeReady(P);
}

extern "C" void *k_par_spawn(int64_t (*fn)(void *), void *frame) {
  std::unique_lock<std::mutex> L(Mu);
  Proc *P = newProc(ProcStack);
  P->fn = fn;
  P->frame = frame;
  P->ctx = ctxRef();
  makeReady(P);
  return P;
}

extern "C" void k_par_join(void *handle) {
  Proc *P = (Proc *)handle;
  std::unique_lock<std::mutex> L(Mu);
  if (!P->done) {
    P->joiners.push_back(Self);
    block(L);
  }
}

// ---------------------------------------------------------------------------
// Channels and guarded choice

// stop: the process ends (the inert process 0)
[[noreturn]] void stopProcess() {
  if (!Self) {
    exit(0);
  }
  longjmp(Self->stopped, 1);
}

KTerm *newChannel() {
  static int Counter = 0;
  KTerm *t = (KTerm *)k_alloc(sizeof(KTerm));
  memset(t, 0, sizeof(KTerm));
  t->tag = T_CHAN;
  t->chan = new Channel{++Counter};
  t->i = t->chan->id;
  return t;
}

static bool live(Offer *O) { return !O->choice->done; }

static Offer *partner(Channel *C, bool wantSender, Choice *mine) {
  std::deque<Offer *> &Q = wantSender ? C->senders : C->receivers;
  while (!Q.empty() && !live(Q.front())) {
    Q.pop_front();
  }
  for (Offer *O : Q) {
    if (live(O) && O->choice != mine) {
      return O;
    }
  }
  return nullptr;
}

static Channel *chanOf(KTerm *t) {
  t = deref(t);
  if (t->tag != T_CHAN) {
    k_fatal("select/send/receive on a value that is not a channel");
  }
  return t->chan;
}

extern "C" int32_t k_select(int32_t n, int32_t *kinds, KTerm **chans, KTerm **msgs) {
  for (int32_t i = 0; i < n; ++i) {
    if (kinds[i] == 1 && !isGround(msgs[i])) {
      k_fatal("a message sent on a channel must be ground");
    }
  }
  std::unique_lock<std::mutex> L(Mu);
  Choice *Ch = new Choice;

  // Branches that can fire now
  std::vector<std::pair<int, Offer *>> Enabled;
  for (int32_t i = 0; i < n; ++i) {
    if (kinds[i] == 2) {
      Enabled.push_back({i, nullptr});
    } else if (Offer *O = partner(chanOf(chans[i]), kinds[i] == 0, Ch)) {
      Enabled.push_back({i, O});
    }
  }
  KTerm *Received = nullptr;
  int Fired;
  if (!Enabled.empty()) {
    auto &E = Enabled[RtSeed ? Rng() % Enabled.size() : 0];
    Fired = E.first;
    Ch->done = true;
    if (Offer *O = E.second) {
      O->choice->done = true;
      O->choice->fired = O->index;
      if (kinds[Fired] == 1) {
        O->choice->received = copyTerm(msgs[Fired]);
      } else {
        Received = O->msg;
      }
      makeReady(O->proc);
    }
  } else {
    // Offer every branch and wait
    for (int32_t i = 0; i < n; ++i) {
      Channel *C = chanOf(chans[i]);
      Offer *O = new Offer{Self, Ch, kinds[i], i, kinds[i] == 1 ? copyTerm(msgs[i]) : nullptr};
      (kinds[i] == 1 ? C->senders : C->receivers).push_back(O);
    }
    if (n == 0) {
      // select with no branches: the inactive process 0
    }
    block(L);
    Fired = Ch->fired;
    Received = Ch->received;
  }
  L.unlock();
  if (kinds[Fired] == 0 && !k_unify(msgs[Fired], Received)) {
    k_fatal("received message does not match");
  }
  return Fired;
}

// ---------------------------------------------------------------------------
// Program start-up

extern "C" int k_main(int argc, char **argv, KDirect main_proc) {
  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--seed") && i + 1 < argc) {
      RtSeed = (unsigned)strtoul(argv[++i], nullptr, 10);
    }
  }
  if (const char *S = getenv("K_STACK_MB")) {
    ProcStack = (size_t)atol(S) << 20;
  }
  if (RtSeed) {
    Rng.seed(RtSeed);
  }
  setvbuf(stdout, nullptr, _IOFBF, 1 << 16);
  std::unique_lock<std::mutex> L(Mu);
  Proc *P = newProc(MainStack);
  P->mainProc = main_proc;
  Current = P;
  P->cv.notify_one();
  FinishCv.wait(L, [] { return Finished; });
  fflush(stdout);
  return ExitCode;
}
