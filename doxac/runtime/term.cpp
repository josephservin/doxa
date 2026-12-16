// Terms, unification, the trail, standard order and term printing.
#include "rt.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unordered_map>

// ---------------------------------------------------------------------------
// Allocation: a bump allocator (no garbage collection). Only one process
// runs at a time, so no locking is needed.

void *k_alloc(size_t n) {
  static char *Cur = nullptr, *End = nullptr;
  n = (n + 15) & ~(size_t)15;
  if (Cur + n > End) {
    size_t Chunk = n > (1u << 20) ? n : (8u << 20);
    Cur = (char *)malloc(Chunk);
    if (!Cur) {
      k_fatal("out of memory");
    }
    End = Cur + Chunk;
  }
  void *P = Cur;
  Cur += n;
  return P;
}

[[noreturn]] void k_fatal(const std::string &msg) {
  fflush(stdout);
  fprintf(stderr, "Doxa runtime error: %s\n", msg.c_str());
  exit(1);
}

static KTerm *newTerm(int32_t tag) {
  KTerm *t = (KTerm *)k_alloc(sizeof(KTerm));
  memset(t, 0, sizeof(KTerm));
  t->tag = tag;
  return t;
}

extern "C" KTerm *k_var(void) {
  KTerm *t = newTerm(T_REF);
  t->ref = t;
  return t;
}

extern "C" KTerm *k_int(int64_t v) {
  KTerm *t = newTerm(T_INT);
  t->i = v;
  return t;
}

extern "C" KTerm *k_float(double v) {
  KTerm *t = newTerm(T_FLOAT);
  t->f = v;
  return t;
}

extern "C" KTerm *k_string(const char *s) {
  KTerm *t = newTerm(T_STR);
  size_t n = strlen(s);
  char *c = (char *)k_alloc(n + 1);
  memcpy(c, s, n + 1);
  t->name = c;
  return t;
}

static KTerm *stringTerm(const std::string &s) { return k_string(s.c_str()); }

extern "C" KTerm *k_atom(const char *name, int32_t tag) {
  // Constants are shared
  static std::map<std::pair<std::string, int32_t>, KTerm *> Atoms;
  KTerm *&a = Atoms[{name, tag}];
  if (!a) {
    a = (KTerm *)malloc(sizeof(KTerm));
    memset(a, 0, sizeof(KTerm));
    a->tag = T_STRUCT;
    a->name = strdup(name);
    a->ctor = tag;
  }
  return a;
}

extern "C" KTerm *k_struct(const char *name, int32_t tag, int32_t arity, KTerm **args) {
  if (arity == 0) {
    return k_atom(name, tag);
  }
  KTerm *t = newTerm(T_STRUCT);
  t->name = name;
  t->ctor = tag;
  t->arity = arity;
  t->args = (KTerm **)k_alloc(sizeof(KTerm *) * arity);
  memcpy(t->args, args, sizeof(KTerm *) * arity);
  return t;
}

extern "C" KTerm *k_closure(KProc cps, KDirect direct, int32_t arity, int32_t ncap, KTerm **cap) {
  KTerm *t = newTerm(T_CLOSURE);
  t->cps = cps;
  t->direct = direct;
  t->arity = arity;
  t->ncap = ncap;
  if (ncap) {
    t->args = (KTerm **)k_alloc(sizeof(KTerm *) * ncap);
    memcpy(t->args, cap, sizeof(KTerm *) * ncap);
  }
  return t;
}

KTerm *k_list(const std::vector<KTerm *> &elems) {
  KTerm *l = k_atom("nil", 0);
  for (size_t i = elems.size(); i-- > 0;) {
    KTerm *a[2] = {elems[i], l};
    l = k_struct("::", 1, 2, a);
  }
  return l;
}

bool listToVector(KTerm *l, std::vector<KTerm *> &out) {
  for (l = deref(l);; l = deref(l->args[1])) {
    if (l->tag != T_STRUCT) {
      return false;
    }
    if (l->arity == 0 && !strcmp(l->name, "nil")) {
      return true;
    }
    if (l->arity != 2 || strcmp(l->name, "::")) {
      return false;
    }
    out.push_back(deref(l->args[0]));
  }
}

// ---------------------------------------------------------------------------
// Unification and the trail

static void bind(KTerm *v, KTerm *t) {
  v->ref = t;
  currentTrail().push_back(v);
}

extern "C" int32_t k_unify(KTerm *a, KTerm *b) {
  a = deref(a);
  b = deref(b);
  if (a == b) {
    return 1;
  }
  if (a->tag == T_REF) {
    bind(a, b);
    return 1;
  }
  if (b->tag == T_REF) {
    bind(b, a);
    return 1;
  }
  if (a->tag != b->tag) {
    return 0;
  }
  switch (a->tag) {
  case T_INT:
    return a->i == b->i;
  case T_FLOAT:
    return a->f == b->f;
  case T_STR:
    return !strcmp(a->name, b->name);
  case T_STRUCT:
    if (a->arity != b->arity || a->ctor != b->ctor || strcmp(a->name, b->name)) {
      return 0;
    }
    for (int32_t i = 0; i < a->arity; ++i) {
      if (!k_unify(a->args[i], b->args[i])) {
        return 0;
      }
    }
    return 1;
  case T_CHAN:
    return a->chan == b->chan;
  case T_CLOSURE:
    k_fatal("attempt to unify two higher-order values");
  }
  return 0;
}

extern "C" int64_t k_mark(void) { return (int64_t)currentTrail().size(); }

extern "C" void k_undo(int64_t mark) {
  std::vector<KTerm *> &tr = currentTrail();
  while ((int64_t)tr.size() > mark) {
    KTerm *v = tr.back();
    tr.pop_back();
    v->ref = v;
  }
}

extern "C" int64_t k_barrier(void) {
  static int64_t next = 1000;
  return ++next;
}

extern "C" int64_t k_ret_barrier(void *env) { return *(int64_t *)env; }

extern "C" KTerm *k_arg(KTerm *t, int32_t i) {
  t = deref(t);
  if (t->tag != T_STRUCT || i >= t->arity) {
    k_fatal("bad type class dictionary");
  }
  return t->args[i];
}

extern "C" void k_det_failed(const char *proc) {
  k_fatal(std::string("det procedure ") + proc + " failed");
}

// ---------------------------------------------------------------------------
// Higher-order calls

static KTerm **closureArgs(KTerm *c, KTerm **args, int32_t n) {
  if (c->ncap + n != c->arity) {
    k_fatal("higher-order call with " + std::to_string(n) + " arguments to a closure expecting " +
            std::to_string(c->arity - c->ncap));
  }
  KTerm **all = (KTerm **)k_alloc(sizeof(KTerm *) * (c->arity ? c->arity : 1));
  for (int32_t i = 0; i < c->ncap; ++i) {
    all[i] = c->args[i];
  }
  for (int32_t i = 0; i < n; ++i) {
    all[c->ncap + i] = args[i];
  }
  return all;
}

extern "C" int64_t k_call(KTerm *c, KTerm **args, int32_t n, KCont *k) {
  c = deref(c);
  if (c->tag != T_CLOSURE) {
    k_fatal("call of a value that is not a closure");
  }
  return c->cps(closureArgs(c, args, n), k);
}

extern "C" int32_t k_call_once(KTerm *c, KTerm **args, int32_t n) {
  c = deref(c);
  if (c->tag != T_CLOSURE) {
    k_fatal("call of a value that is not a closure");
  }
  KTerm **all = closureArgs(c, args, n);
  if (c->direct) {
    return c->direct(all);
  }
  int64_t b = k_barrier();
  KCont k = {k_ret_barrier, &b};
  return c->cps(all, &k) == b;
}

// ---------------------------------------------------------------------------
// Ground terms, copying, standard order

bool isGround(KTerm *t) {
  t = deref(t);
  if (t->tag == T_REF) {
    return false;
  }
  if (t->tag == T_STRUCT || t->tag == T_CLOSURE) {
    int32_t n = t->tag == T_STRUCT ? t->arity : t->ncap;
    for (int32_t i = 0; i < n; ++i) {
      if (!isGround(t->args[i])) {
        return false;
      }
    }
  }
  return true;
}

KTerm *copyTerm(KTerm *t) {
  t = deref(t);
  if (t->tag == T_REF) {
    return k_var();
  }
  if (t->tag == T_STRUCT && t->arity) {
    std::vector<KTerm *> a(t->arity);
    for (int32_t i = 0; i < t->arity; ++i) {
      a[i] = copyTerm(t->args[i]);
    }
    return k_struct(t->name, t->ctor, t->arity, a.data());
  }
  if (t->tag == T_CLOSURE && t->ncap) {
    std::vector<KTerm *> a(t->ncap);
    for (int32_t i = 0; i < t->ncap; ++i) {
      a[i] = copyTerm(t->args[i]);
    }
    return k_closure(t->cps, t->direct, t->arity, t->ncap, a.data());
  }
  return t;
}

int compareTerms(KTerm *a, KTerm *b) {
  a = deref(a);
  b = deref(b);
  if (a == b) {
    return 0;
  }
  if (a->tag != b->tag) {
    return a->tag < b->tag ? -1 : 1;
  }
  switch (a->tag) {
  case T_REF:
    return a < b ? -1 : 1;
  case T_INT:
    return a->i < b->i ? -1 : a->i > b->i ? 1 : 0;
  case T_FLOAT:
    return a->f < b->f ? -1 : a->f > b->f ? 1 : 0;
  case T_STR: {
    int c = strcmp(a->name, b->name);
    return c < 0 ? -1 : c > 0 ? 1 : 0;
  }
  case T_STRUCT: {
    if (a->ctor != b->ctor) {
      return a->ctor < b->ctor ? -1 : 1;
    }
    if (a->arity != b->arity) {
      return a->arity < b->arity ? -1 : 1;
    }
    int c = strcmp(a->name, b->name);
    if (c) {
      return c < 0 ? -1 : 1;
    }
    for (int32_t i = 0; i < a->arity; ++i) {
      int r = compareTerms(a->args[i], b->args[i]);
      if (r) {
        return r;
      }
    }
    return 0;
  }
  case T_CHAN:
    return a->chan < b->chan ? -1 : 1;
  case T_CLOSURE:
    k_fatal("attempt to compare higher-order values");
  }
  return 0;
}

// ---------------------------------------------------------------------------
// Printing in K syntax (as io.write does)

static bool isOpName(const char *n) {
  static const char *Ops[] = {"-", "+", "*", "/", "=", "<", ">", "=<", ">=", "::", "^", "->",
                              ";", ",", "++", "//", "mod", "rem", "\\=", "=>", "<=", nullptr};
  for (int i = 0; Ops[i]; ++i) {
    if (!strcmp(n, Ops[i])) {
      return true;
    }
  }
  return false;
}

static std::string quoteName(const char *n) {
  if (!*n) {
    return "''";
  }
  bool plain = islower((unsigned char)n[0]);
  for (const char *p = n; plain && *p; ++p) {
    plain = isalnum((unsigned char)*p) || *p == '_';
  }
  if (plain || !strcmp(n, "nil") || !strcmp(n, "{}")) {
    return n;
  }
  bool symbolic = true;
  for (const char *p = n; *p; ++p) {
    symbolic &= strchr("+-*/\\^<>=~:.?@#&$", *p) != nullptr;
  }
  if (symbolic) {
    return n;
  }
  std::string s = "'";
  for (const char *p = n; *p; ++p) {
    if (*p == '\'') {
      s += "\\'";
    } else {
      s += *p;
    }
  }
  return s + "'";
}

static std::string quoteString(const char *s) {
  std::string r = "\"";
  for (const char *p = s; *p; ++p) {
    switch (*p) {
    case '"': r += "\\\""; break;
    case '\\': r += "\\\\"; break;
    case '\n': r += "\\n"; break;
    case '\t': r += "\\t"; break;
    default: r += *p;
    }
  }
  return r + "\"";
}

static std::string showFloat(double f) {
  char buf[64];
  snprintf(buf, sizeof buf, "%.15g", f);
  if (!strpbrk(buf, ".eEn")) {
    strcat(buf, ".0");
  }
  return buf;
}

static std::string showArg(KTerm *t);

std::string showTerm(KTerm *t, bool quoteStrings) {
  t = deref(t);
  switch (t->tag) {
  case T_REF: {
    char buf[32];
    snprintf(buf, sizeof buf, "_%lu", ((unsigned long)(uintptr_t)t >> 4) % 100000);
    return buf;
  }
  case T_INT:
    return std::to_string(t->i);
  case T_FLOAT:
    return showFloat(t->f);
  case T_STR:
    return quoteStrings ? quoteString(t->name) : std::string(t->name);
  case T_CLOSURE:
    return "<<closure>>";
  case T_CHAN: {
    char buf[32];
    snprintf(buf, sizeof buf, "<<channel %d>>", (int)t->i);
    return buf;
  }
  case T_STRUCT:
    break;
  }
  if (!strcmp(t->name, "::") && t->arity == 2) {
    std::string s = "[" + showTerm(t->args[0]);
    KTerm *r = deref(t->args[1]);
    while (r->tag == T_STRUCT && r->arity == 2 && !strcmp(r->name, "::")) {
      s += ", " + showTerm(r->args[0]);
      r = deref(r->args[1]);
    }
    if (!(r->tag == T_STRUCT && r->arity == 0 && !strcmp(r->name, "nil"))) {
      s += " | " + showTerm(r);
    }
    return s + "]";
  }
  if (!strcmp(t->name, "{}")) {
    std::string s = "{";
    for (int32_t i = 0; i < t->arity; ++i) {
      s += (i ? ", " : "") + showTerm(t->args[i]);
    }
    return s + "}";
  }
  if (t->arity == 2 && isOpName(t->name)) {
    return showArg(t->args[0]) + " " + t->name + " " + showArg(t->args[1]);
  }
  if (t->arity == 0) {
    return !strcmp(t->name, "nil") ? "[]" : quoteName(t->name);
  }
  // application by juxtaposition, as K writes it: f a (g b)
  std::string s = quoteName(t->name);
  for (int32_t i = 0; i < t->arity; ++i) {
    s += " " + showArg(t->args[i]);
  }
  return s;
}

// An argument of an application: compound terms are parenthesised
static std::string showArg(KTerm *t) {
  t = deref(t);
  bool compound = (t->tag == T_STRUCT && t->arity > 0 && strcmp(t->name, "::") && strcmp(t->name, "{}")) ||
                  (t->tag == T_INT && t->i < 0) || (t->tag == T_FLOAT && t->f < 0);
  std::string s = showTerm(t);
  return compound ? "(" + s + ")" : s;
}

KTerm *showAsString(KTerm *t) { return stringTerm(showTerm(t)); }
