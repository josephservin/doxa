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
#include <string_view>
#include <unistd.h>

#define DOXA_FN extern "C" int32_t

static int64_t I(doxaTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    doxa_fatal(t->tag == T_REF ? "instantiation error: an int is needed, but the argument is an unbound variable"
                            : "expected an int, found " + showTerm(t));
  }
  return t->i;
}

static double F(doxaTerm *t) {
  t = deref(t);
  if (t->tag != T_FLOAT) {
    doxa_fatal(t->tag == T_REF ? "instantiation error: a real is needed, but the argument is an unbound variable"
                            : "expected a real, found " + showTerm(t));
  }
  return t->f;
}

static const char *S(doxaTerm *t) {
  t = deref(t);
  if (t->tag != T_STR) {
    doxa_fatal(t->tag == T_REF ? "instantiation error: a string is needed, but the argument is an unbound variable"
                            : "expected a string, found " + showTerm(t));
  }
  return t->name;
}

// the length in bytes of a string (S checks that it is one)
static size_t SL(doxaTerm *t) {
  S(t);
  return (size_t)deref(t)->i;
}

// a string's bytes and length, with one look at the term
static inline std::string_view SV(doxaTerm *t) {
  doxaTerm *d = deref(t);
  if (__builtin_expect(d->tag != T_STR, 0)) {
    S(t); // the error
  }
  return std::string_view(d->name, (size_t)d->i);
}

static int32_t retI(doxaTerm *out, int64_t v) { return doxa_unify(out, doxa_int(v)); }
static int32_t retF(doxaTerm *out, double v) { return doxa_unify(out, doxa_float(v)); }
static int32_t retS(doxaTerm *out, const std::string &v) { return doxa_unify(out, stringTerm(v)); }

// Standard order. While sorting moves the elements through memory that the
// collector does not scan, a second vector keeps them alive.
static void sortTerms(doxaVec &xs) {
  doxaVec keep(xs);
  std::stable_sort(xs.begin(), xs.end(), [](doxaTerm *x, doxaTerm *y) { return compareTerms(x, y) < 0; });
  __asm__ volatile("" : : "r"(keep.data()) : "memory");
}

// ---------------------------------------------------------------------------
// builtin

DOXA_FN doxa_compare(doxaTerm **a) {
  int c = compareTerms(a[1], a[2]);
  const char *n = c < 0 ? "<" : c == 0 ? "=" : ">";
  return doxa_unify(a[0], doxa_atom(n, c < 0 ? 0 : c == 0 ? 1 : 2));
}
DOXA_FN doxa_std_lt(doxaTerm **a) { return compareTerms(a[0], a[1]) < 0; }
DOXA_FN doxa_std_gt(doxaTerm **a) { return compareTerms(a[0], a[1]) > 0; }
DOXA_FN doxa_std_le(doxaTerm **a) { return compareTerms(a[0], a[1]) <= 0; }
DOXA_FN doxa_std_ge(doxaTerm **a) { return compareTerms(a[0], a[1]) >= 0; }
DOXA_FN doxa_error(doxaTerm **a) { doxa_fatal(S(a[0])); }

// ---------------------------------------------------------------------------
// int

DOXA_FN doxa_int_add(doxaTerm **a) { return retI(a[2], I(a[0]) + I(a[1])); }
DOXA_FN doxa_int_sub(doxaTerm **a) { return retI(a[2], I(a[0]) - I(a[1])); }
DOXA_FN doxa_int_mul(doxaTerm **a) { return retI(a[2], I(a[0]) * I(a[1])); }

extern "C" int64_t doxa_int_value(doxaTerm *t) { return I(t); }
extern "C" double doxa_float_value(doxaTerm *t) { return F(t); }
extern "C" doxaTerm *doxa_deref(doxaTerm *t) { return deref(t); }

// The least int divided by -1 is itself, as it is when numbers overflow
extern "C" int64_t doxa_idiv(int64_t x, int64_t d) {
  if (!d) {
    doxa_fatal("integer division by zero");
  }
  return d == -1 ? (int64_t)(0 - (uint64_t)x) : x / d;
}
extern "C" int64_t doxa_imod(int64_t x, int64_t d) {
  if (!d) {
    doxa_fatal("integer division by zero");
  }
  int64_t m = d == -1 ? 0 : x % d;
  return m && ((m < 0) != (d < 0)) ? m + d : m;
}
extern "C" double doxa_fdiv(double x, double d) {
  if (d == 0) {
    doxa_fatal("float division by zero");
  }
  return x / d;
}

DOXA_FN doxa_int_div(doxaTerm **a) {
  int64_t d = I(a[1]);
  doxa_idiv(0, d); // a division by zero is reported first
  return retI(a[2], doxa_idiv(I(a[0]), d));
}
DOXA_FN doxa_int_rem(doxaTerm **a) {
  int64_t d = I(a[1]);
  if (!d) {
    doxa_fatal("integer division by zero");
  }
  return retI(a[2], I(a[0]) % d);
}
DOXA_FN doxa_int_mod(doxaTerm **a) {
  int64_t x = I(a[0]);
  return retI(a[2], doxa_imod(x, I(a[1])));
}
DOXA_FN doxa_int_neg(doxaTerm **a) { return retI(a[1], -I(a[0])); }
DOXA_FN doxa_int_abs(doxaTerm **a) { return retI(a[1], llabs(I(a[0]))); }
DOXA_FN doxa_int_min(doxaTerm **a) { return retI(a[2], std::min(I(a[0]), I(a[1]))); }
DOXA_FN doxa_int_max(doxaTerm **a) { return retI(a[2], std::max(I(a[0]), I(a[1]))); }
DOXA_FN doxa_int_pow(doxaTerm **a) {
  int64_t b = I(a[0]), e = I(a[1]), r = 1;
  for (; e > 0; --e) {
    r *= b;
  }
  return retI(a[2], r);
}
DOXA_FN doxa_int_lt(doxaTerm **a) { return I(a[0]) < I(a[1]); }
DOXA_FN doxa_int_gt(doxaTerm **a) { return I(a[0]) > I(a[1]); }
DOXA_FN doxa_int_le(doxaTerm **a) { return I(a[0]) <= I(a[1]); }
DOXA_FN doxa_int_ge(doxaTerm **a) { return I(a[0]) >= I(a[1]); }
DOXA_FN doxa_int_to_float(doxaTerm **a) { return retF(a[1], (double)I(a[0])); }

// ---------------------------------------------------------------------------
// float

DOXA_FN doxa_float_add(doxaTerm **a) { return retF(a[2], F(a[0]) + F(a[1])); }
DOXA_FN doxa_float_sub(doxaTerm **a) { return retF(a[2], F(a[0]) - F(a[1])); }
DOXA_FN doxa_float_mul(doxaTerm **a) { return retF(a[2], F(a[0]) * F(a[1])); }
DOXA_FN doxa_float_div(doxaTerm **a) {
  double d = F(a[1]);
  doxa_fdiv(0, d);
  return retF(a[2], doxa_fdiv(F(a[0]), d));
}
DOXA_FN doxa_float_neg(doxaTerm **a) { return retF(a[1], -F(a[0])); }
DOXA_FN doxa_float_abs(doxaTerm **a) { return retF(a[1], fabs(F(a[0]))); }
DOXA_FN doxa_float_min(doxaTerm **a) { return retF(a[2], std::min(F(a[0]), F(a[1]))); }
DOXA_FN doxa_float_max(doxaTerm **a) { return retF(a[2], std::max(F(a[0]), F(a[1]))); }
DOXA_FN doxa_float_sqrt(doxaTerm **a) { return retF(a[1], sqrt(F(a[0]))); }
DOXA_FN doxa_float_pow(doxaTerm **a) { return retF(a[2], pow(F(a[0]), F(a[1]))); }
DOXA_FN doxa_float_truncate(doxaTerm **a) { return retI(a[1], (int64_t)F(a[0])); }
DOXA_FN doxa_float_round(doxaTerm **a) { return retI(a[1], (int64_t)llround(F(a[0]))); }
DOXA_FN doxa_float_floor(doxaTerm **a) { return retI(a[1], (int64_t)floor(F(a[0]))); }
DOXA_FN doxa_float_ceiling(doxaTerm **a) { return retI(a[1], (int64_t)ceil(F(a[0]))); }
DOXA_FN doxa_float_lt(doxaTerm **a) { return F(a[0]) < F(a[1]); }
DOXA_FN doxa_float_gt(doxaTerm **a) { return F(a[0]) > F(a[1]); }
DOXA_FN doxa_float_le(doxaTerm **a) { return F(a[0]) <= F(a[1]); }
DOXA_FN doxa_float_ge(doxaTerm **a) { return F(a[0]) >= F(a[1]); }

// ---------------------------------------------------------------------------
// string

DOXA_FN doxa_str_append(doxaTerm **a) {
  size_t n = SL(a[0]), m = SL(a[1]);
  std::string r;
  r.reserve(n + m);
  r.append(S(a[0]), n).append(S(a[1]), m);
  return doxa_unify(a[2], doxa_string_n(r.data(), r.size()));
}
// The string primitives that are declared foreign native (lib/builtin.doxa) have
// two entries: f takes terms, f_n machine numbers and gives its results through
// pointers (see PredDecl::ForeignNative). Compiled code calls f_n where it can.
DOXA_FN doxa_str_length_n(doxaTerm *s, int64_t *n) {
  *n = (int64_t)SV(s).size();
  return 1;
}
DOXA_FN doxa_str_length(doxaTerm **a) { return retI(a[1], (int64_t)SL(a[0])); }
DOXA_FN doxa_int_to_string(doxaTerm **a) { return retS(a[1], std::to_string(I(a[0]))); }
DOXA_FN doxa_float_to_string(doxaTerm **a) { return retS(a[1], showTerm(a[0])); }
DOXA_FN doxa_term_to_string(doxaTerm **a) { return retS(a[1], showTerm(a[0])); }
DOXA_FN doxa_str_to_int(doxaTerm **a) {
  const char *s = S(a[0]);
  char *end;
  long long v = strtoll(s, &end, 10);
  if (!*s || *end) {
    return 0;
  }
  return retI(a[1], v);
}
DOXA_FN doxa_str_to_float(doxaTerm **a) {
  const char *s = S(a[0]);
  char *end;
  double v = strtod(s, &end);
  if (!*s || *end) {
    return 0;
  }
  return retF(a[1], v);
}
DOXA_FN doxa_str_join(doxaTerm **a) {
  doxaVec xs;
  if (!listToVector(a[1], xs)) {
    doxa_fatal("join_list: not a list");
  }
  std::string r;
  for (size_t i = 0; i < xs.size(); ++i) {
    r += (i ? S(a[0]) : "") + std::string(S(xs[i]));
  }
  return retS(a[2], r);
}
DOXA_FN doxa_str_append_list(doxaTerm **a) {
  doxaVec xs;
  listToVector(a[0], xs);
  std::string r;
  for (auto x : xs) {
    r += S(x);
  }
  return retS(a[1], r);
}
DOXA_FN doxa_str_lt(doxaTerm **a) { return strcmp(S(a[0]), S(a[1])) < 0; }
DOXA_FN doxa_str_pad_right(doxaTerm **a) {
  std::string s = S(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s += ' ';
  }
  return retS(a[2], s);
}
DOXA_FN doxa_str_pad_left(doxaTerm **a) {
  std::string s = S(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s = " " + s;
  }
  return retS(a[2], s);
}

// format Fmt [s S, i I, r R]
static std::string format(const char *fmt, doxaTerm *args) {
  doxaVec xs;
  if (!listToVector(args, xs)) {
    doxa_fatal("format: the arguments are not a list");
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
      doxa_fatal(std::string("format: too few arguments for \"") + fmt + "\"");
    }
    doxaTerm *x = xs[next++];
    char buf[512];
    const char *ctor = x->tag == T_STRUCT ? x->name : "";
    doxaTerm *v = x->tag == T_STRUCT && x->arity == 1 ? deref(x->args[0]) : x;
    switch (conv) {
    case 's':
      if (strcmp(ctor, "s")) {
        doxa_fatal("format: %s needs s(String)");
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
        doxa_fatal("format: %d needs i(Int)");
      }
      snprintf(buf, sizeof buf, (spec + "lld").c_str(), (long long)I(v));
      break;
    case 'f':
    case 'e':
    case 'g':
      if (strcmp(ctor, "f") && strcmp(ctor, "r")) {
        doxa_fatal(std::string("format: %") + conv + " needs r(Real)");
      }
      snprintf(buf, sizeof buf, (spec + conv).c_str(), F(v));
      break;
    default:
      doxa_fatal(std::string("format: unknown conversion %") + conv);
    }
    out += buf;
  }
  return out;
}

DOXA_FN doxa_str_format(doxaTerm **a) { return retS(a[2], format(S(a[0]), a[1])); }

// ---------------------------------------------------------------------------
// io

DOXA_FN doxa_io_write_string(doxaTerm **a) {
  fputs(S(a[0]), stdout);
  return 1;
}
DOXA_FN doxa_io_write(doxaTerm **a) {
  fputs(showTerm(a[0]).c_str(), stdout);
  return 1;
}
DOXA_FN doxa_io_print(doxaTerm **a) {
  fputs(showTerm(a[0], false).c_str(), stdout);
  return 1;
}
DOXA_FN doxa_io_nl(doxaTerm **a) {
  fputc('\n', stdout);
  return 1;
}
DOXA_FN doxa_io_format(doxaTerm **a) {
  fputs(format(S(a[0]), a[1]).c_str(), stdout);
  return 1;
}
DOXA_FN doxa_io_flush(doxaTerm **a) {
  fflush(stdout);
  return 1;
}

// ---------------------------------------------------------------------------
// Input and files. A failed operation fails; io_error tells why.

int32_t ioFail(const std::string &what) {
  ioError() = what;
  return 0;
}

DOXA_FN doxa_io_error(doxaTerm **a) { return retS(a[0], ioError()); }

DOXA_FN doxa_io_read_file(doxaTerm **a) {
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

static int32_t writeFile(doxaTerm **a, const char *mode) {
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
DOXA_FN doxa_io_write_file(doxaTerm **a) { return writeFile(a, "wb"); }
DOXA_FN doxa_io_append_file(doxaTerm **a) { return writeFile(a, "ab"); }
DOXA_FN doxa_io_file_exists(doxaTerm **a) { return access(S(a[0]), F_OK) == 0; }

DOXA_FN doxa_args(doxaTerm **a) {
  doxaVec xs;
  for (auto &s : ProgramArgs) {
    xs.push_back(stringTerm(s));
  }
  return doxa_unify(a[0], doxa_list(xs));
}
DOXA_FN doxa_getenv(doxaTerm **a) {
  const char *v = getenv(S(a[0]));
  return v && retS(a[1], v);
}
DOXA_FN doxa_exit(doxaTerm **a) { exitProgram((int)I(a[0])); }
DOXA_FN doxa_gc(doxaTerm **a) {
  gcSafepoint(true);
  return 1;
}

// split Sep S Parts: Parts are the pieces of S between occurrences of Sep;
// with Sep = "", the characters of S (UTF-8 sequences stay together)
DOXA_FN doxa_str_split(doxaTerm **a) {
  std::string sep = S(a[0]), s = S(a[1]);
  doxaVec xs;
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
  return doxa_unify(a[2], doxa_list(xs));
}
// the lines of a text; a final newline does not start another line
DOXA_FN doxa_str_lines(doxaTerm **a) {
  std::string s = S(a[0]);
  doxaVec xs;
  for (size_t i = 0; i < s.size();) {
    size_t j = s.find('\n', i);
    size_t e = j == std::string::npos ? s.size() : j;
    xs.push_back(stringTerm(s.substr(i, e - i - (e > i && s[e - 1] == '\r'))));
    i = e + 1;
  }
  return doxa_unify(a[1], doxa_list(xs));
}
DOXA_FN doxa_str_trim(doxaTerm **a) {
  std::string s = S(a[0]);
  const char *ws = " \t\r\n";
  size_t i = s.find_first_not_of(ws);
  return retS(a[1], i == std::string::npos ? "" : s.substr(i, s.find_last_not_of(ws) - i + 1));
}
// string_index_from Sub S From I: the first Sub in S that starts at From or after
DOXA_FN doxa_str_index_from_n(doxaTerm *sub, doxaTerm *str, int64_t from, int64_t *at) {
  std::string_view b = SV(sub), s = SV(str);
  from = std::max<int64_t>(from, 0);
  if (from > (int64_t)s.size()) {
    return 0;
  }
  size_t p = s.find(b, (size_t)from);
  if (p == std::string_view::npos) {
    return 0;
  }
  *at = (int64_t)p;
  return 1;
}
DOXA_FN doxa_str_index_from(doxaTerm **a) {
  int64_t p;
  return doxa_str_index_from_n(a[0], a[1], I(a[2]), &p) && retI(a[3], p);
}
DOXA_FN doxa_str_index_n(doxaTerm *sub, doxaTerm *s, int64_t *at) { return doxa_str_index_from_n(sub, s, 0, at); }
DOXA_FN doxa_str_index(doxaTerm **a) {
  int64_t p;
  return doxa_str_index_n(a[0], a[1], &p) && retI(a[2], p);
}
// substring S From N: without copying S, which may be long
DOXA_FN doxa_str_sub_n(doxaTerm *s, int64_t from, int64_t n, doxaTerm **out) {
  std::string_view v = SV(s);
  int64_t len = (int64_t)v.size();
  from = std::max<int64_t>(from, 0), n = std::max<int64_t>(n, 0);
  *out = from >= len ? doxa_string_n("", 0) : doxa_string_n(v.data() + from, (size_t)std::min(n, len - from));
  return 1;
}
DOXA_FN doxa_str_sub(doxaTerm **a) {
  doxaTerm *r;
  doxa_str_sub_n(a[0], I(a[1]), I(a[2]), &r);
  return doxa_unify(a[3], r);
}
// byte_at S I B: the byte at position I (0-255); fails if there is none
DOXA_FN doxa_str_byte_n(doxaTerm *s, int64_t i, int64_t *b) {
  std::string_view v = SV(s);
  if ((uint64_t)i >= v.size()) {
    return 0;
  }
  *b = (unsigned char)v[(size_t)i];
  return 1;
}
DOXA_FN doxa_str_byte(doxaTerm **a) {
  int64_t b;
  return doxa_str_byte_n(a[0], I(a[1]), &b) && retI(a[2], b);
}
// string_to_codes S: the Unicode code points of S, read as UTF-8; a byte that
// does not belong to a character is read as U+FFFD
DOXA_FN doxa_str_codes(doxaTerm **a) {
  const unsigned char *s = (const unsigned char *)S(a[0]);
  size_t n = SL(a[0]);
  std::vector<int64_t> cs;
  cs.reserve(n);
  for (size_t i = 0; i < n;) {
    unsigned c = s[i];
    int k = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    uint32_t v = k == 0 ? c : k == 1 ? c & 0x1F : k == 2 ? c & 0x0F : c & 0x07;
    bool ok = k >= 0 && i + k < n;
    for (int j = 1; ok && j <= k; ++j) {
      ok = (s[i + j] & 0xC0) == 0x80;
      v = (v << 6) | (s[i + j] & 0x3F);
    }
    // the shortest form only, and no surrogates
    ok = ok && v <= 0x10FFFF && !(v >= 0xD800 && v <= 0xDFFF) &&
         (k < 1 || v >= 0x80) && (k < 2 || v >= 0x800) && (k < 3 || v >= 0x10000);
    cs.push_back(ok ? v : 0xFFFD);
    i += ok ? k + 1 : 1;
  }
  doxaVec xs;
  xs.reserve(cs.size());
  for (int64_t c : cs) {
    xs.push_back(doxa_int(c));
  }
  return doxa_unify(a[1], doxa_list(xs));
}
// codes_to_string Cs: the string of the code points Cs, in UTF-8
DOXA_FN doxa_codes_str(doxaTerm **a) {
  doxaVec xs;
  if (!listToVector(a[0], xs)) {
    doxa_fatal("codes_to_string: not a list");
  }
  std::string r;
  r.reserve(xs.size());
  for (doxaTerm *x : xs) {
    int64_t c = I(x);
    if (c <= 0 || c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) {
      doxa_fatal("codes_to_string: " + std::to_string(c) + " is not the code of a character");
    }
    if (c < 0x80) {
      r += (char)c;
    } else if (c < 0x800) {
      r += (char)(0xC0 | (c >> 6));
      r += (char)(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      r += (char)(0xE0 | (c >> 12));
      r += (char)(0x80 | ((c >> 6) & 0x3F));
      r += (char)(0x80 | (c & 0x3F));
    } else {
      r += (char)(0xF0 | (c >> 18));
      r += (char)(0x80 | ((c >> 12) & 0x3F));
      r += (char)(0x80 | ((c >> 6) & 0x3F));
      r += (char)(0x80 | (c & 0x3F));
    }
  }
  return doxa_unify(a[1], doxa_string_n(r.data(), r.size()));
}

// ---------------------------------------------------------------------------
// solutions

struct Collect {
  doxaTerm *var;
  doxaVec sols;
  int64_t mark;
};

static int64_t collect(void *env) {
  Collect *c = (Collect *)env;
  if (doxa_delayed) {
    if (!resumeDelayed()) {
      return 0;
    }
    std::string s = unsolved(c->mark, true);
    if (!s.empty()) {
      doxa_fatal("a solution depends on an equation outside the higher-order pattern fragment, which is still open:" + s);
    }
  }
  c->sols.push_back(copyTerm(c->var));
  return 0; // ask for more solutions
}

static doxaVec allSolutions(doxaTerm *closure) {
  int64_t m = doxa_mark();
  Collect c{doxa_var(), {}, m};
  doxaCont k = {collect, &c};
  doxaTerm *arg[1] = {c.var};
  int64_t s = doxa_call(closure, arg, 1, &k);
  (void)s;
  doxa_undo(m);
  return c.sols;
}

DOXA_FN doxa_solutions(doxaTerm **a) {
  doxaVec xs = allSolutions(a[0]);
  sortTerms(xs);
  xs.erase(std::unique(xs.begin(), xs.end(), [](doxaTerm *x, doxaTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return doxa_unify(a[1], doxa_list(xs));
}

DOXA_FN doxa_unsorted_solutions(doxaTerm **a) { return doxa_unify(a[1], doxa_list(allSolutions(a[0]))); }

// ---------------------------------------------------------------------------
// list

DOXA_FN doxa_list_sort(doxaTerm **a) {
  doxaVec xs;
  if (!listToVector(a[0], xs)) {
    doxa_fatal("sort: not a list");
  }
  sortTerms(xs);
  return doxa_unify(a[1], doxa_list(xs));
}

DOXA_FN doxa_list_sort_and_remove_dups(doxaTerm **a) {
  doxaVec xs;
  if (!listToVector(a[0], xs)) {
    doxa_fatal("sort_and_remove_dups: not a list");
  }
  sortTerms(xs);
  xs.erase(std::unique(xs.begin(), xs.end(), [](doxaTerm *x, doxaTerm *y) { return compareTerms(x, y) == 0; }),
           xs.end());
  return doxa_unify(a[1], doxa_list(xs));
}

// ---------------------------------------------------------------------------
// pi: channels and processes

DOXA_FN doxa_new_channel(doxaTerm **a) { return doxa_unify(a[0], newChannel(0)); }

DOXA_FN doxa_send(doxaTerm **a) {
  int32_t kinds[1] = {1};
  doxaTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  return doxa_select(1, kinds, chans, msgs) == 0;
}

DOXA_FN doxa_receive(doxaTerm **a) {
  int32_t kinds[1] = {0};
  doxaTerm *chans[1] = {a[0]}, *msgs[1] = {a[1]};
  return doxa_select(1, kinds, chans, msgs) == 0;
}

DOXA_FN doxa_spawn(doxaTerm **a) {
  spawnClosure(a[0]);
  return 1;
}

DOXA_FN doxa_stop(doxaTerm **a) { stopProcess(); }

DOXA_FN doxa_channel_id(doxaTerm **a) {
  doxaTerm *c = deref(a[0]);
  return retI(a[1], c->i);
}

// ---------------------------------------------------------------------------
// processes

DOXA_FN doxa_start(doxaTerm **a) { return doxa_unify(a[1], startProcess(a[0])); }
DOXA_FN doxa_watch(doxaTerm **a) {
  watchProcess(a[0], a[1]);
  return 1;
}
DOXA_FN doxa_cancel(doxaTerm **a) {
  cancelProcess(a[0]);
  return 1;
}
DOXA_FN doxa_new_buffered(doxaTerm **a) {
  int64_t n = I(a[0]);
  if (n < 0) {
    doxa_fatal("buffered: the capacity is negative");
  }
  return doxa_unify(a[1], newChannel(n));
}
DOXA_FN doxa_close(doxaTerm **a) {
  closeChannel(a[0]);
  return 1;
}
