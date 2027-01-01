#include "mend.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

extern "C" const char partsText[], partsTextEnd[];
__asm__(".section .rdata\n.globl _partsText\n_partsText:\n.incbin \"" PARTS_FILE "\"\n.byte 0\n.globl _partsTextEnd\n_partsTextEnd:\n.text\n");

namespace {
const std::wstring COOKED = L"cache/itf_cooked/pc/";
uint32_t big(const Bytes& b, size_t k) { return uint32_t(b[k]) << 24 | uint32_t(b[k + 1]) << 16 | uint32_t(b[k + 2]) << 8 | b[k + 3]; }
void put(Bytes& b, uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back(uint8_t(v >> s)); }
bool ends(const std::string& s, std::initializer_list<const char*> all) { return std::any_of(all.begin(), all.end(), [&](const char* e) { return s.ends_with(e); }); }
std::string small(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
std::wstring smallAndPlain(std::wstring s) { std::replace(s.begin(), s.end(), L'\\', L'/'); CharLowerBuffW(s.data(), DWORD(s.size())); return s; }
/** The part that begins with world/ or sound/, or nothing. */
std::wstring inside(const std::wstring& low) {
  if (const size_t at = low.find(COOKED); at != low.npos) return low.substr(at + COOKED.size());
  for (size_t k = 0; k < low.size(); k++) if ((!k || low[k - 1] == L'/') && (low.compare(k, 6, L"world/") == 0 || low.compare(k, 6, L"sound/") == 0) && low.size() > k + 6) return low.substr(k); return L"";
}
Value path(const std::string& f) { const size_t cut = f.rfind('/') + 1; return Value::object({{"dir", f.substr(0, cut)}, {"file", f.substr(cut)}}); }

struct Part { uint32_t size; const Value* part; };
struct Table { Value all; std::map<uint32_t, Part> of; std::set<uint32_t> strange; };
const Table& table() {
  static const Table* const T = [] { auto* t = new Table; Value::parse(std::string(partsText, partsTextEnd - 1), t->all); auto hex = [](const Value& v) { return uint32_t(strtoul(v.str().c_str(), nullptr, 16)); }; for (auto& p : t->all["parts"].items()) t->of[hex(p[0])] = {uint32_t(p[1].num()), &p[2]}; for (auto& u : t->all["unsure"].items()) t->strange.insert(hex(u)); return t; }(); return *T; // it points into itself
}
/** The files a file names, as folder and name. */
void named(const Bytes& d, const std::string& self, std::set<std::string>& out) {
  auto plain = [&](size_t a, size_t n) { if (a + n > d.size()) return false; for (size_t k = a; k < a + n; k++) if (d[k] < 32 || d[k] > 126) return false; return true; };
  for (size_t k = 0; k + 12 < d.size(); k++) {
    const uint32_t l = big(d, k); if (l < 6 || l > 200 || k + 8 + l > d.size() || d[k + 3 + l] != 47 || !plain(k + 4, l)) continue; const uint32_t m = big(d, k + 4 + l); if (m < 4 || m > 120 || !plain(k + 8 + l, m)) continue;
    const std::string p = small(std::string(d.begin() + long(k + 4), d.begin() + long(k + 4 + l)) + std::string(d.begin() + long(k + 8 + l), d.begin() + long(k + 8 + l + m))); if (p != self) out.insert(p); k += l + m + 11;
  }
}
/** An object as the game's scenes would hold it, from its template alone: every part of a template has one in the scene, in the same order. */
Value fromTemplate(const Bytes& b, const std::string& file) {
  const Table& t = table(); if (b.size() < 16 || big(b, 0) != 1 || big(b, 8) != 0x1b857bce) return {}; Value a = t.all["actor"]; std::vector<Value> parts;
  for (size_t k = 8; k + 8 <= b.size(); k++) { const uint32_t id = big(b, k); if (t.strange.count(id)) return {}; auto p = t.of.find(id); if (p != t.of.end() && p->second.size == big(b, k + 4)) parts.push_back(*p->second.part); if (parts.size() > 200) return {}; }
  a.at("LUA") = path(file); a.at("COMPONENTS") = Value::array(std::move(parts)); return a;
}
/** Ground or a strip of scenery, from its .fcg alone. What has a picture for its inside is ground, which is right for nearly all of the game's own. */
Value fromStyle(SceneCodec& codec, const Bytes& b, const std::string& file) {
  Value read; if (b.size() < 20 || big(b, 8) != 0xfeefd98d || !codec.readTemplate(b, read)) return {}; const Value& s = read["actor"]; const auto& looks = s["textureConfigs"].items(); if (looks.empty()) return {};
  Value f = table().all["ground"]; const double tex = s["fill"]["tex"].num(); const bool closed = tex != 4294967295.; auto size = [](const Value& v, double d) { const double n = v.num(); return n > .05 && n < 100 ? n : d; }; const double w = closed ? 8 : size(s["width"], 4), h = closed ? 4.5 : size(s["height"], 2), n = closed ? 2 : 1;
  int at = 0; if (closed) for (size_t k = 0; k < looks.size(); k++) if (looks[k]["friendly"].num() == tex) { at = int(k); break; } using P = std::pair<double, double>; const std::vector<P> corners = closed ? std::vector<P>{{0, 0}, {0, h}, {w, h}, {w, 0}} : std::vector<P>{{0, 0}, {w, 0}};
  Value& l = f.at("PointsList"); const Value sample = l["LocalPoints"][0]; std::vector<Value> points; double all = 0; auto two = [](double x, double y) { return Value::array({x, y}); };
  for (size_t k = 0; k < corners.size(); k++) { const P p = corners[k], q = k + 1 < corners.size() ? corners[k + 1] : p; const double x = q.first - p.first, y = q.second - p.second, len = std::hypot(x, y); all += len; Value v = sample; v.at("POS") = two(p.first, p.second); v.at("HoleMode") = 0; v.at("Vector") = two(x, y); v.at("NormalizedVector") = len > 0 ? two(x / len, y / len) : two(0, 0); v.at("Length") = len; points.push_back(v); }
  l.at("LocalPoints") = Value::array(std::move(points)); l.at("Loop") = closed ? 1 : 0; l.at("Length") = all; Value& m = f.at("MeshBuildData"); m.at("StaticIndexList") = Value::array({Value::object({{"List", Value::array({0, 1, 2, 0, 2, 3})}, {"IdTexConfig", at}})});
  const double across = n * (closed ? w / h : 1); const double V[4][4] = {{0, 0, 0, n}, {w, 0, across, n}, {w, h, across, 0}, {0, h, 0, 0}}; std::vector<Value> mesh; for (auto& v : V) mesh.push_back(Value::object({{"pos", Value::array({v[0], v[1], 0})}, {"color", 4294967295u}, {"uv", two(v[2], v[3])}})); m.at("StaticVertexList") = Value::array(std::move(mesh)); f.at("ConfigName") = path(file); return f;
}
}

std::string mend::goodName(const std::wstring& full) {
  std::wstring c = inside(smallAndPlain(full)); if (!(c.starts_with(L"world/") || c.starts_with(L"sound/")) || !c.ends_with(L".ckd")) return ""; c.resize(c.size() - 4);
  std::wstring d(c.size() * 4 + 16, 0); const int n = NormalizeString(NormalizationD, c.data(), int(c.size()), d.data(), int(d.size())); if (n > 0) d.resize(size_t(n)); else d = c;
  std::string r; for (wchar_t x : d) { if (x >= 0x300 && x <= 0x36f) continue; r += (x >= L'a' && x <= L'z') || (x >= L'0' && x <= L'9') || (x < 128 && strchr("_-./ ", char(x)) && x) ? char(x) : '_'; } if (ends(r, {".isc", ".tsc"})) std::replace(r.begin(), r.end(), ' ', '_'); return r;
}
std::string mend::wasName(const std::wstring& full) { std::wstring c = inside(smallAndPlain(full)); if (c.ends_with(L".ckd")) c.resize(c.size() - 4); std::string r; for (wchar_t x : c) r += x < 256 ? char(x) : '?'; return r; } // files hold names with one byte for a letter
Bytes mend::renamed(const Bytes& b, const std::map<std::string, std::string>& names, const std::set<std::string>& mine) {
  Bytes out; size_t done = 0; if (b.size() < 17) return b;
  for (size_t k = 0; k + 16 < b.size(); k++) {
    if (b[k] || b[k + 1] || b[k + 2] || b[k + 3] < 6 || b[k + 3] > 200) continue; const size_t l = b[k + 3]; if (k + 12 + l > b.size() || b[k + 3 + l] != 47) continue; const size_t m = big(b, k + 4 + l), end = k + 8 + l + m; if (m < 4 || m > 200 || end + 4 > b.size()) continue;
    const std::string was = std::string(b.begin() + long(k + 4), b.begin() + long(k + 4 + l)) + std::string(b.begin() + long(k + 8 + l), b.begin() + long(end)); const uint32_t hash = big(b, end); if (hash != 0xffffffff && hash != stringId(was)) continue; std::string low; for (char c : was) low += uint8_t(c) >= 0xc0 && uint8_t(c) <= 0xde && uint8_t(c) != 0xd7 ? char(c + 32) : c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    auto to = names.find(low); const std::string now = to != names.end() ? to->second : mine.count(low) ? low : was; if (now != was) { const size_t cut = now.rfind('/') + 1; out.insert(out.end(), b.begin() + long(done), b.begin() + long(k)); put(out, uint32_t(cut)); out.insert(out.end(), now.begin(), now.begin() + long(cut)); put(out, uint32_t(now.size() - cut)); out.insert(out.end(), now.begin() + long(cut), now.end()); put(out, hash == 0xffffffff ? hash : stringId(now)); done = end + 4; } k = end + 3;
  }
  if (!done) return b; out.insert(out.end(), b.begin() + long(done), b.end()); return out;
}
std::vector<mend::Scene> mend::scenes(SceneCodec& codec, const std::set<std::string>& mine, const std::function<bool(const std::string&, Bytes&)>& get, const std::function<bool(const std::string&)>& taken, std::vector<std::string>& failed) {
  std::set<std::string> used, took; std::vector<std::string> from; std::vector<Scene> out; Bytes b; const Table& t = table(); for (auto& f : mine) if (!ends(f, {".tga", ".png", ".wav", ".anm", ".skl", ".pbk", ".isc", ".tsc"}) && get(f, b)) named(b, f, used);
  for (auto& f : mine) if (ends(f, {".act", ".tpl", ".fcg"}) && !used.count(f)) from.push_back(f); if (from.empty()) for (auto& f : mine) if (ends(f, {".tpl", ".fcg"})) from.push_back(f);
  for (auto& f : from) {
    Value a, g; if (!get(f, b)) { failed.push_back(f); continue; } if (f.ends_with(".act")) { if (codec.read(b, "actor", a)) a.at("$class") = t.all["actor"]["$class"]; else a = {}; } else if (f.ends_with(".tpl")) a = fromTemplate(b, f); else g = fromStyle(codec, b, f); if (a.isNull() && g.isNull()) { failed.push_back(f); continue; }
    std::string stem = f.substr(0, f.size() - 4); std::replace(stem.begin(), stem.end(), ' ', '_'); std::string name = stem + ".isc"; for (int n = 2; mine.count(name) || took.count(name) || taken(name); n++) name = stem + "_" + std::to_string(n) + ".isc"; took.insert(name); (a.isNull() ? g : a).at("USERFRIENDLY") = stem.substr(stem.rfind('/') + 1);
    Value scene = t.all["scene"]; scene.at("ACTORS") = Value::array(a.isNull() ? std::vector<Value>{} : std::vector<Value>{a}); scene.at("FRISE") = Value::array(g.isNull() ? std::vector<Value>{} : std::vector<Value>{g}); Bytes data; if (!codec.write(scene, "scene", data)) { failed.push_back(f); continue; } out.push_back({name, f, std::move(data)}); if (out.size() >= 51) break;
  }
  return out;
}
