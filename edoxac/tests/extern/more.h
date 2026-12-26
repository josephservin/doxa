/* C code for tests/extern/more.edoxa and owned.edoxa */
#ifndef MORE_H
#define MORE_H
#include <stdio.h>
#include <stdlib.h>
typedef struct point { double x, y; char tag; int n; } point;
typedef struct big { long long v[5]; } big;
static inline point point_add(point a, point b) { point r = {a.x + b.x, a.y + b.y, a.tag, a.n + b.n}; return r; }
static inline int point_half(const point *a, point *r) { *r = *a; r->x /= 2; r->y /= 2; return 0; }
static inline big big_fill(int n) { big b; for (int i = 0; i < 5; ++i) b.v[i] = n + i; return b; }
static inline int big_next(const big *a, big *b) { for (int i = 0; i < 5; ++i) b->v[i] = a->v[i] + 1; return 1; }

typedef int (*visitor)(void *data, int index, const char *name);
static inline int visit(visitor f, void *data) { /* stops when f gives another number than 0 */
  static const char *names[] = {"ann", "bob", "cat"};
  for (int i = 0; i < 3; ++i) { int r = f(data, i, names[i]); if (r) return r; }
  return 0;
}
static inline void each(int n, void (*f)(int)) { for (int i = 0; i < n; ++i) f(i); }
static inline int count(int n, bool (*f)(int)) { int c = 0; for (int i = 0; i < n; ++i) c += f(i); return c; }
static inline double integral(double (*f)(double), double a, double b) {
  double s = 0, h = (b - a) / 100; for (int i = 0; i < 100; ++i) s += f(a + (i + 0.5) * h) * h; return s;
}
static inline int sort3(int a, int b, int c, int (*cmp)(const void *, const void *)) {
  int v[] = {a, b, c}; qsort(v, 3, sizeof(int), cmp); return v[0] * 100 + v[1] * 10 + v[2];
}
static void (*kept)(int);
static inline void keep(void (*f)(int)) { kept = f; }
static inline void call_kept(void) { kept(1); }

/* objects that are made from one another */
typedef struct node { struct node *up; int n, children; } node;
static int Live, Most, Wrong, Made;
static inline node *node_new(int n) { node *p = (node *)malloc(sizeof *p); p->up = NULL; p->n = n; p->children = 0; ++Made; if (++Live > Most) Most = Live; return p; }
static inline node *node_child(node *up, int n) { if (n < 0) return NULL; node *p = node_new(n); p->up = up; ++up->children; return p; }
static inline void node_free(node *p) { if (p->children) ++Wrong; if (p->up) --p->up->children; p->n = -1; --Live; free(p); }
static inline node *node_up(node *p) { return p->up; }
static inline void with_node(void (*f)(node *)) { node p = {NULL, 77, 0}; f(&p); }
static node Fixed = {NULL, 5, 0};
static inline void at_end(void) { printf("%d left, %d in the wrong order\n", Live, Wrong); }
static inline void report_at_end(node *p) { at_end(); free(p); }
#endif
