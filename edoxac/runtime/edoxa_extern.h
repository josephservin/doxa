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
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace edoxa_extern {

[[noreturn]] inline void fail(const char *fn, const std::string &why) {
  edoxa_extern_error((std::string(fn) + ": " + why).c_str());
}

// The call in progress: its name, for errors, and the pointers it works with
struct Call {
  const char *fn;
  int32_t n = 0;
  edoxaTerm *kept[16]; // the compiler allows no more
  explicit Call(const char *fn) : fn(fn) {}
  Call(const Call &) = delete;
  void keep(edoxaTerm *t) { kept[n++] = t; }
  // until here the collector sees them on the stack
  ~Call() { __asm__ volatile("" : : "r"(kept) : "memory"); }
};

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

inline long long vararg(const Int &x) { return x.v; }
inline long long vararg(int64_t x) { return x; }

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

inline double vararg(const Real &x) { return x.v; }
inline double vararg(double x) { return x; }
inline const char *vararg(const Str &x) { return x; }
template <class T> T *vararg(T *x) { return x; }

inline Str str(edoxaTerm *t, const char *fn) {
  size_t n = 0;
  const char *p = edoxa_string_value(t, &n);
  if (!p) {
    fail(fn, "an argument that must be a string is not bound");
  }
  return Str(std::string(p, n), fn);
}

// A string whose bytes C reads where they are. Only a piece of another string,
// which has no zero byte at its end, is copied
class View {
  const char *p, *fn;
  size_t n = 0;
  edoxaTerm *t;
  std::string copy;

public:
  View(edoxaTerm *t, const char *fn) : fn(fn), t(t) {
    int32_t terminated = 0;
    p = edoxa_string_bytes(t, &n, &terminated);
    if (!p) {
      fail(fn, "an argument that must be a string is not bound");
    }
    if (!terminated) {
      copy.assign(p, n);
      p = copy.c_str();
    }
  }
  View(const View &) = delete;
  // until here the collector sees the string on the stack
  ~View() { __asm__ volatile("" : : "r"(t) : "memory"); }
  const char *data() const { return p; }
  size_t size() const { return n; }
  operator const char *() const {
    if (std::memchr(p, 0, n)) {
      fail(fn, "a string with a zero byte cannot be passed as a C string");
    }
    return p;
  }
  operator std::string() const { return std::string(p, n); }
};
inline const char *vararg(const View &x) { return x; }

// A value of any other type: C code that includes edoxart.h gets the term. A
// class, so that it does not become a void * unnoticed
struct Term {
  edoxaTerm *t;
  template <class U, std::enable_if_t<std::is_same_v<std::remove_cv_t<U>, edoxaTerm>, int> = 0> operator U *() const {
    return t;
  }
};

// ---- results ---------------------------------------------------------------

// To the code that called: a number stays one, the rest are terms
inline edoxaTerm *term(int64_t v) { return edoxa_int(v); }
inline edoxaTerm *term(double v) { return edoxa_float(v); }
inline edoxaTerm *term(edoxaTerm *t) { return t; }

struct AsInt {
  using Native = int64_t;
  template <class R> static bool to(R &&r, const Call &c, edoxaTerm *&t) {
    int64_t v = 0;
    bool ok = to(std::forward<R>(r), c, v);
    t = edoxa_int(v);
    return ok;
  }
  static constexpr size_t Size = 16;
  static Int from(edoxaTerm *t, const Call &c) { return Int(edoxa_int_value(t), c.fn); }
  template <class R> static bool to(R &&r, const Call &c, int64_t &t) {
    using U = std::remove_cv_t<std::remove_reference_t<R>>;
    static_assert(IsInt<U>, "declared int in Edoxa, but the C code gives no integer");
    if constexpr (std::is_enum_v<U>) {
      return to(static_cast<std::underlying_type_t<U>>(r), c, t);
    } else {
      if constexpr (std::is_unsigned_v<U> && sizeof(U) >= 8) {
        if (r > (U)std::numeric_limits<int64_t>::max()) {
          fail(c.fn, "the result does not fit an int");
        }
      }
      t = static_cast<int64_t>(r);
      return true;
    }
  }
};

struct AsReal {
  using Native = double;
  template <class R> static bool to(R &&r, const Call &c, edoxaTerm *&t) {
    double v = 0;
    bool ok = to(std::forward<R>(r), c, v);
    t = edoxa_float(v);
    return ok;
  }
  static constexpr size_t Size = 16;
  static double from(edoxaTerm *t, const Call &) { return edoxa_float_value(t); }
  template <class R> static bool to(R &&r, const Call &, double &t) {
    static_assert(std::is_floating_point_v<std::remove_cv_t<std::remove_reference_t<R>>>,
                  "declared real in Edoxa, but the C code gives no float or double");
    t = static_cast<double>(r);
    return true;
  }
};

// char * (the bytes are copied; NULL is failure), std::string, or a
// std::optional<std::string>, which is failure without a value
struct AsString {
  using Native = edoxaTerm *;
  static constexpr size_t Size = 16;
  static Str from(edoxaTerm *t, const Call &c) { return str(t, c.fn); }
  template <class R> static bool to(R &&r, const Call &, edoxaTerm *&t) {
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
    } else if constexpr (std::is_same_v<U, std::optional<std::string>>) {
      if (!r) {
        return false;
      }
      t = edoxa_string_n(r->data(), r->size());
    } else {
      static_assert(std::is_convertible_v<R, std::string>,
                    "declared string in Edoxa, but the C code gives no char * or std::string");
      std::string s(std::forward<R>(r));
      t = edoxa_string_n(s.data(), s.size());
    }
    return true;
  }
};

// NULL is failure
struct AsTerm {
  using Native = edoxaTerm *;
  static constexpr size_t Size = 16;
  static Term from(edoxaTerm *t, const Call &) { return {t}; }
  template <class R> static bool to(R &&r, const Call &, edoxaTerm *&t) {
    static_assert(std::is_same_v<std::decay_t<R>, edoxaTerm *> || std::is_same_v<std::decay_t<R>, Term>,
                  "a type without a C type: use int, real, string or a kind with one (kind k = \"type *\".), "
                  "or give an edoxaTerm *");
    t = r;
    return t != nullptr;
  }
};

// A value of a C type of its own, struct or not (see edoxa_value)
template <class T> struct AsValue {
  static_assert(std::is_trivially_copyable_v<T>,
                "a kind whose values are copied must be a plain struct: use a pointer to the class instead");
  static_assert(alignof(T) <= 16, "the C type of a kind needs an alignment of more than 16 bytes");
  using Native = edoxaTerm *;
  static constexpr size_t Size = sizeof(T);
  template <class R> static bool to(R &&r, const Call &, edoxaTerm *&t) {
    static_assert(std::is_convertible_v<R, T>, "the C code gives another type than that of the kind");
    T v = std::forward<R>(r);
    t = edoxa_value(&v, sizeof v);
    return true;
  }
  static T from(edoxaTerm *t, const Call &) { return *static_cast<const T *>(edoxa_value_bytes(t)); }
};

// kind k = "T *".  NULL is failure
template <class P> struct AsPointer {
  using Native = edoxaTerm *;
  static constexpr size_t Size = 16;
  template <class R> static bool to(R &&r, const Call &, edoxaTerm *&t) {
    static_assert(std::is_convertible_v<R, P>, "the C code gives another type than that of the kind");
    P p = std::forward<R>(r);
    if (!p) {
      return false;
    }
    t = edoxa_int(static_cast<int64_t>(reinterpret_cast<uintptr_t>(p)));
    return true;
  }
  static P from(edoxaTerm *t, const Call &) {
    return reinterpret_cast<P>(static_cast<uintptr_t>(edoxa_int_value(t)));
  }
};

template <class T> using AsKind = std::conditional_t<std::is_pointer_v<T>, AsPointer<T>, AsValue<T>>;

// lent(p): a pointer that belongs to C, though its kind has a function to free it
template <class P> struct Lent {
  P p;
};
template <class P> Lent<P> lent(P p) { return {p}; }

// kind k = "T *" free "f".  Free has the name of the kind and calls f
template <class P, class Free> struct AsOwned {
  static_assert(std::is_pointer_v<P>, "only a kind that is a pointer can have a function that frees it");
  using Native = edoxaTerm *;
  static constexpr size_t Size = 16;
  static void run(void *p) {
#if defined(__cpp_exceptions)
    try {
      Free::free(static_cast<P>(p));
    } catch (...) {
    }
#else
    Free::free(static_cast<P>(p));
#endif
  }
  static bool make(P p, bool own, const Call &c, edoxaTerm *&t) {
    if (!p) {
      return false;
    }
    void *v = const_cast<void *>(static_cast<const void *>(p));
    t = edoxa_owned(v, own ? run : nullptr, Free::kind, const_cast<edoxaTerm **>(c.kept), c.n);
    return true;
  }
  template <class R> static bool to(R &&r, const Call &c, edoxaTerm *&t) {
    static_assert(std::is_convertible_v<R, P>, "the C code gives another type than that of the kind");
    return make(std::forward<R>(r), true, c, t);
  }
  template <class Q> static bool to(Lent<Q> r, const Call &c, edoxaTerm *&t) { return make(r.p, false, c, t); }
  static P from(edoxaTerm *t, const Call &c, bool take = false) {
    void *p = edoxa_owned_pointer(t, take);
    if (!p) {
      fail(c.fn, std::string("this ") + Free::kind + " has been freed");
    }
    return static_cast<P>(p);
  }
};

// What C passes to a callback belongs to C
template <class As> struct Lend {
  template <class R> static bool to(R &&r, const Call &c, edoxaTerm *&t) {
    return As::to(std::forward<R>(r), c, t);
  }
};
template <class P, class Free> struct Lend<AsOwned<P, Free>> {
  template <class R> static bool to(R &&r, const Call &c, edoxaTerm *&t) {
    return AsOwned<P, Free>::to(Lent<P>{std::forward<R>(r)}, c, t);
  }
};

// An argument in mode out: it becomes a pointer to a place of the type that the
// parameter wants, which is read after the call
template <class As> class Out {
  static constexpr size_t Room = As::Size > 16 ? As::Size : 16;
  alignas(16) mutable unsigned char place[Room];
  using Native = typename As::Native;
  mutable bool (*read)(const void *, const Call &, Native &) = nullptr;

public:
  Out() { std::memset(place, 0, sizeof place); }
  Out(const Out &) = delete;
  ~Out() {}
  template <class U> operator U *() const {
    static_assert(!std::is_void_v<U> && !std::is_const_v<U> && std::is_trivially_copyable_v<U> && sizeof(U) <= Room,
                  "an argument in mode out must be a pointer to a number, a pointer or the struct of its kind");
    read = [](const void *p, const Call &c, Native &t) {
      return As::to(static_cast<const U &>(*static_cast<const U *>(p)), c, t);
    };
    return reinterpret_cast<U *>(place);
  }
  bool give(Native &t, const Call &c) const {
    if (!read) {
      fail(c.fn, "an argument in mode out was not used");
    }
    return read(place, c, t);
  }
};

// ---- callbacks -------------------------------------------------------------

template <class R, class... A> using Function = R (*)(A...);

struct Goal {}; // the callback is a predicate, not a function

// An argument of type P1 -> ... -> o (Res = Goal) or P1 -> ... -> T. It has no
// state (see edoxa_callback), so it becomes a plain C function, and can be
// called in a lambda without captures: $3(argv[0], argc)
template <class Tag, class Res, class... Ps> struct Callback {
  static constexpr size_t N = sizeof...(Ps);
  static constexpr bool IsGoal = std::is_same_v<Res, Goal>;
  static inline const char tag = 0;

  struct Frame { // the closure, during the call
    edoxaCallback f;
    explicit Frame(edoxaTerm *closure) : f{&tag, closure, nullptr} { edoxa_callback_push(&f); }
    Frame(const Frame &) = delete;
    ~Frame() { edoxa_callback_pop(&f); }
  };

  template <size_t... I, class... A>
  static bool convert(std::index_sequence<I...>, const Call &c, edoxaTerm **t, A &&...a) {
    return (Lend<std::tuple_element_t<I, std::tuple<Ps...>>>::to(std::forward<A>(a), c, t[I]) && ...);
  }

  template <class... A> auto operator()(A &&...a) const {
    constexpr size_t M = sizeof...(A);
    static_assert(M == N || (IsGoal && M + 1 == N),
                  "the callback has another number of arguments in Edoxa than in C (void * is left out; "
                  "a predicate has its result as one argument more)");
    Call c("callback");
    edoxaTerm *t[N + 2] = {};
    if constexpr (M == N || (IsGoal && M + 1 == N)) {
      if (!convert(std::make_index_sequence<M>(), c, t, std::forward<A>(a)...)) {
        fail(c.fn, "C passed NULL");
      }
      if constexpr (IsGoal && M == N) {
        return edoxa_callback(&tag, t, (int32_t)M, 0) != 0;
      } else {
        t[M] = edoxa_var();
        if (!edoxa_callback(&tag, t, (int32_t)M + 1, !IsGoal)) {
          fail(c.fn, "it failed, but C needs a result");
        }
        if constexpr (IsGoal) {
          return std::tuple_element_t<N - 1, std::tuple<Ps...>>::from(t[M], c);
        } else {
          return Res::from(t[M], c);
        }
      }
    } else {
      return false;
    }
  }

  // the arguments without void *, if there are more than Want
  template <bool Drop, class X> static auto pick(X x) {
    if constexpr (Drop && std::is_pointer_v<X> && std::is_void_v<std::remove_pointer_t<X>>) {
      return std::tuple<>();
    } else {
      return std::tuple<X>(x);
    }
  }
  template <class R, class... A> static R run(A... a) {
    static_assert(!std::is_pointer_v<R> || !std::is_convertible_v<R, const char *>,
                  "a callback cannot return a C string: nobody would free it");
    constexpr bool HasResult = !std::is_void_v<R> && !(IsGoal && std::is_same_v<R, bool>);
    constexpr size_t Want = IsGoal && HasResult ? N - 1 : N;
    return std::apply(
        [](auto... x) -> R {
          if constexpr (std::is_void_v<R>) {
            if constexpr (IsGoal) {
              if (!Callback()(x...)) {
                fail("callback", "it failed, but C cannot know");
              }
            } else {
              Callback()(x...);
            }
          } else {
            return static_cast<R>(Callback()(x...));
          }
        },
        std::tuple_cat(pick<(sizeof...(A) > Want)>(a)...));
  }
  template <class R, class... A> operator Function<R, A...>() const { return &run<R, A...>; }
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
