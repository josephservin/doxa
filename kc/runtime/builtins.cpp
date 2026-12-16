// Foreign procedures of the K standard library (see lib/*.doxa, ":- pragma
// foreign_proc"). Each takes the argument vector and returns 1 on success,
// 0 on failure; a function's result is its last argument.
#include "rt.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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
KFN k_int_div(KTerm **a) {
  int64_t d = I(a[1]);
  if (!d) {
    k_fatal("integer division by zero");
  }
  return retI(a[2], I(a[0]) / d);
}
KFN k_int_rem(KTerm **a) {
  int64_t d = I(a[1]);
  if (!d) {
    k_fatal("integer division by zero");
  }
  return retI(a[2], I(a[0]) % d);
}
KFN k_int_mod(KTerm **a) {
  int64_t x = I(a[0]), d = I(a[1]);
  if (!d) {
    k_fatal("integer division by zero");
  }
  int64_t m = x % d;
  if (m && ((m < 0) != (d < 0))) {
    m += d;
  }
  return retI(a[2], m);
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
  if (d == 0) {
    k_fatal("float division by zero");
  }
  return retF(a[2], F(a[0]) / d);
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
  std::vector<KTerm *> xs;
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
  std::vector<KTerm *> xs;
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
  std::vector<KTerm *> xs;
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
      snprintf(buf, sizeof buf, (spec + "s").c_str(), S(v));
      break;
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
// solutions

struct Collect {
  KTerm *var;
  std::vector<KTerm *> sols;
};

static int64_t collect(void *env) {
  Collect *c = (Collect *)env;
  c->sols.push_back(copyTerm(c->var));
  return 0; // ask for more solutions
}

static std::vector<KTerm *> allSolutions(KTerm *closure) {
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
  std::vector<KTerm *> xs = allSolutions(a[0]);
  std::stable_sort(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) < 0; });
  xs.erase(std::unique(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return k_unify(a[1], k_list(xs));
}

KFN k_unsorted_solutions(KTerm **a) { return k_unify(a[1], k_list(allSolutions(a[0]))); }

// ---------------------------------------------------------------------------
// list

KFN k_list_sort(KTerm **a) {
  std::vector<KTerm *> xs;
  if (!listToVector(a[0], xs)) {
    k_fatal("sort: not a list");
  }
  std::stable_sort(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) < 0; });
  return k_unify(a[1], k_list(xs));
}

KFN k_list_sort_and_remove_dups(KTerm **a) {
  std::vector<KTerm *> xs;
  if (!listToVector(a[0], xs)) {
    k_fatal("sort_and_remove_dups: not a list");
  }
  std::stable_sort(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) < 0; });
  xs.erase(std::unique(xs.begin(), xs.end(), [](KTerm *x, KTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return k_unify(a[1], k_list(xs));
}

// ---------------------------------------------------------------------------
// pi: channels and processes

KFN k_new_channel(KTerm **a) { return k_unify(a[0], newChannel()); }

KFN k_send(KTerm **a) {
  int32_t kinds[1] = {1};
  KTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  k_select(1, kinds, chans, msgs);
  return 1;
}

KFN k_receive(KTerm **a) {
  int32_t kinds[1] = {0};
  KTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  k_select(1, kinds, chans, msgs);
  return 1;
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
