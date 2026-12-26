/* C code for tests/extern/terms.edoxa that works with terms and numbers */
#ifndef TERMS_H
#define TERMS_H
#include <edoxart.h>
#include <stdlib.h>
#include <string.h>
static inline edoxaTerm *twice(edoxaTerm *x) { return edoxa_int(2 * edoxa_int_value(x)); }
static inline edoxaTerm *same(edoxaTerm *x) { return x; }
static inline edoxaTerm *nothing(edoxaTerm *x) { (void)x; return NULL; }
static inline bool swap(edoxaTerm *a, edoxaTerm *b, edoxaTerm **c, edoxaTerm **d) { *c = b; *d = a; return true; }
static inline bool divide(int a, int b, int *q, double *r) { if (!b) return false; *q = a / b; *r = (double)a / b; return true; }
static inline int64_t text(edoxaTerm *t) { size_t n = 0; edoxa_string_value(t, &n); return (int64_t)n; }
static inline void apply(edoxaTerm *x, void (*f)(edoxaTerm *)) { f(x); }
static inline size_t both(const char *a, const char *b) { return strlen(a) * 100 + strlen(b); }
#endif
