#include "source.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
struct Bad { std::string why; };
struct Text {
  const std::string& t; size_t p = 0; int line = 1, deep = 0;
  char c(size_t k = 0) const { return p + k < t.size() ? t[p + k] : 0; }
  void on() { if (c() == '\n') line++; p++; }
  static bool letter(char x) { return (x >= 'a' && x <= 'z') || (x >= 'A' && x <= 'Z') || x == '_' || x == '$'; }
  static bool digit(char x) { return x >= '0' && x <= '9'; }
  void gap() {
    for (;;) {
      while (p < t.size() && uint8_t(c()) <= 32) on();
      if (c() != '-' || c(1) != '-') return;
      if (c(2) == '[' && c(3) == '[') { const int from = line; while (p < t.size() && !(c() == ']' && c(1) == ']')) on(); if (p >= t.size()) { line = from; throw Bad{"this comment does not end"}; } p += 2; } else while (p < t.size() && c() != '\n') p++;
    }
  }
  std::string word() { const size_t a = p; while (letter(c()) || digit(c()) || c() == '.' || c() == '#') p++; return t.substr(a, p - a); }
  std::string string() {
    const char end = c(); const int from = line; p++; std::string r;
    while (c() != end) {
      if (p >= t.size() || c() == '\n') { line = from; throw Bad{"this text has no closing quotes"}; }
      if (c() != '\\') { r += c(); p++; continue; }
      p++; const char e = c(); if (e == 'n') r += '\n'; else if (e == 't') r += '\t'; else if (digit(e)) { int v = 0; for (int k = 0; k < 3 && digit(c()); k++, p++) v = v * 10 + c() - '0'; r += char(v); continue; } else if (e == '\\' || e == '"' || e == '\'' || e == '/') r += e; else throw Bad{"\\ stands for something special in a text. Write folders with /"}; p++;
    }
    p++; return r;
  }
  Value number() {
    const char* a = t.c_str() + p; char* e = nullptr; const bool minus = *a == '-'; if ((a[minus] == '0') && (a[minus + 1] == 'x' || a[minus + 1] == 'X')) { const double v = double(strtoull(a + minus, &e, 16)); p += size_t(e - a); return Value(minus ? -v : v); }
    const double v = strtod(a, &e); if (e == a || letter(*e)) throw Bad{"this is no number"}; p += size_t(e - a); if (c() == 'f') p++; return Value(v);
  }
  Value value() {
    gap(); const char x = c(); if (x == '{') return table(); if (x == '"' || x == '\'') return Value(string()); if (digit(x) || ((x == '-' || x == '.') && (digit(c(1)) || c(1) == '.'))) return number(); if (!letter(x)) throw Bad{x ? std::string("\"") + x + "\" cannot stand here" : "the file ends too early. Is a } missing?"};
    const std::string w = word(); if (w == "true") return Value(true); if (w == "false") return Value(false); if (w == "nil") return Value(); gap();
    if (c() == '(' && (w == "vector2dNew" || w == "vectorNew" || w == "vector3dNew")) { p++; std::vector<Value> a; for (gap(); c() != ')'; gap()) { a.push_back(number()); gap(); if (c() == ',') p++; else if (c() != ')') throw Bad{"a , or ) is missing"}; } p++; return Value::array(std::move(a)); }
    throw Bad{"\"" + w + "\" means nothing here. Text has to be in quotes"};
  }
  Value table() {
    const int from = line; if (++deep > 200) throw Bad{"there are too many tables inside each other"}; p++; std::vector<Value> plain; Value named = Value::object(); bool any = false;
    for (;;) {
      gap(); if (!c()) { line = from; throw Bad{"this table has no closing }"}; } if (c() == '}') break; std::string key; bool has = false; const size_t back = p;
      if (c() == '[' ) { p++; gap(); if (c() == '"' || c() == '\'') { key = string(); has = true; } else number(); gap(); if (c() != ']') throw Bad{"a ] is missing"}; p++; gap(); if (c() != '=') throw Bad{"a = is missing"}; p++; }
      else if (letter(c())) { key = word(); gap(); if (c() == '=' ) { p++; has = true; } else p = back; }
      if (has && named.find(key)) throw Bad{"\"" + key + "\" is there twice"}; Value v = value(); if (has) { any = true; named.at(key) = std::move(v); } else plain.push_back(std::move(v));
      gap(); if (c() == ',' || c() == ';') p++; else if (c() != '}') throw Bad{"a , is missing before this"};
    }
    p++; deep--; if (any && !plain.empty()) { line = from; throw Bad{"this table has values with and without a name"}; } return any || plain.empty() ? named : Value::array(std::move(plain));
  }
};
}

std::string source::parse(const std::string& text, Value& out) {
  Text t{text}; if (text.compare(0, 3, "\xef\xbb\xbf") == 0) t.p = 3;
  try {
    t.gap(); if (t.c() == '<') return "this is an XML file, which the mod cannot read"; if (!t.c()) return "the file is empty";
    if (Text::letter(t.c())) { const std::string w = t.word(); t.gap(); if (t.c() != '=') throw Bad{w.rfind("include", 0) == 0 ? "the mod cannot put other files into this one. Write what is in them here" : "the file has to begin with params ="}; t.p++; t.gap(); }
    if (t.c() != '{') throw Bad{"a { is missing"}; out = t.table(); t.gap(); if (t.c()) throw Bad{"there is something behind the last }"}; return "";
  } catch (const Bad& b) { return "line " + std::to_string(t.line) + ": " + b.why; }
}
std::string source::quoted(const std::string& s) { std::string r = "\""; char b[8]; for (char c : s) if (c == '"' || c == '\\') { r += '\\'; r += c; } else if (uint8_t(c) < 32) { snprintf(b, sizeof b, "\\%03d", uint8_t(c)); r += b; } else r += c; return r + '"'; }
std::string source::number(double n, bool real) {
  char b[40]; if (n == std::floor(n) && std::fabs(n) < 1e15 && !(n == 0 && std::signbit(n))) { snprintf(b, sizeof b, real ? "%.0f.0" : "%.0f", n); return b; }
  for (int k = 1; k <= 9; k++) { snprintf(b, sizeof b, "%.*g", k, n); if (float(strtod(b, nullptr)) == float(n)) break; } if (!strpbrk(b, ".e")) strcat(b, ".0"); return b;
}
