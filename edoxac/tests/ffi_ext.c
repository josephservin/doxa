/* Example C extension linked directly with: edoxac --link ffi_ext.c -lm ffi.edoxa */
#include <edoxart.h>
#include <math.h>
#include <stdint.h>

int32_t c_hypot_fn(edoxaTerm **a) {
  double x = edoxa_float_value(a[0]);
  double y = edoxa_float_value(a[1]);
  return edoxa_unify(a[2], edoxa_float(hypot(x, y)));
}

int32_t c_triple_add(edoxaTerm **a) {
  int64_t x = edoxa_int_value(a[0]);
  int64_t y = edoxa_int_value(a[1]);
  return edoxa_unify(a[2], edoxa_int(x * 3 + y));
}
