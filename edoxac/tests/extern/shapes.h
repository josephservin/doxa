/* C code for tests/extern/c.edoxa, without extern "C" */
#ifndef SHAPES_H
#define SHAPES_H
#define SHAPES_VERSION 7
#define SHAPES_OK 0
typedef struct shape { double w, h; char name[16]; } shape;
typedef enum { SMALL, LARGE } size_class;
shape *shape_new(const char *name, double w, double h); /* NULL if w or h < 0 */
void shape_free(shape *s);
double shape_area(const shape *s);
size_class shape_class(const shape *s);
int shape_split(const shape *s, int *whole, double *part); /* SHAPES_OK or 1 */
const char *shape_name(const shape *s);
int shape_is(size_class c, const shape *s);
unsigned char low_byte(unsigned char b);
int call(int fn); /* names that the glue must not hide */
#endif
