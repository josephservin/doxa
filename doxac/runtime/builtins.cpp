// Foreign procedures of the Doxa standard library (see lib/*.doxa, ":- pragma
// foreign_proc"). Each takes the argument vector and returns 1 on success,
// 0 on failure; a function's result is its last argument.
#include "rt.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <filesystem>
#include <mutex>
#include <string_view>
#include <sys/stat.h>
#include <sys/wait.h>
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
  return t->str;
}

// the length in bytes of a string (S checks that it is one)
static size_t SL(doxaTerm *t) {
  S(t);
  return strLen(deref(t));
}

// a string's bytes and length, with one look at the term
static inline std::string_view SV(doxaTerm *t) {
  doxaTerm *d = deref(t);
  if (__builtin_expect(d->tag != T_STR, 0)) {
    S(t); // the error
  }
  return strView(d);
}

// all the bytes of a string, zero bytes too
static std::string STR(doxaTerm *t) { return std::string(SV(t)); }
// a string for a C function (a file name, a variable of the environment); false
// if it holds a zero byte, which would cut it short there
static bool cstr(doxaTerm *t, std::string &out) {
  out = STR(t);
  return out.find('\0') == std::string::npos;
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
DOXA_FN doxa_error(doxaTerm **a) { doxa_fatal(STR(a[0])); }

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
  r.append(SV(a[0])).append(SV(a[1]));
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
  std::string t;
  if (!cstr(a[0], t)) {
    return 0;
  }
  const char *s = t.c_str();
  char *end;
  long long v = strtoll(s, &end, 10);
  if (!*s || *end) {
    return 0;
  }
  return retI(a[1], v);
}
DOXA_FN doxa_str_to_float(doxaTerm **a) {
  std::string t;
  if (!cstr(a[0], t)) {
    return 0;
  }
  const char *s = t.c_str();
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
    if (i) {
      r += SV(a[0]);
    }
    r += SV(xs[i]);
  }
  return retS(a[2], r);
}
DOXA_FN doxa_str_append_list(doxaTerm **a) {
  doxaVec xs;
  listToVector(a[0], xs);
  std::string r;
  for (auto x : xs) {
    r += SV(x);
  }
  return retS(a[1], r);
}
DOXA_FN doxa_str_lt(doxaTerm **a) { return SV(a[0]).compare(SV(a[1])) < 0; }
DOXA_FN doxa_str_pad_right(doxaTerm **a) {
  std::string s = STR(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s += ' ';
  }
  return retS(a[2], s);
}
DOXA_FN doxa_str_pad_left(doxaTerm **a) {
  std::string s = STR(a[0]);
  int64_t w = I(a[1]);
  while ((int64_t)s.size() < w) {
    s = " " + s;
  }
  return retS(a[2], s);
}

// format Fmt [s S, i I, r R]
static std::string format(const std::string &fmtText, doxaTerm *args) {
  const char *fmt = fmtText.c_str(); // the pattern ends at its first zero byte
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
    const char *ctor = x->tag == T_STRUCT ? x->name() : "";
    doxaTerm *v = x->tag == T_STRUCT && x->arity == 1 ? deref(x->args()[0]) : x;
    switch (conv) {
    case 's':
      if (strcmp(ctor, "s")) {
        doxa_fatal("format: %s needs s(String)");
      }
      { // by hand, since snprintf would stop at a zero byte of the string
        std::string_view str = SV(v);
        bool left = spec.find('-') != std::string::npos;
        size_t dot = spec.find('.'), k = 1;
        while (k < spec.size() && strchr("-+ #0", spec[k])) {
          ++k;
        }
        size_t width = (size_t)atoll(spec.c_str() + k);
        if (dot != std::string::npos) {
          str = str.substr(0, (size_t)atoll(spec.c_str() + dot + 1));
        }
        std::string pad(width > str.size() ? width - str.size() : 0, ' ');
        out += left ? std::string(str) + pad : pad + std::string(str);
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

DOXA_FN doxa_str_format(doxaTerm **a) { return retS(a[2], format(STR(a[0]), a[1])); }

// ---------------------------------------------------------------------------
// io

// output goes by length: a string may hold zero bytes
static void out(std::string_view s) { fwrite(s.data(), 1, s.size(), stdout); }
DOXA_FN doxa_io_write_string(doxaTerm **a) {
  out(SV(a[0]));
  return 1;
}
DOXA_FN doxa_io_write(doxaTerm **a) {
  out(showTerm(a[0]));
  return 1;
}
DOXA_FN doxa_io_print(doxaTerm **a) {
  out(showTerm(a[0], false));
  return 1;
}
DOXA_FN doxa_io_nl(doxaTerm **a) {
  fputc('\n', stdout);
  return 1;
}
DOXA_FN doxa_io_format(doxaTerm **a) {
  out(format(STR(a[0]), a[1]));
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

// a file name with a zero byte would name another file
static int32_t badName(const std::string &name) { return ioFail("a file name with a zero byte: " + name); }

DOXA_FN doxa_io_read_file(doxaTerm **a) {
  std::string name, s, err;
  if (!cstr(a[0], name)) {
    return badName(name);
  }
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
  return retS(a[1], s);
}

static int32_t writeFile(doxaTerm **a, const char *mode) {
  std::string name, s = STR(a[1]), err;
  if (!cstr(a[0], name)) {
    return badName(name);
  }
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
DOXA_FN doxa_io_file_exists(doxaTerm **a) {
  std::string name;
  return cstr(a[0], name) && access(name.c_str(), F_OK) == 0;
}

DOXA_FN doxa_io_is_dir(doxaTerm **a) {
  std::string name;
  struct stat st;
  return cstr(a[0], name) && stat(name.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

DOXA_FN doxa_io_cwd(doxaTerm **a) {
  std::error_code ec;
  auto p = std::filesystem::current_path(ec);
  if (ec) {
    return ioFail(ec.message());
  }
  return retS(a[0], p.string());
}

DOXA_FN doxa_io_mkdir_p(doxaTerm **a) {
  std::string name;
  if (!cstr(a[0], name)) {
    return badName(name);
  }
  std::error_code ec;
  std::filesystem::create_directories(name, ec);
  return ec ? ioFail(name + ": " + ec.message()) : 1;
}

DOXA_FN doxa_io_list_dir(doxaTerm **a) {
  std::string name;
  if (!cstr(a[0], name)) {
    return badName(name);
  }
  std::vector<std::string> entries;
  std::string err;
  blockingCall([&] {
    DIR *dir = opendir(name.c_str());
    if (!dir) {
      err = strerror(errno);
      return;
    }
    struct dirent *ent;
    while ((ent = readdir(dir)) != nullptr) {
      std::string e = ent->d_name;
      if (e != "." && e != "..") {
        entries.push_back(std::move(e));
      }
    }
    closedir(dir);
  });
  if (!err.empty()) {
    return ioFail(name + ": " + err);
  }
  std::sort(entries.begin(), entries.end());
  doxaVec xs;
  xs.reserve(entries.size());
  for (auto &e : entries) {
    xs.push_back(stringTerm(e));
  }
  return doxa_unify(a[1], doxa_list(xs));
}

DOXA_FN doxa_io_remove_all(doxaTerm **a) {
  std::string name;
  if (!cstr(a[0], name)) {
    return badName(name);
  }
  std::error_code ec;
  std::filesystem::remove_all(name, ec);
  return ec ? ioFail(name + ": " + ec.message()) : 1;
}

static std::vector<std::string> strList(doxaTerm *t) {
  doxaVec xs;
  if (!listToVector(t, xs)) {
    doxa_fatal("expected a list of strings, found " + showTerm(t));
  }
  std::vector<std::string> out;
  out.reserve(xs.size());
  for (auto *x : xs) {
    out.push_back(std::string(SV(x)));
  }
  return out;
}

static int32_t runCmdImpl(const std::string *workDir, doxaTerm *progT, doxaTerm *argsT, doxaTerm *codeT, doxaTerm *outT) {
  std::string prog = STR(progT);
  auto args = strList(argsT);
  int exitCode = -1;
  std::string output, err;
  blockingCall([&] {
    int fds[2];
    if (pipe(fds) != 0) {
      err = strerror(errno);
      return;
    }
    pid_t pid = fork();
    if (pid < 0) {
      err = strerror(errno);
      close(fds[0]);
      close(fds[1]);
      return;
    }
    if (pid == 0) {
      if (workDir && !workDir->empty() && chdir(workDir->c_str()) != 0) {
        _exit(127);
      }
      dup2(fds[1], STDOUT_FILENO);
      dup2(fds[1], STDERR_FILENO);
      close(fds[0]);
      close(fds[1]);
      std::vector<char *> argv;
      argv.reserve(args.size() + 2);
      argv.push_back(const_cast<char *>(prog.c_str()));
      for (auto &s : args) {
        argv.push_back(const_cast<char *>(s.c_str()));
      }
      argv.push_back(nullptr);
      execvp(prog.c_str(), argv.data());
      perror(prog.c_str());
      _exit(127);
    }
    close(fds[1]);
    char buf[8192];
    ssize_t n;
    while ((n = read(fds[0], buf, sizeof buf)) > 0) {
      output.append(buf, (size_t)n);
    }
    close(fds[0]);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    if (WIFEXITED(status)) {
      exitCode = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
      exitCode = 128 + WTERMSIG(status);
    }
  });
  if (!err.empty()) {
    return ioFail(prog + ": " + err);
  }
  return retI(codeT, exitCode) && retS(outT, output);
}

DOXA_FN doxa_io_run_cmd(doxaTerm **a) { return runCmdImpl(nullptr, a[0], a[1], a[2], a[3]); }
DOXA_FN doxa_io_run_cmd_in(doxaTerm **a) {
  std::string dir = STR(a[0]);
  return runCmdImpl(&dir, a[1], a[2], a[3], a[4]);
}

DOXA_FN doxa_io_exec_replace(doxaTerm **a) {
  std::string prog = STR(a[0]);
  auto args = strList(a[1]);
  std::vector<char *> argv;
  argv.reserve(args.size() + 2);
  argv.push_back(const_cast<char *>(prog.c_str()));
  for (auto &s : args) {
    argv.push_back(const_cast<char *>(s.c_str()));
  }
  argv.push_back(nullptr);
  execvp(prog.c_str(), argv.data());
  return ioFail(prog + ": " + strerror(errno));
}

// Compact FIPS 180-4 SHA-256 returning lowercase 64-char hex digest.
DOXA_FN doxa_sha256(doxaTerm **a) {
  static const uint32_t K[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
      0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
      0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
      0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
      0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
      0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
      0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
      0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  auto rotr = [](uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); };
  std::string_view sv = SV(a[0]);
  std::vector<uint8_t> msg(sv.begin(), sv.end());
  uint64_t bits = (uint64_t)msg.size() * 8;
  msg.push_back(0x80);
  while ((msg.size() % 64) != 56) {
    msg.push_back(0);
  }
  for (int i = 7; i >= 0; --i) {
    msg.push_back((uint8_t)((bits >> (i * 8)) & 0xff));
  }
  uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                   0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  for (size_t off = 0; off < msg.size(); off += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
      w[i] = ((uint32_t)msg[off + 4 * i] << 24) | ((uint32_t)msg[off + 4 * i + 1] << 16) |
             ((uint32_t)msg[off + 4 * i + 2] << 8) | (uint32_t)msg[off + 4 * i + 3];
    }
    for (int i = 16; i < 64; ++i) {
      uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a0 = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
      uint32_t ch = (e & f) ^ ((~e) & g);
      uint32_t t1 = hh + S1 + ch + K[i] + w[i];
      uint32_t S0 = rotr(a0, 2) ^ rotr(a0, 13) ^ rotr(a0, 22);
      uint32_t maj = (a0 & b) ^ (a0 & c) ^ (b & c);
      uint32_t t2 = S0 + maj;
      hh = g; g = f; f = e; e = d + t1;
      d = c; c = b; b = a0; a0 = t1 + t2;
    }
    h[0] += a0; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  char hex[65];
  for (int i = 0; i < 8; ++i) {
    snprintf(hex + i * 8, 9, "%08x", h[i]);
  }
  return retS(a[1], std::string(hex, 64));
}

DOXA_FN doxa_args(doxaTerm **a) {
  doxaVec xs;
  for (auto &s : ProgramArgs) {
    xs.push_back(stringTerm(s));
  }
  return doxa_unify(a[0], doxa_list(xs));
}
DOXA_FN doxa_getenv(doxaTerm **a) {
  std::string name;
  const char *v = cstr(a[0], name) ? getenv(name.c_str()) : nullptr;
  return v && retS(a[1], v);
}
DOXA_FN doxa_exit(doxaTerm **a) { exitProgram((int)I(a[0])); }
DOXA_FN doxa_gc(doxaTerm **a) {
  gcSafepoint(true);
  return 1;
}

// split Sep S Parts: Parts are the pieces of S between occurrences of Sep;
// with Sep = "", the characters of S (UTF-8 sequences stay together)
// The pieces are slices of S. S stays in a[1], where the collector sees it,
// while they are made; a view of its bytes stays valid, since nothing moves.
DOXA_FN doxa_str_split(doxaTerm **a) {
  std::string_view sep = SV(a[0]), s = SV(a[1]);
  doxaVec xs;
  if (sep.empty()) {
    for (size_t i = 0; i < s.size();) {
      size_t j = i + 1;
      while (j < s.size() && ((unsigned char)s[j] & 0xC0) == 0x80) {
        ++j;
      }
      xs.push_back(stringSlice(a[1], i, j - i));
      i = j;
    }
  } else {
    size_t i = 0;
    for (size_t j; (j = s.find(sep, i)) != std::string_view::npos; i = j + sep.size()) {
      xs.push_back(stringSlice(a[1], i, j - i));
    }
    xs.push_back(stringSlice(a[1], i, s.size() - i));
  }
  return doxa_unify(a[2], doxa_list(xs));
}
// the lines of a text; a final newline does not start another line
DOXA_FN doxa_str_lines(doxaTerm **a) {
  std::string_view s = SV(a[0]);
  doxaVec xs;
  for (size_t i = 0; i < s.size();) {
    size_t j = s.find('\n', i);
    size_t e = j == std::string_view::npos ? s.size() : j;
    xs.push_back(stringSlice(a[0], i, e - i - (e > i && s[e - 1] == '\r')));
    i = e + 1;
  }
  return doxa_unify(a[1], doxa_list(xs));
}
DOXA_FN doxa_str_trim(doxaTerm **a) {
  std::string_view s = SV(a[0]);
  const char *ws = " \t\r\n";
  size_t i = s.find_first_not_of(ws);
  return doxa_unify(a[1], i == std::string_view::npos ? doxa_string_n("", 0)
                                                      : stringSlice(a[0], i, s.find_last_not_of(ws) - i + 1));
}
// copy_string S: S with bytes of its own, so that a small slice does not keep a
// large string alive
DOXA_FN doxa_str_copy(doxaTerm **a) {
  std::string_view s = SV(a[0]);
  return doxa_unify(a[1], doxa_string_n(s.data(), s.size()));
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
// substring S From N: a slice, which shares the bytes of S
DOXA_FN doxa_str_sub_n(doxaTerm *s, int64_t from, int64_t n, doxaTerm **out) {
  int64_t len = (int64_t)SV(s).size();
  from = std::max<int64_t>(from, 0), n = std::max<int64_t>(n, 0);
  *out = from >= len ? doxa_string_n("", 0) : stringSlice(s, (size_t)from, (size_t)std::min(n, len - from));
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
