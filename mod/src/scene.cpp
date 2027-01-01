#include "scene.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include "source.h"

extern "C" const char wordsText[], wordsTextEnd[];
__asm__(".section .rdata\n.globl _wordsText\n_wordsText:\n.incbin \"" WORDS_FILE "\"\n.byte 0\n.globl _wordsTextEnd\n_wordsTextEnd:\n.text\n");

uint32_t stringId(const std::string& text) {
  std::string s = text; for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
  uint32_t a = 0x9e3779b9, b = a, c = 0; size_t p = 0;
  auto at = [&](size_t i) { return p + i < s.size() ? uint32_t(uint8_t(s[p + i])) : 0u; };
  auto w = [&](size_t i) { return at(i) | at(i + 1) << 8 | at(i + 2) << 16 | at(i + 3) << 24; };
  auto mix = [&] {
    a = (a - b - c) ^ (c >> 13); b = (b - c - a) ^ (a << 8); c = (c - a - b) ^ (b >> 13);
    a = (a - b - c) ^ (c >> 12); b = (b - c - a) ^ (a << 16); c = (c - a - b) ^ (b >> 5);
    a = (a - b - c) ^ (c >> 3); b = (b - c - a) ^ (a << 10); c = (c - a - b) ^ (b >> 15);
  };
  for (; p + 12 <= s.size(); p += 12) { a += w(0); b += w(4); c += w(8); mix(); }
  a += w(0); b += w(4); c += uint32_t(s.size()) + (at(8) << 8 | at(9) << 16 | at(10) << 24); mix();
  return c;
}

namespace {
enum class Prim : uint8_t { None, U8, U32, I32, U16, B8, String, Path, F32, Vec2, Vec3, Color, Mat44, Bool8, Object, Nullable, List, Generic };
struct Failure { std::string why; };
struct Test { enum Kind : uint8_t { Not, And, Or, Compare } kind; std::vector<Test> of; int off = 0; bool masked = false; int mask = 0; double v = 0; std::string cmp; };
struct Layout;
struct Kind { Prim p = Prim::None; bool id = false, choice = false; const Layout* fn = nullptr; std::unique_ptr<Kind> of; };
struct Op { enum Type : uint8_t { Field, Base, If, Return, Bad } type; std::string name; int off = -1; Kind kind; const Layout* fn = nullptr; Test test; std::vector<Op> a, b; };
struct Layout { bool known = false; std::string name; std::vector<Op> ops; };

struct Stream {
  bool reading; const uint8_t* in = nullptr; size_t n = 0, p = 0; Bytes out{}; std::vector<std::string> trail{}; bool sized = false, loose = false; std::map<std::string, SceneCodec::Mark>* marks = nullptr;
  void mark(SceneCodec::Mark::As as, size_t at, const std::string& more = "") { if (!marks) return; std::string t; for (auto& k : trail) t += (t.empty() ? "" : "/") + k; marks->insert_or_assign(t + more, SceneCodec::Mark{as, at}); }
  void need(size_t k) { if (k > n - p) throw Failure{"file ends too early"}; }
  uint8_t u8() { need(1); return in[p++]; }
  uint32_t u32() { need(4); p += 4; return uint32_t(in[p - 4]) << 24 | in[p - 3] << 16 | in[p - 2] << 8 | in[p - 1]; }
  std::string str() { uint32_t k = u32(); if (k > 4096) throw Failure{"text too long"}; need(k); p += k; return std::string(reinterpret_cast<const char*>(in + p - k), k); }
  void u8(uint32_t v) { out.push_back(uint8_t(v)); }
  void u32(uint32_t v) { for (int s = 24; s >= 0; s -= 8) out.push_back(uint8_t(v >> s)); }
  void str(const std::string& s) { u32(uint32_t(s.size())); out.insert(out.end(), s.begin(), s.end()); }
};
uint32_t toU32(const Value& v) { double d = v.num(); return d < 0 ? uint32_t(int32_t(d)) : uint32_t(d); }
Value f32(Stream& s) { uint32_t u = s.u32(); float f; memcpy(&f, &u, 4); return std::isfinite(f) ? Value(f) : Value::object({{"bits", Value(u)}}); }
void f32(Stream& s, const Value& v) { uint32_t u; if (v.isObject()) u = toU32(v["bits"]); else { float f = v.f(); memcpy(&u, &f, 4); } s.u32(u); }
}

struct SceneCodec::Impl {
  std::map<std::string, std::unique_ptr<Layout>> layouts;
  std::map<uint32_t, const Layout*> classes;

  Layout* layout(const std::string& name) { auto& l = layouts[name]; if (!l) { l = std::make_unique<Layout>(); l->name = name; } return l.get(); }
  Kind kind(const Value& t) {
    static const std::map<std::string, Prim> P = {{"u8", Prim::U8}, {"u32", Prim::U32}, {"i32", Prim::I32}, {"u16", Prim::U16}, {"b8", Prim::B8}, {"id", Prim::U32}, {"enum", Prim::U32}, {"string", Prim::String},
      {"path", Prim::Path}, {"f32", Prim::F32}, {"vec2", Prim::Vec2}, {"vec3", Prim::Vec3}, {"color", Prim::Color}, {"mat44", Prim::Mat44}, {"bool8", Prim::Bool8}, {"object", Prim::Object}, {"nullable", Prim::Nullable}, {"list", Prim::List}, {"generic", Prim::Generic}};
    Kind k; auto i = P.find(t["type"].str()); if (i != P.end()) k.p = i->second;
    k.id = t["type"].str() == "id"; k.choice = t["type"].str() == "enum"; if (k.p == Prim::Object) k.fn = layout(t["fn"].str());
    if (k.p == Prim::Nullable || k.p == Prim::List) k.of = std::make_unique<Kind>(kind(t["of"]));
    return k;
  }
  Test test(const Value& c) {
    Test t{};
    if (c.find("not")) { t.kind = Test::Not; t.of.push_back(test(c["not"])); }
    else if (c.find("and")) { t.kind = Test::And; for (auto& x : c["and"].items()) t.of.push_back(test(x)); }
    else if (c.find("or")) { t.kind = Test::Or; for (auto& x : c["or"].items()) t.of.push_back(test(x)); }
    else { t.kind = Test::Compare; t.off = c["off"].i(-1); t.masked = c.find("mask") != nullptr; t.mask = c["mask"].i(); t.v = c["v"].num(); t.cmp = c["cmp"].str(); }
    return t;
  }
  std::vector<Op> ops(const Value& list) {
    std::vector<Op> r;
    for (auto& o : list.items()) {
      Op x{}; const std::string& t = o["op"].str();
      if (t == "field") { x.type = Op::Field; x.name = o["name"].str(); x.off = o.find("off") ? o["off"].i() : -1; x.kind = kind(o); }
      else if (t == "base") { x.type = Op::Base; x.fn = layout(o["fn"].str()); }
      else if (t == "if") { x.type = Op::If; x.test = test(o["c"]); x.a = ops(o["a"]); x.b = ops(o["b"]); }
      else if (t == "return") x.type = Op::Return;
      else x.type = Op::Bad;
      r.push_back(std::move(x));
    }
    return r;
  }

  struct Frame { std::map<int, double> seen; std::map<std::string, int> used; };
  static double plain(const Value& v) { return v.isNull() ? 0 : v.type() == Value::Bool || v.isNumber() ? v.num() : 1; }
  static bool check(const Test& t, const Frame& f) {
    switch (t.kind) {
      case Test::Not: return !check(t.of[0], f);
      case Test::And: for (auto& x : t.of) if (!check(x, f)) return false; return true;
      case Test::Or: for (auto& x : t.of) if (check(x, f)) return true; return false;
      default: break;
    }
    auto i = f.seen.find(t.off); if (i == f.seen.end()) throw Failure{"condition on a field that was not read"};
    double v = i->second; if (v == std::floor(v) && v >= 0 && v <= 4294967295.0) v = int32_t(uint32_t(v));
    if (t.masked) v = int32_t(v) & t.mask;
    if (t.cmp == "==") return v == t.v;
    if (t.cmp == "!=") return v != t.v;
    if (t.cmp == "<") return v < t.v;
    if (t.cmp == ">") return v > t.v;
    if (t.cmp == "<=") return v <= t.v;
    return v >= t.v;
  }
  /** What stands for nothing. */
  static Value blank(const Kind& k) {
    switch (k.p) {
      case Prim::B8: return Value(std::string(16, '0'));
      case Prim::String: return Value(std::string());
      case Prim::Path: case Prim::Object: return Value::object();
      case Prim::Vec2: case Prim::Vec3: case Prim::Color: case Prim::Mat44: return Value::array(std::vector<Value>(k.p == Prim::Vec2 ? 2 : k.p == Prim::Vec3 ? 3 : k.p == Prim::Color ? 4 : 16, Value(0)));
      case Prim::Bool8: return Value(false);
      case Prim::Nullable: case Prim::Generic: return Value();
      case Prim::List: return Value::array();
      default: return k.id ? Value(0xffffffffu) : Value(0);
    }
  }
  bool made_up = false; // inside something that stands for nothing
  /** `maybe`: these fields are only there because of what another one says. That one may have been changed, so they can be missing. */
  bool run(Stream& s, const std::vector<Op>& list, Value* made, const Value* given, Frame& f, bool maybe = false) {
    for (auto& o : list) switch (o.type) {
      case Op::Field: {
        int n = f.used[o.name]++; std::string key = n ? o.name + "#" + std::to_string(n + 1) : o.name;
        s.trail.push_back(key);
        if (made) { Value v = read(s, o.kind); if (o.off >= 0) f.seen[o.off] = plain(v); made->at(key) = std::move(v); }
        else { const Value* v = given->find(key); Value none; const bool was = made_up; if (!v) { if (!maybe && !made_up) throw Failure{"missing field"}; none = blank(o.kind); v = &none; made_up = true; } write(s, o.kind, *v); made_up = was; if (o.off >= 0) f.seen[o.off] = plain(*v); }
        s.trail.pop_back(); break;
      }
      case Op::Base: if (!o.fn->known) throw Failure{"no layout " + o.fn->name}; run(s, o.fn->ops, made, given, f, maybe); break;
      case Op::If: if (run(s, check(o.test, f) ? o.a : o.b, made, given, f, true)) return true; break;
      case Op::Return: return true;
      case Op::Bad: throw Failure{"unsupported layout"};
    }
    return false;
  }
  Value readObject(Stream& s, const Layout* l, Value start = Value::object()) { if (!l->known) throw Failure{"no layout " + l->name}; if (s.sized) start.at("$size") = s.u32(); Frame f; run(s, l->ops, &start, nullptr, f); return start; }
  void writeObject(Stream& s, const Layout* l, const Value& v) { if (!l->known) throw Failure{"no layout " + l->name}; if (s.sized) s.u32(toU32(v["$size"])); Frame f; run(s, l->ops, nullptr, &v, f); }

  Value read(Stream& s, const Kind& k) {
    using M = SceneCodec::Mark; auto floats = [&](int n) { std::vector<Value> a; for (int i = 0; i < n; i++) { if (s.marks) s.mark(M::Float, s.p, "/" + std::to_string(k.p == Prim::Color && i < 3 ? 2 - i : i)); a.push_back(f32(s)); } return Value::array(std::move(a)); }; if (s.marks && !k.id && !k.choice) if (k.p == Prim::U8 || k.p == Prim::Bool8 || k.p == Prim::U16 || k.p == Prim::U32 || k.p == Prim::I32 || k.p == Prim::F32) s.mark(k.p == Prim::U16 ? M::Short : k.p == Prim::U32 ? M::Whole : k.p == Prim::I32 ? M::Signed : k.p == Prim::F32 ? M::Float : M::Byte, s.p);
    switch (k.p) {
      case Prim::U8: return Value(uint32_t(s.u8()));
      case Prim::U32: return Value(s.u32());
      case Prim::I32: return Value(int32_t(s.u32()));
      case Prim::U16: { uint32_t h = s.u8(); return Value(h << 8 | s.u8()); }
      case Prim::B8: { std::string t; char b[3]; for (int i = 0; i < 8; i++) { snprintf(b, 3, "%02x", s.u8()); t += b; } return Value(t); }
      case Prim::String: return Value(s.str());
      case Prim::Path: {
        std::string d = s.str(), f = s.str(); uint32_t hash = s.u32(), flags = s.u32();
        Value v = Value::object({{"dir", Value(d)}, {"file", Value(f)}});
        uint32_t want = (d + f).empty() ? 0xffffffff : stringId(d + f);
        if (hash != want) { if (hash != 0xffffffff) throw Failure{"path hash does not match"}; v.at("hash") = Value(hash); }
        if (flags) v.at("flags") = Value(flags);
        return v;
      }
      case Prim::F32: return f32(s);
      case Prim::Vec2: return floats(2);
      case Prim::Vec3: return floats(3);
      case Prim::Color: { Value v = floats(4); std::swap(v.items()[0], v.items()[2]); return v; }
      case Prim::Mat44: return floats(16);
      case Prim::Bool8: { uint8_t b = s.u8(); if (b > 1) throw Failure{"not a yes/no value"}; return Value(b == 1); }
      case Prim::Object: return readObject(s, k.fn);
      case Prim::Nullable: { uint32_t b = s.u32(); if (b > 1) throw Failure{"not a yes/no value"}; return b ? read(s, *k.of) : Value(); }
      case Prim::List: { uint32_t n = s.u32(); if (n > s.n - s.p) throw Failure{"list too long"}; if (s.loose && s.trail.size() == 1 && s.trail[0] == "COMPONENTS") return components(s, n); std::vector<Value> a; for (uint32_t i = 0; i < n; i++) { if (s.marks) s.trail.push_back(std::to_string(i)); a.push_back(read(s, *k.of)); if (s.marks) s.trail.pop_back(); } return Value::array(std::move(a)); }
      case Prim::Generic: {
        uint32_t id = s.u32(); if (id == 0xffffffff) return Value();
        auto c = classes.find(id); char b[12]; snprintf(b, sizeof b, "%x", id);
        if (c == classes.end()) throw Failure{std::string("unknown class ") + b};
        return readObject(s, c->second, Value::object({{"$class", Value(b)}}));
      }
      default: throw Failure{"unsupported type"};
    }
  }
  void write(Stream& s, const Kind& k, const Value& v) {
    auto floats = [&](int n) { if (v.items().size() < size_t(n)) throw Failure{"too few numbers"}; for (int i = 0; i < n; i++) f32(s, v[i]); };
    switch (k.p) {
      case Prim::U8: s.u8(toU32(v)); break;
      case Prim::U32: case Prim::I32: s.u32(toU32(v)); break;
      case Prim::U16: s.u8(toU32(v) >> 8); s.u8(toU32(v)); break;
      case Prim::B8: { const std::string& t = v.str(); if (t.size() != 16) throw Failure{"bad id"}; for (int i = 0; i < 16; i += 2) s.u8(uint32_t(strtoul(t.substr(size_t(i), 2).c_str(), nullptr, 16))); break; }
      case Prim::String: s.str(v.str()); break;
      case Prim::Path: { const std::string d = v["dir"].str(), f = v["file"].str(); s.str(d); s.str(f); s.u32(v.find("hash") ? toU32(v["hash"]) : (d + f).empty() ? 0xffffffff : stringId(d + f)); s.u32(toU32(v["flags"])); break; }
      case Prim::F32: f32(s, v); break;
      case Prim::Vec2: floats(2); break;
      case Prim::Vec3: floats(3); break;
      case Prim::Color: if (v.items().size() < 4) throw Failure{"bad colour"}; for (int i : {2, 1, 0, 3}) f32(s, v[i]); break;
      case Prim::Mat44: floats(16); break;
      case Prim::Bool8: s.u8(v.truthy()); break;
      case Prim::Object: if (!v.isObject()) throw Failure{"expected an object"}; writeObject(s, k.fn, v); break;
      case Prim::Nullable: s.u32(uint32_t(!v.isNull())); if (!v.isNull()) write(s, *k.of, v); break;
      case Prim::List: s.u32(uint32_t(v.items().size())); for (auto& x : v.items()) write(s, *k.of, x); break;
      case Prim::Generic: {
        if (v.isNull()) { s.u32(0xffffffff); break; }
        if (const Value* raw = v.find("$raw")) { const std::string& t = raw->str(); if (t.size() < 16 || t.size() % 2) throw Failure{"RAW is damaged"}; for (size_t i = 0; i < t.size(); i += 2) s.u8(uint32_t(strtoul(t.substr(i, 2).c_str(), nullptr, 16))); break; }
        uint32_t id = uint32_t(strtoul(v["$class"].str().c_str(), nullptr, 16)); auto c = classes.find(id);
        if (c == classes.end()) throw Failure{"unknown class " + v["$class"].str()};
        s.u32(id); writeObject(s, c->second, v); break;
      }
      default: throw Failure{"unsupported type"};
    }
  }
  // --- Files with parts nobody understands. The components are the last thing in a template, and each begins with its class and its size.
  Value components(Stream& s, uint32_t n) {
    std::vector<Value> out; int left = 4000; const size_t from = s.p; auto word = [&](size_t i) { return uint32_t(s.in[i]) << 24 | s.in[i + 1] << 16 | s.in[i + 2] << 8 | s.in[i + 3]; };
    auto begins = [&](size_t i) { if (i + 8 > s.n) return false; auto z = words().classes.find(word(i)); return z != words().classes.end() && z->second == word(i + 4); };
    auto raw = [&](size_t a, size_t b) { std::string t; char q[3]; t.reserve(2 * (b - a)); for (size_t i = a; i < b; i++) { snprintf(q, 3, "%02x", s.in[i]); t += q; } char id[12]; snprintf(id, sizeof id, "%x", word(a)); return Value::object({{"$class", id}, {"$raw", t}}); };
    std::function<bool(uint32_t, size_t)> go = [&](uint32_t i, size_t at) {
      if (i == n) return at == s.n; if (--left < 0 || at + 4 > s.n) return false; const auto trail = s.trail;
      try { s.p = at; Value v = read(s, any); const size_t end = s.p; if (i + 1 == n ? end == s.n : end + 4 <= s.n && (word(end) == 0xffffffff || begins(end))) { out.push_back(std::move(v)); if (go(i + 1, end)) return true; out.pop_back(); } } catch (const Failure&) { s.trail = trail; }
      if (i + 1 == n) { out.push_back(raw(at, s.n)); return true; }
      for (size_t k = at + 8; k + 8 <= s.n && left > 0; k++) if (begins(k)) { out.push_back(raw(at, k)); if (go(i + 1, k)) return true; out.pop_back(); } return false;
    };
    if (!go(0, from)) throw Failure{"its parts cannot be told apart"}; s.p = s.n; return Value::array(std::move(out));
  }

  // --- The text form.
  struct Words { std::map<uint32_t, std::string> names; std::map<std::string, uint32_t> ids; std::map<std::string, double> sizes; std::map<uint32_t, uint32_t> classes; Value all; };
  static const Words& words() {
    static const Words* const W = [] {
      auto* w = new Words; Value::parse(std::string(wordsText, wordsTextEnd - 1), w->all); auto hex = [](const std::string& t) { return uint32_t(strtoul(t.c_str(), nullptr, 16)); }; static const std::map<uint32_t, uint32_t> KNOWN = {
#include "sizes.inc"
      };
      w->classes = KNOWN; for (auto& [k, v] : w->all["names"].members()) { w->names[hex(k)] = v.str(); w->ids[v.str()] = hex(k); } for (auto& [k, v] : w->all["sizes"].members()) w->sizes[k] = v.num(); for (auto& [k, v] : w->all["classes"].members()) w->classes[hex(k)] = toU32(v); return w; }(); return *W;
  }
  static std::string named(uint32_t id) { auto n = words().names.find(id); if (n != words().names.end()) return n->second; char b[16]; snprintf(b, sizeof b, "0x%08X", id); return b; }
  /** A field of a layout by its name, wherever it stands in it. `n`: which of several. */
  static const Op* seek(const std::vector<Op>& ops, const std::string& name, const Layout* in, const Layout*& owner) {
    for (auto& o : ops) { if (o.type == Op::Field && o.name == name) { owner = in; return &o; } const Op* f = o.type == Op::Base ? seek(o.fn->ops, name, o.fn, owner) : o.type == Op::If ? seek(o.a, name, in, owner) : nullptr; if (!f && o.type == Op::If) f = seek(o.b, name, in, owner); if (f) return f; } return nullptr;
  }
  static const Op* seek(const Layout* l, std::string name, const Layout*& owner) { if (const size_t n = name.find('#'); n != name.npos) name.resize(n); return seek(l->ops, name, l, owner); }
  static bool word(const std::string& s) { if (s.empty() || (s[0] >= '0' && s[0] <= '9')) return false; for (char c : s) if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false; return true; }
  static std::string key(const std::string& s) { return word(s) ? s : "[" + source::quoted(s) + "]"; }

  void members(std::string& o, const Layout* l, const Value& v, int deep, double size) {
    const std::string tab(size_t(deep), '\t'); if (const Value* z = v.find("$size"); z && z->num() != size) o += tab + "[\"$size\"] = " + source::number(z->num(), false) + ",\n";
    for (auto& [name, x] : v.members()) { if (name[0] == '$') continue; const Layout* in; const Op* f = seek(l, name, in); if (!f) continue; o += tab + key(name) + " = "; print(o, f->kind, x, deep); o += ",\n"; }
  }
  void table(std::string& o, int deep, const std::function<void(int)>& inside) { const std::string tab(size_t(deep), '\t'); const size_t was = o.size(); o += "{\n"; const size_t from = o.size(); inside(deep + 1); if (o.size() == from) { o.resize(was); o += "{}"; } else o += tab + "}"; }
  void generic(std::string& o, const Value& v, int deep) {
    const uint32_t id = uint32_t(strtoul(v["$class"].str().c_str(), nullptr, 16)); const std::string name = named(id);
    table(o, deep, [&](int d) { const std::string tab(size_t(d), '\t'); o += tab + "NAME = " + source::quoted(name) + ",\n"; if (const Value* raw = v.find("$raw")) { o += tab + "RAW = \"" + raw->str() + "\",\n"; return; } auto c = classes.find(id); if (c == classes.end()) return; auto z = words().classes.find(id); o += tab + key(name) + " = "; table(o, d, [&](int e) { members(o, c->second, v, e, z == words().classes.end() ? -1 : z->second); }); o += ",\n"; });
  }
  void print(std::string& o, const Kind& k, const Value& v, int deep) {
    auto floats = [&](size_t n) { o += "{ "; for (size_t i = 0; i < n; i++) { if (i) o += ", "; real(o, v[i]); } o += " }"; };
    switch (k.p) {
      case Prim::U8: case Prim::U16: case Prim::I32: o += source::number(v.num(), false); break;
      case Prim::U32: if (k.id) { char b[16]; snprintf(b, sizeof b, "\"0x%08X\"", toU32(v)); o += toU32(v) == 0xffffffff ? "\"\"" : b; } else o += source::number(v.num(), false); break;
      case Prim::B8: case Prim::String: o += source::quoted(v.str()); break;
      case Prim::Path: { const std::string f = source::quoted(v["dir"].str() + v["file"].str()); const size_t cut = v["dir"].str().size(), want = (v["dir"].str() + v["file"].str()).rfind('/') + 1; if (!v.find("hash") && !v.find("flags") && cut == want) { o += f; break; }
        o += "{ PATH = " + f; if (cut != want) o += ", folder = " + std::to_string(cut); for (const char* n : {"hash", "flags"}) if (const Value* x = v.find(n)) o += std::string(", ") + n + " = " + source::number(x->num(), false); o += " }"; break; }
      case Prim::F32: real(o, v); break;
      case Prim::Vec2: floats(2); break; case Prim::Vec3: floats(3); break; case Prim::Color: floats(4); break; case Prim::Mat44: floats(16); break;
      case Prim::Bool8: o += v.truthy() ? "true" : "false"; break;
      case Prim::Object: { auto z = words().sizes.find(k.fn->name); table(o, deep, [&](int d) { members(o, k.fn, v, d, z == words().sizes.end() ? -1 : z->second); }); break; }
      case Prim::Nullable: if (v.isNull()) o += "nil"; else print(o, *k.of, v, deep); break;
      case Prim::List: { const Prim p = k.of->p; if (p != Prim::Object && p != Prim::Generic && p != Prim::List && p != Prim::Nullable && p != Prim::Path && p != Prim::Mat44 && v.size() <= 400) { if (!v.size()) { o += "{}"; break; } o += "{ "; for (size_t i = 0; i < v.size(); i++) { if (i) o += ", "; print(o, *k.of, v[i], deep); } o += " }"; break; } table(o, deep, [&](int d) { for (auto& x : v.items()) { o.append(size_t(d), '\t'); print(o, *k.of, x, d); o += ",\n"; } }); break; }
      case Prim::Generic: if (v.isNull()) o += "nil"; else generic(o, v, deep); break;
      default: o += "nil";
    }
  }
  static void real(std::string& o, const Value& v) { if (v.isObject()) o += "{ bits = " + source::number(v["bits"].num(), false) + " }"; else o += source::number(v.num(), true); }

  /** Turns what somebody wrote into what write() takes. `trail` is where it stands. */
  struct Fit { std::vector<std::string> trail; bool sized; };
  Value usual(const Layout* in, const Op& o, Fit& f) {
    if (const Value& u = words().all["usual"][in->name.c_str()]; u.isObject()) if (const Value* v = u.find(o.name)) return *v; if (o.kind.p == Prim::Object) return inside(o.kind.fn, Value::object(), f); return blank(o.kind);
  }
  void rest(const std::vector<Op>& ops, const Layout* in, Value& v, std::map<std::string, int>& used, Fit& f) { for (auto& o : ops) if (o.type == Op::Base) rest(o.fn->ops, o.fn, v, used, f); else if (o.type == Op::Field) { const int n = used[o.name]++; const std::string k = n ? o.name + "#" + std::to_string(n + 1) : o.name; if (!v.find(k)) v.at(k) = usual(in, o, f); } }
  Value inside(const Layout* l, const Value& given, Fit& f, const Value* size = nullptr) {
    if (!l->known) throw Failure{"the mod does not know this kind"}; Value v = Value::object(); if (given.isArray()) throw Failure{"this needs names, like X = 1"}; if (!given.isObject()) throw Failure{"this has to be a table"};
    for (auto& [name, x] : given.members()) { if (name == "$size") continue; f.trail.push_back(name); const Layout* in; const Op* o = seek(l, name, in); if (!o) throw Failure{"there is no such setting here"}; v.at(name) = fit(o->kind, x, f); f.trail.pop_back(); }
    std::map<std::string, int> used; rest(l->ops, l, v, used, f); if (f.sized) { auto z = words().sizes.find(l->name); if (const Value* own = given.find("$size")) v.at("$size") = *own; else if (size) v.at("$size") = *size; else if (z != words().sizes.end()) v.at("$size") = z->second; else throw Failure{"none of the game's files has one of these, so the mod cannot make it"}; } return v;
  }
  Value fit(const Kind& k, const Value& given, Fit& f) {
    const Value* g = &given; const bool table = given.isObject(); if (table && given.size() == 1 && given.find("VAL") && k.p != Prim::Object) g = &given["VAL"]; const Value& v = *g;
    auto whole = [&](double lo, double hi) { const double n = v.num(NAN); if (!(n >= lo && n <= hi) || n != std::floor(n)) throw Failure{"this has to be a whole number" + std::string(lo == 0 && hi < 70000 ? " from 0 to " + std::to_string(int(hi)) : "")}; return Value(n); };
    auto real = [&](const Value& x) { if (x.isObject() && x.find("bits")) return x; if (!x.isNumber()) throw Failure{"this has to be a number"}; return x; };
    auto floats = [&](size_t n) { if (v.size() != n || !v.isArray()) throw Failure{"this needs " + std::to_string(n) + " numbers, like { 0.0, 1.0 }"}; std::vector<Value> a; for (auto& x : v.items()) a.push_back(real(x)); return Value::array(std::move(a)); };
    switch (k.p) {
      case Prim::U8: return whole(0, 255); case Prim::U16: return whole(0, 65535); case Prim::I32: return whole(-2147483648., 4294967295.);
      case Prim::U32: if (v.isString()) { const std::string& t = v.str(); if (t.empty()) return Value(4294967295u); if (t.size() > 2 && t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) { char* e; const unsigned long long n = strtoull(t.c_str(), &e, 16); if (*e || n > 0xffffffffu) throw Failure{"this is no such number"}; return Value(uint32_t(n)); } if (!k.id) throw Failure{"this has to be a number"}; return Value(stringId(t)); } return whole(-2147483648., 4294967295.);
      case Prim::B8: if (v.str().size() != 16 || v.str().find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) throw Failure{"this has to be 16 digits in quotes"}; return v;
      case Prim::String: if (!v.isString()) throw Failure{"this has to be a text in quotes"}; return v;
      case Prim::Path: { const Value& t = v.isObject() ? v["PATH"] : v; if (v.isObject() && !v.size()) return Value::object({{"dir", ""}, {"file", ""}}); if (!t.isString()) throw Failure{"this has to be a file in quotes, like \"world/mine/x.tga\""}; const std::string& s = t.str(); const size_t cut = v.find("folder") ? std::min(s.size(), size_t(std::max(0, v["folder"].i()))) : s.rfind('/') + 1; Value p = Value::object({{"dir", s.substr(0, cut)}, {"file", s.substr(cut)}}); for (const char* n : {"hash", "flags"}) if (const Value* x = v.find(n)) p.at(n) = *x; return p; }
      case Prim::F32: return real(v); case Prim::Vec2: return floats(2); case Prim::Vec3: return floats(3); case Prim::Mat44: return floats(16);
      case Prim::Color: if (v.isString()) { const uint32_t c = uint32_t(strtoul(v.str().c_str(), nullptr, 16)); auto q = [&](int s) { return Value(double((c >> s) & 255) / 255); }; return Value::array({q(16), q(8), q(0), q(24)}); } return floats(4);
      case Prim::Bool8: if (v.type() == Value::Bool) return v; if (v.num(-1) != 0 && v.num(-1) != 1) throw Failure{"this has to be true or false"}; return Value(v.num() == 1);
      case Prim::Object: { const Layout* in; if (v.size() == 1 && v.isObject() && v.members()[0].second.isObject() && !seek(k.fn, v.members()[0].first, in)) return inside(k.fn, v.members()[0].second, f); return inside(k.fn, v, f); } // { Kind = { ... } } is as good as { ... }
      case Prim::Nullable: return v.isNull() ? Value() : fit(*k.of, v, f);
      case Prim::List: { if (!v.isArray() && !(v.isObject() && !v.size())) throw Failure{"this has to be a list, like { a, b }"}; std::vector<Value> a; for (size_t i = 0; i < v.items().size(); i++) { f.trail.push_back(std::to_string(i + 1)); a.push_back(fit(*k.of, v[i], f)); f.trail.pop_back(); } return Value::array(std::move(a)); }
      case Prim::Generic: {
        if (v.isNull()) return Value(); if (!v.isObject() || !v.size()) throw Failure{"this has to be { NAME = \"Kind\", Kind = { ... } }"}; const std::string name = v.find("NAME") ? v["NAME"].str() : v.members()[0].first; auto n = words().ids.find(name); uint32_t id = n != words().ids.end() ? n->second : name.rfind("0x", 0) == 0 ? uint32_t(strtoul(name.c_str(), nullptr, 16)) : stringId(name);
        f.trail.push_back(name); char b[12]; snprintf(b, sizeof b, "%x", id); auto c = classes.find(id); if (const Value* raw = v.find("RAW")) { f.trail.pop_back(); if (raw->str().find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) throw Failure{"RAW is damaged"}; return Value::object({{"$class", b}, {"$raw", raw->str()}}); } if (c == classes.end()) throw Failure{"the game has no such kind"};
        const Value* in = v.find(name); Value size; if (auto z = words().classes.find(id); z != words().classes.end()) size = Value(z->second); Value r = inside(c->second, in ? *in : Value::object(), f, size.isNull() ? nullptr : &size); r.at("$class") = Value(b); f.trail.pop_back(); return r;
      }
      default: throw Failure{"the mod cannot write this yet"};
    }
  }
  /** At least as much memory as the game needs to hold all of it. */
  static double room(const Value& v) { double n = 32 + v["$size"].num(); if (v.isString()) n += double(v.str().size()); for (auto& x : v.items()) n += 16 + (x.isNumber() ? 0 : room(x)); for (auto& [k, x] : v.members()) if (k == "$raw") n += 4. * double(x.str().size()); else if (!x.isNumber() && !x.isNull()) n += room(x); return n; }

  Kind any = [] { Kind k; k.p = Prim::Generic; return k; }();
  const Layout* root(const char* kind) { return classes[strcmp(kind, "actor") ? 0xc75b172 : 0x97ca628b]; }
};

SceneCodec::SceneCodec(const std::string& text) : impl_(std::make_unique<Impl>()) {
  Value s;
  if (!Value::parse(text, s)) { error_ = "layout file is damaged"; return; }
  for (auto& [name, list] : s["types"].members()) { Layout* l = impl_->layout(name); l->known = true; l->ops = impl_->ops(list); }
  for (auto& [id, c] : s["classes"].members()) impl_->classes[uint32_t(strtoul(id.c_str(), nullptr, 16))] = impl_->layout(c["fn"].str());
}
SceneCodec::~SceneCodec() = default;

static std::string explain(const Failure& f, const Stream& s) { std::string t = f.why + " in"; size_t n = s.trail.size(); for (size_t i = n > 6 ? n - 6 : 0; i < n; i++) t += " > " + s.trail[i]; return t; }

bool SceneCodec::read(const Bytes& d, const char* kind, Value& out) {
  Stream s{true, d.data(), d.size()};
  try {
    if (s.u32() != 1) throw Failure{"unknown file version"};
    out = impl_->readObject(s, impl_->root(kind));
    if (s.p != s.n) throw Failure{"extra data at the end"};
    return true;
  } catch (const Failure& f) { error_ = explain(f, s); return false; }
}
bool SceneCodec::readTemplate(const Bytes& d, Value& out) {
  Stream s{true, d.data(), d.size()}; s.sized = true;
  try { if (s.u32() != 1) throw Failure{"unknown file version"}; const uint32_t all = s.u32(); Value a = impl_->read(s, impl_->any); if (s.p != s.n) throw Failure{"extra data at the end"}; out = Value::object({{"$size", all}, {"actor", std::move(a)}}); return true; }
  catch (const Failure& f) { error_ = explain(f, s); return false; }
}
bool SceneCodec::readAll(const Bytes& d, Value& out) {
  if (readTemplate(d, out)) return true; Stream s{true, d.data(), d.size()}; s.sized = s.loose = true;
  try { if (s.u32() != 1) throw Failure{"unknown file version"}; const uint32_t all = s.u32(); const uint32_t id = s.u32(); auto c = impl_->classes.find(id); if (c == impl_->classes.end()) throw Failure{"unknown class"}; char b[12]; snprintf(b, sizeof b, "%x", id); Value a = impl_->readObject(s, c->second, Value::object({{"$class", Value(b)}})); if (s.p != s.n) throw Failure{"extra data at the end"}; out = Value::object({{"$size", all}, {"actor", std::move(a)}}); return true; }
  catch (const Failure& f) { error_ = explain(f, s); return false; }
}
static int formOf(const std::string& e) { for (const char* x : {".tpl", ".fcg", ".gmt", ".msh", ".isg"}) if (e == x) return 1; return e == ".act" ? 2 : e == ".isc" || e == ".tsc" ? 3 : 0; }
bool SceneCodec::hasText(const std::string& e) { return formOf(e) != 0; }
std::string SceneCodec::text(const Bytes& d, const std::string& ending) {
  const int form = formOf(ending); Value v; std::string o = "params =\n"; if (!form) { error_ = "files of this kind have no text form"; return ""; }
  if (form == 1) { if (!readAll(d, v)) return ""; impl_->generic(o, v["actor"], 0); } else { const char* kind = form == 2 ? "actor" : "scene"; if (!read(d, kind, v)) return ""; const std::string name = form == 2 ? "Actor" : "Scene"; o += "{\n\tNAME = \"" + name + "\",\n\t" + name + " = "; Kind k; k.p = Prim::Object; k.fn = impl_->root(kind); impl_->print(o, k, v, 1); o += ",\n}"; }
  return o + "\n";
}
bool SceneCodec::cook(const std::string& text, const std::string& ending, Bytes& out) {
  const int form = formOf(ending); Value t; if (!form) { error_ = "files of this kind have no text form"; return false; } error_ = source::parse(text, t); if (!error_.empty()) return false; Impl::Fit f{{}, form == 1};
  try {
    if (form == 1) { Value a = impl_->fit(impl_->any, t, f); const double all = Impl::room(a); return writeTemplate(Value::object({{"$size", std::ceil(all / 16) * 16}, {"actor", std::move(a)}}), out); }
    const char* kind = form == 2 ? "actor" : "scene"; const std::string name = form == 2 ? "Actor" : "Scene"; if (t.find("NAME") && t["NAME"].str() != name) throw Failure{"NAME has to be \"" + name + "\" in a file like this"}; const Value* in = t.find(name); return write(impl_->inside(impl_->root(kind), in ? *in : t, f), kind, out);
  } catch (const Failure& x) { std::string w; const size_t n = f.trail.size(); for (size_t i = n > 5 ? n - 5 : 0; i < n; i++) w += f.trail[i] + (i + 1 < n ? " > " : ": "); error_ = w + x.why; return false; }
}
bool SceneCodec::writeTemplate(const Value& v, Bytes& out) {
  Stream s{false}; s.sized = true; impl_->made_up = false;
  try { s.u32(1u); s.u32(toU32(v["$size"])); impl_->write(s, impl_->any, v["actor"]); out = std::move(s.out); return true; }
  catch (const Failure& f) { error_ = explain(f, s); return false; }
}
SceneCodec::Parts SceneCodec::parts(const Bytes& d) {
  static const std::map<uint32_t, uint32_t> SIZES = {
#include "sizes.inc"
  };
  Parts r; auto word = [&](size_t i) { return uint32_t(d[i]) << 24 | d[i + 1] << 16 | d[i + 2] << 8 | d[i + 3]; };
  for (size_t i = 8; i + 8 <= d.size();) {
    const uint32_t id = word(i); auto z = SIZES.find(id); if (z == SIZES.end() || word(i + 4) != z->second || !impl_->classes.count(id)) { i++; continue; }
    char name[12]; snprintf(name, sizeof name, "%x", id); std::map<std::string, Mark> marks; Stream s{true, d.data(), d.size()}; s.p = i; s.sized = true; s.marks = &marks; s.trail.push_back(name);
    try { Value v = impl_->read(s, impl_->any); if (r.of.emplace(name, std::move(v)).second) r.marks.merge(marks); i = s.p; } catch (const Failure&) { i++; }
  }
  return r;
}
bool SceneCodec::write(const Value& v, const char* kind, Bytes& out) {
  Stream s{false};
  impl_->made_up = false; try { s.u32(1u); impl_->writeObject(s, impl_->root(kind), v); out = std::move(s.out); return true; }
  catch (const Failure& f) { error_ = explain(f, s); return false; }
}
