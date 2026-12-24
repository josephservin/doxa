// The tracer and the profiler.
//
// The tracer reports when a predicate is called, succeeds (exit), is asked for
// another solution (redo) and fails. Programs compiled with edoxac -g call it for
// the predicates that --trace switches on.
//
// A predicate that may have several solutions runs the rest of the program in
// its continuation, so edoxa_trace_call sees all four events. One with at most one
// solution may end in a jump to another (edoxa_tail), and both end together: its
// open calls form a list, which edoxa_run closes.
//
// The field `on` of a predicate that is switched on is its number plus one, so
// the profiler can count without a search; Reported says which of them the
// tracer reports. With --profile all are switched on, and the boxes of the open
// calls are the stack that a sample looks at.
//
// The debugger (--debug) stops at the same four events and reads commands: see
// "The debugger" below.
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
const edoxaSite *edoxa_site = nullptr;
bool TraceSilent = false; // only the profiler is on: nothing is reported

static edoxaTraceInfo **Infos = nullptr;
static int32_t NumInfos = 0;
static std::vector<bool> Reported;
static bool TraceProgram = false, TraceAll = false, TraceAny = false, TraceLoc = false;
static std::string TraceNames;
static std::atomic<uint64_t> CallCounter{0};
static std::atomic<uint64_t> *Calls = nullptr; // of each predicate, with --profile

extern "C" void edoxa_traceable(edoxaTraceInfo **infos, int32_t n) {
  Infos = infos;
  NumInfos = n;
}

// The debugger, below
bool Debugging = false;
static bool DebugJson = false;
static int DebugInFd = -1, DebugOutFd = -1;
static std::string DebugInput; // a file of commands; "" for the terminal
static bool debugStops(const char *port, const TraceBox *b);
static void debugPrompt(const char *port, const TraceBox *b);

// The predicates whose name is `name`, or name/arity
static std::vector<int32_t> predicatesNamed(const std::string &name) {
  std::vector<int32_t> found;
  for (int32_t i = 0; i < NumInfos; ++i) {
    edoxaTraceInfo *I = Infos[i];
    if (name == I->name || name == std::string(I->name) + "/" + std::to_string(I->arity)) {
      found.push_back(i);
    }
  }
  return found;
}

bool traceOption(const std::string &option) {
  if (option == "--debug" || option.rfind("--debug=", 0) == 0) {
    Debugging = Tracing = true;
    TraceProgram = true;
    DebugInput = option.size() > 7 ? option.substr(8) : "";
    return true;
  }
  if (option == "--debug-json" || option.rfind("--debug-json=", 0) == 0) {
    Debugging = Tracing = true;
    DebugJson = true;
    TraceProgram = true;
    TraceAll = true;
    if (option.size() > 13) {
      std::string fds = option.substr(13);
      size_t comma = fds.find(',');
      if (comma != std::string::npos) {
        DebugInFd = std::atoi(fds.substr(0, comma).c_str());
        DebugOutFd = std::atoi(fds.substr(comma + 1).c_str());
      }
    }
    return true;
  }
  if (option == "--trace") {
    TraceProgram = true;
  } else if (option == "--trace-loc") {
    TraceProgram = TraceLoc = true;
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
  fprintf(stderr, "--%s: %s\n", Debugging ? "debug" : TraceAny ? "trace" : "profile", msg.c_str());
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
    badTrace("compile the program with edoxac -g");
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
    std::vector<int32_t> found = predicatesNamed(name);
    for (int32_t i : found) {
      Reported[(size_t)i] = true;
    }
    if (found.empty()) {
      badTrace("the program has no predicate " + name);
    }
  }
  if (Profiling) {
    Calls = new std::atomic<uint64_t>[(size_t)NumInfos]();
  }
  // the debugger may be asked to stop in any predicate, so all are followed
  for (int32_t i = 0; i < NumInfos; ++i) {
    Infos[i]->on = Profiling || Debugging || Reported[(size_t)i] ? i + 1 : 0;
  }
}

// To show an abstraction, the runtime evaluates it. The variables this makes
// are dropped, so their numbers are used again
template <class F> static auto quietly(F f) {
  TraceState &T = traceState();
  NoPreempt N;
  T.mute = true;
  uint64_t serial = currentWorker()->serial;
  auto r = f();
  currentWorker()->serial = serial;
  T.mute = false;
  return r;
}

static std::string traceLine(const char *port, const TraceBox *b, size_t MaxLine = 500) {
  std::string call = quietly([&] { return showCall(b->info, b->args); });
  if (call.size() > MaxLine) {
    size_t n = MaxLine;
    while (n && ((unsigned char)call[n] & 0xC0) == 0x80) {
      --n; // not within a character
    }
    call = call.substr(0, n) + " ...";
  }
  char head[48];
  snprintf(head, sizeof head, "%6llu %-5s", (unsigned long long)b->number, port);
  return processLabel() + head + std::string(2 * (size_t)(b->depth <= 20 ? b->depth - 1 : 20), ' ') + call + "\n";
}

// Where a call is in the source: the place of the call, or, if that is not
// known (main, a call from the runtime), where its predicate is declared
static std::string place(const TraceBox *b) {
  const char *file = b->site ? b->site->file : b->info->file;
  int32_t line = b->site ? b->site->line : b->info->line;
  return file && *file && line > 0 ? std::string(file) + ":" + std::to_string(line) : "";
}

// A line of the trace, with the place of the call at its end
static std::string placedLine(const char *port, const TraceBox *b, size_t MaxLine = 500) {
  std::string line = traceLine(port, b, MaxLine), at = place(b);
  if (!at.empty()) {
    line.insert(line.size() - 1, "   (" + at + ")");
  }
  return line;
}

static void report(const char *port, const TraceBox *b) {
  if (!Reported[(size_t)b->info->on - 1]) {
    return;
  }
  bool stop = Debugging && debugStops(port, b);
  if (!TraceAny && !stop) {
    return;
  }
  fflush(stdout); // what the program has written so far comes first
  if (stop && DebugJson) {
    debugPrompt(port, b);
    return;
  }
  std::string line = (stop || TraceLoc) ? placedLine(port, b) : traceLine(port, b);
  fwrite(line.data(), 1, line.size(), stderr);
  if (stop) {
    debugPrompt(port, b);
  }
}

static void open(TraceBox *b, edoxaTraceInfo *info, edoxaTerm **args) {
  TraceState &T = traceState();
  if (TraceSilent) { // the profiler needs only these
    b->parent = T.top;
    b->info = info;
  } else {
    // number and depth count the calls that are reported
    bool shown = Reported[(size_t)info->on - 1];
    *b = {T.top, info, args, edoxa_mark(), shown ? ++CallCounter : 0, (T.top ? T.top->depth : 0) + shown, edoxa_site};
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
  edoxa_undo(b->mark);
  report("fail", b);
}

extern "C" void edoxa_trace_enter(edoxaTraceInfo *info, edoxaTerm **args) {
  if (!traceState().mute) {
    open((TraceBox *)edoxa_alloc(sizeof(TraceBox)), info, args);
  }
}

void traceClose(TraceBox *base, bool ok) {
  TraceState &T = traceState();
  for (TraceBox *b = T.top; b != base; b = b->parent) {
    ok ? report("exit", b) : failed(b);
    T.top = b->parent;
  }
}

extern "C" int32_t edoxa_trace_foreign(edoxaTraceInfo *info, edoxaDirect proc, edoxaTerm **args) {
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
  edoxaCont *k;
};

static int64_t solution(void *env) {
  TracedCont *c = (TracedCont *)env;
  report("exit", &c->box);
  traceState().top = c->box.parent; // the rest of the caller
  int64_t mark = edoxa_mark();
  int64_t r = c->k->fn(c->k->env);
  if (!r) {
    edoxa_undo(mark);
    traceState().top = &c->box;
    report("redo", &c->box);
  }
  return r; // not 0: the caller wants no more solutions
}

extern "C" int64_t edoxa_trace_call(edoxaTraceInfo *info, edoxaProc proc, edoxaTerm **args, edoxaCont *k) {
  if (traceState().mute) {
    return proc(args, k);
  }
  TracedCont c;
  c.k = k;
  open(&c.box, info, args);
  edoxaCont mine = {solution, &c};
  int64_t r = proc(args, &mine);
  if (!r) {
    failed(&c.box);
  }
  traceState().top = c.box.parent;
  return r;
}

// ---------------------------------------------------------------------------
// The debugger (--debug): it stops at the events of the tracer and reads a
// command from the terminal, or from the file of --debug=FILE. It runs every
// process on one worker (see sched.cpp): while one waits for a command, no other
// runs, so none can wait for it to take part in a collection.

namespace {
enum class Mode { Step, Next, Out, Continue, Detached };
Mode DebugMode = Mode::Step;
int64_t TargetDepth = 0;       // next and out: stop at this depth or above
const TraceState *Target = nullptr; // in this process
std::vector<bool> Breaks;      // of each predicate
struct LineBreak {
  std::string file;
  int32_t line;
};
std::vector<LineBreak> LineBreaks;
FILE *DebugIn = nullptr;
FILE *DebugOut = nullptr;

std::string baseName(const std::string &p) {
  size_t s = p.find_last_of("/\\");
  return s == std::string::npos ? p : p.substr(s + 1);
}

bool sameFile(const std::string &actual, const std::string &want) {
  if (want.empty()) return true;
  if (actual == want) return true;
  return !actual.empty() && baseName(actual) == baseName(want);
}

bool parseLineSpec(const std::string &spec, std::string &file, int32_t &line) {
  size_t col = spec.rfind(':');
  if (col == std::string::npos || col + 1 >= spec.size()) return false;
  char *end = nullptr;
  long ln = std::strtol(spec.c_str() + col + 1, &end, 10);
  if (!end || *end != '\0' || ln <= 0) return false;
  file = spec.substr(0, col);
  line = (int32_t)ln;
  return true;
}

bool lineBreakAt(const char *file, int32_t line) {
  if (LineBreaks.empty() || line <= 0) return false;
  std::string f = file ? file : "";
  for (const auto &lb : LineBreaks) {
    if (lb.line == line && sameFile(f, lb.file)) return true;
  }
  return false;
}

void setLineBreak(const std::string &file, int32_t line, bool on) {
  for (auto it = LineBreaks.begin(); it != LineBreaks.end();) {
    if (it->line == line && sameFile(it->file, file)) {
      it = LineBreaks.erase(it);
    } else {
      ++it;
    }
  }
  if (on) {
    LineBreaks.push_back({file, line});
  }
}

std::string jsonEscape(const std::string &s) {
  std::string out = "\"";
  for (unsigned char c : s) {
    switch (c) {
    case '"':  out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    case '\b': out += "\\b"; break;
    case '\f': out += "\\f"; break;
    case '\n': out += "\\n"; break;
    case '\r': out += "\\r"; break;
    case '\t': out += "\\t"; break;
    default:
      if (c < 0x20) {
        char buf[8];
        snprintf(buf, sizeof buf, "\\u%04x", c);
        out += buf;
      } else {
        out.push_back((char)c);
      }
    }
  }
  out.push_back('"');
  return out;
}

void emitJson(const std::string &line) {
  if (!DebugOut) {
    DebugOut = DebugOutFd >= 0 ? fdopen(DebugOutFd, "w") : stderr;
    if (!DebugOut) {
      DebugOut = stderr;
    }
  }
  fwrite(line.data(), 1, line.size(), DebugOut);
  fputc('\n', DebugOut);
  fflush(DebugOut);
}

std::string jsonBreakpoints() {
  std::string s = "{\"event\":\"breakpoints\",\"names\":[";
  bool first = true;
  if (!Breaks.empty()) {
    for (int32_t i = 0; i < NumInfos; ++i) {
      if (Breaks[(size_t)i]) {
        if (!first) s += ",";
        first = false;
        s += jsonEscape(std::string(Infos[i]->name) + "/" + std::to_string(Infos[i]->arity));
      }
    }
  }
  for (const auto &lb : LineBreaks) {
    if (!first) s += ",";
    first = false;
    s += jsonEscape(lb.file + ":" + std::to_string(lb.line));
  }
  s += "]}";
  return s;
}

const char *boxFile(const TraceBox *b) {
  if (b->site && b->site->file) return b->site->file;
  return b->info && b->info->file ? b->info->file : "";
}
int32_t boxLine(const TraceBox *b) {
  if (b->site && b->site->line > 0) return b->site->line;
  return b->info ? b->info->line : 0;
}

const char *DebugHelp = "  s, step, (empty)  stop at the next event\n"
                        "  n, next           stop at the end of this call (exit or fail), skipping what it calls\n"
                        "  o, out            stop at the end of the call that made this one\n"
                        "  c, continue       run to the next breakpoint\n"
                        "  b NAME, break NAME  stop at every event of a predicate (NAME or NAME/ARITY)\n"
                        "  b, break          list the breakpoints\n"
                        "  d NAME, delete NAME  remove a breakpoint; d alone removes all\n"
                        "  bt, where         the open calls, this one first\n"
                        "  a, args           the arguments of this call, each in full\n"
                        "  p, print          this call again\n"
                        "  q, quit           end the program (exit status 1)\n"
                        "  h, help           this list\n"
                        "At the end of the commands of a file, the program runs on without stopping.\n";

void say(const std::string &s) { fwrite(s.data(), 1, s.size(), stderr); }

bool readCommand(std::string &line) {
  if (!DebugIn) {
    if (DebugJson) {
      DebugIn = DebugInFd >= 0 ? fdopen(DebugInFd, "r") : stdin;
    } else {
      DebugIn = DebugInput.empty() ? fopen("/dev/tty", "r") : fopen(DebugInput.c_str(), "r");
      if (!DebugIn && DebugInput.empty()) {
        DebugIn = stdin;
      }
    }
    if (!DebugIn) {
      say("--debug: cannot read " + DebugInput + ": " + strerror(errno) + "\n");
      exit(2);
    }
  }
  if (!DebugJson) {
    say("debug> ");
    fflush(stderr);
  }
  char buf[4096];
  if (!fgets(buf, sizeof buf, DebugIn)) {
    if (!DebugJson) {
      say(DebugInput.empty() ? "\n" : "(end of the commands)\n");
    }
    return false;
  }
  line = buf;
  while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
    line.pop_back();
  }
  if (!DebugJson && !DebugInput.empty()) {
    say(line + "\n"); // a transcript reads like a session at the terminal
  }
  return true;
}

void breakpoint(const std::string &name, bool on) {
  if (Breaks.empty()) {
    Breaks.assign((size_t)NumInfos, false);
  }
  if (name.empty()) {
    bool any = false;
    for (int32_t i = 0; i < NumInfos; ++i) {
      if (Breaks[(size_t)i]) {
        any = true;
        on ? say("  " + std::string(Infos[i]->name) + "/" + std::to_string(Infos[i]->arity) + "\n")
           : (void)(Breaks[(size_t)i] = false);
      }
    }
    for (const auto &lb : LineBreaks) {
      any = true;
      if (on) say("  " + lb.file + ":" + std::to_string(lb.line) + "\n");
    }
    if (!on) LineBreaks.clear();
    say(!any ? "no breakpoints\n" : on ? "" : "all breakpoints removed\n");
    return;
  }
  std::string lbFile;
  int32_t lbLine = 0;
  if (parseLineSpec(name, lbFile, lbLine)) {
    setLineBreak(lbFile, lbLine, on);
    say(std::string(on ? "breakpoint at " : "no breakpoint at ") + lbFile + ":" + std::to_string(lbLine) + "\n");
    return;
  }
  std::vector<int32_t> found = predicatesNamed(name);
  if (found.empty()) {
    say("the program has no predicate " + name + "\n");
    return;
  }
  for (int32_t i : found) {
    Breaks[(size_t)i] = on;
    if (on) {
      Reported[(size_t)i] = true; // a predicate of the library too
    }
    say(std::string(on ? "breakpoint at " : "no breakpoint at ") + Infos[i]->name + "/" + std::to_string(Infos[i]->arity) + "\n");
  }
}
} // namespace

static bool debugStops(const char *, const TraceBox *b) {
  if (DebugMode != Mode::Detached) {
    if (!Breaks.empty() && Breaks[(size_t)b->info->on - 1]) {
      return true;
    }
    if (lineBreakAt(boxFile(b), boxLine(b))) {
      return true;
    }
  }
  switch (DebugMode) {
  case Mode::Step:
    return true;
  case Mode::Next:
  case Mode::Out:
    return &traceState() == Target && b->depth <= TargetDepth;
  default:
    return false;
  }
}

static void debugPrompt(const char *port, const TraceBox *b) {
  if (DebugJson) {
    bool isBp = (!Breaks.empty() && Breaks[(size_t)b->info->on - 1]) || lineBreakAt(boxFile(b), boxLine(b));
    std::string reason = isBp ? "breakpoint" : "step";
    emitJson("{\"event\":\"stopped\",\"reason\":" + jsonEscape(reason)
             + ",\"port\":" + jsonEscape(port)
             + ",\"name\":" + jsonEscape(b->info->name)
             + ",\"arity\":" + std::to_string(b->info->arity)
             + ",\"func\":" + (b->info->func ? "true" : "false")
             + ",\"depth\":" + std::to_string(b->depth)
             + ",\"file\":" + jsonEscape(boxFile(b))
             + ",\"line\":" + std::to_string(boxLine(b)) + "}");
  }
  for (std::string line; readCommand(line);) {
    size_t sp = line.find(' ');
    std::string cmd = line.substr(0, sp), arg = sp == std::string::npos ? "" : line.substr(sp + 1);
    while (!arg.empty() && arg.back() == ' ') {
      arg.pop_back();
    }
    if (cmd.empty() || cmd == "s" || cmd == "step") {
      DebugMode = Mode::Step;
      return;
    }
    if (cmd == "n" || cmd == "next" || cmd == "o" || cmd == "out") {
      bool next = cmd[0] == 'n';
      DebugMode = next ? Mode::Next : Mode::Out;
      Target = &traceState();
      TargetDepth = next ? b->depth : b->depth - 1;
      return;
    }
    if (cmd == "c" || cmd == "continue") {
      DebugMode = Mode::Continue;
      return;
    }
    if (cmd == "b" || cmd == "break" || cmd == "d" || cmd == "delete") {
      if (DebugJson) {
        if (Breaks.empty()) Breaks.assign((size_t)NumInfos, false);
        bool on = cmd[0] == 'b';
        std::string lbFile;
        int32_t lbLine = 0;
        if (arg.empty() && !on) {
          Breaks.assign((size_t)NumInfos, false);
          LineBreaks.clear();
        } else if (parseLineSpec(arg, lbFile, lbLine)) {
          setLineBreak(lbFile, lbLine, on);
        } else if (!arg.empty()) {
          for (int32_t i : predicatesNamed(arg)) {
            Breaks[(size_t)i] = on;
            if (on) Reported[(size_t)i] = true;
          }
        }
        emitJson(jsonBreakpoints());
      } else {
        breakpoint(arg, cmd[0] == 'b');
      }
    } else if (cmd == "bt" || cmd == "where") {
      if (DebugJson) {
        std::string s = "{\"event\":\"frames\",\"frames\":[";
        bool first = true;
        int id = 0;
        for (const TraceBox *x = b; x; x = x->parent) {
          if (x->number) {
            if (!first) s += ",";
            first = false;
            std::string label = std::string(x->info->name) + "/" + std::to_string(x->info->arity);
            s += "{\"id\":" + std::to_string(id++)
               + ",\"name\":" + jsonEscape(label)
               + ",\"port\":" + jsonEscape(x == b ? port : "")
               + ",\"file\":" + jsonEscape(boxFile(x))
               + ",\"line\":" + std::to_string(boxLine(x)) + "}";
          }
        }
        s += "]}";
        emitJson(s);
      } else {
        for (const TraceBox *x = b; x; x = x->parent) {
          if (x->number) { // a call that the debugger follows
            say(placedLine(x == b ? port : "", x));
          }
        }
      }
    } else if (cmd == "a" || cmd == "args") {
      int32_t n = b->info->arity;
      if (DebugJson) {
        std::string s = "{\"event\":\"args\",\"args\":[";
        for (int32_t i = 0; i < n; ++i) {
          if (i) s += ",";
          std::string v = quietly([&] { return showTerm(b->args[i]); });
          std::string nm = b->info->func && i == n - 1 ? "=" : std::to_string(i + 1);
          s += "{\"name\":" + jsonEscape(nm) + ",\"value\":" + jsonEscape(v) + "}";
        }
        s += "]}";
        emitJson(s);
      } else {
        for (int32_t i = 0; i < n; ++i) {
          std::string v = quietly([&] { return showTerm(b->args[i]); });
          say("  " + std::string(b->info->func && i == n - 1 ? "=" : std::to_string(i + 1)) + "  " + v + "\n");
        }
      }
    } else if (cmd == "p" || cmd == "print") {
      say(placedLine(port, b, (size_t)-1));
    } else if (cmd == "q" || cmd == "quit") {
      fflush(stdout);
      if (DebugJson) {
        emitJson("{\"event\":\"exited\",\"exitCode\":1}");
      } else {
        say("quit\n");
      }
      std::_Exit(1);
    } else if (cmd == "h" || cmd == "help") {
      say(DebugHelp);
    } else if (DebugJson) {
      emitJson("{\"event\":\"error\",\"message\":" + jsonEscape("unknown command: " + cmd) + "}");
    } else {
      say("no command " + cmd + "; h lists them\n");
    }
  }
  DebugMode = Mode::Detached; // no more commands: run on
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
    const edoxaTraceInfo *I = Infos[i];
    snprintf(line, sizeof line, " %6.1f  %6.1f %12llu  %s/%d%s\n", pc(Self[i]), pc(Total[i]),
             (unsigned long long)Calls[i].load(), I->name, I->arity, I->library ? "  (library)" : "");
    out += line;
    ++shown;
  }
  fflush(stdout);
  fwrite(out.data(), 1, out.size(), stderr);
}
