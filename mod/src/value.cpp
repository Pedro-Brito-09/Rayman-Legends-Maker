#include "value.h"
#include <charconv>
#include <cmath>

namespace {
struct Parser {
  const char *p, *e;
  void space() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  bool word(const char* w) { const char* q = p; for (; *w; w++, q++) if (q == e || *q != *w) return false; p = q; return true; }
  bool string(std::string& s) {
    if (p == e || *p != '"') return false;
    for (p++; p < e && *p != '"'; p++) {
      if (*p != '\\') { s += *p; continue; }
      if (++p == e) return false;
      switch (*p) {
        case 'n': s += '\n'; break; case 't': s += '\t'; break; case 'r': s += '\r'; break; case 'b': s += '\b'; break; case 'f': s += '\f'; break;
        case 'u': { unsigned c = 0; if (e - p < 5 || std::from_chars(p + 1, p + 5, c, 16).ptr != p + 5) return false; p += 4;
          if (c < 0x80) s += char(c); else if (c < 0x800) { s += char(0xc0 | c >> 6); s += char(0x80 | (c & 63)); } else { s += char(0xe0 | c >> 12); s += char(0x80 | (c >> 6 & 63)); s += char(0x80 | (c & 63)); } break; }
        default: s += *p;
      }
    }
    if (p == e) return false;
    p++; return true;
  }
  bool value(Value& v, int depth) {
    space();
    if (p == e || depth > 200) return false;
    if (*p == '{') {
      std::vector<Value::Member> m; p++; space();
      if (p < e && *p == '}') p++;
      else for (;;) { std::string k; Value x; space(); if (!string(k)) return false; space(); if (p == e || *p++ != ':' || !value(x, depth + 1)) return false; m.emplace_back(std::move(k), std::move(x)); space(); if (p == e) return false; char c = *p++; if (c == '}') break; if (c != ',') return false; }
      v = Value::object(std::move(m)); return true;
    }
    if (*p == '[') {
      std::vector<Value> a; p++; space();
      if (p < e && *p == ']') p++;
      else for (;;) { Value x; if (!value(x, depth + 1)) return false; a.push_back(std::move(x)); space(); if (p == e) return false; char c = *p++; if (c == ']') break; if (c != ',') return false; }
      v = Value::array(std::move(a)); return true;
    }
    if (*p == '"') { std::string s; if (!string(s)) return false; v = Value(std::move(s)); return true; }
    if (word("true")) { v = Value(true); return true; }
    if (word("false")) { v = Value(false); return true; }
    if (word("null")) { v = Value(); return true; }
    double d; auto r = std::from_chars(p, e, d);
    if (r.ec != std::errc() || !std::isfinite(d)) return false;
    p = r.ptr; v = Value(d); return true;
  }
};
void quote(std::string& s, const std::string& t) {
  s += '"';
  for (unsigned char c : t) { if (c == '"' || c == '\\') { s += '\\'; s += char(c); } else if (c == '\n') s += "\\n"; else if (c < 32) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); s += b; } else s += char(c); }
  s += '"';
}
}

bool Value::parse(const std::string& t, Value& out) { Parser p{t.data(), t.data() + t.size()}; if (!p.value(out, 0)) return false; p.space(); return p.p == p.e; }

void Value::write(std::string& s, bool pretty, int depth) const {
  auto line = [&](int d) { if (pretty) { s += '\n'; s.append(size_t(d), ' '); } };
  switch (type_) {
    case Null: s += "null"; break;
    case Bool: s += num_ ? "true" : "false"; break;
    case Number: { char b[40]; auto r = std::isfinite(num_) ? (num_ == double(float(num_)) && std::fabs(num_) < 1e7 ? std::to_chars(b, b + 40, float(num_)) : std::to_chars(b, b + 40, num_)) : std::to_chars(b, b + 40, 0); s.append(b, r.ptr); break; }
    case String: quote(s, str_); break;
    case Array: { bool flat = !pretty || arr_.empty() || (!arr_[0].isObject() && !arr_[0].isArray()); s += '['; for (size_t i = 0; i < arr_.size(); i++) { if (i) s += ','; if (!flat) line(depth + 1); arr_[i].write(s, pretty, depth + 1); } if (!flat) line(depth); s += ']'; break; }
    case Object: s += '{'; for (size_t i = 0; i < obj_.size(); i++) { if (i) s += ','; line(depth + 1); quote(s, obj_[i].first); s += pretty ? ": " : ":"; obj_[i].second.write(s, pretty, depth + 1); } if (!obj_.empty()) line(depth); s += '}';
  }
}
