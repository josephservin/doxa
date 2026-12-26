// Terms, unification, the trail, standard order and term printing.
#include "rt.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <map>
#include <unordered_map>
#include <mutex>
#include <unistd.h>

// ---------------------------------------------------------------------------
// Construction. A cell is as long as its tag needs; arguments follow it.

// Constants of pi carry increasing stamps. A variable remembers the stamp of
// the newest constant that existed when it was created, and may only be bound
// to terms whose constants are not newer: the scope condition of pi.
static std::atomic<int64_t> Stamp{0};

static const size_t SmallCell = offsetof(edoxaTerm, xargs);
static const size_t StructCell = offsetof(edoxaTerm, cps);

// Inlined, so that size is a constant and clearing the cell is a few stores
__attribute__((always_inline)) static inline edoxaTerm *newCell(int32_t tag, size_t size, int32_t nargs) {
  edoxaTerm *t = (edoxaTerm *)heapAlloc(H_CELL, size + sizeof(edoxaTerm *) * nargs);
  memset(t, 0, size);
  t->tag = tag;
  if (size > SmallCell) {
    t->xargs = (edoxaTerm **)((char *)t + size);
  }
  return t;
}

// The caller stores the arguments before it allocates again
static void copyArgs(edoxaTerm *t, edoxaTerm **args, int32_t n) {
  switch (n) { // most terms are small: no call of memcpy
  case 3: t->args()[2] = args[2]; [[fallthrough]];
  case 2: t->args()[1] = args[1]; [[fallthrough]];
  case 1: t->args()[0] = args[0]; break;
  default: memcpy(t->args(), args, sizeof(edoxaTerm *) * n);
  }
}

static edoxaTerm *newTerm(int32_t tag, size_t size, int32_t nargs = 0) {
  edoxaTerm *t = newCell(tag, size, nargs);
  memset((char *)t + size, 0, sizeof(edoxaTerm *) * nargs);
  return t;
}

static edoxaTerm *varWithStamp(int64_t stamp) {
  edoxaTerm *t = newCell(T_REF, SmallCell, 0);
  t->ref = t;
  t->stamp = stamp;
  t->serial = ++currentWorker()->serial;
  return t;
}

extern "C" edoxaTerm *edoxa_var(void) { return varWithStamp(Stamp.load(std::memory_order_relaxed)); }

// The numbers from SmallMin to SmallMax are made once, outside the heap, and
// shared: a number is never changed after it is made (only compound terms and
// variables are written to), and the collector leaves alone a pointer that is
// not into the heap, as it does for atoms. The size and the shift of every
// array, and most counters, then cost no cell.
static constexpr int64_t SmallMin = -256, SmallMax = 1023;
// Compiled code takes them from here too (edoxa_small_ints), without a call
extern "C" {
alignas(64) edoxaTerm edoxa_small_ints[SmallMax - SmallMin + 1];
}
static edoxaTerm *const SmallInts = edoxa_small_ints;
static_assert(sizeof(edoxaTerm) == 56 && T_INT == 1 && T_STR == 3 && T_STRUCT == 4, "codegen.cpp builds cells with this layout");
[[maybe_unused]] static const bool SmallIntsMade = [] {
  for (int64_t v = SmallMin; v <= SmallMax; ++v) {
    SmallInts[v - SmallMin].tag = T_INT;
    SmallInts[v - SmallMin].i = v;
  }
  return true;
}();

extern "C" edoxaTerm *edoxa_int(int64_t v) {
  if ((uint64_t)(v - SmallMin) <= (uint64_t)(SmallMax - SmallMin)) {
    return &SmallInts[v - SmallMin];
  }
  edoxaTerm *t = newCell(T_INT, SmallCell, 0);
  t->i = v;
  return t;
}

extern "C" edoxaTerm *edoxa_float(double v) {
  edoxaTerm *t = newCell(T_FLOAT, SmallCell, 0);
  t->f = v;
  return t;
}

static const char *heapString(const char *s, size_t n) {
  char *c = (char *)heapAlloc(H_DATA, n + 1);
  memcpy(c, s, n);
  c[n] = 0;
  return c;
}

// A string keeps its length, so that size, substring and the other operations
// on positions take constant time (the layout: strLen in rt.h). Its bytes
// follow the cell, in one allocation, with a zero byte after them for C.
static edoxaTerm *stringCell(size_t n, size_t extra, size_t &head) {
  bool large = n > (size_t)INT32_MAX;
  head = large ? 24 : 16;
  edoxaTerm *t = (edoxaTerm *)heapAlloc(H_CELL, head + extra);
  t->tag = T_STR;
  t->arity = large ? -1 : (int32_t)n;
  if (large) {
    t->i = (int64_t)n;
  }
  return t;
}

extern "C" edoxaTerm *edoxa_string_n(const char *s, size_t n) {
  size_t head;
  edoxaTerm *t = stringCell(n, n + 1, head); // s stays alive: the caller holds it
  char *c = (char *)t + head;
  memcpy(c, s, n);
  c[n] = 0;
  t->str = c;
  return t;
}

extern "C" const char *edoxa_string_bytes(edoxaTerm *t, size_t *len, int32_t *terminated) {
  t = deref(t);
  if (t->tag != T_STR) {
    return nullptr;
  }
  *len = strLen(t);
  *terminated = t->str == (const char *)t + (t->arity < 0 ? 24 : 16); // bytes of its own (stringCell)
  return t->str;
}

// shown X: a string as it is, any other term in Edoxa syntax (lib/proofs.edoxa)
extern "C" int32_t edoxa_term_shown(edoxaTerm **a) {
  edoxaTerm *t = deref(a[0]);
  return edoxa_unify(a[1], t->tag == T_STR ? t : stringTerm(showTerm(t, false)));
}

static edoxaTerm *newConst(const char *name, int64_t stamp);

// settled X Y: Y is X with a constant for each unbound variable, so that it can be
// sent on a channel (lib/proofs.edoxa)
extern "C" int32_t edoxa_term_settled(edoxaTerm **a) {
  if (isGround(a[0])) {
    return edoxa_unify(a[1], a[0]);
  }
  VarMap vars;
  edoxaTerm *t = copyTermWith(a[0], vars);
  for (size_t i = 0; i < vars.size(); i += 2) {
    std::string name = "_" + std::to_string(i / 2 + 1);
    if (!edoxa_unify(vars[i + 1], newConst(name.c_str(), 0))) {
      return 0;
    }
  }
  return edoxa_unify(a[1], t);
}

// call_name C: the predicate of a goal in a proof (lib/proofs.edoxa)
extern "C" int32_t edoxa_call_name(edoxaTerm **a) {
  edoxaTerm *t = deref(a[0]);
  return edoxa_unify(a[1], edoxa_string(t->tag == T_STRUCT ? t->name() : ""));
}

extern "C" edoxaTerm *edoxa_string(const char *s) { return edoxa_string_n(s, strlen(s)); }

// n bytes of the string s from `from` on, sharing its bytes: no copy. A slice has
// no zero byte after its end; everything goes by the length. The collector keeps
// the bytes of s alive for it, since a pointer into a block keeps the block.
edoxaTerm *stringSlice(edoxaTerm *s, size_t from, size_t n) {
  s = deref(s);
  if (from == 0 && n == strLen(s)) {
    return s;
  }
  if (n == 0) {
    return edoxa_string_n("", 0);
  }
  size_t head;
  const char *c = s->str + from;
  edoxaTerm *t = stringCell(n, 0, head);
  t->str = c;
  return t;
}

// up to the first null byte, as before strings knew their length
edoxaTerm *stringTerm(const std::string &s) {
  return edoxa_string_n(s.data(), s.size());
}

// ---------------------------------------------------------------------------
// Constructors (rt.h): their numbers, names and indexes

const char *edoxaCtorName[EdoxaMaxCtors];
int32_t edoxaCtorIndex[EdoxaMaxCtors];
static std::mutex CtorMu;
static std::unordered_map<std::string, int32_t> CtorIds; // "index:name"
static int32_t NumCtors = 0;
// The shared cell of each constructor without arguments; never collected
static std::atomic<edoxaTerm *> AtomCells[EdoxaMaxCtors];

static std::string ctorKey(const char *name, int32_t index) { return std::to_string(index) + ":" + name; }

// With CtorMu held
static int32_t addCtor(const char *name, int32_t index) {
  if (NumCtors == EdoxaMaxCtors) {
    dieWith("too many constructors");
  }
  int32_t id = NumCtors++;
  edoxaCtorName[id] = name;
  edoxaCtorIndex[id] = index;
  CtorIds.emplace(ctorKey(name, index), id);
  return id;
}

int32_t ctorId(const char *name, int32_t index) {
  std::lock_guard<std::mutex> L(CtorMu);
  auto It = CtorIds.find(ctorKey(name, index));
  return It != CtorIds.end() ? It->second : addCtor(strdup(name), index);
}

// The constructors of the program, numbered by the compiler: before anything
// else is numbered (from the program's main, before edoxa_main)
extern "C" void edoxa_ctors(const char *const *names, const int32_t *indexes, int32_t n) {
  std::lock_guard<std::mutex> L(CtorMu);
  if (NumCtors != 0) {
    dieWith("the constructors of the program come too late");
  }
  for (int32_t i = 0; i < n; ++i) {
    if (addCtor(names[i], indexes[i]) != i) {
      dieWith("a constructor of the program appears twice");
    }
  }
}

edoxaTerm *atomOf(int32_t cid) {
  edoxaTerm *a = AtomCells[cid].load(std::memory_order_acquire);
  if (!a) {
    edoxaTerm *n = (edoxaTerm *)calloc(1, sizeof(edoxaTerm));
    n->tag = T_STRUCT;
    n->cid = cid;
    n->cname = edoxaCtorName[cid];
    if (AtomCells[cid].compare_exchange_strong(a, n, std::memory_order_acq_rel)) {
      a = n;
    } else {
      free(n);
    }
  }
  return a;
}

extern "C" edoxaTerm *edoxa_atom_id(int32_t cid) { return atomOf(cid); }

extern "C" edoxaTerm *edoxa_atom(const char *name, int32_t tag) {
  // Names are static strings, so a small cache by address avoids most look-ups
  AtomSlot &C = currentWorker()->atoms[(((uintptr_t)name >> 2) ^ (uintptr_t)tag * 31) & 1023];
  if (C.name == name && C.tag == tag) {
    return C.atom;
  }
  edoxaTerm *a = atomOf(ctorId(name, tag));
  C = {name, tag, a};
  return a;
}

// A structure with arguments: the caller stores them before it allocates again
static inline edoxaTerm *newStruct(int32_t cid, int32_t arity) {
  edoxaTerm *t = (edoxaTerm *)heapAlloc(H_CELL, 16 + sizeof(edoxaTerm *) * (size_t)arity);
  t->tag = T_STRUCT;
  t->arity = arity;
  t->cid = cid;
  t->slevel = 0;
  return t;
}


// A constant equal only to itself
static edoxaTerm *newConst(const char *name, int64_t stamp) {
  const char *c = heapString(name, strlen(name));
  edoxaTerm *t = newTerm(T_STRUCT, StructCell);
  t->cname = c;
  t->cid = -1;
  t->i = stamp;
  return t;
}

// pi x\ G: a new constant
extern "C" edoxaTerm *edoxa_fresh(void) {
  static std::atomic<int> Counter{0};
  char buf[32];
  snprintf(buf, sizeof buf, "c%d", ++Counter);
  return newConst(buf, ++Stamp);
}

edoxaTerm *structOf(int32_t cid, int32_t arity, edoxaTerm **args) {
  if (arity == 0) {
    return atomOf(cid);
  }
  edoxaTerm *t = newStruct(cid, arity);
  copyArgs(t, args, arity);
  return t;
}

extern "C" edoxaTerm *edoxa_struct_id(int32_t cid, int32_t arity, edoxaTerm **args) { return structOf(cid, arity, args); }

extern "C" edoxaTerm *edoxa_struct(const char *name, int32_t tag, int32_t arity, edoxaTerm **args) {
  return arity == 0 ? edoxa_atom(name, tag) : structOf(ctorId(name, tag), arity, args);
}

extern "C" edoxaTerm *edoxa_closure(edoxaProc cps, edoxaDirect direct, int32_t arity, int32_t ncap, edoxaTerm **cap,
                                 int32_t kind) {
  edoxaTerm *t = newTerm(T_CLOSURE, sizeof(edoxaTerm), ncap);
  t->cps = cps;
  t->direct = direct;
  t->arity = arity;
  t->ncap = ncap;
  t->kind = kind;
  if (ncap) {
    memcpy(t->args(), cap, sizeof(edoxaTerm *) * ncap);
  }
  return t;
}

// F(args), F unbound
static edoxaTerm *newApp(edoxaTerm *f, int32_t n, edoxaTerm **args) {
  edoxaTerm *t = newTerm(T_APP, StructCell, n + 1);
  t->ref = t;
  t->arity = n + 1;
  t->args()[0] = f;
  memcpy(t->args() + 1, args, sizeof(edoxaTerm *) * n);
  return t;
}

edoxaTerm *edoxa_list(const edoxaVec &elems) {
  edoxaTerm *l = atomOf(EDOXA_CTOR("nil", 0));
  for (size_t i = elems.size(); i-- > 0;) {
    edoxaTerm *a[2] = {elems[i], l};
    l = structOf(EDOXA_CTOR("::", 1), 2, a);
  }
  return l;
}

bool listToVector(edoxaTerm *l, edoxaVec &out) {
  for (l = deref(l);; l = deref(l->args()[1])) {
    if (l->tag != T_STRUCT) {
      return false;
    }
    if (l->arity == 0 && l->cid == EDOXA_CTOR("nil", 0)) {
      return true;
    }
    if (l->arity != 2 || l->cid != EDOXA_CTOR("::", 1)) {
      return false;
    }
    out.push_back(deref(l->args()[0]));
  }
}

// ---------------------------------------------------------------------------
// The trail

static bool sameClosure(edoxaTerm *a, edoxaTerm *b);

static int32_t unify(edoxaTerm *a, edoxaTerm *b);

void bindRaw(edoxaTerm *v, edoxaTerm *t) {
  v->ref = t;
  Trail &tr = currentTrail();
  tr.push(v);
  if (v->arity && v->tag == T_REF) {
    tr.wake = true;
  }
}

extern "C" int64_t edoxa_mark(void) { return currentTrail().top; }

extern "C" void edoxa_undo(int64_t mark) {
  Trail &T = currentTrail();
  std::vector<TrailEntry> &tr = T.entries;
  while (!tr.empty() && tr.back().pos >= mark) {
    edoxaTerm *v = tr.back().var;
    tr.pop_back();
    if (v->tag == T_STRUCT) { // a level that held while bindings did
      v->slevel = 0;
    } else {
      v->ref = v;
    }
  }
  T.fresh = std::min(T.fresh, tr.size());
  while (T.delayed && T.delayed->pos >= mark) {
    T.delayed = T.delayed->next;
  }
}

extern "C" int64_t edoxa_barrier(void) { return (int64_t)nextBarrier(); }

extern "C" int64_t edoxa_ret_barrier(void *env) { return *(int64_t *)env; }

extern "C" edoxaTerm *edoxa_arg(edoxaTerm *t, int32_t i) {
  t = deref(t);
  if (t->tag != T_STRUCT || i >= t->arity) {
    edoxa_fatal("bad type class dictionary");
  }
  return t->args()[i];
}

extern "C" void edoxa_det_failed(const char *proc) {
  edoxa_fatal(std::string("det procedure ") + proc + " failed");
}

// ---------------------------------------------------------------------------
// Higher-order calls

static edoxaTerm **closureArgs(edoxaTerm *c, edoxaTerm **args, int32_t n) {
  if (c->ncap + n != c->arity) {
    edoxa_fatal("higher-order call with " + std::to_string(n) + " arguments to a closure expecting " +
               std::to_string(c->arity - c->ncap));
  }
  edoxaTerm **all = (edoxaTerm **)edoxa_alloc(sizeof(edoxaTerm *) * (c->arity ? c->arity : 1));
  for (int32_t i = 0; i < c->ncap; ++i) {
    all[i] = c->args()[i];
  }
  for (int32_t i = 0; i < n; ++i) {
    all[c->ncap + i] = args[i];
  }
  return all;
}

extern "C" int64_t edoxa_call(edoxaTerm *c, edoxaTerm **args, int32_t n, edoxaCont *k) {
  c = deref(c);
  if (c->tag != T_CLOSURE) {
    edoxa_fatal("call of a value that is not a closure");
  }
  return c->cps(closureArgs(c, args, n), k);
}

static int32_t callClosure(edoxaTerm *c, edoxaTerm **all) {
  if (c->direct) {
    return c->direct(all);
  }
  int64_t b = edoxa_barrier();
  edoxaCont k = {edoxa_ret_barrier, &b};
  return c->cps(all, &k) == b;
}

extern "C" int32_t edoxa_call_once(edoxaTerm *c, edoxaTerm **args, int32_t n) {
  c = deref(c);
  if (c->tag != T_CLOSURE) {
    edoxa_fatal("call of a value that is not a closure");
  }
  return callClosure(c, closureArgs(c, args, n));
}

// ---------------------------------------------------------------------------
// Abstractions as data
//
// A function value X1\ ... Xn\ t is a compiled closure or, when unification
// computed it, a T_LAM cell: its parameters are constants that occur nowhere
// else, so substitution cannot capture. Applying a function value that is
// still unbound gives a T_APP cell, evaluated by deref once it is bound.

// The newest thing in a compound term or T_LAM: the level of a constant with stamp s
// is 2s, that of an unbound variable 2s + 1. Solver finds it out, and the cell keeps it
// as a word: (level + 1) * 2, + 1 if it holds only while the present bindings
// do. Then it is on the trail, and edoxa_undo forgets it. A structure keeps the
// word in slevel, if it fits in 32 bits (else it is not kept); a T_LAM in i,
// forgotten by making ref the cell itself. 0: not known. Binding a variable
// cannot raise a level, since the value is not newer than the variable.
static inline int64_t levelWord(const edoxaTerm *t) {
  return t->tag == T_STRUCT ? t->slevel : t->ref == t ? 0 : t->i;
}
static inline int64_t levelOf(const edoxaTerm *t) {
  int64_t w = levelWord(t);
  return w == 0 ? -1 : (w >> 1) - 1;
}

// A substitution is done as far as needed. It copies the top of a term; what is
// below becomes a pending cell, T_APP with arity 0, which deref evaluates like
// other applications. So opening an abstraction does not cost the size of its body,
// and opening nested ones does not copy the innermost body once for each: a
// substitution that meets a pending cell is merged with that of the cell. When this
// happens to a cell again (arity -1), it belongs to a term that is used more than
// once, and is evaluated completely, so that the work is not repeated.

// A substitution: the first binding of a constant counts
struct Env {
  edoxaTerm *from, *to;
  Env *next;
};

static Env *newEnv(edoxaTerm *from, edoxaTerm *to, Env *next) {
  Env *e = (Env *)edoxa_alloc(sizeof(Env));
  e->from = from;
  e->to = to;
  e->next = next;
  return e;
}

static Env *envOf(int32_t n, edoxaTerm **from, edoxaTerm **to) {
  Env *e = nullptr;
  for (int32_t i = n; i-- > 0;) {
    e = newEnv(deref(from[i]), to[i], e);
  }
  return e;
}

static Env *lookup(Env *e, const edoxaTerm *c) {
  while (e && e->from != c) {
    e = e->next;
  }
  return e;
}

static edoxaTerm *newPending(edoxaTerm *t, Env *e) {
  edoxaTerm *p = newCell(T_APP, SmallCell, 0);
  p->ref = p;
  p->env = e;
  p->body = t;
  return p;
}

// As deref, but a pending substitution stays one
static edoxaTerm *derefPending(edoxaTerm *t) {
  while ((t->tag == T_REF || t->tag == T_APP) && t->ref != t) {
    t = t->ref;
  }
  return isPending(t) ? t : deref(t);
}

static bool isAtomic(const edoxaTerm *t) {
  return (t->tag >= T_INT && t->tag <= T_STR) || (t->tag == T_STRUCT && t->arity == 0) || t->tag == T_CHAN ||
         t->tag == T_HANDLE;
}

// The substitution that does first a, then b
static Env *compose(Env *a, Env *b) {
  Env *first = nullptr, **last = &first, *same = a; // same: not copied yet
  for (Env *e = a; e; e = e->next) {
    edoxaTerm *t = derefPending(e->to), *to = t;
    if (isConst(t)) {
      Env *f = lookup(b, t);
      to = f ? f->to : t;
    } else if (!isAtomic(t)) {
      to = newPending(t, b);
    }
    if (to == t) {
      continue;
    }
    for (; same != e; same = same->next) {
      *last = newEnv(same->from, same->to, nullptr);
      last = &(*last)->next;
    }
    *last = newEnv(e->from, to, nullptr);
    last = &(*last)->next;
    same = e->next;
  }
  // The bindings of b, behind those of a. If b has only one, it may go in front
  if (!first && b && !b->next) {
    return lookup(a, b->from) ? a : newEnv(b->from, b->to, a);
  }
  for (; same; same = same->next) {
    *last = newEnv(same->from, same->to, nullptr);
    last = &(*last)->next;
  }
  *last = b;
  return first;
}

// Are the constants that e replaces newer than all of t? Parameters have stamp 0.
static bool tooNew(const edoxaTerm *t, const Env *e) {
  int64_t level = levelOf(t);
  while (level >= 0 && e && 2 * e->from->i > level) {
    e = e->next;
  }
  return level >= 0 && !e;
}

// How many levels of a term are copied at once (measured with benchmarks/)
static const int CopyDepth = 4;

static edoxaTerm *subst(edoxaTerm *t, Env *e, int depth) {
  t = derefPending(t);
  while (isPending(t)) {
    if (t->arity) { // met before: it is shared, so its value is worth keeping
      t = deref(t);
      break;
    }
    t->arity = -1;
    e = compose(t->env, e);
    t = derefPending(t->body);
  }
  switch (t->tag) {
  case T_STRUCT:
    if (t->arity == 0) {
      Env *b = isConst(t) ? lookup(e, t) : nullptr;
      return b ? b->to : t;
    }
    if (tooNew(t, e)) {
      return t;
    }
    break;
  case T_LAM:
    if (tooNew(t, e)) {
      return t;
    }
    for (int32_t i = 0; i < t->arity; ++i) {
      if (lookup(e, t->args()[i])) {
        // another copy of the abstraction binds it itself
        Env *kept = nullptr;
        for (Env *b = e; b; b = b->next) {
          if (b->from != t->args()[i] && !lookup(kept, b->from)) {
            kept = newEnv(b->from, b->to, kept);
          }
        }
        e = kept;
      }
    }
    break;
  case T_CLOSURE:
  case T_APP:
    break;
  default:
    return t;
  }
  int32_t k = t->tag == T_CLOSURE ? t->ncap : t->tag == T_LAM ? t->arity + 1 : t->arity;
  if (!e || k == 0) {
    return t;
  }
  if (depth == 0) {
    return newPending(t, e);
  }
  edoxaTerm *few[8];
  edoxaTerm **a = k <= 8 ? few : (edoxaTerm **)edoxa_alloc(sizeof(edoxaTerm *) * k);
  bool changed = false;
  for (int32_t i = 0; i < k; ++i) {
    a[i] = subst(t->args()[i], e, depth - 1);
    changed |= a[i] != t->args()[i] && a[i] != derefPending(t->args()[i]);
  }
  if (!changed) {
    return t;
  }
  switch (t->tag) {
  case T_STRUCT:
    return structOf(t->cid, t->arity, a);
  case T_CLOSURE:
    return edoxa_closure(t->cps, t->direct, t->arity, t->ncap, a, (int32_t)t->kind);
  case T_LAM: {
    edoxaTerm *l = newTerm(T_LAM, StructCell, k);
    l->arity = t->arity;
    copyArgs(l, a, k);
    return l;
  }
  default:
    return newApp(a[0], k - 1, a + 1);
  }
}

// c1\ ... cn\ t, with new parameters for the constants ci
static edoxaTerm *newLam(int32_t n, edoxaTerm **consts, edoxaTerm *t) {
  edoxaVec ps(n);
  for (int32_t i = 0; i < n; ++i) {
    ps[i] = newConst("x", 0);
  }
  edoxaTerm *body = subst(t, envOf(n, consts, ps.data()), CopyDepth);
  edoxaTerm *l = newTerm(T_LAM, StructCell, n + 1);
  l->arity = n;
  for (int32_t i = 0; i < n; ++i) {
    l->args()[i] = ps[i];
  }
  l->args()[n] = body;
  return l;
}

static int32_t params(edoxaTerm *f) { return f->tag == T_LAM ? f->arity : f->arity - f->ncap - 1; }

// The value of F(args): null when the function is undefined there
static edoxaTerm *applyVal(edoxaTerm *f, edoxaTerm **args, int32_t n) {
  f = deref(f);
  if (n == 0) {
    return f;
  }
  if (f->tag == T_REF) {
    return newApp(f, n, args);
  }
  if (f->tag == T_APP) {
    edoxaVec a(f->args() + 1, f->args() + f->arity);
    a.insert(a.end(), args, args + n);
    return newApp(f->args()[0], (int32_t)a.size(), a.data());
  }
  if (!isFunVal(f)) {
    edoxa_fatal("application of a value that is not a function: " + showTerm(f));
  }
  int32_t m = params(f);
  edoxaTerm *r;
  if (f->tag == T_LAM) {
    int32_t k = std::min(n, m);
    r = subst(f->args()[m], envOf(k, f->args(), args), CopyDepth);
    if (n < m) {
      edoxaTerm *l = newTerm(T_LAM, StructCell, m - n + 1);
      l->arity = m - n;
      memcpy(l->args(), f->args() + n, sizeof(edoxaTerm *) * (m - n));
      l->args()[m - n] = r;
      return l;
    }
  } else {
    if (n < m) {
      edoxaVec a(f->args(), f->args() + f->ncap);
      a.insert(a.end(), args, args + n);
      return edoxa_closure(f->cps, f->direct, f->arity, f->ncap + n, a.data(), (int32_t)f->kind);
    }
    edoxaVec a(args, args + m);
    a.push_back(r = edoxa_var());
    if (!callClosure(f, closureArgs(f, a.data(), m + 1))) {
      return nullptr;
    }
  }
  return n > m ? applyVal(r, args + m, n - m) : deref(r);
}

// The value of a function where it is undefined: equal to nothing
static edoxaTerm *undefined() { return atomOf(EDOXA_CTOR("$undefined", -2)); }
static bool isUndefined(edoxaTerm *t) { return t->tag == T_STRUCT && t->ctor() == -2; }

// An application met by deref: evaluate it if its function is known now. The
// value is kept in the cell, and on the trail, like a binding.
edoxaTerm *normApp(edoxaTerm *t) {
  if (t->arity <= 0) {
    edoxaTerm *r = subst(t->body, t->env, t->arity ? INT_MAX : CopyDepth);
    bindRaw(t, r);
    return r;
  }
  edoxaTerm *f = deref(t->args()[0]);
  if (f->tag == T_REF) {
    return t;
  }
  NoPreempt N;
  edoxaTerm *r = applyVal(f, t->args() + 1, t->arity - 1);
  r = r ? r : undefined();
  if (r != t) {
    bindRaw(t, r);
  }
  return r;
}

extern "C" int32_t edoxa_apply(edoxaTerm *f, edoxaTerm **args, int32_t n) {
  f = deref(f);
  if (f->tag == T_CLOSURE && f->ncap + n == f->arity) {
    return callClosure(f, closureArgs(f, args, n));
  }
  edoxaTerm *r = applyVal(f, args, n - 1);
  return r && edoxa_unify(args[n - 1], r);
}

// ---------------------------------------------------------------------------
// Unification
//
// First-order unification, extended to abstractions by Miller's higher-order
// patterns: F(c1, ..., cn) = t, where the ci are distinct constants of pi
// newer than F, has the most general solution F = c1\ ... cn\ t provided the
// constants of t are visible to F or among the ci. An equation that is not of
// this form is delayed.

static int32_t delay(edoxaTerm *a, edoxaTerm *b);

struct Solver {
  edoxaTerm *F;   // the unbound variable being solved
  int64_t stamp; // what it may contain
  int32_t n;     // and the constants it is applied to
  edoxaTerm **cs;
  bool failPattern = false;

  bool allowed(edoxaTerm *c) const {
    if (c->i <= stamp) {
      return true;
    }
    for (int32_t i = 0; i < n; ++i) {
      if (c == cs[i]) {
        return true;
      }
    }
    return false;
  }

  // Give the variable v the scope of F; what it could see of the ci it keeps
  // as arguments: v = v'(ci...)
  void raise(edoxaTerm *v) {
    edoxaVec vis;
    for (int32_t i = 0; i < n; ++i) {
      if (cs[i]->i <= v->stamp) {
        vis.push_back(cs[i]);
      }
    }
    edoxaTerm *w = varWithStamp(stamp);
    bindRaw(v, vis.empty() ? w : newApp(w, (int32_t)vis.size(), vis.data()));
  }

  // What has been seen of a term: the level of its newest part, and that of the
  // newest bound variable on the way, which backtracking may make unbound again
  // (Always: something else that depends on bindings)
  static const int64_t Always = INT64_MAX;
  struct Seen {
    int64_t level = 0, bound = -1;
    void part(int64_t l) { level = std::max(level, l); }
    void through(int64_t l) { bound = std::max(bound, l); }
  };

  // As deref
  static edoxaTerm *look(edoxaTerm *t, Seen &seen) {
    while (t->tag == T_REF && t->ref != t) {
      seen.through(2 * t->stamp + 1);
      t = t->ref;
    }
    if (t->tag == T_APP) {
      seen.through(Always);
      return deref(t);
    }
    return t;
  }

  void keep(edoxaTerm *t, const Seen &seen) {
    bool sure = seen.bound <= std::max(seen.level, 2 * stamp); // also after backtracking
    int64_t word = ((sure ? std::max(seen.level, seen.bound) : seen.level) + 1) * 2 + !sure;
    if (levelWord(t) == word) {
      return;
    }
    if (t->tag != T_STRUCT) {
      t->i = word;
    } else if (word <= INT32_MAX) {
      t->slevel = (int32_t)word;
    } else {
      t->slevel = 0; // not known: always safe, and nothing to undo
      return;
    }
    if (!sure) {
      currentTrail().push(t);
    }
  }

  // Make t a possible value for F: no F inside, and only allowed constants
  bool adjust(edoxaTerm *t) {
    Seen seen;
    return adjust(t, seen);
  }

  bool adjust(edoxaTerm *start, Seen &all) {
    Seen seen;
    int64_t length = 0; // of the way to the last arguments, e.g. along a list
    if (!walk(start, seen, length)) {
      return false;
    }
    for (edoxaTerm *t = start; length; --length) {
      t = deref(t);
      keep(t, seen);
      t = t->args()[t->tag == T_LAM ? t->arity : t->arity - 1];
    }
    all.part(seen.level);
    all.through(seen.bound);
    return true;
  }

  bool walk(edoxaTerm *t, Seen &seen, int64_t &length) {
    for (;; ++length) {
      t = look(t, seen);
      if (t->tag == T_LAM || (t->tag == T_STRUCT && t->arity)) {
        int64_t level = levelOf(t);
        if (level >= 0 && level <= 2 * stamp) { // F has the level 2 * stamp + 1
          seen.part(level);
          if (levelWord(t) & 1) {
            seen.through(Always);
          }
          return true;
        }
      }
      switch (t->tag) {
      case T_REF:
        if (t == F) {
          return false;
        }
        if (t->stamp > stamp) {
          raise(t);
          anything(seen);
        } else {
          seen.part(2 * t->stamp + 1);
        }
        return true;
      case T_STRUCT:
        if (t->arity == 0) {
          if (isConst(t)) {
            seen.part(2 * t->i);
            return allowed(t);
          }
          return !isUndefined(t);
        }
        for (int32_t i = 0; i + 1 < t->arity; ++i) {
          if (!adjust(t->args()[i], seen)) {
            return false;
          }
        }
        t = t->args()[t->arity - 1]; // the tail of a list, without recursion
        continue;
      case T_LAM:
        t = t->args()[t->arity];
        continue;
      case T_CLOSURE: {
        int64_t mark = edoxa_mark();
        bool ok = true;
        for (int32_t i = 0; i < t->ncap && ok; ++i) {
          ok = adjust(t->args()[i], seen);
        }
        if (ok || t->kind != 2) {
          return ok;
        }
        // The function may ignore what it captures: look at its values
        edoxa_undo(mark);
        edoxaVec ps(params(t));
        for (auto &p : ps) {
          p = newConst("x", 0);
        }
        edoxaTerm *r = applyVal(t, ps.data(), (int32_t)ps.size());
        anything(seen);
        return r && adjust(r);
      }
      case T_APP:
        anything(seen);
        return adjustApp(t);
      default:
        return true;
      }
    }
  }

  // A part that contains at most what F may
  void anything(Seen &seen) {
    seen.part(2 * stamp + 1);
    for (int32_t i = 0; i < n; ++i) {
      seen.part(2 * cs[i]->i);
    }
    seen.through(Always);
  }

  bool adjustApp(edoxaTerm *t) {
    edoxaTerm *g = deref(t->args()[0]);
    if (g == F) {
      return false;
    }
    if (g->stamp > stamp) {
      raise(g);
      t = deref(t);
      g = deref(t->args()[0]);
    }
    int32_t m = t->arity - 1;
    edoxaVec as(t->args() + 1, t->args() + t->arity), ps(m), kept;
    bool pruned = false;
    for (int32_t i = 0; i < m; ++i) {
      as[i] = deref(as[i]);
      ps[i] = newConst("x", 0);
      if (isConst(as[i]) ? allowed(as[i]) : adjust(as[i])) {
        kept.push_back(ps[i]);
      } else {
        // g cannot use this argument, if it is a constant it sees only here
        for (int32_t j = 0; j < m; ++j) {
          failPattern |= j != i && deref(as[j]) == as[i];
        }
        failPattern |= !isConst(as[i]);
        pruned = true;
      }
    }
    if (pruned) {
      edoxaTerm *h = varWithStamp(g->stamp);
      edoxaTerm *body = kept.empty() ? h : newApp(h, (int32_t)kept.size(), kept.data());
      bindRaw(g, newLam(m, ps.data(), body));
    }
    return !failPattern;
  }
};

// Are the arguments of the application t distinct constants newer than F?
static bool isPattern(edoxaTerm *t, edoxaVec &cs) {
  edoxaTerm *F = deref(t->args()[0]);
  for (int32_t i = 1; i < t->arity; ++i) {
    edoxaTerm *c = deref(t->args()[i]);
    if (!isConst(c) || c->i <= F->stamp) {
      return false;
    }
    for (edoxaTerm *d : cs) {
      if (c == d) {
        return false;
      }
    }
    cs.push_back(c);
  }
  return true;
}

// F(cs) = t: 1 solved, 0 no solution, -1 not a pattern
static int solveApp(edoxaTerm *a, edoxaTerm *t) {
  edoxaVec cs;
  if (!isPattern(a, cs)) {
    return -1;
  }
  edoxaTerm *F = deref(a->args()[0]);
  int32_t n = (int32_t)cs.size();
  if (t->tag == T_APP && deref(t->args()[0]) == F) {
    // F(c...) = F(d...): F ignores the arguments that differ
    edoxaVec ds, kept;
    if (!isPattern(t, ds) || ds.size() != cs.size()) {
      return -1;
    }
    for (int32_t i = 0; i < n; ++i) {
      if (cs[i] == ds[i]) {
        kept.push_back(cs[i]);
      }
    }
    if ((int32_t)kept.size() < n) {
      edoxaTerm *h = varWithStamp(F->stamp);
      bindRaw(F, newLam(n, cs.data(), kept.empty() ? h : newApp(h, (int32_t)kept.size(), kept.data())));
    }
    return 1;
  }
  Solver S{F, F->stamp, n, cs.data()};
  if (!S.adjust(t)) {
    return S.failPattern ? -1 : 0;
  }
  bindRaw(F, newLam(n, cs.data(), t));
  return 1;
}

// Is the function value t the variable v itself: X1\ ... Xn\ v(X1, ..., Xn)?
static bool isEta(edoxaTerm *v, edoxaTerm *t) {
  if (t->tag == T_CLOSURE && t->kind != 2) {
    return false; // it computes: do not run it on a symbolic argument
  }
  int64_t mark = edoxa_mark();
  edoxaVec ps(params(t));
  for (auto &p : ps) {
    p = newConst("x", 0);
  }
  edoxaTerm *r = applyVal(t, ps.data(), (int32_t)ps.size());
  bool ok = r && r->tag == T_APP && deref(r->args()[0]) == v && r->arity == (int32_t)ps.size() + 1;
  for (size_t i = 0; ok && i < ps.size(); ++i) {
    ok = deref(r->args()[i + 1]) == ps[i];
  }
  edoxa_undo(mark);
  return ok;
}

static int32_t bindVar(edoxaTerm *v, edoxaTerm *t) {
  if (isFunVal(t) || t->tag == T_APP || v->stamp < Stamp.load(std::memory_order_relaxed)) {
    NoPreempt N;
    int64_t mark = edoxa_mark();
    Solver S{v, v->stamp, 0, nullptr};
    if (!S.adjust(t)) {
      edoxa_undo(mark);
      if (isFunVal(t) && isEta(v, t)) {
        return 1;
      }
      return S.failPattern ? delay(v, t) : 0;
    }
    t = deref(t);
  }
  bindRaw(v, t);
  return 1;
}

static int32_t unifyApp(edoxaTerm *a, edoxaTerm *b) {
  NoPreempt N;
  int64_t mark = edoxa_mark();
  if (a->tag == T_APP) {
    int r = solveApp(a, b);
    if (r >= 0) {
      return r;
    }
    edoxa_undo(mark);
  }
  if (b->tag == T_APP) {
    int r = solveApp(b, a);
    if (r >= 0) {
      return r;
    }
    edoxa_undo(mark);
  }
  return compareTerms(a, b) == 0 ? 1 : delay(a, b);
}

// The same code with the same captured arguments
static bool sameClosure(edoxaTerm *a, edoxaTerm *b) {
  if (a->tag != T_CLOSURE || b->tag != T_CLOSURE || a->cps != b->cps || a->ncap != b->ncap) {
    return false;
  }
  for (int32_t i = 0; i < a->ncap; ++i) {
    if (compareTerms(a->args()[i], b->args()[i])) {
      return false;
    }
  }
  return true;
}

// Two functions are equal when they agree on new constants
static int32_t unifyFun(edoxaTerm *a, edoxaTerm *b) {
  if (sameClosure(a, b)) {
    return 1;
  }
  edoxaVec cs(std::max(params(a), params(b)));
  for (auto &c : cs) {
    c = newConst("x", ++Stamp);
  }
  edoxaTerm *x = applyVal(a, cs.data(), (int32_t)cs.size());
  edoxaTerm *y = x ? applyVal(b, cs.data(), (int32_t)cs.size()) : nullptr;
  return y && unify(x, y);
}

// Predicates cannot be inspected: they are equal when they are the same code
// with the same captured arguments
static int32_t unifyPred(edoxaTerm *a, edoxaTerm *b) {
  if (!sameClosure(a, b)) {
    edoxa_fatal("attempt to unify two higher-order values (two different predicates)");
  }
  return 1;
}

static int32_t unify(edoxaTerm *a, edoxaTerm *b) {
  for (;;) {
    a = deref(a);
    b = deref(b);
    if (a == b) {
      return 1;
    }
    if (isUndefined(a) || isUndefined(b)) {
      return 0;
    }
    if (a->tag == T_REF) {
      // between variables, the one with the smaller scope is bound
      return b->tag == T_REF && b->stamp > a->stamp ? (bindRaw(b, a), 1) : bindVar(a, b);
    }
    if (b->tag == T_REF) {
      return bindVar(b, a);
    }
    if (a->tag == T_APP || b->tag == T_APP) {
      return unifyApp(a, b);
    }
    if (isFunVal(a) && isFunVal(b)) {
      return unifyFun(a, b);
    }
    if (a->tag != b->tag) {
      return 0;
    }
    switch (a->tag) {
    case T_INT:
      return a->i == b->i;
    case T_FLOAT:
      return a->f == b->f;
    case T_STR: // by length: a string may hold zero bytes
      return strView(a) == strView(b);
    case T_STRUCT:
      if (a->arity != b->arity || a->cid != b->cid || a->cid < 0) { // a constant is equal only to itself
        return 0;
      }
      if (a->arity == 0) {
        return 1;
      }
      for (int32_t i = 0; i + 1 < a->arity; ++i) {
        if (!unify(a->args()[i], b->args()[i])) {
          return 0;
        }
      }
      {
        int32_t l = a->arity - 1;
        a = a->args()[l];
        b = b->args()[l];
      }
      continue;
    case T_CHAN:
    case T_HANDLE:
      return a->name() == b->name();
    case T_CLOSURE:
      return unifyPred(a, b);
    }
    return 0;
  }
}

// Can v be bound to t without a look inside t? (See bindVar)
static inline bool isPlain(const edoxaTerm *v, const edoxaTerm *t) {
  return v->tag == T_REF && !v->arity && t->tag >= T_INT && t->tag <= T_STRUCT && !isUndefined((edoxaTerm *)t) &&
         v->stamp >= Stamp.load(std::memory_order_relaxed);
}

extern "C" int32_t edoxa_unify(edoxaTerm *a, edoxaTerm *b) {
  a = deref(a);
  b = deref(b);
  // most equations
  if (isPlain(a, b) || isPlain(b, a)) {
    edoxaTerm *v = a->tag == T_REF ? a : b;
    v->ref = v == a ? b : a;
    currentTrail().push(v);
    return 1;
  }
  return unify(a, b) && (!edoxa_delayed || resumeDelayed());
}

// ---------------------------------------------------------------------------
// Delayed equations
//
// An equation such as F k = t or F X = t may have no solution, one, or many that
// are not instances of one. It is kept with the trail of the process, which
// forgets it on backtracking, and tried again when one of its variables is
// bound: by then it may be an ordinary equation.
//
// The compiler relies on values that it takes for bound (infer.cpp), and an
// equation may now succeed without binding anything. That matters where a
// procedure commits to a clause by the constructor of an argument: it asks
// edoxa_needed first. And a condition must not be taken for true, nor a solution
// be collected, while an equation in it is open: edoxa_settled, unsolved.

extern "C" int32_t edoxa_delayed = 0;

static void freeVars(edoxaTerm *t, edoxaVec &out) {
  for (;;) {
    t = deref(t);
    int32_t n = 0;
    switch (t->tag) {
    case T_REF:
      if (std::find(out.begin(), out.end(), t) == out.end()) {
        out.push_back(t);
      }
      return;
    case T_STRUCT:
    case T_APP:
      n = t->arity;
      break;
    case T_CLOSURE:
      n = t->ncap;
      break;
    case T_LAM:
      n = t->arity + 1;
      break;
    default:
      break;
    }
    if (n == 0) {
      return;
    }
    for (int32_t i = 0; i + 1 < n; ++i) {
      freeVars(t->args()[i], out);
    }
    t = t->args()[n - 1];
  }
}

static bool isOpen(const Delayed *D) { return D->solved->ref == D->solved; }

// Always succeeds
static int32_t delay(edoxaTerm *a, edoxaTerm *b) {
  edoxaVec vars;
  freeVars(a, vars);
  freeVars(b, vars);
  Delayed *D = (Delayed *)edoxa_alloc(sizeof(Delayed));
  D->a = a;
  D->b = b;
  D->solved = edoxa_var();
  D->n = (int32_t)vars.size();
  D->vars = (edoxaTerm **)edoxa_alloc(sizeof(edoxaTerm *) * vars.size());
  for (size_t i = 0; i < vars.size(); ++i) {
    D->vars[i] = vars[i];
    vars[i]->arity = 1;
  }
  Trail &T = currentTrail();
  D->pos = T.top++;
  D->next = D->open = T.delayed;
  while (D->open && !isOpen(D->open)) {
    D->open = D->open->open;
  }
  __atomic_store_n(&edoxa_delayed, 1, __ATOMIC_RELAXED);
  T.delayed = D;
  return 1;
}

int32_t resumeDelayed() {
  Trail *T = &currentTrail();
  // In the middle of a unification that solves for a variable (which evaluates
  // functions, and those unify) it is too early: the next one does it
  while (T->wake && T->delayed && !inCritical()) {
    T->wake = false;
    for (Delayed *D = T->delayed; D; D = D->open) {
      bool bound = D->n == 0;
      for (int32_t i = 0; i < D->n && !bound; ++i) {
        bound = D->vars[i]->ref != D->vars[i];
      }
      if (!bound || !isOpen(D)) {
        continue;
      }
      bindRaw(D->solved, D->a);
      if (!unify(D->a, D->b)) { // if it is delayed again, that is a new one
        T->wake = true;
        return 0;
      }
    }
  }
  return 1;
}

void joinDelayed(const Trail &child) {
  for (Delayed *D = child.delayed; D; D = D->open) {
    if (isOpen(D)) {
      delay(D->a, D->b);
      currentTrail().delayed->n = 0; // try it in any case: they may be bound already
    }
  }
  Trail &T = currentTrail();
  T.wake |= T.delayed != nullptr; // the conjuncts have bound variables
}

// Is t an application of an unbound function?
static bool isFlex(edoxaTerm *t) { return deref(t)->tag == T_APP; }

// The equations delayed since mark that are still open, as a text. Without
// all, those between two applications of unbound functions are left out: they
// have a solution in any case.
std::string unsolved(int64_t mark, bool all) {
  std::string s;
  for (Delayed *D = currentTrail().delayed; D && D->pos >= mark; D = D->open) {
    if (isOpen(D) && (all || !isFlex(D->a) || !isFlex(D->b))) {
      s = "\n  " + showTerm(D->a) + " = " + showTerm(D->b) + s;
    }
  }
  return s;
}

extern "C" int32_t edoxa_settled(int64_t mark) {
  if (!resumeDelayed()) {
    return 0;
  }
  std::string s = unsolved(mark, false);
  if (!s.empty()) {
    edoxa_fatal("a condition depends on an equation outside the higher-order pattern fragment, which is still open:" + s);
  }
  return 1;
}

extern "C" void edoxa_needed(edoxaTerm *t) {
  t = deref(t);
  if (t->tag == T_REF || t->tag == T_APP) {
    std::string s = unsolved(0, true);
    edoxa_fatal("the value of " + showTerm(t) + " is needed, but it depends on an equation outside the higher-order " +
               "pattern fragment, which is still open:" + s);
  }
}

// ---------------------------------------------------------------------------
// Ground terms, copying, standard order

bool isGround(edoxaTerm *t) {
  for (;;) {
    t = deref(t);
    int32_t n = 0;
    switch (t->tag) {
    case T_REF:
    case T_APP:
      return false;
    case T_STRUCT:
      n = t->arity;
      break;
    case T_CLOSURE:
      n = t->ncap;
      break;
    case T_LAM:
      n = t->arity + 1;
      break;
    default:
      return true;
    }
    if (n == 0) {
      return true;
    }
    for (int32_t i = 0; i + 1 < n; ++i) {
      if (!isGround(t->args()[i])) {
        return false;
      }
    }
    t = t->args()[n - 1];
  }
}

edoxaTerm *copyTermWith(edoxaTerm *t, VarMap &vars) {
  t = deref(t);
  int32_t n = 0;
  switch (t->tag) {
  case T_REF: {
    for (size_t i = 0; i < vars.size(); i += 2) {
      if (vars[i] == t) {
        return vars[i + 1];
      }
    }
    edoxaTerm *v = varWithStamp(t->stamp);
    vars.push_back(t);
    vars.push_back(v);
    return v;
  }
  case T_STRUCT:
  case T_APP:
    n = t->arity;
    break;
  case T_CLOSURE:
    n = t->ncap;
    break;
  case T_LAM:
    n = t->arity + 1;
    break;
  default:
    return t;
  }
  if (n == 0) {
    return t;
  }
  edoxaVec a(n);
  for (int32_t i = 0; i < n; ++i) {
    a[i] = copyTermWith(t->args()[i], vars);
  }
  switch (t->tag) {
  case T_STRUCT:
    return structOf(t->cid, n, a.data());
  case T_APP:
    return newApp(a[0], n - 1, a.data() + 1);
  case T_CLOSURE:
    return edoxa_closure(t->cps, t->direct, t->arity, n, a.data(), (int32_t)t->kind);
  default: {
    edoxaTerm *l = newTerm(T_LAM, StructCell, n);
    l->arity = t->arity;
    memcpy(l->args(), a.data(), sizeof(edoxaTerm *) * n);
    return l;
  }
  }
}

edoxaTerm *copyTerm(edoxaTerm *t) {
  VarMap vars;
  return copyTermWith(t, vars);
}

template <class T> static int cmp(T a, T b) { return a < b ? -1 : a > b ? 1 : 0; }

int compareTerms(edoxaTerm *a, edoxaTerm *b) {
  for (;;) {
    a = deref(a);
    b = deref(b);
    if (a == b) {
      return 0;
    }
    if (isFunVal(a) && isFunVal(b)) {
      if (sameClosure(a, b)) {
        return 0;
      }
      NoPreempt N;
      edoxaVec cs(std::max(params(a), params(b)));
      for (auto &c : cs) {
        c = newConst("x", 0);
      }
      edoxaTerm *x = applyVal(a, cs.data(), (int32_t)cs.size());
      edoxaTerm *y = applyVal(b, cs.data(), (int32_t)cs.size());
      if (!x || !y) {
        return cmp(x != nullptr, y != nullptr);
      }
      a = x;
      b = y;
      continue;
    }
    if (a->tag != b->tag) {
      return cmp(a->tag, b->tag);
    }
    switch (a->tag) {
    case T_REF:
      return cmp(a->serial, b->serial);
    case T_INT:
      return cmp(a->i, b->i);
    case T_FLOAT:
      return cmp(a->f, b->f);
    case T_STR:
      return cmp(strView(a).compare(strView(b)), 0);
    case T_STRUCT:
      if (a->ctor() != b->ctor()) {
        return cmp(a->ctor(), b->ctor());
      }
      if (a->arity == b->arity) {
        if (int c = strcmp(a->name(), b->name())) {
          return cmp(c, 0);
        }
        if (isConst(a)) {
          return a->i != b->i ? cmp(a->i, b->i) : cmp((uintptr_t)a, (uintptr_t)b);
        }
      }
      [[fallthrough]];
    case T_APP: {
      if (a->arity != b->arity) {
        return cmp(a->arity, b->arity);
      }
      int32_t n = a->arity;
      for (int32_t i = 0; i + 1 < n; ++i) {
        if (int r = compareTerms(a->args()[i], b->args()[i])) {
          return r;
        }
      }
      if (n == 0) {
        return 0;
      }
      a = a->args()[n - 1];
      b = b->args()[n - 1];
      continue;
    }
    case T_HANDLE:
      if (a->ctor() != b->ctor()) {
        return cmp(a->ctor(), b->ctor());
      }
      [[fallthrough]];
    case T_CHAN:
      return cmp(a->i, b->i);
    case T_CLOSURE: {
      if (!sameClosure(a, b)) {
        edoxa_fatal("attempt to compare higher-order values (two different predicates)");
      }
      return 0;
    }
    }
    return 0;
  }
}

// ---------------------------------------------------------------------------
// Printing in Edoxa syntax (as io.write does)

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

// As a literal of Edoxa: the lexer reads it back as the same bytes
static std::string quoteString(std::string_view s) {
  std::string r = "\"";
  for (char c : s) {
    switch (c) {
    case '"': r += "\\\""; break;
    case '\\': r += "\\\\"; break;
    case '\n': r += "\\n"; break;
    case '\t': r += "\\t"; break;
    case '\r': r += "\\r"; break;
    default:
      if ((unsigned char)c < 0x20 || c == 0x7F) {
        char buf[8];
        snprintf(buf, sizeof buf, "\\x%02X", (unsigned char)c);
        r += buf;
      } else {
        r += c;
      }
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

static std::string showArg(edoxaTerm *t);

// Can a function value be shown as x1\ t? Only if evaluating it on symbolic
// arguments does nothing but build a term
static bool printable(edoxaTerm *t) {
  t = deref(t);
  if (t->tag == T_LAM) {
    return true; // its body is shown in turn
  }
  if (t->tag != T_CLOSURE) {
    return true;
  }
  if (t->kind != 2) {
    return false;
  }
  for (int32_t i = 0; i < t->ncap; ++i) {
    if (!printable(t->args()[i])) {
      return false;
    }
  }
  return true;
}

std::string showTerm(edoxaTerm *t, bool quoteStrings) {
  t = deref(t);
  switch (t->tag) {
  case T_REF: {
    char buf[32];
    snprintf(buf, sizeof buf, "_%llu", (unsigned long long)t->serial);
    return buf;
  }
  case T_INT:
    return std::to_string(t->i);
  case T_FLOAT:
    return showFloat(t->f);
  case T_STR:
    return quoteStrings ? quoteString(strView(t)) : std::string(strView(t));
  case T_CLOSURE:
  case T_LAM: {
    if (!printable(t)) {
      return "<<closure>>";
    }
    NoPreempt N;
    static thread_local int Depth = 0;
    int64_t mark = edoxa_mark();
    std::string s;
    edoxaVec ps(params(t));
    for (auto &p : ps) {
      std::string x = "x" + std::to_string(++Depth);
      p = newConst(x.c_str(), 0);
      s += x + "\\ ";
    }
    edoxaTerm *r = applyVal(t, ps.data(), (int32_t)ps.size());
    s += r ? showTerm(r) : "fail";
    Depth -= (int)ps.size();
    edoxa_undo(mark);
    return s;
  }
  case T_APP: {
    std::string s = showArg(t->args()[0]);
    for (int32_t i = 1; i < t->arity; ++i) {
      s += " " + showArg(t->args()[i]);
    }
    return s;
  }
  case T_CHAN: {
    char buf[32];
    snprintf(buf, sizeof buf, "<<channel %d>>", (int)t->i);
    return buf;
  }
  case T_HANDLE: {
    if (t->ctor() == HD_EXTERN) {
      return "<<" + showOwned(t) + ">>";
    }
    static const char *Kinds[] = {"process", "socket", "listener", "", "value"};
    return std::string("<<") + Kinds[t->ctor()] + " " + std::to_string(t->i) + ">>";
  }
  case T_STRUCT:
    break;
  }
  if (!strcmp(t->name(), "::") && t->arity == 2) {
    std::string s = "[" + showTerm(t->args()[0]);
    edoxaTerm *r = deref(t->args()[1]);
    while (r->tag == T_STRUCT && r->arity == 2 && !strcmp(r->name(), "::")) {
      s += ", " + showTerm(r->args()[0]);
      r = deref(r->args()[1]);
    }
    if (!(r->tag == T_STRUCT && r->arity == 0 && !strcmp(r->name(), "nil"))) {
      s += " | " + showTerm(r);
    }
    return s + "]";
  }
  if (t->arity == 0 && !strcmp(t->name(), "$map")) {
    return "map []";
  }
  if (isMap(t) || isArray(t)) {
    edoxaVec xs;
    bool map = isMap(t);
    map ? mapItems(t, xs) : arrayItems(t, xs);
    std::string s = map ? "map [" : "array [";
    for (size_t i = 0; i < xs.size(); ++i) {
      s += i ? ", " : "";
      s += map ? "pr " + showArg(xs[i]) + " " + showArg(xs[i + 1]) : showTerm(xs[i]);
      i += map;
    }
    return s + "]";
  }
  if (!strcmp(t->name(), "{}")) {
    std::string s = "{";
    for (int32_t i = 0; i < t->arity; ++i) {
      s += (i ? ", " : "") + showTerm(t->args()[i]);
    }
    return s + "}";
  }
  if (t->arity == 2 && isOpName(t->name())) {
    return showArg(t->args()[0]) + " " + t->name() + " " + showArg(t->args()[1]);
  }
  if (t->arity == 0) {
    return !strcmp(t->name(), "nil") ? "[]" : quoteName(t->name());
  }
  // application by juxtaposition, as Edoxa writes it: f a (g b)
  std::string s = quoteName(t->name());
  for (int32_t i = 0; i < t->arity; ++i) {
    s += " " + showArg(t->args()[i]);
  }
  return s;
}

std::string showCall(const edoxaTraceInfo *info, edoxaTerm **args) {
  std::string s = info->name;
  int32_t n = info->arity - (info->func != 0);
  for (int32_t i = 0; i < n; ++i) {
    s += " " + showArg(args[i]);
  }
  return info->func ? s + " = " + showTerm(args[n]) : s;
}

// An argument of an application: compound terms are parenthesised
static std::string showArg(edoxaTerm *t) {
  t = deref(t);
  bool compound = t->tag == T_APP || (isFunVal(t) && printable(t)) || (t->tag == T_STRUCT && t->arity > 0 && strcmp(t->name(), "::") && strcmp(t->name(), "{}")) ||
                  (t->tag == T_INT && t->i < 0) || (t->tag == T_FLOAT && t->f < 0);
  std::string s = showTerm(t);
  return compound ? "(" + s + ")" : s;
}

// ---- on several lines (term_to_text) ----
namespace {
struct Doc {
  std::string open, close; // all of a leaf is in open
  std::vector<Doc> parts;
  bool list = false; // [a, b] and {a, b}; otherwise f a b
  size_t len = 0;    // on one line, in characters
};
const size_t TextWidth = 80, TextIndent = 60; // no indentation beyond: a deep term would be all spaces

size_t characters(const std::string &s) {
  size_t n = 0;
  for (char c : s) {
    n += ((unsigned char)c & 0xC0) != 0x80;
  }
  return n;
}

Doc docOf(edoxaTerm *t, bool arg) {
  t = deref(t);
  Doc D;
  edoxaVec xs;
  bool st = t->tag == T_STRUCT && t->arity > 0;
  bool cons = st && t->arity == 2 && !strcmp(t->name(), "::");
  if (cons && listToVector(t, xs)) {
    D.open = "[", D.close = "]", D.list = true;
  } else if (st && !strcmp(t->name(), "{}")) {
    D.open = "{", D.close = "}", D.list = true;
    xs.assign(t->args(), t->args() + t->arity);
  } else if (st && !cons && !isMap(t) && !isArray(t) && !(t->arity == 2 && isOpName(t->name()))) {
    D.open = (arg ? "(" : "") + quoteName(t->name()), D.close = arg ? ")" : "";
    xs.assign(t->args(), t->args() + t->arity);
  } else if ((isMap(t) || isArray(t)) && !(t->tag == T_STRUCT && t->arity == 0)) {
    bool map = isMap(t);
    map ? mapItems(t, xs) : arrayItems(t, xs);
    D.open = std::string(arg ? "(" : "") + (map ? "map [" : "array ["), D.close = arg ? "])" : "]", D.list = true;
    if (map) {
      for (size_t i = 0; i + 1 < xs.size(); i += 2) {
        Doc P;
        P.open = "pr";
        P.parts.push_back(docOf(xs[i], true));
        P.parts.push_back(docOf(xs[i + 1], true));
        P.len = 4 + P.parts[0].len + P.parts[1].len;
        D.parts.push_back(std::move(P));
      }
      xs.clear();
    }
  } else {
    D.open = arg ? showArg(t) : showTerm(t);
  }
  for (edoxaTerm *x : xs) {
    D.parts.push_back(docOf(x, !D.list));
  }
  D.len = characters(D.open) + D.close.size();
  for (size_t i = 0; i < D.parts.size(); ++i) {
    D.len += D.parts[i].len + (D.list ? (i ? 2 : 0) : 1);
  }
  return D;
}

void flat(const Doc &D, std::string &out) {
  out += D.open;
  for (size_t i = 0; i < D.parts.size(); ++i) {
    out += D.list ? (i ? ", " : "") : " ";
    flat(D.parts[i], out);
  }
  out += D.close;
}

// From the column col on; after: how many characters must follow on the last line
void layOut(const Doc &D, size_t col, size_t after, std::string &out) {
  if (D.parts.empty() || col + D.len + after <= TextWidth) {
    flat(D, out);
    return;
  }
  out += D.open;
  size_t in = std::min(TextIndent, D.list ? col + D.open.size() : col + 4);
  std::string line = "\n" + std::string(in, ' ');
  bool fill = D.list; // elements without parts share lines
  for (auto &P : D.parts) {
    fill = fill && P.parts.empty();
  }
  size_t at = D.list ? in : col + characters(D.open);
  bool head = !D.list; // the first arguments, if they have no parts, stay on the line of f
  for (size_t i = 0; i < D.parts.size(); ++i) {
    const Doc &P = D.parts[i];
    size_t more = i + 1 < D.parts.size() ? D.list : after + D.close.size();
    head = head && P.parts.empty() && at + 1 + P.len + more <= TextWidth;
    if (((i && fill) || head) && at + 1 + P.len + more <= TextWidth) {
      out += " ";
      ++at;
    } else if (i || !D.list) {
      out += line;
      at = in;
    }
    layOut(P, at, more, out);
    at += P.len;
    if (D.list && i + 1 < D.parts.size()) {
      out += ",";
      ++at;
    }
  }
  out += D.close;
}
} // namespace

// term_to_text X: as term_to_string, on several lines if one is too short
extern "C" int32_t edoxa_term_to_text(edoxaTerm **a) {
  std::string out;
  layOut(docOf(a[0], false), 0, 0, out);
  return edoxa_unify(a[1], stringTerm(out));
}
