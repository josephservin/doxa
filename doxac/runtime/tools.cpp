// The tracer and the profiler.
//
// The tracer reports when a predicate is called, succeeds (exit), is asked for
// another solution (redo) and fails. Programs compiled with doxac -g call it for
// the predicates that --trace switches on.
//
// A predicate that may have several solutions runs the rest of the program in
// its continuation, so doxa_trace_call sees all four events. One with at most one
// solution may end in a jump to another (doxa_tail), and both end together: its
// open calls form a list, which doxa_run closes.
//
// The field `on` of a predicate that is switched on is its number plus one, so
// the profiler can count without a search; Reported says which of them the
// tracer reports. With --profile all are switched on, and the boxes of the open
// calls are the stack that a sample looks at.
#include "rt.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <pthread.h>
#include <thread>
#include <vector>

bool Tracing = false;
bool TraceSilent = false; // only the profiler is on: nothing is reported

static doxaTraceInfo **Infos = nullptr;
static int32_t NumInfos = 0;
static std::vector<bool> Reported;
static bool TraceProgram = false, TraceAll = false, TraceAny = false;
static std::string TraceNames;
static std::atomic<uint64_t> CallCounter{0};
static std::atomic<uint64_t> *Calls = nullptr; // of each predicate, with --profile

extern "C" void doxa_traceable(doxaTraceInfo **infos, int32_t n) {
  Infos = infos;
  NumInfos = n;
}

bool traceOption(const std::string &option) {
  if (option == "--trace") {
    TraceProgram = true;
  } else if (option == "--trace-all") {
    TraceAll = true;
  } else if (option.rfind("--trace=", 0) == 0) {
    TraceNames += option.substr(8) + ",";
  } else {
    return false;
  }
  Tracing = TraceAny = true;
  return true;
}

[[noreturn]] static void badTrace(const std::string &msg) {
  fprintf(stderr, "--%s: %s\n", TraceAny ? "trace" : "profile", msg.c_str());
  exit(2);
}

void traceStart() {
  if (Profiling) {
    Tracing = true;
    TraceSilent = !TraceAny;
  }
  if (!Tracing) {
    return;
  }
  if (!Infos) {
    badTrace("compile the program with doxac -g");
  }
  Reported.assign((size_t)NumInfos, false);
  for (int32_t i = 0; i < NumInfos; ++i) {
    Reported[(size_t)i] = TraceAll || (TraceProgram && !Infos[i]->library);
  }
  for (size_t from = 0, to; (to = TraceNames.find(',', from)) != std::string::npos; from = to + 1) {
    std::string name = TraceNames.substr(from, to - from);
    if (name.empty()) {
      continue;
    }
    bool found = false;
    for (int32_t i = 0; i < NumInfos; ++i) {
      doxaTraceInfo *I = Infos[i];
      if (name == I->name || name == std::string(I->name) + "/" + std::to_string(I->arity)) {
        Reported[(size_t)i] = true;
        found = true;
      }
    }
    if (!found) {
      badTrace("the program has no predicate " + name);
    }
  }
  if (Profiling) {
    Calls = new std::atomic<uint64_t>[(size_t)NumInfos]();
  }
  for (int32_t i = 0; i < NumInfos; ++i) {
    Infos[i]->on = Profiling || Reported[(size_t)i] ? i + 1 : 0;
  }
}

static void report(const char *port, const TraceBox *b) {
  if (!Reported[(size_t)b->info->on - 1]) {
    return;
  }
  const size_t MaxLine = 500;
  TraceState &T = traceState();
  std::string call;
  {
    // To show an abstraction, the runtime evaluates it. The variables this
    // makes are dropped, so their numbers are used again
    NoPreempt N;
    T.mute = true;
    uint64_t serial = currentWorker()->serial;
    call = showCall(b->info, b->args);
    currentWorker()->serial = serial;
    T.mute = false;
  }
  if (call.size() > MaxLine) {
    size_t n = MaxLine;
    while (n && ((unsigned char)call[n] & 0xC0) == 0x80) {
      --n; // not within a character
    }
    call = call.substr(0, n) + " ...";
  }
  char head[48];
  snprintf(head, sizeof head, "%6llu %-5s", (unsigned long long)b->number, port);
  std::string line = processLabel() + head + std::string(2 * (size_t)(b->depth <= 20 ? b->depth - 1 : 20), ' ') + call + "\n";
  fflush(stdout); // what the program has written so far comes first
  fwrite(line.data(), 1, line.size(), stderr);
}

static void open(TraceBox *b, doxaTraceInfo *info, doxaTerm **args) {
  TraceState &T = traceState();
  if (TraceSilent) { // the profiler needs only these
    b->parent = T.top;
    b->info = info;
  } else {
    // number and depth count the calls that are reported
    bool shown = Reported[(size_t)info->on - 1];
    *b = {T.top, info, args, doxa_mark(), shown ? ++CallCounter : 0, (T.top ? T.top->depth : 0) + shown};
  }
  if (Calls) {
    Calls[info->on - 1].fetch_add(1, std::memory_order_relaxed);
  }
  std::atomic_signal_fence(std::memory_order_release); // the box is whole before a sample sees it
  T.top = b;
  report("call", b);
}

// The bindings since the call are void; whoever tries the next clause would
// undo them anyway
static void failed(TraceBox *b) {
  if (TraceSilent) {
    return;
  }
  doxa_undo(b->mark);
  report("fail", b);
}

extern "C" void doxa_trace_enter(doxaTraceInfo *info, doxaTerm **args) {
  if (!traceState().mute) {
    open((TraceBox *)doxa_alloc(sizeof(TraceBox)), info, args);
  }
}

void traceClose(TraceBox *base, bool ok) {
  TraceState &T = traceState();
  for (TraceBox *b = T.top; b != base; b = b->parent) {
    ok ? report("exit", b) : failed(b);
    T.top = b->parent;
  }
}

extern "C" int32_t doxa_trace_foreign(doxaTraceInfo *info, doxaDirect proc, doxaTerm **args) {
  if (traceState().mute) {
    return proc(args);
  }
  TraceBox b;
  open(&b, info, args);
  int32_t r = proc(args);
  r ? report("exit", &b) : failed(&b);
  traceState().top = b.parent;
  return r;
}

struct TracedCont {
  TraceBox box;
  doxaCont *k;
};

static int64_t solution(void *env) {
  TracedCont *c = (TracedCont *)env;
  report("exit", &c->box);
  traceState().top = c->box.parent; // the rest of the caller
  int64_t mark = doxa_mark();
  int64_t r = c->k->fn(c->k->env);
  if (!r) {
    doxa_undo(mark);
    traceState().top = &c->box;
    report("redo", &c->box);
  }
  return r; // not 0: the caller wants no more solutions
}

extern "C" int64_t doxa_trace_call(doxaTraceInfo *info, doxaProc proc, doxaTerm **args, doxaCont *k) {
  if (traceState().mute) {
    return proc(args, k);
  }
  TracedCont c;
  c.k = k;
  open(&c.box, info, args);
  doxaCont mine = {solution, &c};
  int64_t r = proc(args, &mine);
  if (!r) {
    failed(&c.box);
  }
  traceState().top = c.box.parent;
  return r;
}

// ---------------------------------------------------------------------------
// The profiler (--profile): a thread interrupts every worker each millisecond,
// and the worker notes the predicate it is in (its time "self") and the open
// calls below it (their time "total": each predicate once per sample, however
// often it is open). Calls are counted by open.

bool Profiling = false;

namespace {
const int MaxThreads = 1024;
const int MaxWalk = 10000; // boxes looked at in one sample
std::atomic<int> NumThreads{0};
pthread_t Threads[MaxThreads];
uint64_t *Seen[MaxThreads]; // of each thread: the sample in which a predicate was counted
uint64_t Stamp[MaxThreads];
thread_local int Slot = -1;
std::atomic<uint64_t> *Self = nullptr, *Total = nullptr;
std::atomic<uint64_t> Busy{0}, Outside{0}, Cut{0};
std::atomic<bool> Stopped{false};
std::chrono::steady_clock::time_point Began;

void sample(int) {
  int saved = errno;
  int k = Slot;
  TraceBox *top;
  if (k >= 0 && !Stopped.load(std::memory_order_relaxed) && runningTop(&top)) {
    Busy.fetch_add(1, std::memory_order_relaxed);
    if (!top) {
      Outside.fetch_add(1, std::memory_order_relaxed);
    } else {
      uint64_t stamp = ++Stamp[k];
      Self[top->info->on - 1].fetch_add(1, std::memory_order_relaxed);
      int n = 0;
      for (TraceBox *b = top; b; b = b->parent) {
        if (++n > MaxWalk) {
          Cut.fetch_add(1, std::memory_order_relaxed);
          break;
        }
        int32_t i = b->info->on - 1;
        if (Seen[k][i] != stamp) {
          Seen[k][i] = stamp;
          Total[i].fetch_add(1, std::memory_order_relaxed);
        }
      }
    }
  }
  errno = saved;
}

void sampler() {
  while (!Stopped.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
    int n = NumThreads.load();
    for (int i = 0; i < n && !Stopped.load(); ++i) {
      pthread_kill(Threads[i], SIGPROF);
    }
  }
}
} // namespace

void profileStart() {
  Self = new std::atomic<uint64_t>[(size_t)NumInfos]();
  Total = new std::atomic<uint64_t>[(size_t)NumInfos]();
  struct sigaction sa = {};
  sa.sa_handler = sample;
  sa.sa_flags = SA_RESTART;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGPROF, &sa, nullptr);
  Began = std::chrono::steady_clock::now();
  std::thread(sampler).detach();
}

// A worker thread, before it runs processes
void profileThread() {
  int k = NumThreads.load();
  while (k < MaxThreads && !NumThreads.compare_exchange_weak(k, k + 1)) {
  }
  if (k >= MaxThreads) {
    return;
  }
  Seen[k] = new uint64_t[(size_t)std::max(NumInfos, 1)]();
  Threads[k] = pthread_self();
  Slot = k;
}

void profileReport() {
  Stopped = true;
  double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - Began).count();
  uint64_t busy = Busy.load();
  std::vector<int32_t> order;
  for (int32_t i = 0; i < NumInfos; ++i) {
    if (Calls[i] || Total[i]) {
      order.push_back(i);
    }
  }
  std::sort(order.begin(), order.end(), [](int32_t a, int32_t b) {
    return Self[a] != Self[b] ? Self[a] > Self[b] : Total[a] != Total[b] ? Total[a] > Total[b] : Calls[a] > Calls[b];
  });
  auto pc = [&](uint64_t n) { return busy ? 100.0 * (double)n / (double)busy : 0.0; };
  std::string out;
  char line[512];
  if (busy) {
    snprintf(line, sizeof line, "\nprofile: %.2f s, %llu samples, about one a millisecond (%.1f%% outside the predicates)\n",
             secs, (unsigned long long)busy, pc(Outside));
  } else {
    snprintf(line, sizeof line, "\nprofile: %.3f s, too short for a sample; the calls:\n", secs);
  }
  out += line;
  if (Cut) {
    snprintf(line, sizeof line, "  %llu samples looked at the innermost %d calls only\n", (unsigned long long)Cut.load(),
             MaxWalk);
    out += line;
  }
  out += "  self%  total%        calls  predicate\n";
  const size_t MaxRows = 40;
  size_t shown = 0;
  for (int32_t i : order) {
    if (shown == MaxRows) {
      snprintf(line, sizeof line, "  ... %zu more\n", order.size() - shown);
      out += line;
      break;
    }
    const doxaTraceInfo *I = Infos[i];
    snprintf(line, sizeof line, " %6.1f  %6.1f %12llu  %s/%d%s\n", pc(Self[i]), pc(Total[i]),
             (unsigned long long)Calls[i].load(), I->name, I->arity, I->library ? "  (library)" : "");
    out += line;
    ++shown;
  }
  fflush(stdout);
  fwrite(out.data(), 1, out.size(), stderr);
}
