// C++ code for tests/extern/cpp.edoxa
#pragma once
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>
namespace demo {
class Counter {
  std::string name_;
  int n_ = 0;
public:
  explicit Counter(const std::string &name) : name_(name) {}
  void add(int by) { if (by < 0) throw std::invalid_argument("by is negative"); n_ += by; }
  int value() const { return n_; }
  std::string label() const { return name_ + "=" + std::to_string(n_); }
  bool over(int limit) const { return n_ > limit; }
};
inline std::string twice(std::string s) { return s + s; }
inline int width(const char *) { return 1; }
inline int width(double) { return 8; }
}
