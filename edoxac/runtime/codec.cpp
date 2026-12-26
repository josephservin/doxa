// Terms as text, for other programs: the encoding of send_term, and JSON.
//
// A term is written in prefix form: i<int>;  r<hexadecimal real>;
// s<length>:<bytes>  c<length>:<constructor><arity>; and its arguments.
// It is read by the description of the type that is expected (see describe in
// check/typecheck.cpp), so that whatever arrives, the result is a well-typed
// term or an error.
#include "rt.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string_view>

namespace {

struct CtorDesc {
  std::string name;
  std::vector<size_t> args;
  int32_t id = -1; // its number (ctorId)
};
struct TypeDesc {
  char kind;
  std::vector<CtorDesc> ctors;
};
using Schema = std::vector<TypeDesc>;

// Schemas are made by the compiler, so they are well-formed and few
const Schema &schemaOf(const char *s) {
  static std::mutex Mu;
  static std::map<std::string, std::unique_ptr<Schema>> Known;
  std::lock_guard<std::mutex> L(Mu);
  std::unique_ptr<Schema> &E = Known[s];
  if (!E) {
    E.reset(new Schema);
    char *p = const_cast<char *>(s);
    while (*p) {
      TypeDesc T{*p++, {}};
      if (T.kind == 'd') {
        size_t n = strtoul(p, &p, 10);
        ++p;
        for (size_t i = 0; i < n; ++i) {
          size_t len = strtoul(p, &p, 10);
          CtorDesc C{std::string(p + 1, len), {}};
          p += 1 + len;
          size_t arity = strtoul(p, &p, 10);
          for (size_t j = 0; j < arity; ++j) {
            C.args.push_back(strtoul(p + 1, &p, 10));
          }
          ++p;
          C.id = ctorId(C.name.c_str(), (int32_t)i);
          T.ctors.push_back(C);
        }
      }
      E->push_back(T);
    }
  }
  return *E;
}

const int MaxDepth = 100000; // of nesting; long lists do not count

void encode(edoxaTerm *t, std::string &out, int depth) {
  if (depth > MaxDepth) {
    edoxa_fatal("the term to be sent is nested too deeply");
  }
  for (;;) {
    t = deref(t);
    char buf[64];
    switch (t->tag) {
    case T_INT:
      snprintf(buf, sizeof buf, "i%lld;", (long long)t->i);
      out += buf;
      return;
    case T_FLOAT:
      snprintf(buf, sizeof buf, "r%a;", t->f);
      out += buf;
      return;
    case T_STR:
      out += "s" + std::to_string(strLen(t)) + ":";
      out.append(strView(t));
      return;
    case T_STRUCT:
      if (t->ctor() >= 0) {
        break;
      }
      // fall through
    default:
      edoxa_fatal("a term to be sent must be ground data, found " + showTerm(t));
    }
    out += "c" + std::to_string(strlen(t->name())) + ":" + t->name() + std::to_string(t->arity) + ";";
    if (!t->arity) {
      return;
    }
    for (int i = 0; i + 1 < t->arity; ++i) {
      encode(t->args()[i], out, depth + 1);
    }
    t = t->args()[t->arity - 1];
  }
}

struct Decoder {
  const Schema &S;
  const std::string &in;
  size_t at = 0;
  std::string error;

  bool bad(const std::string &what) {
    if (error.empty()) {
      error = what + " at byte " + std::to_string(at);
    }
    return false;
  }
  // an unsigned number and the character after it
  bool number(size_t &n, char end) {
    size_t from = at;
    n = 0;
    while (at < in.size() && in[at] >= '0' && in[at] <= '9' && at - from < 12) {
      n = n * 10 + (size_t)(in[at++] - '0');
    }
    if (at == from || at >= in.size() || in[at] != end) {
      return bad("malformed term");
    }
    ++at;
    return true;
  }
  bool text(std::string &s) {
    size_t n;
    if (!number(n, ':')) {
      return false;
    }
    if (n > in.size() - at) {
      return bad("the term is cut off");
    }
    s = in.substr(at, n);
    at += n;
    return true;
  }

  // Stores the term in *where, which the collector can see
  bool term(size_t type, edoxaTerm **where, int depth) {
    if (depth > MaxDepth) {
      return bad("the term is nested too deeply");
    }
    for (;;) {
      const TypeDesc &T = S[type];
      char c = at < in.size() ? in[at++] : 0;
      if (c != (T.kind == 'd' ? 'c' : T.kind)) {
        --at;
        return bad("a term of another type");
      }
      if (c == 's') {
        std::string s;
        if (!text(s)) {
          return false;
        }
        *where = stringTerm(s); // zero bytes too
        edoxa_remember(where); // in a structure that may have survived a collection
        return true;
      }
      if (c != 'c') {
        size_t end = in.find(';', at);
        if (end == std::string::npos || end - at > 40 || end == at) {
          return bad("malformed number");
        }
        std::string s = in.substr(at, end - at);
        char *stop;
        errno = 0;
        int64_t i = 0;
        double d = 0;
        if (c == 'i') {
          i = strtoll(s.c_str(), &stop, 10);
        } else {
          d = strtod(s.c_str(), &stop);
        }
        // before the allocation: another process may run there, and set errno
        if (*stop || (c == 'i' && errno)) {
          return bad("malformed number");
        }
        at = end + 1;
        *where = c == 'i' ? edoxa_int(i) : edoxa_float(d);
        edoxa_remember(where);
        return true;
      }
      std::string name;
      size_t arity, k = 0;
      if (!text(name) || !number(arity, ';')) {
        return false;
      }
      while (k < T.ctors.size() && (T.ctors[k].name != name || T.ctors[k].args.size() != arity)) {
        ++k;
      }
      if (k == T.ctors.size()) {
        return bad("unexpected constructor " + name + "/" + std::to_string(arity));
      }
      const CtorDesc &C = T.ctors[k];
      edoxaTerm *none = atomOf(EDOXA_CTOR("none", 0));
      edoxaVec args(arity, none);
      edoxaTerm *t = structOf(C.id, (int32_t)arity, args.data());
      *where = t;
      edoxa_remember(where);
      if (!arity) {
        return true;
      }
      for (size_t i = 0; i + 1 < arity; ++i) {
        if (!term(C.args[i], &t->args()[i], depth + 1)) {
          return false;
        }
      }
      type = C.args[arity - 1]; // the last argument without recursion
      where = &t->args()[arity - 1];
    }
  }
};

} // namespace

std::string encodeTerm(edoxaTerm *t) {
  std::string out;
  encode(t, out, 0);
  return out;
}

// nullptr, and error, if the text is not a term of the type
edoxaTerm *decodeTerm(const std::string &text, const char *schema, std::string &error) {
  Decoder D{schemaOf(schema), text, 0, ""};
  edoxaTerm *root[1] = {nullptr};
  if (D.term(0, root, 0) && D.at != text.size()) {
    D.bad("text after the term");
  }
  error = D.error;
  return error.empty() ? root[0] : nullptr;
}

// ---------------------------------------------------------------------------
// JSON (lib/json.edoxa). The order of the constructors of kind json:
enum { J_NULL, J_TRUE, J_FALSE, J_INT, J_REAL, J_STR, J_ARR, J_OBJ };

static void jsonString(std::string_view str, std::string &out) {
  out += '"';
  for (char ch : str) {
    unsigned char c = (unsigned char)ch;
    char buf[8];
    switch (c) {
    case '"': out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    case '\n': out += "\\n"; break;
    case '\t': out += "\\t"; break;
    case '\r': out += "\\r"; break;
    default:
      if (c < 0x20) {
        snprintf(buf, sizeof buf, "\\u%04x", c);
        out += buf;
      } else {
        out += (char)c;
      }
    }
  }
  out += '"';
}

static edoxaTerm *jsonArg(edoxaTerm *t, int i, int tag) {
  t = deref(t);
  if (t->tag != T_STRUCT || t->arity <= i) {
    edoxa_fatal("json: the value is not ground");
  }
  t = deref(t->args()[i]);
  if (tag >= 0 && t->tag != tag) {
    edoxa_fatal("json: the value is not ground");
  }
  return t;
}

// indent < 0: on one line
static void jsonWrite(edoxaTerm *t, std::string &out, int indent, int depth) {
  t = deref(t);
  if (t->tag != T_STRUCT || depth > MaxDepth) {
    edoxa_fatal("json: the value is not ground");
  }
  auto line = [&](int d) {
    if (indent >= 0) {
      out += "\n" + std::string((size_t)(indent * d), ' ');
    }
  };
  switch (t->ctor()) {
  case J_NULL: out += "null"; return;
  case J_TRUE: out += "true"; return;
  case J_FALSE: out += "false"; return;
  case J_INT: out += std::to_string(jsonArg(t, 0, T_INT)->i); return;
  case J_REAL: {
    double v = jsonArg(t, 0, T_FLOAT)->f;
    if (!std::isfinite(v)) {
      edoxa_fatal("json: infinities and NaN have no JSON form");
    }
    char buf[40];
    for (int p = 15; p <= 17; ++p) { // the shortest that reads back as v
      snprintf(buf, sizeof buf, "%.*g", p, v);
      if (strtod(buf, nullptr) == v) {
        break;
      }
    }
    out += buf;
    if (!strpbrk(buf, ".e")) {
      out += ".0";
    }
    return;
  }
  case J_STR: {
    edoxaTerm *x = jsonArg(t, 0, T_STR);
    jsonString(strView(x), out);
    return;
  }
  default:
    break;
  }
  edoxaVec xs;
  if (!listToVector(t->args()[0], xs)) {
    edoxa_fatal("json: the value is not ground");
  }
  bool obj = t->ctor() == J_OBJ;
  out += obj ? '{' : '[';
  for (size_t i = 0; i < xs.size(); ++i) {
    out += i ? "," : "";
    line(depth + 1);
    if (obj) {
      edoxaTerm *k = jsonArg(xs[i], 0, T_STR);
      jsonString(strView(k), out);
      out += indent >= 0 ? ": " : ":";
      jsonWrite(jsonArg(xs[i], 1, -1), out, indent, depth + 1);
    } else {
      jsonWrite(xs[i], out, indent, depth + 1);
    }
  }
  if (!xs.empty()) {
    line(depth);
  }
  out += obj ? '}' : ']';
}

namespace {
struct JsonReader {
  const char *s, *p;
  std::string error;

  edoxaTerm *bad(const char *what) {
    if (error.empty()) {
      int line = 1;
      for (const char *q = s; q < p; ++q) {
        line += *q == '\n';
      }
      error = std::string("line ") + std::to_string(line) + ": " + what;
    }
    return nullptr;
  }
  void space() {
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') {
      ++p;
    }
  }
  bool word(const char *w) {
    size_t n = strlen(w);
    if (strncmp(p, w, n)) {
      return false;
    }
    p += n;
    return true;
  }
  static void utf8(uint32_t c, std::string &o) {
    if (c < 0x80) {
      o += (char)c;
    } else if (c < 0x800) {
      o += (char)(0xC0 | c >> 6);
      o += (char)(0x80 | (c & 63));
    } else if (c < 0x10000) {
      o += (char)(0xE0 | c >> 12);
      o += (char)(0x80 | (c >> 6 & 63));
      o += (char)(0x80 | (c & 63));
    } else {
      o += (char)(0xF0 | c >> 18);
      o += (char)(0x80 | (c >> 12 & 63));
      o += (char)(0x80 | (c >> 6 & 63));
      o += (char)(0x80 | (c & 63));
    }
  }
  bool hex4(uint32_t &v) {
    v = 0;
    for (int i = 0; i < 4; ++i, ++p) {
      int d = *p >= '0' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10
              : *p >= 'A' && *p <= 'F' ? *p - 'A' + 10 : -1;
      if (d < 0) {
        return bad("malformed \\u escape") != nullptr;
      }
      v = v * 16 + (uint32_t)d;
    }
    return true;
  }
  bool string(std::string &o) {
    ++p;
    for (; *p != '"'; ) {
      if ((unsigned char)*p < 0x20) {
        return bad("unterminated string") != nullptr;
      }
      if (*p != '\\') {
        o += *p++;
        continue;
      }
      ++p;
      char c = *p ? *p++ : 0;
      uint32_t v, w;
      switch (c) {
      case '"': case '\\': case '/': o += c; break;
      case 'n': o += '\n'; break;
      case 't': o += '\t'; break;
      case 'r': o += '\r'; break;
      case 'b': o += '\b'; break;
      case 'f': o += '\f'; break;
      case 'u':
        if (!hex4(v)) {
          return false;
        }
        if (v >= 0xD800 && v < 0xDC00) {
          if (!word("\\u") || !hex4(w) || w < 0xDC00 || w > 0xDFFF) {
            return bad("half of a surrogate pair") != nullptr;
          }
          v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00);
        } else if (v >= 0xDC00 && v < 0xE000) {
          return bad("half of a surrogate pair") != nullptr;
        }
        utf8(v, o); // \u0000 too: a string may hold zero bytes
        break;
      default:
        return bad("unknown escape in a string") != nullptr;
      }
    }
    ++p;
    return true;
  }
  edoxaTerm *number() {
    const char *q = p;
    bool real = false;
    q += *q == '-';
    if (!(*q >= '0' && *q <= '9') || (*q == '0' && q[1] >= '0' && q[1] <= '9')) {
      return bad("expected a value");
    }
    while (strchr("0123456789.eE+-", *q) && *q) {
      real |= strchr(".eE", *q) != nullptr;
      ++q;
    }
    std::string n(p, (size_t)(q - p));
    char *end;
    errno = 0;
    edoxaTerm *v;
    int64_t i = strtoll(n.c_str(), &end, 10);
    if (!real && !*end && !errno) {
      v = edoxa_int(i);
    } else {
      real = true; // also integers that do not fit
      v = edoxa_float(strtod(n.c_str(), &end));
    }
    if (*end || n.back() == '.') {
      return bad("malformed number");
    }
    p = q;
    return edoxa_struct(real ? "jreal" : "jint", real ? J_REAL : J_INT, 1, &v);
  }
  edoxaTerm *value(int depth) {
    if (depth > 10000) {
      return bad("nested too deeply");
    }
    space();
    if (word("null")) {
      return atomOf(EDOXA_CTOR("jnull", J_NULL));
    }
    if (word("true")) {
      return atomOf(EDOXA_CTOR("jtrue", J_TRUE));
    }
    if (word("false")) {
      return atomOf(EDOXA_CTOR("jfalse", J_FALSE));
    }
    if (*p == '"') {
      std::string o;
      if (!string(o)) {
        return nullptr;
      }
      edoxaTerm *v = stringTerm(o);
      return structOf(EDOXA_CTOR("jstr", J_STR), 1, &v);
    }
    if (*p != '[' && *p != '{') {
      return number();
    }
    bool obj = *p == '{';
    char close = obj ? '}' : ']';
    edoxaVec xs;
    ++p;
    space();
    while (*p != close || !xs.empty()) {
      edoxaTerm *a[2];
      if (obj) {
        std::string k;
        space();
        if (*p != '"') {
          return bad("expected a member name in quotes");
        }
        if (!string(k)) {
          return nullptr;
        }
        space();
        if (*p != ':') {
          return bad("expected :");
        }
        ++p;
        a[0] = stringTerm(k);
      }
      a[1] = value(depth + 1);
      if (!a[1]) {
        return nullptr;
      }
      xs.push_back(obj ? structOf(EDOXA_CTOR("pr", 0), 2, a) : a[1]);
      space();
      if (*p == ',') {
        ++p;
        continue;
      }
      if (*p != close) {
        return bad(obj ? "expected , or }" : "expected , or ]");
      }
      break;
    }
    ++p;
    edoxaTerm *l = edoxa_list(xs);
    return edoxa_struct(obj ? "jobj" : "jarr", obj ? J_OBJ : J_ARR, 1, &l);
  }
};
} // namespace

extern "C" int32_t edoxa_json_write(edoxaTerm **a) {
  std::string out;
  jsonWrite(a[0], out, -1, 0);
  return edoxa_unify(a[1], stringTerm(out));
}

extern "C" int32_t edoxa_json_pretty(edoxaTerm **a) {
  std::string out;
  jsonWrite(a[0], out, 2, 0);
  return edoxa_unify(a[1], stringTerm(out + "\n"));
}

extern "C" int32_t edoxa_json_read(edoxaTerm **a) {
  edoxaTerm *t = deref(a[0]);
  if (t->tag != T_STR) {
    edoxa_fatal("string_to_json: the text is not known");
  }
  // a copy that ends with a zero byte, for the reader (t may be a slice)
  std::string text(strView(t));
  JsonReader R{text.c_str(), text.c_str(), ""};
  edoxaTerm *v = R.value(0);
  R.space();
  if (v && R.p != text.c_str() + text.size()) { // a zero byte, which JSON has not, ends the reading too
    v = R.bad(*R.p ? "text after the value" : "a zero byte in the text");
  }
  if (!v) {
    return ioFail("JSON, " + R.error);
  }
  return edoxa_unify(a[1], v);
}

// ---------------------------------------------------------------------------
// Values of any type as JSON (to_json, from_json), by the description of the type:
//   int, real, string       a number, a number, a string
//   list                    an array; a list of pr <string> <value>, an object
//   pr A B                  an array of two
//   json                    itself
//   c   (no arguments)      "c"
//   c A                     {"c": A}
//   c A B ...               {"c": [A, B, ...]}
namespace {
bool hasCtors(const TypeDesc &T, std::initializer_list<const char *> names) {
  return T.ctors.size() == names.size() &&
         std::equal(names.begin(), names.end(), T.ctors.begin(), [](const char *n, const CtorDesc &C) { return C.name == n; });
}
bool isListType(const TypeDesc &T) { return hasCtors(T, {"nil", "::"}); }
bool isPairType(const TypeDesc &T) { return hasCtors(T, {"pr"}) && T.ctors[0].args.size() == 2; }
bool isRowType(const TypeDesc &T) { return isPairType(T) || hasCtors(T, {"{}"}); }
bool isJsonType(const TypeDesc &T) {
  return hasCtors(T, {"jnull", "jtrue", "jfalse", "jint", "jreal", "jstr", "jarr", "jobj"});
}
// the elements of a list of that type are the members of an object
bool isMembers(const Schema &S, size_t elem) {
  return isPairType(S[elem]) && S[S[elem].ctors[0].args[0]].kind == 's';
}

edoxaTerm *json1(const char *name, int32_t tag, edoxaTerm *x) { return edoxa_struct(name, tag, 1, &x); }
edoxaTerm *jsonMember(edoxaTerm *key, edoxaTerm *value) {
  edoxaTerm *a[2] = {key, value};
  return structOf(EDOXA_CTOR("pr", 0), 2, a);
}

edoxaTerm *toJson(const Schema &S, size_t type, edoxaTerm *t, int depth) {
  const TypeDesc &T = S[type];
  t = deref(t);
  if (depth > MaxDepth) {
    edoxa_fatal("to_json: the value is nested too deeply");
  }
  if (t->tag != (T.kind == 'i' ? T_INT : T.kind == 'r' ? T_FLOAT : T.kind == 's' ? T_STR : T_STRUCT)) {
    edoxa_fatal("to_json: the value must be ground data, found " + showTerm(t));
  }
  switch (T.kind) {
  case 'i': return json1("jint", J_INT, t);
  case 'r': return json1("jreal", J_REAL, t);
  case 's': return json1("jstr", J_STR, t);
  }
  if (isJsonType(T)) {
    if (!isGround(t)) {
      edoxa_fatal("to_json: the value must be ground data, found " + showTerm(t));
    }
    return t;
  }
  edoxaVec xs;
  if (isListType(T)) {
    size_t elem = T.ctors[1].args[0];
    bool obj = isMembers(S, elem);
    if (!listToVector(t, xs)) {
      edoxa_fatal("to_json: the value must be ground data, found a list without an end");
    }
    for (auto &x : xs) {
      if (!obj) {
        x = toJson(S, elem, x, depth + 1);
        continue;
      }
      const std::vector<size_t> &A = S[elem].ctors[0].args;
      edoxaTerm *m = deref(x);
      if (m->tag != T_STRUCT || deref(m->args()[0])->tag != T_STR) {
        edoxa_fatal("to_json: the value must be ground data, found " + showTerm(m));
      }
      x = jsonMember(m->args()[0], toJson(S, A[1], m->args()[1], depth + 1));
    }
    return obj ? json1("jobj", J_OBJ, edoxa_list(xs)) : json1("jarr", J_ARR, edoxa_list(xs));
  }
  const CtorDesc *C = nullptr;
  for (auto &D : T.ctors) {
    if (D.id == t->cid && D.args.size() == (size_t)t->arity) {
      C = &D;
    }
  }
  if (!C) {
    edoxa_fatal("to_json: the value must be ground data, found " + showTerm(t));
  }
  for (size_t i = 0; i < C->args.size(); ++i) {
    xs.push_back(toJson(S, C->args[i], t->args()[i], depth + 1));
  }
  if (isRowType(T)) {
    return json1("jarr", J_ARR, edoxa_list(xs));
  }
  edoxaTerm *name = stringTerm(C->name);
  if (xs.empty()) {
    return json1("jstr", J_STR, name);
  }
  edoxaTerm *v = xs.size() == 1 ? xs[0] : json1("jarr", J_ARR, edoxa_list(xs));
  xs.assign(1, jsonMember(name, v));
  return json1("jobj", J_OBJ, edoxa_list(xs));
}

struct FromJson {
  const Schema &S;
  std::string error;             // what is wrong
  std::vector<std::string> path; // where, from the inside out

  edoxaTerm *bad(const std::string &what) {
    error = what;
    return nullptr;
  }
  static std::string found(edoxaTerm *j) {
    static const char *Names[] = {"null", "true", "false", "an integer", "a number", "a string", "an array", "an object"};
    if (j->ctor() == J_STR) {
      std::string s;
      std::string_view v = strView(jsonArg(j, 0, T_STR));
      jsonString(v.substr(0, 40), s);
      return v.size() > 40 ? "a long string" : "the string " + s;
    }
    return Names[j->ctor()];
  }
  edoxaTerm *at(const std::string &step, size_t type, edoxaTerm *j, int depth) {
    edoxaTerm *x = value(type, j, depth);
    if (!x) {
      path.push_back(step);
    }
    return x;
  }
  static std::string key(const std::string &k) {
    std::string s;
    jsonString(k, s);
    return "[" + s + "]";
  }
  static std::string index(size_t i) { return "[" + std::to_string(i) + "]"; }

  // The elements of j, an array or object
  static void items(edoxaTerm *j, edoxaVec &xs) {
    if (!listToVector(jsonArg(j, 0, -1), xs)) {
      edoxa_fatal("from_json: the JSON value is not ground");
    }
  }
  edoxaTerm *row(const CtorDesc &C, edoxaTerm *j, int depth) {
    size_t n = C.args.size();
    if (j->ctor() != J_ARR) {
      return bad("expected an array of " + std::to_string(n) + ", found " + found(j));
    }
    edoxaVec xs;
    items(j, xs);
    if (xs.size() != n) {
      return bad("expected an array of " + std::to_string(n) + ", found one of " + std::to_string(xs.size()));
    }
    for (size_t i = 0; i < n; ++i) {
      xs[i] = at(index(i), C.args[i], xs[i], depth + 1);
      if (!xs[i]) {
        return nullptr;
      }
    }
    return structOf(C.id, (int32_t)n, xs.data());
  }

  edoxaTerm *value(size_t type, edoxaTerm *j, int depth) {
    const TypeDesc &T = S[type];
    j = deref(j);
    if (j->tag != T_STRUCT) {
      edoxa_fatal("from_json: the JSON value is not ground");
    }
    if (depth > MaxDepth) {
      return bad("nested too deeply");
    }
    int32_t c = j->ctor();
    switch (T.kind) {
    case 'i': return c == J_INT ? jsonArg(j, 0, T_INT) : bad("expected an integer, found " + found(j));
    case 'r':
      return c == J_REAL ? jsonArg(j, 0, T_FLOAT) : c == J_INT ? edoxa_float((double)jsonArg(j, 0, T_INT)->i)
                                                            : bad("expected a number, found " + found(j));
    case 's': return c == J_STR ? jsonArg(j, 0, T_STR) : bad("expected a string, found " + found(j));
    }
    if (isJsonType(T)) {
      return j;
    }
    edoxaVec xs;
    if (isListType(T)) {
      size_t elem = T.ctors[1].args[0];
      bool obj = isMembers(S, elem);
      if (c != (obj ? J_OBJ : J_ARR)) {
        return bad(std::string("expected an ") + (obj ? "object" : "array") + ", found " + found(j));
      }
      items(j, xs);
      for (size_t i = 0; i < xs.size(); ++i) {
        if (!obj) {
          xs[i] = at(index(i), elem, xs[i], depth + 1);
        } else {
          edoxaTerm *k = jsonArg(xs[i], 0, T_STR);
          edoxaTerm *v = at(key(std::string(strView(k))), S[elem].ctors[0].args[1], jsonArg(xs[i], 1, -1), depth + 1);
          xs[i] = v ? jsonMember(k, v) : nullptr;
        }
        if (!xs[i]) {
          return nullptr;
        }
      }
      return edoxa_list(xs);
    }
    if (isRowType(T)) {
      return row(T.ctors[0], j, depth);
    }
    // the name of a constructor, or an object with it as the only member
    edoxaTerm *k = nullptr, *v = nullptr;
    if (c == J_STR) {
      k = jsonArg(j, 0, T_STR);
    } else if (c == J_OBJ) {
      items(j, xs);
      if (xs.size() == 1) {
        k = jsonArg(xs[0], 0, T_STR);
        v = jsonArg(xs[0], 1, -1);
      }
    }
    std::string names;
    for (size_t i = 0; i < T.ctors.size(); ++i) {
      const CtorDesc &C = T.ctors[i];
      if (k && strView(k) == C.name && C.args.empty() == !v) {
        if (!v) {
          return atomOf(C.id);
        }
        if (C.args.size() > 1) {
          edoxaTerm *x = row(C, v, depth + 1);
          if (!x) {
            path.push_back(key(C.name));
          }
          return x;
        }
        edoxaTerm *x = at(key(C.name), C.args[0], v, depth + 1);
        return x ? structOf(C.id, 1, &x) : nullptr;
      }
      if (i < 8) {
        std::string s;
        jsonString(C.name, s);
        names += (i ? ", " : "") + (C.args.empty() ? s : "{" + s + ": ...}");
      } else if (i == 8) {
        names += ", ...";
      }
    }
    std::string what = found(j);
    if (c == J_OBJ) {
      std::string s;
      if (k) {
        jsonString(strView(k).substr(0, 40), s);
      }
      what = k ? "{" + s + ": ...}" : "an object with " + std::to_string(xs.size()) + " members";
    }
    return bad((T.ctors.size() > 1 ? "expected one of " : "expected ") + names + ", found " + what);
  }
};

const Schema &schemaArg(edoxaTerm *t) { return schemaOf(std::string(strView(deref(t))).c_str()); }
} // namespace

extern "C" int32_t edoxa_to_json(edoxaTerm **a) {
  return edoxa_unify(a[1], toJson(schemaArg(a[2]), 0, a[0], 0));
}

extern "C" int32_t edoxa_from_json(edoxaTerm **a) {
  FromJson R{schemaArg(a[2]), "", {}};
  edoxaTerm *x = R.value(0, a[0], 0);
  if (!x) {
    std::string where;
    for (size_t i = R.path.size(); i--;) {
      if (R.path.size() > 20 && i == R.path.size() - 11) { // the first 10 steps and the last 10
        where += "...";
        i = 10;
        continue;
      }
      where += R.path[i];
    }
    return ioFail("JSON, " + (where.empty() ? "" : "at " + where + ": ") + R.error);
  }
  return edoxa_unify(a[1], x);
}

// ---------------------------------------------------------------------------
// Values of a type, for tests (lib/samples.edoxa)
namespace {
const size_t NoLimit = (size_t)1 << 40;

// The size of a value is the number of its constructors, plus that of its numbers and
// strings: 0 has size 1, 1 and -1 size 2, and so on. min and max are the sizes of the
// values of each type: min is NoLimit if it has none, max if there is no largest
struct Sizes {
  std::vector<size_t> min, max;
  static size_t add(size_t a, size_t b) { return std::min(a + b, NoLimit); }
  explicit Sizes(const Schema &S) : min(S.size(), NoLimit), max(S.size(), 0) {
    for (bool more = true; more;) {
      more = false;
      for (size_t t = 0; t < S.size(); ++t) {
        size_t m = S[t].kind == 'd' ? NoLimit : 1;
        for (auto &C : S[t].ctors) {
          m = std::min(m, smallest(C));
        }
        more |= m < min[t];
        min[t] = std::min(min[t], m);
      }
    }
    // a type without cycles below it has its max after as many rounds as there are types
    for (size_t round = 0; round <= S.size(); ++round) {
      for (size_t t = 0; t < S.size(); ++t) {
        size_t m = S[t].kind == 'd' ? 0 : NoLimit;
        for (auto &C : S[t].ctors) {
          if (smallest(C) < NoLimit) {
            size_t n = 1;
            for (size_t a : C.args) {
              n = add(n, max[a]);
            }
            m = std::max(m, n);
          }
        }
        if (m > max[t]) {
          max[t] = round == S.size() ? NoLimit : m; // it still grows: there is a cycle
        }
      }
    }
    for (size_t round = 0; round < S.size(); ++round) { // and what contains such a type
      for (size_t t = 0; t < S.size(); ++t) {
        for (auto &C : S[t].ctors) {
          for (size_t a : C.args) {
            if (smallest(C) < NoLimit && max[a] == NoLimit) {
              max[t] = NoLimit;
            }
          }
        }
      }
    }
  }
  size_t smallest(const CtorDesc &C) const {
    size_t n = 1;
    for (size_t a : C.args) {
      n = add(n, min[a]);
    }
    return n;
  }
};

struct Samples {
  const Schema &S;
  Sizes Z;
  size_t limit;    // values of one type and size are no more than this
  edoxaVec &terms; // all that were made, where the collector sees them
  std::map<std::pair<size_t, size_t>, std::vector<size_t>> known;

  void leaf(char kind, size_t size, std::vector<size_t> &out) {
    auto put = [&](edoxaTerm *t) {
      out.push_back(terms.size());
      terms.push_back(t);
    };
    int64_t n = (int64_t)size - 1;
    if (kind == 'i') {
      put(edoxa_int(n));
      if (n) {
        put(edoxa_int(-n));
      }
    } else if (kind == 'r') {
      put(edoxa_float((double)n / 2));
      if (n) {
        put(edoxa_float(-(double)n / 2));
      }
    } else {
      static const std::vector<std::vector<const char *>> Small = {{""}, {"a"}, {"b", " "}, {"ab", "\"", "\\", "\n", "\xc3\xa9"}};
      if (size <= Small.size()) {
        for (const char *t : Small[size - 1]) {
          put(stringTerm(t));
        }
      } else {
        std::string t;
        for (size_t i = 0; i + 2 < size; ++i) {
          t += (char)('a' + i % 26);
        }
        put(stringTerm(t));
      }
    }
  }

  // The values of a type of one size
  const std::vector<size_t> &of(size_t type, size_t size) {
    auto It = known.find({type, size});
    if (It != known.end()) {
      return It->second;
    }
    std::vector<size_t> out;
    if (size >= Z.min[type] && size <= Z.max[type]) {
      if (S[type].kind != 'd') {
        leaf(S[type].kind, size, out);
      }
      for (auto &C : S[type].ctors) {
        std::vector<size_t> args;
        fill(C, size - 1, args, out);
      }
    }
    return known[{type, size}] = out;
  }

  // The arguments of C from args.size() on, of this size together
  void fill(const CtorDesc &C, size_t size, std::vector<size_t> &args, std::vector<size_t> &out) {
    size_t k = args.size();
    if (out.size() >= limit) {
      return;
    }
    if (k == C.args.size()) {
      if (size == 0) {
        edoxaVec as;
        for (size_t a : args) {
          as.push_back(terms[a]);
        }
        out.push_back(terms.size());
        terms.push_back(as.empty() ? atomOf(C.id) : structOf(C.id, (int32_t)as.size(), as.data()));
      }
      return;
    }
    size_t least = 0, most = 0; // of the arguments after this one
    for (size_t i = k + 1; i < C.args.size(); ++i) {
      least = Sizes::add(least, Z.min[C.args[i]]);
      most = Sizes::add(most, Z.max[C.args[i]]);
    }
    if (least > size) {
      return;
    }
    size_t from = std::max(Z.min[C.args[k]], size > most ? size - most : 0);
    size_t to = std::min(Z.max[C.args[k]], size - least);
    for (size_t n = from; n <= to && out.size() < limit; ++n) {
      std::vector<size_t> xs = of(C.args[k], n); // a copy: the map may change
      for (size_t i = 0; i < xs.size() && out.size() < limit; ++i) {
        args.push_back(xs[i]);
        fill(C, size - n, args, out);
        args.pop_back();
      }
    }
  }
};

struct RandomValues {
  const Schema &S;
  Sizes Z;
  uint64_t state;

  uint64_t next() { // splitmix64
    uint64_t z = (state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
  }
  size_t below(size_t n) { return (size_t)(next() % n); }

  edoxaTerm *leaf(char kind, size_t size) {
    if (kind == 'i') {
      static const int64_t Odd[] = {INT64_MAX, INT64_MIN, INT64_MAX - 1, 1ll << 31, -(1ll << 31), 1ll << 53, 255, 256, -1, 0};
      switch (below(8)) {
      case 0: return edoxa_int(Odd[below(10)]);
      case 1: return edoxa_int((int64_t)next());
      default: return edoxa_int((int64_t)below(20 * size + 1) - (int64_t)(10 * size));
      }
    }
    if (kind == 'r') {
      static const double Odd[] = {0.1, -0.1, 1e300, -1e300, 5e-324, 1.0 / 3, 1e16, 0.0};
      return edoxa_float(below(5) ? (double)((int64_t)below(4000) - 2000) / 16 : Odd[below(8)]);
    }
    static const char *Pieces[] = {"\"", "\\", "\n", "\t", " ", "%s", "\xc3\xa9", "\xf0\x9f\x98\x80", "'", ",", "0", "-"};
    std::string s;
    for (size_t n = below(std::min(size, (size_t)40) + 1); n--;) {
      s += below(4) ? std::string(1, (char)('a' + below(26))) : std::string(Pieces[below(12)]);
    }
    return stringTerm(s);
  }

  // A value of this size or a little less; size >= Z.min[type]
  edoxaTerm *value(size_t type, size_t size) {
    const TypeDesc &T = S[type];
    if (T.kind != 'd') {
      return leaf(T.kind, size);
    }
    std::vector<const CtorDesc *> fit;
    for (auto &C : T.ctors) {
      if (Z.smallest(C) <= size) {
        fit.push_back(&C);
        if (size > 4 && !C.args.empty()) { // so that large values do not end at once
          fit.push_back(&C);
          fit.push_back(&C);
        }
      }
    }
    const CtorDesc &C = *fit[below(fit.size())];
    if (C.args.empty()) {
      return atomOf(C.id);
    }
    size_t spare = size - Z.smallest(C);
    edoxaVec args;
    for (size_t i = 0; i < C.args.size(); ++i) {
      size_t more = i + 1 < C.args.size() ? below(spare + 1) : spare;
      if (isListType(T) && i == 0) {
        more = below(std::min(spare, (size_t)8) + 1); // lists longer than one or two
      }
      spare -= more;
      args.push_back(value(C.args[i], Z.min[C.args[i]] + more));
    }
    return structOf(C.id, (int32_t)args.size(), args.data());
  }
};

size_t howMany(edoxaTerm *t, const char *name) {
  int64_t n = deref(t)->i;
  if (n < 0 || n > 10000000) {
    edoxa_fatal(std::string(name) + ": cannot make " + std::to_string(n) + " values");
  }
  return (size_t)n;
}
} // namespace

extern "C" int32_t edoxa_samples(edoxaTerm **a) {
  const Schema &S = schemaArg(a[2]);
  size_t n = howMany(a[0], "samples");
  edoxaVec terms, xs;
  Samples G{S, Sizes(S), n, terms, {}};
  for (size_t size = G.Z.min[0]; xs.size() < n && size <= G.Z.max[0]; ++size) {
    if (size == NoLimit) {
      break; // the type has no values
    }
    for (size_t x : G.of(0, size)) {
      if (xs.size() < n) {
        xs.push_back(terms[x]);
      }
    }
  }
  return edoxa_unify(a[1], edoxa_list(xs));
}

extern "C" int32_t edoxa_random_samples(edoxaTerm **a) {
  const Schema &S = schemaArg(a[3]);
  size_t n = howMany(a[1], "random_samples");
  RandomValues G{S, Sizes(S), (uint64_t)deref(a[0])->i};
  edoxaVec xs;
  for (size_t i = 0; i < n && G.Z.min[0] < NoLimit; ++i) {
    xs.push_back(G.value(0, G.Z.min[0] + G.below(1 + std::min(i, (size_t)60)))); // small ones first
  }
  return edoxa_unify(a[2], edoxa_list(xs));
}

// ---------------------------------------------------------------------------
// Terms as data (lib/meta.edoxa). The order of the constructors of kind tm:
enum { TM_NUM, TM_DEC, TM_TXT, TM_APP, TM_PRED, TM_OPAQUE, TM_VAR };

static edoxaTerm *tm(const char *name, int32_t tag, edoxaTerm *a, edoxaTerm *b = nullptr) {
  edoxaTerm *args[2] = {a, b};
  return edoxa_struct(name, tag, b ? 2 : 1, args);
}

using TmVars = VarMap;

static edoxaTerm *toTm(edoxaTerm *t, TmVars &vars) {
  edoxaVec spine; // t, its last argument, the last argument of that, ...
  edoxaTerm *r;
  for (;;) {
    t = deref(t);
    if (t->tag != T_STRUCT || t->arity == 0) {
      break;
    }
    spine.push_back(t);
    t = t->args()[t->arity - 1];
  }
  switch (t->tag) {
  case T_INT: r = tm("num", TM_NUM, t); break;
  case T_FLOAT: r = tm("dec", TM_DEC, t); break;
  case T_STR: r = tm("txt", TM_TXT, t); break;
  case T_REF: {
    r = nullptr;
    for (size_t i = 0; i < vars.size() && !r; i += 2) {
      r = vars[i] == t ? vars[i + 1] : nullptr;
    }
    if (!r) {
      r = edoxa_var();
      vars.push_back(t);
      vars.push_back(r);
    }
    break;
  }
  case T_STRUCT:
    r = isConst(t) ? tm("opaque", TM_OPAQUE, stringTerm(showTerm(t)))
                   : tm("app", TM_APP, edoxa_string(t->name()), edoxa_list({}));
    break;
  default: r = tm("opaque", TM_OPAQUE, stringTerm(showTerm(t))); break;
  }
  for (size_t i = spine.size(); i--;) {
    edoxaVec args;
    for (int32_t k = 0; k + 1 < spine[i]->arity; ++k) {
      args.push_back(toTm(spine[i]->args()[k], vars));
    }
    args.push_back(r);
    r = tm("app", TM_APP, edoxa_string(spine[i]->name()), edoxa_list(args));
  }
  return r;
}

// to_tm X T: T is X as data, with a new variable for each variable of X
extern "C" int32_t edoxa_to_tm(edoxaTerm **a) {
  TmVars vars;
  return edoxa_unify(a[1], toTm(a[0], vars));
}

// The encoding of the term that t stands for; false if it stands for none
static bool encodeTm(edoxaTerm *t, std::string &out, int depth) {
  for (;;) {
    t = deref(t);
    if (t->tag != T_STRUCT || depth > MaxDepth) {
      return false;
    }
    edoxaTerm *x = t->arity ? deref(t->args()[0]) : t;
    if (t->ctor() <= TM_TXT) {
      if (x->tag == T_REF) {
        return false;
      }
      encode(x, out, depth);
      return true;
    }
    edoxaVec args;
    if (t->ctor() != TM_APP || x->tag != T_STR || !listToVector(t->args()[1], args)) {
      return false;
    }
    std::string name(strView(x));
    out += "c" + std::to_string(name.size()) + ":" + name + std::to_string(args.size()) + ";";
    if (args.empty()) {
      return true;
    }
    for (size_t i = 0; i + 1 < args.size(); ++i) {
      if (!encodeTm(args[i], out, depth + 1)) {
        return false;
      }
    }
    t = args.back();
  }
}

// from_tm T X: X is the term of its type that T stands for
extern "C" int32_t edoxa_from_tm(edoxaTerm **a) {
  std::string text, error;
  if (!encodeTm(a[0], text, 0)) {
    return 0;
  }
  edoxaTerm *t = decodeTerm(text, std::string(strView(deref(a[2]))).c_str(), error);
  return t && edoxa_unify(a[1], t);
}

// with_names X Y: Y is X, whose unbound variables all have the kind tm, with
// var "A", var "B", ... for them, in the order in which they occur
extern "C" int32_t edoxa_tm_names(edoxaTerm **a) {
  VarMap vars;
  edoxaTerm *t = copyTermWith(a[0], vars);
  for (size_t i = 0; i < vars.size(); i += 2) {
    size_t n = i / 2;
    std::string name(1, (char)('A' + n % 26));
    if (n >= 26) {
      name += std::to_string(n / 26);
    }
    if (!edoxa_unify(vars[i + 1], tm("var", TM_VAR, stringTerm(name)))) {
      return 0;
    }
  }
  return edoxa_unify(a[1], t);
}
