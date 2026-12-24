// Persistent maps and arrays (lib/maps.edoxa, lib/arrays.edoxa), the clock, and
// calendar arithmetic (lib/dates.edoxa). An update makes a new version that
// shares most of its cells with the old one, so backtracking costs nothing.
#include "rt.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <ctime>
#include <functional>

static int64_t intArg(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_INT) {
    edoxa_fatal("instantiation error: an int is needed");
  }
  return t->i;
}

// ---------------------------------------------------------------------------
// Maps: treaps ordered by compareTerms, whose priorities are hashes of the
// keys. The shape depends only on the contents, so equal maps are equal terms.

enum { M_META, M_KEY, M_VAL, M_LEFT, M_RIGHT, M_ARGS }; // meta: hash, size

static uint32_t hashTerm(edoxaTerm *t, uint32_t h = 2166136261u) {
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
      bytes(t->str, strLen(t));
      break;
    case T_STRUCT:
      bytes(t->name(), strlen(t->name()));
      if (t->arity) {
        for (int i = 0; i + 1 < t->arity; ++i) {
          h = hashTerm(t->args()[i], h);
        }
        t = t->args()[t->arity - 1];
        continue;
      }
      break;
    default:
      edoxa_fatal("the key of a map must be ground data");
    }
    // neighbouring keys must get unrelated priorities
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    return (h ^ h >> 16) & 0x7fffffffu;
  }
}

static edoxaTerm *emptyMap() { return atomOf(EDOXA_CTOR("$map", 0)); }
static bool isEmpty(edoxaTerm *m) { return m->arity == 0; }
static edoxaTerm *mapArg(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_STRUCT) {
    edoxa_fatal("instantiation error: a map is needed");
  }
  return t;
}
static int64_t metaOf(edoxaTerm *m) { return m->args()[M_META]->i; }
static int64_t sizeOf(edoxaTerm *m) { return isEmpty(m) ? 0 : metaOf(m) & 0xffffffff; }
static int64_t hashOf(edoxaTerm *m) { return metaOf(m) >> 32; }

static edoxaTerm *mapNode(int64_t hash, edoxaTerm *key, edoxaTerm *val, edoxaTerm *l, edoxaTerm *r) {
  edoxaTerm *a[M_ARGS] = {edoxa_int(hash << 32 | (sizeOf(l) + sizeOf(r) + 1)), key, val, l, r};
  return structOf(EDOXA_CTOR("$map", 1), M_ARGS, a);
}

// Does the node (h1, k1) stand above (h2, k2)?
static bool above(int64_t h1, edoxaTerm *k1, int64_t h2, edoxaTerm *k2) {
  return h1 != h2 ? h1 > h2 : compareTerms(k1, k2) < 0;
}

// The nodes of m before and after key
static void splitMap(edoxaTerm *m, edoxaTerm *key, edoxaTerm *&l, edoxaTerm *&r) {
  if (isEmpty(m)) {
    l = r = m;
    return;
  }
  edoxaTerm *x, *y, **a = m->args();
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

static edoxaTerm *joinMaps(edoxaTerm *l, edoxaTerm *r) { // all keys of l < those of r
  if (isEmpty(l) || isEmpty(r)) {
    return isEmpty(l) ? r : l;
  }
  edoxaTerm **a = l->args(), **b = r->args();
  if (above(hashOf(l), a[M_KEY], hashOf(r), b[M_KEY])) {
    return mapNode(hashOf(l), a[M_KEY], a[M_VAL], a[M_LEFT], joinMaps(a[M_RIGHT], r));
  }
  return mapNode(hashOf(r), b[M_KEY], b[M_VAL], joinMaps(l, b[M_LEFT]), b[M_RIGHT]);
}

static edoxaTerm *putMap(edoxaTerm *m, int64_t hash, edoxaTerm *key, edoxaTerm *val) {
  if (isEmpty(m)) {
    return mapNode(hash, key, val, m, m);
  }
  edoxaTerm **a = m->args();
  int c = compareTerms(key, a[M_KEY]);
  if (c == 0) {
    return mapNode(hash, key, val, a[M_LEFT], a[M_RIGHT]);
  }
  if (above(hash, key, hashOf(m), a[M_KEY])) {
    edoxaTerm *l, *r;
    splitMap(m, key, l, r);
    return mapNode(hash, key, val, l, r);
  }
  if (c < 0) {
    return mapNode(hashOf(m), a[M_KEY], a[M_VAL], putMap(a[M_LEFT], hash, key, val), a[M_RIGHT]);
  }
  return mapNode(hashOf(m), a[M_KEY], a[M_VAL], a[M_LEFT], putMap(a[M_RIGHT], hash, key, val));
}

static edoxaTerm *findMap(edoxaTerm *m, edoxaTerm *key) {
  while (!isEmpty(m)) {
    int c = compareTerms(key, m->args()[M_KEY]);
    if (c == 0) {
      return m;
    }
    m = m->args()[c < 0 ? M_LEFT : M_RIGHT];
  }
  return nullptr;
}

static edoxaTerm *removeMap(edoxaTerm *m, edoxaTerm *key) {
  edoxaTerm **a = m->args();
  int c = compareTerms(key, a[M_KEY]);
  if (c == 0) {
    return joinMaps(a[M_LEFT], a[M_RIGHT]);
  }
  return c < 0 ? mapNode(hashOf(m), a[M_KEY], a[M_VAL], removeMap(a[M_LEFT], key), a[M_RIGHT])
               : mapNode(hashOf(m), a[M_KEY], a[M_VAL], a[M_LEFT], removeMap(a[M_RIGHT], key));
}

static void listMap(edoxaTerm *m, const std::function<void(edoxaTerm *, edoxaTerm *)> &f) {
  for (; !isEmpty(m); m = m->args()[M_RIGHT]) {
    listMap(m->args()[M_LEFT], f);
    f(m->args()[M_KEY], m->args()[M_VAL]);
  }
}

bool isMap(edoxaTerm *t) { return t->tag == T_STRUCT && t->arity == M_ARGS && t->cid == EDOXA_CTOR("$map", 1); }
// An array of at most 32 elements is one cell $sarray(x0, ..., xn-1), the
// empty one the constant $sarray; a larger one is $array(size, shift, root).
// Every operation gives the small form up to 32 elements, so equal arrays have
// equal terms.
static bool isSmallArray(edoxaTerm *t) { return t->tag == T_STRUCT && t->cid == EDOXA_CTOR("$sarray", 0); }
bool isArray(edoxaTerm *t) {
  return isSmallArray(t) || (t->tag == T_STRUCT && t->arity == 3 && t->cid == EDOXA_CTOR("$array", 0));
}

#define EDOXA_FN extern "C" int32_t

EDOXA_FN edoxa_map_empty(edoxaTerm **a) { return edoxa_unify(a[0], emptyMap()); }
EDOXA_FN edoxa_map_put(edoxaTerm **a) {
  int64_t h = hashTerm(a[0]); // also checks that the key is ground
  return edoxa_unify(a[3], putMap(mapArg(a[2]), h, deref(a[0]), deref(a[1])));
}
EDOXA_FN edoxa_map_get(edoxaTerm **a) {
  edoxaTerm *n = findMap(mapArg(a[1]), deref(a[0]));
  return n && edoxa_unify(a[2], n->args()[M_VAL]);
}
EDOXA_FN edoxa_map_remove(edoxaTerm **a) {
  edoxaTerm *m = mapArg(a[1]), *key = deref(a[0]);
  return edoxa_unify(a[2], findMap(m, key) ? removeMap(m, key) : m);
}
EDOXA_FN edoxa_map_size(edoxaTerm **a) { return edoxa_unify(a[1], edoxa_int(sizeOf(mapArg(a[0])))); }
EDOXA_FN edoxa_map_to_list(edoxaTerm **a) {
  edoxaVec xs;
  listMap(mapArg(a[0]), [&](edoxaTerm *k, edoxaTerm *v) {
    edoxaTerm *p[2] = {k, v};
    xs.push_back(structOf(EDOXA_CTOR("pr", 0), 2, p));
  });
  return edoxa_unify(a[1], edoxa_list(xs));
}
EDOXA_FN edoxa_map_keys(edoxaTerm **a) {
  edoxaVec xs;
  listMap(mapArg(a[0]), [&](edoxaTerm *k, edoxaTerm *) { xs.push_back(k); });
  return edoxa_unify(a[1], edoxa_list(xs));
}
EDOXA_FN edoxa_map_values(edoxaTerm **a) {
  edoxaVec xs;
  listMap(mapArg(a[0]), [&](edoxaTerm *, edoxaTerm *v) { xs.push_back(v); });
  return edoxa_unify(a[1], edoxa_list(xs));
}

// ---------------------------------------------------------------------------
// Arrays: array(size, shift, root); a tree whose nodes have up to 32 children

static const int Bits = 5, Width = 1 << Bits;

static edoxaTerm *arrayOf(edoxaTerm *size, int64_t shift, edoxaTerm *root) {
  edoxaTerm *a[3] = {size, edoxa_int(shift), root};
  return structOf(EDOXA_CTOR("$array", 0), 3, a);
}

static edoxaTerm *arrayNode(edoxaTerm **xs, size_t n) { return structOf(EDOXA_CTOR("$node", 0), (int32_t)n, xs); }

static edoxaTerm *smallArray(edoxaTerm **xs, size_t n) { return structOf(EDOXA_CTOR("$sarray", 0), (int32_t)n, xs); }

static edoxaTerm *arrayFrom(edoxaVec level) {
  if (level.size() <= (size_t)Width) {
    return smallArray(level.data(), level.size());
  }
  edoxaTerm *size = edoxa_int((int64_t)level.size());
  int64_t shift = 0;
  for (;; shift += Bits) {
    edoxaVec up;
    for (size_t i = 0; i < level.size(); i += Width) {
      up.push_back(arrayNode(&level[i], std::min<size_t>(Width, level.size() - i)));
    }
    if (up.size() <= 1) {
      return arrayOf(size, shift, up.empty() ? atomOf(EDOXA_CTOR("$node", 0)) : up[0]);
    }
    level = up;
  }
}

static edoxaTerm *arrayArg(edoxaTerm *t) {
  t = deref(t);
  if (t->tag != T_STRUCT) {
    edoxa_fatal("instantiation error: an array is needed");
  }
  return t;
}
// The small form is told apart by its name: "$sarray" against "$array"
static bool small(edoxaTerm *A) { return A->cid == EDOXA_CTOR("$sarray", 0); }
static int64_t arraySize(edoxaTerm *A) { return small(A) ? A->arity : A->args()[0]->i; }

// n: the node at height shift, perhaps missing, with element i set to x
static edoxaTerm *arrayPut(edoxaTerm *n, int64_t shift, int64_t i, edoxaTerm *x) {
  edoxaVec xs;
  if (n) {
    xs.assign(n->args(), n->args() + n->arity);
  }
  size_t k = (size_t)(i >> shift) & (Width - 1);
  edoxaTerm *y = shift ? arrayPut(k < xs.size() ? xs[k] : nullptr, shift - Bits, i, x) : x;
  if (k < xs.size()) {
    xs[k] = y;
  } else {
    xs.push_back(y);
  }
  return arrayNode(xs.data(), xs.size());
}

edoxaTerm *arrayOfItems(edoxaVec items) { return arrayFrom(std::move(items)); }

EDOXA_FN edoxa_array_from_list(edoxaTerm **a) {
  edoxaVec xs;
  if (!listToVector(a[0], xs)) {
    edoxa_fatal("list_to_array: not a list");
  }
  return edoxa_unify(a[1], arrayFrom(xs));
}
EDOXA_FN edoxa_array_make(edoxaTerm **a) {
  int64_t n = intArg(a[0]);
  if (n < 0 || n > (int64_t)1 << 31) {
    edoxa_fatal("new_array: impossible size " + std::to_string(n));
  }
  return edoxa_unify(a[2], arrayFrom(edoxaVec((size_t)n, deref(a[1]))));
}
EDOXA_FN edoxa_array_size(edoxaTerm **a) { return edoxa_unify(a[1], edoxa_int(arraySize(arrayArg(a[0])))); }
EDOXA_FN edoxa_array_get(edoxaTerm **a) {
  int64_t i = intArg(a[0]);
  edoxaTerm *A = arrayArg(a[1]);
  if (i < 0 || i >= arraySize(A)) {
    return 0;
  }
  if (small(A)) {
    return edoxa_unify(a[2], A->args()[i]);
  }
  edoxaTerm *n = A->args()[2];
  for (int64_t shift = A->args()[1]->i; shift >= 0; shift -= Bits) {
    n = n->args()[(i >> shift) & (Width - 1)];
  }
  return edoxa_unify(a[2], n);
}
EDOXA_FN edoxa_array_set(edoxaTerm **a) {
  int64_t i = intArg(a[0]);
  edoxaTerm *A = arrayArg(a[2]);
  if (i < 0 || i >= arraySize(A)) {
    return 0;
  }
  if (small(A)) {
    edoxaVec xs(A->args(), A->args() + A->arity);
    xs[i] = deref(a[1]);
    return edoxa_unify(a[3], smallArray(xs.data(), xs.size()));
  }
  int64_t shift = A->args()[1]->i;
  return edoxa_unify(a[3], arrayOf(A->args()[0], shift, arrayPut(A->args()[2], shift, i, deref(a[1]))));
}
EDOXA_FN edoxa_array_push(edoxaTerm **a) {
  edoxaTerm *A = arrayArg(a[1]);
  if (small(A)) { // at 32 elements, the 33rd makes it a tree
    edoxaVec xs(A->args(), A->args() + A->arity);
    xs.push_back(deref(a[0]));
    return edoxa_unify(a[2], arrayFrom(std::move(xs)));
  }
  edoxaTerm *root = A->args()[2];
  int64_t n = arraySize(A), shift = A->args()[1]->i;
  if (n == (int64_t)Width << shift) { // full: one more level
    root = arrayNode(&root, 1);
    shift += Bits;
  }
  return edoxa_unify(a[2], arrayOf(edoxa_int(n + 1), shift, arrayPut(root, shift, n, deref(a[0]))));
}
void arrayItems(edoxaTerm *A, edoxaVec &xs) {
  if (small(A)) {
    xs.insert(xs.end(), A->args(), A->args() + A->arity);
    return;
  }
  std::function<void(edoxaTerm *, int64_t)> go = [&](edoxaTerm *n, int64_t shift) {
    for (int i = 0; i < n->arity; ++i) {
      if (shift) {
        go(n->args()[i], shift - Bits);
      } else {
        xs.push_back(n->args()[i]);
      }
    }
  };
  go(A->args()[2], A->args()[1]->i);
}
EDOXA_FN edoxa_array_to_list(edoxaTerm **a) {
  edoxaVec xs;
  arrayItems(arrayArg(a[0]), xs);
  return edoxa_unify(a[1], edoxa_list(xs));
}
void mapItems(edoxaTerm *m, edoxaVec &xs) {
  listMap(m, [&](edoxaTerm *k, edoxaTerm *v) {
    xs.push_back(k);
    xs.push_back(v);
  });
}

// ---------------------------------------------------------------------------
// Time

EDOXA_FN edoxa_time_now(edoxaTerm **a) {
  using namespace std::chrono;
  return edoxa_unify(a[0], edoxa_int(duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count()));
}
EDOXA_FN edoxa_time_clock(edoxaTerm **a) {
  using namespace std::chrono;
  return edoxa_unify(a[0], edoxa_int(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count()));
}
// local_offset T M: local time is M minutes ahead of UTC at the time T
EDOXA_FN edoxa_time_offset(edoxaTerm **a) {
  time_t t = (time_t)(intArg(a[0]) / 1000);
  struct tm tm {};
  localtime_r(&t, &tm);
  return edoxa_unify(a[1], edoxa_int(tm.tm_gmtoff / 60));
}
// Days since 1970-01-01 in the Gregorian calendar. The year starts in March,
// so that a leap day is its last day
EDOXA_FN edoxa_days_from_date(edoxaTerm **a) {
  int64_t y = intArg(a[0]), m = intArg(a[1]), d = intArg(a[2]);
  if (m < 1 || m > 12) {
    return 0;
  }
  y -= m <= 2;
  int64_t era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
  int64_t doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  return edoxa_unify(a[3], edoxa_int(era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468));
}
EDOXA_FN edoxa_date_from_days(edoxaTerm **a) {
  int64_t z = intArg(a[0]) + 719468;
  int64_t era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
  int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  int64_t m = mp < 10 ? mp + 3 : mp - 9;
  return edoxa_unify(a[1], edoxa_int(yoe + era * 400 + (m <= 2))) && edoxa_unify(a[2], edoxa_int(m)) &&
         edoxa_unify(a[3], edoxa_int(doy - (153 * mp + 2) / 5 + 1));
}
