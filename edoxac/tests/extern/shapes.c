#include "shapes.h"
#include <stdlib.h>
#include <string.h>
shape *shape_new(const char *name, double w, double h) {
  if (w < 0 || h < 0) return NULL;
  shape *s = (shape *)malloc(sizeof *s);
  s->w = w; s->h = h;
  strncpy(s->name, name, 15); s->name[15] = 0;
  return s;
}
void shape_free(shape *s) { free(s); }
double shape_area(const shape *s) { return s->w * s->h; }
size_class shape_class(const shape *s) { return shape_area(s) > 10 ? LARGE : SMALL; }
int shape_split(const shape *s, int *whole, double *part) {
  double a = shape_area(s);
  if (a > 1000) return 1;
  *whole = (int)a; *part = a - *whole;
  return SHAPES_OK;
}
const char *shape_name(const shape *s) { return s->name[0] ? s->name : NULL; }
int shape_is(size_class c, const shape *s) { return shape_class(s) == c; }
unsigned char low_byte(unsigned char b) { return b; }
int call(int fn) { return fn + 1; }
