/* zlib compression/decompression extension for Edoxa.
 * Link with: edoxac --link edoxac/lib/zlib_ext.c -lz your_program.edoxa
 */
#include <edoxart.h>
#include <stdint.h>
#include <stdlib.h>
#include <zlib.h>

int32_t edoxa_zlib_version(edoxaTerm **a) {
  return edoxa_unify(a[0], edoxa_string(zlibVersion()));
}

int32_t edoxa_zlib_compress(edoxaTerm **a) {
  size_t len = 0;
  const char *src = edoxa_string_value(a[0], &len);
  if (!src) return 0;
  uLongf dst_cap = compressBound((uLong)len);
  Bytef *dst = (Bytef *)malloc(dst_cap);
  if (!dst) return 0;
  uLongf dst_len = dst_cap;
  int rc = compress(dst, &dst_len, (const Bytef *)src, (uLong)len);
  int32_t ok = 0;
  if (rc == Z_OK) {
    ok = edoxa_unify(a[1], edoxa_string_n((const char *)dst, (size_t)dst_len));
  }
  free(dst);
  return ok;
}

int32_t edoxa_zlib_decompress(edoxaTerm **a) {
  size_t len = 0;
  const char *src = edoxa_string_value(a[0], &len);
  if (!src) return 0;
  uLongf cap = (uLongf)(len * 4 + 64);
  if (cap < 256) cap = 256;
  for (int tries = 0; tries < 10; ++tries) {
    Bytef *dst = (Bytef *)malloc(cap);
    if (!dst) return 0;
    uLongf out_len = cap;
    int rc = uncompress(dst, &out_len, (const Bytef *)src, (uLong)len);
    if (rc == Z_OK) {
      int32_t ok = edoxa_unify(a[1], edoxa_string_n((const char *)dst, (size_t)out_len));
      free(dst);
      return ok;
    }
    free(dst);
    if (rc != Z_BUF_ERROR) return 0;
    cap *= 4;
  }
  return 0;
}
