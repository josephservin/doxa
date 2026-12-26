// The glue of 'extern' blocks. For every function of an extern block edoxac
// writes a small C++ function that converts the arguments, calls the C or C++
// code and converts the result (src/extern/extern.cpp); the conversions are
// here. The C++ compiler checks each of them against the real header.
#ifndef EDOXA_EXTERN_H
#define EDOXA_EXTERN_H

#include "edoxart.h"

#include <cstdint>
#include <cstring>
#include <exception>
#include <limits>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

namespace edoxa_extern {

[[noreturn]] inline void fail(const char *fn, const std::string &why) {
  edoxa_extern_error((std::string(fn) + ": " + why).c_str());
}

template <class U>
constexpr bool IsInt = (std::is_integral_v<U> || std::is_enum_v<U>)&&!std::is_reference_v<U>;

template <class U, class V> bool fits(V v) {
  if constexpr (std::is_enum_v<U>) {
    return fits<std::underlying_type_t<U>>(v);
  } else if constexpr (std::is_same_v<U, bool>) {
    return v == 0 || v == 1;
  } else if constexpr (std::is_signed_v<V> == std::is_signed_v<U>) {
    return v >= std::numeric_limits<U>::min() && v <= std::numeric_limits<U>::max();
  } else if constexpr (std::is_signed_v<V>) {
    return v >= 0 && (uint64_t)v <= std::numeric_limits<U>::max();
  } else {
    return v <= (uint64_t)std::numeric_limits<U>::max();
  }
}

// ---- arguments in ----------------------------------------------------------

// An int becomes any integer or enum type that the parameter has, if it fits
struct Int {
  int64_t v;
  const char *fn;
  Int(int64_t v, const char *fn) : v(v), fn(fn) {}
  Int(const Int &o) : v(o.v), fn(o.fn) {}
  ~Int() {} // not trivial: so it cannot pass through '...' unnoticed
  template <class U, std::enable_if_t<IsInt<U>, int> = 0> operator U() const {
    if (!fits<U>(v)) {
      fail(fn, std::to_string(v) + " does not fit the type of the C parameter");
    }
    return static_cast<U>(v);
  }
};

struct Real {
  double v;
  explicit Real(double v) : v(v) {}
  Real(const Real &o) : v(o.v) {}
  ~Real() {}
  template <class U, std::enable_if_t<std::is_floating_point_v<U>, int> = 0> operator U() const {
    return static_cast<U>(v);
  }
};

// A string: a std::string that is also a const char * (valid during the call)
struct Str : std::string {
  const char *fn;
  Str(const std::string &s, const char *fn) : std::string(s), fn(fn) {}
  operator const char *() const {
    if (find('\0') != npos) {
      fail(fn, "a string with a zero byte cannot be passed as a C string");
    }
    return c_str();
  }
};

inline Str str(edoxaTerm *t, const char *fn) {
  size_t n = 0;
  const char *p = edoxa_string_value(t, &n);
  if (!p) {
    fail(fn, "an argument that must be a string is not bound");
  }
  return Str(std::string(p, n), fn);
}

// ---- results ---------------------------------------------------------------

struct AsInt {
  template <class R> static bool to(R &&r, const char *fn, edoxaTerm *&t) {
    using U = std::remove_cv_t<std::remove_reference_t<R>>;
    static_assert(IsInt<U>, "declared int in Edoxa, but the C code gives no integer");
    if constexpr (std::is_enum_v<U>) {
      return to(static_cast<std::underlying_type_t<U>>(r), fn, t);
    } else {
      if constexpr (std::is_unsigned_v<U> && sizeof(U) >= 8) {
        if (r > (U)std::numeric_limits<int64_t>::max()) {
          fail(fn, "the result does not fit an int");
        }
      }
      t = edoxa_int(static_cast<int64_t>(r));
      return true;
    }
  }
};

struct AsReal {
  template <class R> static bool to(R &&r, const char *, edoxaTerm *&t) {
    static_assert(std::is_floating_point_v<std::remove_cv_t<std::remove_reference_t<R>>>,
                  "declared real in Edoxa, but the C code gives no float or double");
    t = edoxa_float(static_cast<double>(r));
    return true;
  }
};

// char * (the bytes are copied; NULL is failure) or std::string
struct AsString {
  template <class R> static bool to(R &&r, const char *, edoxaTerm *&t) {
    using U = std::decay_t<R>;
    if constexpr (std::is_pointer_v<U>) {
      using C = std::remove_cv_t<std::remove_pointer_t<U>>;
      static_assert(std::is_same_v<C, char> || std::is_same_v<C, unsigned char> || std::is_same_v<C, signed char>,
                    "declared string in Edoxa, but the C code gives another kind of pointer");
      const char *p = reinterpret_cast<const char *>(static_cast<U>(r));
      if (!p) {
        return false;
      }
      t = edoxa_string_n(p, std::strlen(p));
    } else {
      static_assert(std::is_convertible_v<R, std::string>,
                    "declared string in Edoxa, but the C code gives no char * or std::string");
      std::string s(std::forward<R>(r));
      t = edoxa_string_n(s.data(), s.size());
    }
    return true;
  }
};

// kind k = "T *".  NULL is failure
template <class P> struct AsHandle {
  static_assert(std::is_pointer_v<P>, "the C type of a kind in an extern block must be a pointer");
  template <class R> static bool to(R &&r, const char *, edoxaTerm *&t) {
    static_assert(std::is_convertible_v<R, P>, "the C code gives another type than that of the kind");
    P p = std::forward<R>(r);
    if (!p) {
      return false;
    }
    t = edoxa_int(static_cast<int64_t>(reinterpret_cast<uintptr_t>(p)));
    return true;
  }
};

template <class P> P handle(edoxaTerm *t) {
  return reinterpret_cast<P>(static_cast<uintptr_t>(edoxa_int_value(t)));
}

// An argument in mode out: it becomes a pointer to a place of the type that the
// parameter wants, which is read after the call
template <class As> class Out {
  alignas(16) mutable unsigned char place[16];
  mutable bool (*read)(const void *, const char *, edoxaTerm *&) = nullptr;

public:
  Out() { std::memset(place, 0, sizeof place); }
  Out(const Out &) = delete;
  ~Out() {}
  template <class U> operator U *() const {
    static_assert(!std::is_void_v<U> && !std::is_const_v<U> && std::is_trivially_copyable_v<U> && sizeof(U) <= 16,
                  "an argument in mode out must be a pointer to a number or to a pointer");
    read = [](const void *p, const char *fn, edoxaTerm *&t) {
      U u;
      std::memcpy(&u, p, sizeof u);
      return As::to(u, fn, t);
    };
    return new (place) U();
  }
  bool unify(edoxaTerm *a, const char *fn) const {
    edoxaTerm *t = nullptr;
    if (!read) {
      fail(fn, "an argument in mode out was not used");
    }
    return read(place, fn, t) && edoxa_unify(a, t);
  }
};

// ---- calls -----------------------------------------------------------------

// "M_PI" is a value and "rand" is a function to call
template <class F> decltype(auto) valueOrCall(F &&f) {
  if constexpr (std::is_invocable_v<F>) {
    return std::forward<F>(f)();
  } else {
    return std::forward<F>(f);
  }
}

template <class F> bool succeeds(F &&f) {
  using R = std::remove_cv_t<std::remove_reference_t<decltype(f())>>;
  static_assert(std::is_void_v<R> || std::is_same_v<R, bool>,
                "a predicate needs C code that returns void or bool: compare its result, "
                "as in \"0 == f\", ignore it, as in \"(void)f\", or declare it with func");
  if constexpr (std::is_void_v<R>) {
    f();
    return true;
  } else {
    return f();
  }
}

// Run the code; an exception of C++ is an error of the Edoxa program
template <class F> int32_t guard(const char *fn, F &&f) {
#if defined(__cpp_exceptions)
  std::string why;
  try {
    return f() ? 1 : 0;
  } catch (const std::exception &e) {
    why = e.what();
  } catch (...) {
    why = "unknown C++ exception";
  }
  fail(fn, why); // outside the handler, which must end first
#else
  return f() ? 1 : 0;
#endif
}

} // namespace edoxa_extern

#endif
