// The buffers of zlib.edoxa: zlib writes to memory that its caller provides
#ifndef EDOXA_ZLIB_EXT_H
#define EDOXA_ZLIB_EXT_H

#include <optional>
#include <string>
#include <zlib.h>

namespace edoxa_zlib {

inline std::optional<std::string> pack(const char *data, size_t size) {
  std::string out;
  uLongf n = compressBound((uLong)size);
  out.resize(n);
  if (compress((Bytef *)&out[0], &n, (const Bytef *)data, (uLong)size) != Z_OK) {
    return std::nullopt;
  }
  out.resize(n);
  return out;
}

// The size of the result is not known: larger and larger buffers are tried
inline std::optional<std::string> unpack(const char *data, size_t size) {
  std::string out;
  uLongf room = (uLongf)size * 4 + 256;
  for (int tries = 0; tries < 10; ++tries, room *= 4) {
    uLongf n = room;
    out.resize(room);
    int rc = uncompress((Bytef *)&out[0], &n, (const Bytef *)data, (uLong)size);
    if (rc == Z_OK) {
      out.resize(n);
      return out;
    }
    if (rc != Z_BUF_ERROR) {
      return std::nullopt;
    }
  }
  return std::nullopt;
}

} // namespace edoxa_zlib

#endif
