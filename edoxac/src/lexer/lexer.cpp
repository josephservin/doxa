#include "lexer/lexer.h"
#include "logger/logger.h"

#include <cctype>
#include <cstdlib>

bool isSymbolChar(int C) {
  switch (C) {
  case '+': case '-': case '*': case '/': case '\\': case '^': case '<': case '>':
  case '=': case '~': case ':': case '.': case '?': case '@': case '#': case '&':
  case '$':
    return true;
  default:
    return false;
  }
}

static bool isAlnum(int C) { return isalnum(C) || C == '_'; }

Lexer::Lexer(const std::string &Source, const std::string &FileName)
    : Src(Source), File(FileName) {}

int Lexer::peek(size_t Ahead) const {
  return Pos + Ahead < Src.size() ? (unsigned char)Src[Pos + Ahead] : EOF;
}

int Lexer::get() {
  if (Pos >= Src.size()) {
    return EOF;
  }
  int C = (unsigned char)Src[Pos++];
  if (C == '\n') {
    ++Line;
  }
  return C;
}

// A line comment starts at two or more dashes not followed by another
// symbol character (as in Haskell): '-- text' and '-----' are comments,
// '-->' (a DCG rule) is not
bool Lexer::lineCommentAt(int At) {
  if (peek(At) != '-' || peek(At + 1) != '-') {
    return false;
  }
  int I = At + 2;
  while (peek(I) == '-') {
    ++I;
  }
  return !isSymbolChar(peek(I));
}

// Skip whitespace and comments: '--' to end of line, '/* ... */'
bool Lexer::skipLayout() {
  bool Skipped = false;
  for (;;) {
    int C = peek();
    if (C != EOF && isspace(C)) {
      get();
      Skipped = true;
    } else if (lineCommentAt(0)) {
      while (peek() != EOF && peek() != '\n') {
        get();
      }
      Skipped = true;
    } else if (C == '/' && peek(1) == '*') {
      get();
      get();
      while (peek() != EOF && !(peek() == '*' && peek(1) == '/')) {
        get();
      }
      get();
      get();
      Skipped = true;
    } else {
      return Skipped;
    }
  }
}

static int escape(int C) {
  switch (C) {
  case 'n': return '\n';
  case 't': return '\t';
  case 'r': return '\r';
  case '0': return '\0';
  default: return C;
  }
}

Token Lexer::gettok() {
  Token T;
  T.LayoutBefore = skipLayout() || Pos == 0;
  T.Line = Line;
  int C = peek();

  if (C == EOF) {
    T.Kind = tok_eof;
    return T;
  }

  // Variables: [A-Z_][A-Za-z0-9_]*
  if (isupper(C) || C == '_') {
    T.Kind = tok_var;
    while (isAlnum(peek())) {
      T.Text += (char)get();
    }
    return T;
  }

  // Names (constants): [a-z][A-Za-z0-9_']*
  if (islower(C)) {
    T.Kind = tok_name;
    while (isAlnum(peek()) || peek() == '\'') {
      T.Text += (char)get();
    }
    return T;
  }

  // Numbers: integers and floats (digits '.' digits [e[+-]digits])
  if (isdigit(C)) {
    std::string Num;
    while (isdigit(peek()) || peek() == '_') {
      int D = get();
      if (D != '_') {
        Num += (char)D;
      }
    }
    bool IsFloat = false;
    if (peek() == '.' && isdigit(peek(1))) {
      IsFloat = true;
      Num += (char)get();
      while (isdigit(peek())) {
        Num += (char)get();
      }
    }
    if ((peek() == 'e' || peek() == 'E') &&
        (isdigit(peek(1)) || ((peek(1) == '-' || peek(1) == '+') && isdigit(peek(2))))) {
      IsFloat = true;
      Num += (char)get();
      if (peek() == '-' || peek() == '+') {
        Num += (char)get();
      }
      while (isdigit(peek())) {
        Num += (char)get();
      }
    }
    T.Kind = IsFloat ? tok_float : tok_int;
    T.Text = Num;
    if (IsFloat) {
      T.Float = strtod(Num.c_str(), nullptr);
    } else {
      T.Int = strtoll(Num.c_str(), nullptr, 10);
    }
    return T;
  }

  // Strings: "..." with escapes; "" inside a string is a quote
  if (C == '"') {
    get();
    T.Kind = tok_string;
    for (;;) {
      int D = get();
      if (D == EOF) {
        LogErrorAt(File, T.Line, "unterminated string");
        break;
      }
      if (D == '"') {
        if (peek() == '"') {
          get();
          T.Text += '"';
          continue;
        }
        break;
      }
      if (D == '\\') {
        if (peek() == 'x' && isxdigit(peek(1)) && isxdigit(peek(2))) { // \xHH: any byte
          get();
          char H[3] = {(char)get(), (char)get(), 0};
          D = (int)strtol(H, nullptr, 16);
        } else {
          D = escape(get());
        }
      }
      T.Text += (char)D;
    }
    return T;
  }

  // Quoted names: 'any text'
  if (C == '\'') {
    get();
    T.Kind = tok_name;
    for (;;) {
      int D = get();
      if (D == EOF) {
        LogErrorAt(File, T.Line, "unterminated quoted name");
        break;
      }
      if (D == '\'') {
        if (peek() == '\'') {
          get();
          T.Text += '\'';
          continue;
        }
        break;
      }
      if (D == '\\') {
        D = escape(get());
      }
      T.Text += (char)D;
    }
    return T;
  }

  // The end token: '.' followed by layout or end of file
  if (C == '.' && (peek(1) == EOF || isspace(peek(1)) || lineCommentAt(1))) {
    get();
    T.Kind = tok_end;
    T.Text = ".";
    return T;
  }

  // Punctuation
  if (C == '(' || C == ')' || C == '[' || C == ']' || C == '{' || C == '}' || C == ',' ||
      C == '|') {
    get();
    T.Kind = tok_punct;
    T.Text = (char)C;
    // "||" is a name (used by nothing yet, but keep Prolog's reading)
    return T;
  }

  // Solo characters that are names: ! ;
  if (C == ';') {
    get();
    T.Kind = tok_name;
    T.Text = ";";
    return T;
  }
  // '!' (send) and '\' (abstraction) are tokens on their own; "\=" is a name
  if (C == '!') {
    get();
    T.Kind = tok_name;
    T.Text = "!";
    return T;
  }
  if (C == '\\' && peek(1) != '=') {
    get();
    T.Kind = tok_name;
    T.Text = "\\";
    return T;
  }

  // Symbol-character names: + - * / \ ^ < > = ~ : . ? @ # & $
  if (isSymbolChar(C)) {
    T.Kind = tok_name;
    while (isSymbolChar(peek())) {
      T.Text += (char)get();
    }
    return T;
  }

  if (C == '%') {
    // the comment character of Prolog and lambdaProlog: report it once and
    // skip the line
    LogErrorAt(File, T.Line, "comments start with -- in Edoxa, not %");
    while (peek() != EOF && peek() != '\n') {
      get();
    }
    return gettok();
  }
  LogErrorAt(File, T.Line, std::string("unexpected character '") + (char)C + "'");
  get();
  return gettok();
}

std::vector<Token> Lexer::tokenize() {
  std::vector<Token> Toks;
  for (;;) {
    Token T = gettok();
    Toks.push_back(T);
    if (T.Kind == tok_eof) {
      return Toks;
    }
  }
}
