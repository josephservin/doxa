#ifndef DOXA_LEXER_H
#define DOXA_LEXER_H

#include <string>
#include <vector>

#include "lexer/token.h"

// Like Kaleidoscope's gettok(), the lexer reads characters one at a time and
// groups them into tokens. Doxa reads whole source files and keeps the tokens
// in a vector, because the term reader needs to look ahead.
class Lexer {
public:
  Lexer(const std::string &Source, const std::string &FileName);

  // Return the next token
  Token gettok();

  // Tokenize the whole source
  std::vector<Token> tokenize();

  const std::string &fileName() const { return File; }

private:
  std::string Src;
  std::string File;
  size_t Pos = 0;
  int Line = 1;

  int peek(size_t Ahead = 0) const;
  int get();
  bool skipLayout(); // returns true if any layout was skipped
  bool lineCommentAt(int At); // does a line comment (--) start At characters ahead?
};

bool isSymbolChar(int C);

#endif
