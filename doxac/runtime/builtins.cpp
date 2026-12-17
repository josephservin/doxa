// Foreign procedures of the Doxa standard library (see lib/*.doxa, ":- pragma
// foreign_proc"). Each takes the argument vector and returns 1 on success,
// 0 on failure; a function's result is its last argument.
#include "rt.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unistd.h>

#define KFN extern "C" int32_t

static int64_t I(KTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    k_fatal(t->tag == T_REF ? "instantiation error: an int is needed, but the argument is an unbound variable"
                            : "expected an int, found " + showTerm(t));
  }
  return t->i;
}

static double F(KTerm *t) {
  t = deref(t);
  if (t->tag != T_FLOAT) {
    k_fatal(t->tag == T_REF ? "instantiation error: a real is needed, but the argument is an unbound variable"
                            : "expected a real, found " + showTerm(t));
  }
  return t->f;
}

static const char *S(KTerm *t) {
  t = deref(t);
  if (t->tag != T_STR) {
    k_fatal(t->tag == T_REF ? "instantiation error: a string is needed, but the argument is an unbound variable"
                            : "expected a string, found " + showTerm(t));
  }
  return t->name;
}

static int32_t retI(KTerm *out, int64_t v) { return k_unify(out, k_int(v)); }
static int32_t retF(KTerm *out, double v) { return k_unify(out, k_float(v)); }
static int32_t retS(KTerm *out, const std::string &v) { return k_unify(out, k_string(v.c_str())); }

// Standard order. While sorting moves the elements through memory that the
// collector does not scan, a second vector keeps them alive.
static void sortTerms(KVec &xs) {
  KVec keep(xs);
  std::stable_sort(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) < 0; });
  __asm__ volatile("" : : "r"(keep.data()) : "memory");
}

// ---------------------------------------------------------------------------
// builtin

KFN k_compare(KTerm **a) {
  int c = compareTerms(a[1], a[2]);
  const char *n = c < 0 ? "<" : c == 0 ? "=" : ">";
  return k_unify(a[0], k_atom(n, c < 0 ? 0 : c == 0 ? 1 : 2));
}
KFN k_std_lt(KTerm **a) { return compareTerms(a[0], a[1]) < 0; }
KFN k_std_gt(KTerm **a) { return compareTerms(a[0], a[1]) > 0; }
KFN k_std_le(KTerm **a) { return compareTerms(a[0], a[1]) <= 0; }
KFN k_std_ge(KTerm **a) { return compareTerms(a[0], a[1]) >= 0; }
KFN k_error(KTerm **a) { k_fatal(S(a[0])); }

// ---------------------------------------------------------------------------
// int

KFN k_int_add(KTerm **a) { return retI(a[2], I(a[0]) + I(a[1])); }
KFN k_int_sub(KTerm **a) { return retI(a[2], I(a[0]) - I(a[1])); }
KFN k_int_mul(KTerm **a) { return retI(a[2], I(a[0]) * I(a[1])); }

extern "C" int64_t k_int_value(KTerm *t) { return I(t); }
extern "C" double k_float_value(KTerm *t) { return F(t); }
extern "C" KTerm *k_deref(KTerm *t) { return deref(t); }

// The least int divided by -1 is itself, as it is when numbers overflow
extern "C" int64_t k_idiv(int64_t x, int64_t d) {
  if (!d) {
    k_fatal("integer division by zero");
  }
  return d == -1 ? (int64_t)(0 - (uint64_t)x) : x / d;
}
extern "C" int64_t k_imod(int64_t x, int64_t d) {
  if (!d) {
    k_fatal("integer division by zero");
  }
  int64_t m = d == -1 ? 0 : x % d;
  return m && ((m < 0) != (d < 0)) ? m + d : m;
}
extern "C" double k_fdiv(double x, double d) {
  if (d == 0) {
    k_fatal("float division by zero");
  }
  return x / d;
}

KFN k_int_div(KTerm **a) {
  int64_t d = I(a[1]);
  k_idiv(0, d); // a division by zero is reported first
  return retI(a[2], k_idiv(I(a[0]), d));
}
KFN k_int_rem(KTerm **a) {
  int64_t d = I(a[1]);
  if (!d) {
    k_fatal("integer division by zero");
  }
  return retI(a[2], I(a[0]) % d);
}
KFN k_int_mod(KTerm **a) {
  int64_t x = I(a[0]);
  return retI(a[2], k_imod(x, I(a[1])));
}
KFN k_int_neg(KTerm **a) { return retI(a[1], -I(a[0])); }
KFN k_int_abs(KTerm **a) { return retI(a[1], llabs(I(a[0]))); }
KFN k_int_min(KTerm **a) { return retI(a[2], std::min(I(a[0]), I(a[1]))); }
KFN k_int_max(KTerm **a) { return retI(a[2], std::max(I(a[0]), I(a[1]))); }
KFN k_int_pow(KTerm **a) {
  int64_t b = I(a[0]), e = I(a[1]), r = 1;
  for (; e > 0; --e) {
    r *= b;
  }
  return retI(a[2], r);
}
KFN k_int_lt(KTerm **a) { return I(a[0]) < I(a[1]); }
KFN k_int_gt(KTerm **a) { return I(a[0]) > I(a[1]); }
KFN k_int_le(KTerm **a) { return I(a[0]) <= I(a[1]); }
KFN k_int_ge(KTerm **a) { return I(a[0]) >= I(a[1]); }
KFN k_int_to_float(KTerm **a) { return retF(a[1], (double)I(a[0])); }

// ---------------------------------------------------------------------------
// float

KFN k_float_add(KTerm **a) { return retF(a[2], F(a[0]) + F(a[1])); }
KFN k_float_sub(KTerm **a) { return retF(a[2], F(a[0]) - F(a[1])); }
KFN k_float_mul(KTerm **a) { return retF(a[2], F(a[0]) * F(a[1])); }
KFN k_float_div(KTerm **a) {
  double d = F(a[1]);
  k_fdiv(0, d);
  return retF(a[2], k_fdiv(F(a[0]), d));
}
KFN k_float_neg(KTerm **a) { return retF(a[1], -F(a[0])); }
KFN k_float_abs(KTerm **a) { return retF(a[1], fabs(F(a[0]))); }
KFN k_float_min(KTerm **a) { return retF(a[2], std::min(F(a[0]), F(a[1]))); }
KFN k_float_max(KTerm **a) { return retF(a[2], std::max(F(a[0]), F(a[1]))); }
KFN k_float_sqrt(KTerm **a) { return retF(a[1], sqrt(F(a[0]))); }
KFN k_float_pow(KTerm **a) { return retF(a[2], pow(F(a[0]), F(a[1]))); }
KFN k_float_truncate(KTerm **a) { return retI(a[1], (int64_t)F(a[0])); }
KFN k_float_round(KTerm **a) { return retI(a[1], (int64_t)llround(F(a[0]))); }
KFN k_float_floor(KTerm **a) { return retI(a[1], (int64_t)floor(F(a[0]))); }
KFN k_float_ceiling(KTerm **a) { return retI(a[1], (int64_t)ceil(F(a[0]))); }
KFN k_float_lt(KTerm **a) { return F(a[0]) < F(a[1]); }
KFN k_float_gt(KTerm **a) { return F(a[0]) > F(a[1]); }
KFN k_float_le(KTerm **a) { return F(a[0]) <= F(a[1]); }
KFN k_float_ge(KTerm **a) { return F(a[0]) >= F(a[1]); }

// ---------------------------------------------------------------------------
// string

KFN k_str_append(KTerm **a) { return retS(a[2], std::string(S(a[0])) + S(a[1])); }
KFN k_str_length(KTerm **a) { return retI(a[1], (int64_t)strlen(S(a[0]))); }
KFN k_int_to_string(KTerm **a) { return retS(a[1], std::to_string(I(a[0]))); }
KFN k_float_to_string(KTerm **a) { return retS(a[1], showTerm(a[0])); }
KFN k_term_to_string(KTerm **a) { return retS(a[1], showTerm(a[0])); }
KFN k_str_to_int(KTerm **a) {
  const char *s = S(a[0]);
  char *end;
  long long v = strtoll(s, &end, 10);
  if (!*s || *end) {
    return 0;
  }
  return retI(a[1], v);
}
KFN k_str_to_float(KTerm **a) {
  const char *s = S(a[0]);
  char *end;
  double v = strtod(s, &end);
  if (!*s || *end) {
    return 0;
  }
  return retF(a[1], v);
}
KFN k_str_join(KTerm **a) {
  KVec xs;
  if (!listToVector(a[1], xs)) {
    k_fatal("join_list: not a list");
  }
  std::string r;
  for (size_t i = 0; i < xs.size(); ++i) {
    r += (i ? S(a[0]) : "") + std::string(S(xs[i]));
  }
  return retS(a[2], r);
}
KFN k_str_append_list(KTerm **a) {
  KVec xs;
  listToVector(a[0], xs);
  std::string r;
  for (auto x : xs) {
    r += S(x);
  }
  return retS(a[1], r);
}
KFN k_str_lt(KTerm **a) { return strcmp(S(a[0]), S(a[1])) < 0; }
KFN k_str_pad_right(KTerm **a) {
  std::string s = S(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s += ' ';
  }
  return retS(a[2], s);
}
KFN k_str_pad_left(KTerm **a) {
  std::string s = S(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s = " " + s;
  }
  return retS(a[2], s);
}

// format Fmt [s S, i I, r R]
static std::string format(const char *fmt, KTerm *args) {
  KVec xs;
  if (!listToVector(args, xs)) {
    k_fatal("format: the arguments are not a list");
  }
  std::string out;
  size_t next = 0;
  for (const char *p = fmt; *p; ++p) {
    if (*p != '%') {
      out += *p;
      continue;
    }
    if (p[1] == '%') {
      out += '%';
      ++p;
      continue;
    }
    std::string spec = "%";
    ++p;
    while (*p && strchr("-+ #0123456789.", *p)) {
      spec += *p++;
    }
    char conv = *p;
    if (!conv) {
      break;
    }
    if (next >= xs.size()) {
      k_fatal(std::string("format: too few arguments for \"") + fmt + "\"");
    }
    KTerm *x = xs[next++];
    char buf[512];
    const char *ctor = x->tag == T_STRUCT ? x->name : "";
    KTerm *v = x->tag == T_STRUCT && x->arity == 1 ? deref(x->args[0]) : x;
    switch (conv) {
    case 's':
      if (strcmp(ctor, "s")) {
        k_fatal("format: %s needs s(String)");
      }
      {
        std::string f = spec + "s";
        std::string big((size_t)snprintf(nullptr, 0, f.c_str(), S(v)) + 1, 0);
        snprintf(&big[0], big.size(), f.c_str(), S(v));
        out += big.c_str();
      }
      continue;
    case 'd':
    case 'i':
      if (strcmp(ctor, "i")) {
        k_fatal("format: %d needs i(Int)");
      }
      snprintf(buf, sizeof buf, (spec + "lld").c_str(), (long long)I(v));
      break;
    case 'f':
    case 'e':
    case 'g':
      if (strcmp(ctor, "f") && strcmp(ctor, "r")) {
        k_fatal(std::string("format: %") + conv + " needs r(Real)");
      }
      snprintf(buf, sizeof buf, (spec + conv).c_str(), F(v));
      break;
    default:
      k_fatal(std::string("format: unknown conversion %") + conv);
    }
    out += buf;
  }
  return out;
}

KFN k_str_format(KTerm **a) { return retS(a[2], format(S(a[0]), a[1])); }

// ---------------------------------------------------------------------------
// io

KFN k_io_write_string(KTerm **a) {
  fputs(S(a[0]), stdout);
  return 1;
}
KFN k_io_write(KTerm **a) {
  fputs(showTerm(a[0]).c_str(), stdout);
  return 1;
}
KFN k_io_print(KTerm **a) {
  fputs(showTerm(a[0], false).c_str(), stdout);
  return 1;
}
KFN k_io_nl(KTerm **a) {
  fputc('\n', stdout);
  return 1;
}
KFN k_io_format(KTerm **a) {
  fputs(format(S(a[0]), a[1]).c_str(), stdout);
  return 1;
}
KFN k_io_flush(KTerm **a) {
  fflush(stdout);
  return 1;
}

// ---------------------------------------------------------------------------
// Input and files. A failed operation fails; io_error tells why.

int32_t ioFail(const std::string &what) {
  ioError() = what;
  return 0;
}

KFN k_io_error(KTerm **a) { return retS(a[0], ioError()); }

KFN k_io_read_file(KTerm **a) {
  std::string name = S(a[0]), s, err;
  blockingCall([&] {
    FILE *f = fopen(name.c_str(), "rb");
    if (!f) {
      err = strerror(errno);
      return;
    }
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) {
      s.append(buf, n);
    }
    if (ferror(f)) {
      err = strerror(errno);
    }
    fclose(f);
  });
  if (!err.empty()) {
    return ioFail(name + ": " + err);
  }
  if (s.find('\0') != std::string::npos) {
    return ioFail(name + ": not a text file");
  }
  return retS(a[1], s);
}

static int32_t writeFile(KTerm **a, const char *mode) {
  std::string name = S(a[0]), s = S(a[1]), err;
  blockingCall([&] {
    FILE *f = fopen(name.c_str(), mode);
    if (!f) {
      err = strerror(errno);
      return;
    }
    if (fwrite(s.data(), 1, s.size(), f) != s.size()) {
      err = strerror(errno);
    }
    if (fclose(f) && err.empty()) {
      err = strerror(errno);
    }
  });
  return err.empty() ? 1 : ioFail(name + ": " + err);
}
KFN k_io_write_file(KTerm **a) { return writeFile(a, "wb"); }
KFN k_io_append_file(KTerm **a) { return writeFile(a, "ab"); }
KFN k_io_file_exists(KTerm **a) { return access(S(a[0]), F_OK) == 0; }

KFN k_args(KTerm **a) {
  KVec xs;
  for (auto &s : ProgramArgs) {
    xs.push_back(stringTerm(s));
  }
  return k_unify(a[0], k_list(xs));
}
KFN k_getenv(KTerm **a) {
  const char *v = getenv(S(a[0]));
  return v && retS(a[1], v);
}
KFN k_exit(KTerm **a) { exitProgram((int)I(a[0])); }
KFN k_gc(KTerm **a) {
  gcSafepoint(true);
  return 1;
}

// split Sep S Parts: Parts are the pieces of S between occurrences of Sep;
// with Sep = "", the characters of S (UTF-8 sequences stay together)
KFN k_str_split(KTerm **a) {
  std::string sep = S(a[0]), s = S(a[1]);
  KVec xs;
  if (sep.empty()) {
    for (size_t i = 0; i < s.size();) {
      size_t j = i + 1;
      while (j < s.size() && ((unsigned char)s[j] & 0xC0) == 0x80) {
        ++j;
      }
      xs.push_back(stringTerm(s.substr(i, j - i)));
      i = j;
    }
  } else {
    size_t i = 0;
    for (size_t j; (j = s.find(sep, i)) != std::string::npos; i = j + sep.size()) {
      xs.push_back(stringTerm(s.substr(i, j - i)));
    }
    xs.push_back(stringTerm(s.substr(i)));
  }
  return k_unify(a[2], k_list(xs));
}
// the lines of a text; a final newline does not start another line
KFN k_str_lines(KTerm **a) {
  std::string s = S(a[0]);
  KVec xs;
  for (size_t i = 0; i < s.size();) {
    size_t j = s.find('\n', i);
    size_t e = j == std::string::npos ? s.size() : j;
    xs.push_back(stringTerm(s.substr(i, e - i - (e > i && s[e - 1] == '\r'))));
    i = e + 1;
  }
  return k_unify(a[1], k_list(xs));
}
KFN k_str_trim(KTerm **a) {
  std::string s = S(a[0]);
  const char *ws = " \t\r\n";
  size_t i = s.find_first_not_of(ws);
  return retS(a[1], i == std::string::npos ? "" : s.substr(i, s.find_last_not_of(ws) - i + 1));
}
KFN k_str_index(KTerm **a) {
  const char *s = S(a[1]), *p = strstr(s, S(a[0]));
  return p && retI(a[2], p - s);
}
KFN k_str_sub(KTerm **a) {
  std::string s = S(a[0]);
  int64_t from = std::max<int64_t>(I(a[1]), 0), n = std::max<int64_t>(I(a[2]), 0);
  return retS(a[3], from >= (int64_t)s.size() ? "" : s.substr((size_t)from, (size_t)n));
}

// ---------------------------------------------------------------------------
// solutions

struct Collect {
  KTerm *var;
  KVec sols;
};

static int64_t collect(void *env) {
  Collect *c = (Collect *)env;
  c->sols.push_back(copyTerm(c->var));
  return 0; // ask for more solutions
}

static KVec allSolutions(KTerm *closure) {
  Collect c{k_var(), {}};
  int64_t m = k_mark();
  KCont k = {collect, &c};
  KTerm *arg[1] = {c.var};
  int64_t s = k_call(closure, arg, 1, &k);
  (void)s;
  k_undo(m);
  return c.sols;
}

KFN k_solutions(KTerm **a) {
  KVec xs = allSolutions(a[0]);
  sortTerms(xs);
  xs.erase(std::unique(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return k_unify(a[1], k_list(xs));
}

KFN k_unsorted_solutions(KTerm **a) { return k_unify(a[1], k_list(allSolutions(a[0]))); }

// ---------------------------------------------------------------------------
// list

KFN k_list_sort(KTerm **a) {
  KVec xs;
  if (!listToVector(a[0], xs)) {
    k_fatal("sort: not a list");
  }
  sortTerms(xs);
  return k_unify(a[1], k_list(xs));
}

KFN k_list_sort_and_remove_dups(KTerm **a) {
  KVec xs;
  if (!listToVector(a[0], xs)) {
    k_fatal("sort_and_remove_dups: not a list");
  }
  sortTerms(xs);
  xs.erase(std::unique(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return k_unify(a[1], k_list(xs));
}

// ---------------------------------------------------------------------------
// pi: channels and processes

KFN k_new_channel(KTerm **a) { return k_unify(a[0], newChannel(0)); }

KFN k_send(KTerm **a) {
  int32_t kinds[1] = {1};
  KTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  return k_select(1, kinds, chans, msgs) == 0;
}

KFN k_receive(KTerm **a) {
  int32_t kinds[1] = {0};
  KTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  return k_select(1, kinds, chans, msgs) == 0;
}

KFN k_spawn(KTerm **a) {
  spawnClosure(a[0]);
  return 1;
}

KFN k_stop(KTerm **a) { stopProcess(); }

KFN k_channel_id(KTerm **a) {
  KTerm *c = deref(a[0]);
  return retI(a[1], c->i);
}

// ---------------------------------------------------------------------------
// processes

KFN k_start(KTerm **a) { return k_unify(a[1], startProcess(a[0])); }
KFN k_watch(KTerm **a) {
  watchProcess(a[0], a[1]);
  return 1;
}
KFN k_cancel(KTerm **a) {
  cancelProcess(a[0]);
  return 1;
}
KFN k_new_buffered(KTerm **a) {
  int64_t n = I(a[0]);
  if (n < 0) {
    k_fatal("buffered: the capacity is negative");
  }
  return k_unify(a[1], newChannel(n));
}
KFN k_close(KTerm **a) {
  closeChannel(a[0]);
  return 1;
}
