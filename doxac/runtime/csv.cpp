// Comma-separated values (lib/csv.doxa), and text in other encodings
// (to_utf8 in lib/builtin.doxa).
//
// The fields of a record are separated by a delimiter of one byte (a comma, a
// semicolon, a tab, ...); the records by a line break (LF, CR LF or CR). A field
// in double quotes may contain the delimiter, line breaks and quotes, written
// twice (RFC 4180). A line with nothing on it is no record. Text in Latin-1 or
// Windows-1252, as many files of government portals are, is converted to UTF-8
// first; a UTF-8 byte order mark is dropped.
#include "rt.h"

#include <cstring>
#include <string>
#include <string_view>

static doxaTerm *strTerm(doxaTerm *t, const char *who) {
  t = deref(t);
  if (t->tag != T_STR) {
    doxa_fatal(std::string(who) + (t->tag == T_REF ? ": instantiation error: a string is needed"
                                                   : ": expected a string, found " + showTerm(t)));
  }
  return t;
}
static std::string_view view(doxaTerm *t, const char *who) {
  t = strTerm(t, who);
  return std::string_view(t->name, (size_t)t->i);
}

// ---------------------------------------------------------------------------
// Encodings

// Windows-1252 differs from Latin-1 in 0x80-0x9F; 0 where it has no character
static const uint16_t Cp1252[32] = {
    0x20AC, 0,      0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0,      0x017D, 0,      0,      0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0,      0x017E, 0x0178};

static void putUtf8(std::string &r, uint32_t c) {
  if (c < 0x80) {
    r += (char)c;
  } else if (c < 0x800) {
    r += (char)(0xC0 | (c >> 6));
    r += (char)(0x80 | (c & 0x3F));
  } else {
    r += (char)(0xE0 | (c >> 12));
    r += (char)(0x80 | ((c >> 6) & 0x3F));
    r += (char)(0x80 | (c & 0x3F));
  }
}

// The text s, in the encoding enc, as UTF-8
static std::string toUtf8(std::string_view s, const std::string &enc) {
  if (enc == "utf8" || enc == "utf-8" || enc == "") {
    if (s.substr(0, 3) == "\xEF\xBB\xBF") {
      s.remove_prefix(3);
    }
    return std::string(s);
  }
  bool latin1 = enc == "latin1" || enc == "iso-8859-1";
  if (!latin1 && enc != "cp1252" && enc != "windows-1252") {
    doxa_fatal("to_utf8: unknown encoding " + enc + " (utf8, latin1 or cp1252)");
  }
  std::string r;
  r.reserve(s.size() + s.size() / 8);
  for (unsigned char c : s) {
    if (c < 0x80) {
      r += (char)c;
    } else if (c < 0xA0 && !latin1) {
      putUtf8(r, Cp1252[c - 0x80] ? Cp1252[c - 0x80] : 0xFFFD);
    } else {
      putUtf8(r, c);
    }
  }
  return r;
}

// to_utf8 Encoding T U
extern "C" int32_t doxa_to_utf8(doxaTerm **a) {
  std::string enc(view(a[0], "to_utf8"));
  std::string u = toUtf8(view(a[1], "to_utf8"), enc);
  return doxa_unify(a[2], doxa_string_n(u.data(), u.size()));
}

// ---------------------------------------------------------------------------
// Reading

static char delimiter(doxaTerm *t, const char *who) {
  std::string_view d = view(t, who);
  if (d.size() != 1 || d[0] == '"' || d[0] == '\n' || d[0] == '\r') {
    doxa_fatal(std::string(who) + ": the delimiter must be one byte, not a quote or a line break: \"" +
               std::string(d) + "\"");
  }
  return d[0];
}

static bool isUtf8Name(const std::string &enc) { return enc == "utf8" || enc == "utf-8" || enc == ""; }

// A field: a piece of the text (off, len), or, when it had to be rebuilt (a
// doubled quote, text after the closing quote), a string of its own
struct Field {
  size_t off = 0, len = 0;
  int32_t own = -1; // index in Parsed::owned
};
struct Parsed {
  std::vector<std::vector<Field>> rows;
  std::vector<std::string> owned;
};

// The records of text; false (and io_error) if a quoted field is not closed
static bool parseCsv(char delim, std::string_view text, Parsed &P) {
  const char *s = text.data();
  size_t n = text.size(), i = 0;
  int64_t line = 1;
  // no term is made here: the vectors hold positions, which the collector
  // need not see
  std::vector<Field> row;
  std::string field;
  auto endLine = [&](size_t &k) { // at a line break: skip it
    if (s[k] == '\r' && k + 1 < n && s[k + 1] == '\n') {
      ++k;
    }
    ++k;
    ++line;
  };
  while (i < n) {
    // a field starts at i
    Field f;
    if (s[i] == '"') {
      int64_t from = line;
      ++i;
      f.off = i;
      bool rebuilt = false;
      field.clear();
      for (;;) {
        const char *q = (const char *)memchr(s + i, '"', n - i);
        if (!q) {
          ioFail("csv: line " + std::to_string(from) + ": a quoted field is not closed");
          return false;
        }
        size_t j = (size_t)(q - s);
        for (size_t k = i; k < j; ++k) { // line breaks inside the field
          line += s[k] == '\n' || (s[k] == '\r' && (k + 1 >= n || s[k + 1] != '\n'));
        }
        field.append(s + i, j - i);
        f.len = j - f.off;
        i = j + 1;
        if (i < n && s[i] == '"') { // "" is a quote
          field += '"';
          rebuilt = true;
          ++i;
          continue;
        }
        break;
      }
      // anything after the closing quote, up to the delimiter, belongs to it
      while (i < n && s[i] != delim && s[i] != '\n' && s[i] != '\r') {
        field += s[i++];
        rebuilt = true;
      }
      if (rebuilt) {
        f.own = (int32_t)P.owned.size();
        P.owned.push_back(field);
      }
    } else {
      size_t j = i;
      while (j < n && s[j] != delim && s[j] != '\n' && s[j] != '\r') {
        ++j;
      }
      f.off = i;
      f.len = j - i;
      i = j;
    }
    row.push_back(f);
    if (i < n && s[i] == delim) {
      ++i;
      if (i == n) { // a delimiter at the very end: one more empty field
        row.push_back(Field{i, 0, -1});
      }
      continue;
    }
    // the end of a record: a line with nothing on it is none
    if (!(row.size() == 1 && row[0].len == 0 && row[0].own < 0)) {
      P.rows.push_back(std::move(row));
    }
    row.clear();
    if (i < n) {
      endLine(i);
    }
  }
  if (!row.empty()) {
    P.rows.push_back(std::move(row));
  }
  return true;
}

// Read a[2] as CSV: base is the string whose bytes the fields share, from off on
// (the text itself if it is UTF-8, past a byte order mark; else its conversion)
static bool readCsv(doxaTerm **a, const char *who, Parsed &P, doxaTerm *&base, size_t &off) {
  char delim = delimiter(a[0], who);
  std::string enc(view(a[1], who));
  std::string_view text = view(a[2], who);
  off = 0;
  if (isUtf8Name(enc)) {
    base = strTerm(a[2], who);
    off = text.substr(0, 3) == "\xEF\xBB\xBF" ? 3 : 0;
  } else {
    std::string u = toUtf8(text, enc);
    base = doxa_string_n(u.data(), u.size());
  }
  std::string_view t(base->name + off, (size_t)base->i - off);
  return parseCsv(delim, t, P);
}

// A field as a string: a slice of base, or a string of its own
static doxaTerm *fieldTerm(const Parsed &P, const Field &f, doxaTerm *base, size_t off) {
  return f.own >= 0 ? stringTerm(P.owned[(size_t)f.own]) : stringSlice(base, off + f.off, f.len);
}

// csv_rows_with Delim Encoding Text Rows; fails if a quoted field is not
// closed, and io_error says where. The fields share the bytes of the text.
extern "C" int32_t doxa_csv_read(doxaTerm **a) {
  Parsed P;
  doxaTerm *base;
  size_t off;
  if (!readCsv(a, "csv_rows_with", P, base, off)) {
    return 0;
  }
  doxaVec rs;
  rs.reserve(P.rows.size());
  for (auto &r : P.rows) {
    doxaVec fs;
    fs.reserve(r.size());
    for (auto &f : r) {
      fs.push_back(fieldTerm(P, f, base, off));
    }
    rs.push_back(doxa_list(fs));
  }
  __asm__ volatile("" : : "r"(base) : "memory"); // base stays alive until here
  return doxa_unify(a[3], doxa_list(rs));
}

// csv_table_with Delim Encoding Text Table: the same as an array of arrays,
// which the collector follows node by node, not field by field
extern "C" int32_t doxa_csv_table(doxaTerm **a) {
  Parsed P;
  doxaTerm *base;
  size_t off;
  if (!readCsv(a, "csv_table_with", P, base, off)) {
    return 0;
  }
  doxaVec rs;
  rs.reserve(P.rows.size());
  for (auto &r : P.rows) {
    doxaVec fs;
    fs.reserve(r.size());
    for (auto &f : r) {
      fs.push_back(fieldTerm(P, f, base, off));
    }
    rs.push_back(arrayOfItems(std::move(fs)));
  }
  __asm__ volatile("" : : "r"(base) : "memory");
  return doxa_unify(a[3], arrayOfItems(std::move(rs)));
}

// ---------------------------------------------------------------------------
// Writing

// rows_to_csv_with Delim Rows: a field is quoted when it holds the delimiter,
// a quote or a line break; each record ends with a newline
extern "C" int32_t doxa_csv_write(doxaTerm **a) {
  char delim = delimiter(a[0], "rows_to_csv_with");
  doxaVec rows;
  if (!listToVector(a[1], rows)) {
    doxa_fatal("rows_to_csv_with: not a list of rows");
  }
  std::string out;
  for (doxaTerm *r : rows) {
    doxaVec fs;
    if (!listToVector(r, fs)) {
      doxa_fatal("rows_to_csv_with: a row is not a list");
    }
    for (size_t k = 0; k < fs.size(); ++k) {
      std::string_view f = view(fs[k], "rows_to_csv_with");
      if (k) {
        out += delim;
      }
      if (f.find_first_of(std::string{delim, '"', '\n', '\r'}) == std::string_view::npos) {
        out += f;
        continue;
      }
      out += '"';
      for (char c : f) {
        out += c;
        if (c == '"') {
          out += '"';
        }
      }
      out += '"';
    }
    out += '\n';
  }
  return doxa_unify(a[2], doxa_string_n(out.data(), out.size()));
}
