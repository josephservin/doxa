// Persistent maps and arrays (lib/maps.doxa, lib/arrays.doxa), the clock, and
// calendar arithmetic (lib/dates.doxa). An update makes a new version that
// shares most of its cells with the old one, so backtracking costs nothing.
#include "rt.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <functional>

static int64_t intArg(KTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    k_fatal("instantiation error: an int is needed");
  }
  return t->i;
}

// ---------------------------------------------------------------------------
// Maps: treaps ordered by compareTerms, whose priorities are hashes of the
// keys. The shape depends only on the contents, so equal maps are equal terms.

enum { M_META, M_KEY, M_VAL, M_LEFT, M_RIGHT, M_ARGS }; // meta: hash, size

static uint32_t hashTerm(KTerm *t, uint32_t h = 2166136261u) {
  auto bytes = [&](const void *p, size_t n) {
    for (size_t i = 0; i < n; ++i) {
      h = (h ^ ((const unsigned char *)p)[i]) * 16777619u;
    }
  };
  for (;;) {
    t = deref(t);
    switch (t->tag) {
    case T_INT:
      bytes(&t->i, sizeof t->i);
      break;
    case T_CHAN:
    case T_HANDLE:
      bytes(&t->i, sizeof t->i);
      break;
    case T_FLOAT: {
      double d = t->f == 0 ? 0.0 : t->f; // -0.0 = 0.0
      bytes(&d, sizeof d);
      break;
    }
    case T_STR:
      bytes(t->name, strlen(t->name));
      break;
    case T_STRUCT:
      bytes(t->name, strlen(t->name));
      if (t->arity) {
        for (int i = 0; i + 1 < t->arity; ++i) {
          h = hashTerm(t->args[i], h);
        }
        t = t->args[t->arity - 1];
        continue;
      }
      break;
    default:
      k_fatal("the key of a map must be ground data");
    }
    // neighbouring keys must get unrelated priorities
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    return (h ^ h >> 16) & 0x7fffffffu;
  }
}

static KTerm *emptyMap() { return k_atom("$map", 0); }
static bool isEmpty(KTerm *m) { return m->arity == 0; }
static KTerm *mapArg(KTerm *t) {
  t = deref(t);
  if (t->tag != T_STRUCT) {
    k_fatal("instantiation error: a map is needed");
  }
  return t;
}
static int64_t metaOf(KTerm *m) { return m->args[M_META]->i; }
static int64_t sizeOf(KTerm *m) { return isEmpty(m) ? 0 : metaOf(m) & 0xffffffff; }
static int64_t hashOf(KTerm *m) { return metaOf(m) >> 32; }

static KTerm *mapNode(int64_t hash, KTerm *key, KTerm *val, KTerm *l, KTerm *r) {
  KTerm *a[M_ARGS] = {k_int(hash << 32 | (sizeOf(l) + sizeOf(r) + 1)), key, val, l, r};
  return k_struct("$map", 1, M_ARGS, a);
}

// Does the node (h1, k1) stand above (h2, k2)?
static bool above(int64_t h1, KTerm *k1, int64_t h2, KTerm *k2) {
  return h1 != h2 ? h1 > h2 : compareTerms(k1, k2) < 0;
}

// The nodes of m before and after key
static void splitMap(KTerm *m, KTerm *key, KTerm *&l, KTerm *&r) {
  if (isEmpty(m)) {
    l = r = m;
    return;
  }
  KTerm *x, *y, **a = m->args;
  int c = compareTerms(key, a[M_KEY]);
  if (c < 0) {
    splitMap(a[M_LEFT], key, x, y);
    l = x;
    r = mapNode(hashOf(m), a[M_KEY], a[M_VAL], y, a[M_RIGHT]);
  } else if (c > 0) {
    splitMap(a[M_RIGHT], key, x, y);
    l = mapNode(hashOf(m), a[M_KEY], a[M_VAL], a[M_LEFT], x);
    r = y;
  } else {
    l = a[M_LEFT];
    r = a[M_RIGHT];
  }
}

static KTerm *joinMaps(KTerm *l, KTerm *r) { // all keys of l < those of r
  if (isEmpty(l) || isEmpty(r)) {
    return isEmpty(l) ? r : l;
  }
  KTerm **a = l->args, **b = r->args;
  if (above(hashOf(l), a[M_KEY], hashOf(r), b[M_KEY])) {
    return mapNode(hashOf(l), a[M_KEY], a[M_VAL], a[M_LEFT], joinMaps(a[M_RIGHT], r));
  }
  return mapNode(hashOf(r), b[M_KEY], b[M_VAL], joinMaps(l, b[M_LEFT]), b[M_RIGHT]);
}

static KTerm *putMap(KTerm *m, int64_t hash, KTerm *key, KTerm *val) {
  if (isEmpty(m)) {
    return mapNode(hash, key, val, m, m);
  }
  KTerm **a = m->args;
  int c = compareTerms(key, a[M_KEY]);
  if (c == 0) {
    return mapNode(hash, key, val, a[M_LEFT], a[M_RIGHT]);
  }
  if (above(hash, key, hashOf(m), a[M_KEY])) {
    KTerm *l, *r;
    splitMap(m, key, l, r);
    return mapNode(hash, key, val, l, r);
  }
  if (c < 0) {
    return mapNode(hashOf(m), a[M_KEY], a[M_VAL], putMap(a[M_LEFT], hash, key, val), a[M_RIGHT]);
  }
  return mapNode(hashOf(m), a[M_KEY], a[M_VAL], a[M_LEFT], putMap(a[M_RIGHT], hash, key, val));
}

static KTerm *findMap(KTerm *m, KTerm *key) {
  while (!isEmpty(m)) {
    int c = compareTerms(key, m->args[M_KEY]);
    if (c == 0) {
      return m;
    }
    m = m->args[c < 0 ? M_LEFT : M_RIGHT];
  }
  return nullptr;
}

static KTerm *removeMap(KTerm *m, KTerm *key) {
  KTerm **a = m->args;
  int c = compareTerms(key, a[M_KEY]);
  if (c == 0) {
    return joinMaps(a[M_LEFT], a[M_RIGHT]);
  }
  return c < 0 ? mapNode(hashOf(m), a[M_KEY], a[M_VAL], removeMap(a[M_LEFT], key), a[M_RIGHT])
               : mapNode(hashOf(m), a[M_KEY], a[M_VAL], a[M_LEFT], removeMap(a[M_RIGHT], key));
}

static void listMap(KTerm *m, const std::function<void(KTerm *, KTerm *)> &f) {
  for (; !isEmpty(m); m = m->args[M_RIGHT]) {
    listMap(m->args[M_LEFT], f);
    f(m->args[M_KEY], m->args[M_VAL]);
  }
}

bool isMap(KTerm *t) { return t->tag == T_STRUCT && t->arity == M_ARGS && t->ctor == 1 && !strcmp(t->name, "$map"); }
bool isArray(KTerm *t) { return t->tag == T_STRUCT && t->arity == 3 && t->ctor == 0 && !strcmp(t->name, "$array"); }

#define KFN extern "C" int32_t

KFN k_map_empty(KTerm **a) { return k_unify(a[0], emptyMap()); }
KFN k_map_put(KTerm **a) {
  int64_t h = hashTerm(a[0]); // also checks that the key is ground
  return k_unify(a[3], putMap(mapArg(a[2]), h, deref(a[0]), deref(a[1])));
}
KFN k_map_get(KTerm **a) {
  KTerm *n = findMap(mapArg(a[1]), deref(a[0]));
  return n && k_unify(a[2], n->args[M_VAL]);
}
KFN k_map_remove(KTerm **a) {
  KTerm *m = mapArg(a[1]), *key = deref(a[0]);
  return k_unify(a[2], findMap(m, key) ? removeMap(m, key) : m);
}
KFN k_map_size(KTerm **a) { return k_unify(a[1], k_int(sizeOf(mapArg(a[0])))); }
KFN k_map_to_list(KTerm **a) {
  KVec xs;
  listMap(mapArg(a[0]), [&](KTerm *k, KTerm *v) {
    KTerm *p[2] = {k, v};
    xs.push_back(k_struct("pr", 0, 2, p));
  });
  return k_unify(a[1], k_list(xs));
}
KFN k_map_keys(KTerm **a) {
  KVec xs;
  listMap(mapArg(a[0]), [&](KTerm *k, KTerm *) { xs.push_back(k); });
  return k_unify(a[1], k_list(xs));
}
KFN k_map_values(KTerm **a) {
  KVec xs;
  listMap(mapArg(a[0]), [&](KTerm *, KTerm *v) { xs.push_back(v); });
  return k_unify(a[1], k_list(xs));
}

// ---------------------------------------------------------------------------
// Arrays: array(size, shift, root); a tree whose nodes have up to 32 children

static const int Bits = 5, Width = 1 << Bits;

static KTerm *arrayOf(KTerm *size, int64_t shift, KTerm *root) {
  KTerm *a[3] = {size, k_int(shift), root};
  return k_struct("$array", 0, 3, a);
}

static KTerm *arrayNode(KTerm **xs, size_t n) { return k_struct("$node", 0, (int32_t)n, xs); }

static KTerm *arrayFrom(KVec level) {
  KTerm *size = k_int((int64_t)level.size());
  int64_t shift = 0;
  for (;; shift += Bits) {
    KVec up;
    for (size_t i = 0; i < level.size(); i += Width) {
      up.push_back(arrayNode(&level[i], std::min<size_t>(Width, level.size() - i)));
    }
    if (up.size() <= 1) {
      return arrayOf(size, shift, up.empty() ? k_atom("$node", 0) : up[0]);
    }
    level = up;
  }
}

static KTerm *arrayArg(KTerm *t) {
  t = deref(t);
  if (t->tag != T_STRUCT) {
    k_fatal("instantiation error: an array is needed");
  }
  return t;
}
static int64_t arraySize(KTerm *A) { return A->args[0]->i; }

// n: the node at height shift, perhaps missing, with element i set to x
static KTerm *arrayPut(KTerm *n, int64_t shift, int64_t i, KTerm *x) {
  KVec xs;
  if (n) {
    xs.assign(n->args, n->args + n->arity);
  }
  size_t k = (size_t)(i >> shift) & (Width - 1);
  KTerm *y = shift ? arrayPut(k < xs.size() ? xs[k] : nullptr, shift - Bits, i, x) : x;
  if (k < xs.size()) {
    xs[k] = y;
  } else {
    xs.push_back(y);
  }
  return arrayNode(xs.data(), xs.size());
}

KFN k_array_from_list(KTerm **a) {
  KVec xs;
  if (!listToVector(a[0], xs)) {
    k_fatal("list_to_array: not a list");
  }
  return k_unify(a[1], arrayFrom(xs));
}
KFN k_array_make(KTerm **a) {
  int64_t n = intArg(a[0]);
  if (n < 0 || n > (int64_t)1 << 31) {
    k_fatal("new_array: impossible size " + std::to_string(n));
  }
  return k_unify(a[2], arrayFrom(KVec((size_t)n, deref(a[1]))));
}
KFN k_array_size(KTerm **a) { return k_unify(a[1], k_int(arraySize(arrayArg(a[0])))); }
KFN k_array_get(KTerm **a) {
  int64_t i = intArg(a[0]);
  KTerm *A = arrayArg(a[1]);
  if (i < 0 || i >= arraySize(A)) {
    return 0;
  }
  KTerm *n = A->args[2];
  for (int64_t shift = A->args[1]->i; shift >= 0; shift -= Bits) {
    n = n->args[(i >> shift) & (Width - 1)];
  }
  return k_unify(a[2], n);
}
KFN k_array_set(KTerm **a) {
  int64_t i = intArg(a[0]);
  KTerm *A = arrayArg(a[2]);
  if (i < 0 || i >= arraySize(A)) {
    return 0;
  }
  int64_t shift = A->args[1]->i;
  return k_unify(a[3], arrayOf(A->args[0], shift, arrayPut(A->args[2], shift, i, deref(a[1]))));
}
KFN k_array_push(KTerm **a) {
  KTerm *A = arrayArg(a[1]), *root = A->args[2];
  int64_t n = arraySize(A), shift = A->args[1]->i;
  if (n == (int64_t)Width << shift) { // full: one more level
    root = arrayNode(&root, 1);
    shift += Bits;
  }
  return k_unify(a[2], arrayOf(k_int(n + 1), shift, arrayPut(root, shift, n, deref(a[0]))));
}
void arrayItems(KTerm *A, KVec &xs) {
  std::function<void(KTerm *, int64_t)> go = [&](KTerm *n, int64_t shift) {
    for (int i = 0; i < n->arity; ++i) {
      if (shift) {
        go(n->args[i], shift - Bits);
      } else {
        xs.push_back(n->args[i]);
      }
    }
  };
  go(A->args[2], A->args[1]->i);
}
KFN k_array_to_list(KTerm **a) {
  KVec xs;
  arrayItems(arrayArg(a[0]), xs);
  return k_unify(a[1], k_list(xs));
}
void mapItems(KTerm *m, KVec &xs) {
  listMap(m, [&](KTerm *k, KTerm *v) {
    xs.push_back(k);
    xs.push_back(v);
  });
}

// ---------------------------------------------------------------------------
// Time

KFN k_time_now(KTerm **a) {
  using namespace std::chrono;
  return k_unify(a[0], k_int(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()));
}
KFN k_time_clock(KTerm **a) {
  using namespace std::chrono;
  return k_unify(a[0], k_int(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count()));
}
// local_offset T M: local time is M minutes ahead of UTC at the time T
KFN k_time_offset(KTerm **a) {
  time_t t = (time_t)(intArg(a[0]) / 1000);
  struct tm tm {};
  localtime_r(&t, &tm);
  return k_unify(a[1], k_int(tm.tm_gmtoff / 60));
}
// Days since 1970-01-01 in the Gregorian calendar. The year starts in March,
// so that a leap day is its last day
KFN k_days_from_date(KTerm **a) {
  int64_t y = intArg(a[0]), m = intArg(a[1]), d = intArg(a[2]);
  if (m < 1 || m > 12) {
    return 0;
  }
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
  int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return k_unify(a[3], k_int(era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468));
}
KFN k_date_from_days(KTerm **a) {
  int64_t z = intArg(a[0]) + 719468;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
  int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  int64_t m = mp < 10 ? mp + 3 : mp - 9;
  return k_unify(a[1], k_int(yoe + era * 400 + (m <= 2))) && k_unify(a[2], k_int(m)) &&
         k_unify(a[3], k_int(doy - (153 * mp + 2) / 5 + 1));
}
