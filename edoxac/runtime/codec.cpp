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
