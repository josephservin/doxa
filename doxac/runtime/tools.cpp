// The tracer: reports when a predicate is called, succeeds (exit), is asked for
// another solution (redo) and fails. Programs compiled with doxac -g call it for
// the predicates that --trace switches on.
//
// A predicate that may have several solutions runs the rest of the program in
// its continuation, so doxa_trace_call sees all four events. One with at most one
// solution may end in a jump to another (doxa_tail), and both end together: its
// open calls form a list, which doxa_run closes.
#include "rt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

bool Tracing = false;

static doxaTraceInfo **Infos = nullptr;
static int32_t NumInfos = 0;
static bool TraceProgram = false, TraceAll = false;
static std::string TraceNames;
static std::atomic<uint64_t> CallCounter{0};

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
  Tracing = true;
  return true;
}

[[noreturn]] static void badTrace(const std::string &msg) {
  fprintf(stderr, "--trace: %s\n", msg.c_str());
  exit(2);
}

void traceStart() {
  if (!Tracing) {
    return;
  }
  if (!Infos) {
    badTrace("compile the program with doxac -g");
  }
  for (int32_t i = 0; i < NumInfos; ++i) {
    Infos[i]->on = TraceAll || (TraceProgram && !Infos[i]->library);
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
        I->on = 1;
        found = true;
      }
    }
    if (!found) {
      badTrace("the program has no predicate " + name);
    }
  }
}

static void report(const char *port, const TraceBox *b) {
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
  std::string line = processLabel() + head + std::string(2 * (size_t)(b->depth < 20 ? b->depth : 20), ' ') + call + "\n";
  fflush(stdout); // what the program has written so far comes first
  fwrite(line.data(), 1, line.size(), stderr);
}

static void open(TraceBox *b, doxaTraceInfo *info, doxaTerm **args) {
  TraceState &T = traceState();
  *b = {T.top, info, args, doxa_mark(), ++CallCounter, T.top ? T.top->depth + 1 : 0};
  T.top = b;
  report("call", b);
}

// The bindings since the call are void; whoever tries the next clause would
// undo them anyway
static void failed(TraceBox *b) {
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

// Profiling: not implemented
bool Profiling = false;
void profileStart() {}
void profileReport() {}
