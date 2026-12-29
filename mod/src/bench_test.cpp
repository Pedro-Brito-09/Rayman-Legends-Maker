// Test builds only: puts things in a row of arenas and plays each with real keys, taking pictures and notes. See `bench` in editor_test.cpp.
#ifdef EDITOR_TEST
#include <cmath>
#include <cstdio>
#include <deque>
#include <sstream>
#include "editor.h"
namespace {
struct Cell { std::string name; float up = 0; int id = 0; Vec2 at, lo, hi; };
struct Bench { Vec2 goal; DWORD until = 0, died = 0; bool on = false, linked = false, water = false, wide = false, climb = false, quick = false, leap = false, close = false; std::string dir; std::vector<Cell> cells; int step = 0; size_t cell = 0, next = 0; DWORD since = 0, noted = 0, opened = 0; int deaths = 0; std::string shot; FILE* f = nullptr; } B;
constexpr float GAP = 70;
std::vector<int> held;
void send(int k, bool up) { INPUT i{}; i.type = INPUT_KEYBOARD; i.ki.wVk = WORD(k); i.ki.wScan = WORD(MapVirtualKeyW(UINT(k), 0)); i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (k >= 0x21 && k <= 0x2e ? KEYEVENTF_EXTENDEDKEY : 0); SendInput(1, &i, sizeof i); }
void hands(std::vector<int> want) { for (int k : held) send(k, true); held = want; for (int k : held) send(k, false); }
bool front() { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); return p == GetCurrentProcessId(); }
void hero(Vec2 to) { for (auto& o : bridge::objects()) if (o.name == "rayman") bridge::move(o.at, to, o.z, 0); }
}
/** `bench <folder> <l for a linked trigger, w for water, or -> name@height|name|...` */
void Editor::benchStart(const std::string& line) {
  std::istringstream w(line); std::string how, all; w >> B.dir >> how >> std::ws; std::getline(w, all); B.linked = how.find('l') != std::string::npos; B.water = how.find('w') != std::string::npos; B.wide = how.find('W') != std::string::npos; B.climb = how.find('c') != std::string::npos; B.leap = how.find('r') != std::string::npos; B.quick = how.find('q') != std::string::npos; B.close = how.find('n') != std::string::npos;
  B.cells.clear(); std::istringstream names(all); std::string n; while (std::getline(names, n, '|')) { Cell c; size_t a = n.find('@'); c.name = n.substr(0, a); c.up = a == std::string::npos ? -100 : strtof(n.c_str() + a + 1, nullptr); B.cells.push_back(c); }
  Level l; l.name = "Bench"; l.mood.sky = 0xff6a87a8;
  auto block = [&](const char* style, float x0, float y1, float x1, float y0) { Item f = make(*catalog_.named(style), {}); f.points = {{{x0, y1}}, {{x1, y1}}, {{x1, y0}}, {{x0, y0}}}; f.closed = true; l.add(f); };
  l.add(make(*catalog_.named("Start"), {-40, 1.5f})); block("Enchanted forest", -50, 0, -30, -3);
  for (size_t k = 0; k < B.cells.size(); k++) {
    Cell& c = B.cells[k]; float x = float(k) * GAP; const Entry* e = nullptr; for (auto& q : catalog_.entries()) if (q.name == c.name && (!e || q.tested())) { e = &q; if (q.tested()) break; } if (!e) { logf("bench: no %s", c.name.c_str()); continue; }
    block("Enchanted forest", x - 20, 0, x + 20, -4); block("Enchanted forest", x - 23, 14, x - 20, -4); block("Enchanted forest", x + 20, 14, x + 23, -4);
    if (B.water) block("Swimming water", x - 20, 11, x + 20, 0);
    Item i = make(*e, {x, c.up > -99 ? c.up : 1.2f}); if (c.up < -99 && e->sized && !i.ground) i.pos.y = std::min(9.f, std::max(.05f, -e->lo.y * std::fabs(i.scale.y)) + .05f); bool upright = e->group == "Walls behind" || e->group == "Light and fog";
    if (i.ground) { if (i.closed) i.points = {{{x - 4, upright ? 6 : 3.f}}, {{x + 4, upright ? 6 : 3.f}}, {{x + 4, 1}}, {{x - 4, 1}}}; else i.points = {{{x - 4, 2}}, {{x + 4, 2}}}; }
    c.at = {x, 0}; c.id = l.add(i).id;
    if (B.linked) { Item t = make(*catalog_.named("Trigger, once"), {x + 4.5f, 2}); t.scale = {2, 4}; t.links = {c.id}; l.add(t); }
  }
  level_ = kept_ = l; page_ = Page::None; open_ = true; cam_ = {0, 5, 26}; startEditing(); B.on = true; B.step = 0; B.cell = 0; B.since = 0;
}
bool Editor::benchFrame(IDirect3DDevice9* dev) {
  if (!B.on) return false; DWORD now = GetTickCount();
  if (!B.shot.empty()) { // shrunk to what matters
    using Save = HRESULT(WINAPI*)(const char*, int, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*); static Save save = reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("d3dx9_43.dll"), "D3DXSaveSurfaceToFileA")));
    IDirect3DSurface9 *b = nullptr, *s = nullptr; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b); D3DSURFACE_DESC d; b->GetDesc(&d); LONG cut = LONG(d.Width) / 8; RECT r{cut, 0, LONG(d.Width) - cut, LONG(d.Height)};
    if (SUCCEEDED(dev->CreateRenderTarget(480, 360, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &s, nullptr))) { dev->StretchRect(b, &r, s, nullptr, D3DTEXF_LINEAR); if (save) save(B.shot.c_str(), 1, s, nullptr, nullptr); s->Release(); } b->Release(); B.shot.clear();
  }
  if (B.step == 0) { // look at sizes first
    if (stage_->state() != Stage::Editing) { B.since = now; return true; } if (now - B.since < 1800) return true;
    for (auto& c : B.cells) if (Item* i = level_.find(c.id)) { Vec2 m, h; bool known = stage_->box(*i, m, h); settle(*i); logf("bench: %s at %.2f, middle %.2f %.2f half %.2f %.2f%s", c.name.c_str(), i->pos.y, m.x, m.y, h.x, h.y, known ? "" : " unknown"); c.lo = i->pos + m - h; c.hi = i->pos + m + h; if (const Entry* e = catalog_.find(i->ref); e && e->sized && !i->ground) { c.lo = i->pos + Vec2{e->lo.x * i->scale.x, e->lo.y * i->scale.y}; c.hi = i->pos + Vec2{e->hi.x * i->scale.x, e->hi.y * i->scale.y}; } }
    kept_ = level_; open_ = false; stage_->play(level_); B.step = 1; return true;
  }
  if (B.step == 1) { if (stage_->state() != Stage::Playing || !front()) { B.since = now; return true; } if (now - B.since < 1200) return true; B.step = 2; B.since = now; B.next = 0; }
  if (B.cell >= B.cells.size()) { hands({}); bridge::freeCamera(); B.on = false; logf("bench: over"); return false; }
  Cell& c = B.cells[B.cell]; const float x = c.at.x; float t = float(now - B.since) / 1000; std::string key = B.dir + "/" + c.name; for (char& q : key) if (q == ' ' || q == ',') q = '_';
  if (B.next == 0 && !B.f) { B.f = fopen((key + ".txt").c_str(), "wb"); B.opened = now; B.deaths = 0; }
  if (B.f && front() && (B.deaths > 2 || now - B.opened > 25000)) { fprintf(B.f, "GAVE UP after %d deaths\n", B.deaths); logf("bench: gave up on %s", c.name.c_str()); hands({}); fclose(B.f); B.f = nullptr; B.cell++; B.next = 0; B.since = now; B.until = B.died = 0; return true; }
  bridge::holdCamera({x, B.wide ? 6.f : 3.6f, B.wide ? 32.f : 15.f});
  bridge::Object me{}, it{}; bool alive = false, there = false; int others = 0; std::string near_; std::string live = Cook::liveName(c.id);
  for (auto& o : bridge::objects()) { if (o.name == "rayman") { me = o; alive = true; } else if (o.name == live) { it = o; there = true; } else if (std::fabs(o.pos.x - x) < 19 && o.name.rfind("le_", 0) && o.name.rfind("level", 0)) { others++; if (near_.size() < 200) near_ += " " + o.name; } }
  if (now - B.noted > 190 && B.f) { B.noted = now; fprintf(B.f, "%.1f me %d %.2f %.2f it %d %.2f %.2f a %.2f box %.1f %.1f %.1f %.1f others %d%s\n", double(t), alive, double(me.pos.x - x), double(me.pos.y), there, double(it.pos.x - x), double(it.pos.y), double(it.angle), double(it.lo.x - x), double(it.lo.y), double(it.hi.x - x), double(it.hi.y), others, near_.c_str()); }
  struct Do { float at; char what; Vec2 to; }; float top = 2.f, over = 0; if (c.hi.y > c.lo.y && c.hi.x - c.lo.x > 1.5f) { top = std::clamp(c.hi.y - 1.5f, 2.f, 9.f); over = std::clamp((c.lo.x + c.hi.x) / 2 - x, -8.f, 8.f); }
  const Do PLAN[] = {{0, 't', {-6, 1.6f}}, {.1f, 'h', {}}, {1.3f, 's', {}}, {2.3f, 's', {}}, {2.4f, 'd', {}}, {3.2f, 's', {}}, {4.2f, 's', {}}, {4.6f, 'n', {}}, {5.f, 't', {over, top + 3.f}}, {5.8f, 's', {}}, {6.9f, 's', {}}, {7.f, 't', {std::clamp(c.lo.x - x - 1.5f, -4.f, -1.5f), .8f}}, {7.5f, 'd', {}}, {B.close ? 7.75f : 7.57f, 'n', {}}, {7.8f, 'p', {}}, {7.9f, 'n', {}}, {8.05f, 's', {}}, {8.3f, 'p', {}}, {8.4f, 'n', {}}, {8.8f, 'p', {}}, {8.9f, 'n', {}}, {10.f, 's', {}}, {10.1f, 'm', {}}, {10.6f, 's', {}}, {11.1f, 's', {}}, {11.15f, 'n', {}}, {11.3f, 'e', {}}};
  static const Do CLIMB[] = {{0, 't', {-4.2f, .8f}}, {.7f, 'd', {}}, {1.2f, 'j', {}}, {1.95f, 'u', {}}, {2.05f, 's', {}}, {2.2f, 's', {}}, {3.f, 's', {}}, {3.8f, 's', {}}, {4.6f, 's', {}}, {5.4f, 'n', {}}, {5.6f, 's', {}}, {7.f, 's', {}}, {8.5f, 's', {}}, {9.f, 'e', {}}};
  static const Do LEAP[] = {{0, 't', {-12, .8f}}, {.9f, 'd', {}}, {1.7f, 'J', {}}, {2.05f, 'd', {}}, {2.15f, 'J', {}}, {4.3f, 'n', {}}, {4.6f, 't', {-12, .8f}}, {5.3f, 'R', {}}, {5.9f, 'S', {}}, {6.25f, 'R', {}}, {6.35f, 'S', {}}, {8.4f, 'n', {}}, {8.5f, 's', {}}, {8.7f, 'e', {}}};
  static const Do QUICK[] = {{0, 't', {-13, .8f}}, {.1f, 'd', {}}, {2.9f, 's', {}}, {3.05f, 's', {}}, {3.2f, 's', {}}, {3.35f, 's', {}}, {3.5f, 's', {}}, {3.7f, 's', {}}, {3.9f, 's', {}}, {4.2f, 's', {}}, {4.6f, 's', {}}, {4.7f, 'n', {}}, {4.8f, 'e', {}}};
  static DWORD before; DWORD frame = std::min<DWORD>(now - before, 200); before = now;
  if (B.until) { if (alive && std::fabs(me.pos.x - B.goal.x) < 1.2f && (me.pos - B.goal).length() < 6) { B.until = 0; hands({}); } else if (now > B.until) { logf("bench: cannot get to %s", c.name.c_str()); B.until = 0; } else { DWORD left = B.until - now; if (left < 8700 && front()) hands(left / 100 % 5 ? std::vector<int>{} : std::vector<int>{0x4c}); if (alive) hero(B.goal); B.since += frame; return true; } }
  if (B.next > 0 && !B.until && (!alive || std::fabs(me.pos.x - x) > 30)) { if (!B.died) { B.died = now; B.deaths++; hands({}); if (B.f) fprintf(B.f, "%.1f DIED\n", double(t)); } }
  if (B.died) { if (now - B.died < 2600) { B.since += frame; return true; } B.died = 0; B.goal = {x - 6, 1.6f}; B.until = now + 9000; hero(B.goal); return true; }
  if (!front()) { B.since += frame; return true; }
  const Do* plan = B.leap ? LEAP : B.climb ? CLIMB : B.quick ? QUICK : PLAN;
  if (t >= plan[B.next].at) { const Do& d = plan[B.next++]; if (d.what == 'u') hands({0x57}); if (d.what == 'J') hands({0x44, 0x4c}); if (d.what == 'R') hands({0x44, 0xde}); if (d.what == 'S') hands({0x44, 0xde, 0x4c}); if (d.what == 'U') hands({0x4c}); if (d.what == 'j') hands({0x44, 0x4c, 0x57}); static int n; if (d.what == 't' && !alive) { B.next--; B.since += 16; return true; }
    if (d.what == 't') { B.goal = {x + d.to.x, d.to.y}; B.until = now + 9000; hero(B.goal); if (B.next == 1) n = 0; } if (d.what == 's') B.shot = key + "_" + std::to_string(n++) + ".jpg"; if (d.what == 'd') hands({0x44}); if (d.what == 'n') hands({}); if (d.what == 'p') hands({0xba}); if (d.what == 'm') hands({0x50});
    if (d.what == 'e') { if (B.f) fclose(B.f); B.f = nullptr; B.cell++; B.next = 0; B.since = now; } }
  return true;
}

namespace {
struct Measure { bool on = false, playing = false, bend = false, raw = false; DWORD bentAt = 0; FILE* f = nullptr; std::vector<std::pair<int, std::string>> all; size_t k = 0; bool blank = false; int step = 0, frames = 0, tries = 0; DWORD since = 0; float half = 0; Vec2 at; std::string shots; } M;
constexpr uint32_t PINK = 0xffd020c0;
}
/** What a check of editing does to everything: move, turn, mirror and enlarge. */
static void bent(Item& i) { i.pos = i.pos + Vec2{7, 3}; i.scale = i.scale * 1.5f; i.angle += .5f; i.flip = !i.flip; }
/** With x they are changed in the live view first, with y they come changed from the file: both should look the same. */
/** `measure <file> <e or p> [group|name|...]`: how much of each thing shows, by looking at the picture. */
void Editor::measureStart(const std::string& line) {
  std::istringstream w(line); std::string file, how, only; w >> file >> how >> std::ws; std::getline(w, only); only = "|" + only + "|"; Level l; l.name = "Measure"; l.mood.sky = PINK; l.mood.back = 0xff000000; M = {}; M.playing = how == "p"; M.bend = how == "x"; M.raw = how == "x" || how == "y"; int n = 0;
  Item floor = make(*catalog_.named("Enchanted forest"), {}); floor.points = {{{-1480, 1500}}, {{-1460, 1500}}, {{-1460, 1496}}, {{-1480, 1496}}}; l.add(floor); l.add(make(*catalog_.named("Start"), {-1470, 1502}));
  for (auto& e : catalog_.entries()) if (e.tested() && (e.kind == Entry::Object || e.kind == Entry::Scenery) && (only == "||" || only.find("|" + e.name + "|") != std::string::npos || only.find("|" + e.group + "|") != std::string::npos)) {
    bool each = how == "a"; if (each && e.kind != Entry::Scenery) continue;
    for (int q = 0; q < (each ? e.pictures : 1); q++) { Vec2 at{float(n % 20) * 120 - 1200, 1100 - float(n / 20) * 120}; n++; Item i = make(e, at); if (each) i.set("/AtlasIndex", q), i.scale = {1, 1}; if (how == "y") bent(i); if (how == "f") i.flip = true; M.all.push_back({l.add(i).id, e.group + "\t" + e.name + (each ? "#" + std::to_string(q) : "")}); } }
  M.f = fopen(file.c_str(), "wb"); M.shots = file; level_ = kept_ = l; page_ = Page::None; open_ = true; startEditing(); M.on = true;
}
bool Editor::measureFrame(IDirect3DDevice9* dev) {
  if (!M.on) return false; DWORD now = GetTickCount();
  if (M.step == 0) { if (stage_->state() != Stage::Editing) { M.since = now; return true; } if (now - M.since < 2500) return true; if (M.playing) { open_ = false; stage_->play(level_); } M.step = 1; M.since = now; return true; }
  if (M.step == 1) { if (stage_->state() != (M.playing ? Stage::Playing : Stage::Editing)) { M.since = now; return true; } if (now - M.since < 1500) return true; M.step = 2; }
  if (M.k >= M.all.size()) { fclose(M.f); M.on = false; bridge::freeCamera(); logf("measure: over"); return false; }
  const Item& i = *level_.find(M.all[M.k].first);
  auto look = [&](Vec2 c, float half) { M.at = c; M.half = half; M.frames = 0; M.since = now; M.step = 3; };
  if (M.step == 2 && M.bend) { if (!M.bentAt) { bent(*level_.find(M.all[M.k].first)); M.bentAt = now; } if (now - M.bentAt < 500) return true; }
  if (M.step == 2) { M.bentAt = 0; M.tries = 0; M.blank = false; look(i.pos, 12); }
  cam_ = {M.at.x, M.at.y, M.half / bridge::viewSlope()}; bridge::holdCamera(cam_);
  if (M.step != 3 || ++M.frames < 8 || now - M.since < (M.playing ? 900 : M.tries == 1 && M.blank ? 1500 : 160)) return true;
  // what differs from the sky
  static IDirect3DSurface9 *small, *mem; constexpr int N = 540; IDirect3DSurface9* b = nullptr; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b); D3DSURFACE_DESC d; b->GetDesc(&d);
  if (!small) { dev->CreateRenderTarget(N, N, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &small, nullptr); dev->CreateOffscreenPlainSurface(N, N, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, nullptr); }
  LONG h = LONG(d.Height), x0 = (LONG(d.Width) - h) / 2; RECT from{x0, 0, x0 + h, h}; dev->StretchRect(b, &from, small, nullptr, D3DTEXF_LINEAR); b->Release(); dev->GetRenderTargetData(small, mem);
  std::vector<int> across(N), down(N); int seen = 0; D3DLOCKED_RECT r;
  if (SUCCEEDED(mem->LockRect(&r, nullptr, D3DLOCK_READONLY))) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { const uint8_t* p = static_cast<uint8_t*>(r.pBits) + y * r.Pitch + x * 4; if (std::abs(p[0] - int(PINK & 255)) + std::abs(p[1] - int(PINK >> 8 & 255)) + std::abs(p[2] - int(PINK >> 16 & 255)) > 40) { across[size_t(x)]++; down[size_t(y)]++; seen++; } } mem->UnlockRect(); }
  auto span = [&](const std::vector<int>& v, int& lo, int& hi) { lo = 0; hi = N - 1; int few = seen / 300, sum = 0; while (lo < hi && (sum += v[size_t(lo)]) <= few) lo++; sum = 0; while (hi > lo && (sum += v[size_t(hi)]) <= few) hi--; };
  int l0, l1, t0, t1; span(across, l0, l1); span(down, t0, t1); M.tries++;
  if (seen <= 25 && !M.blank) { M.blank = true; M.tries = 1; look(M.at, M.half); return true; } // some take a moment to appear
  bool rim = seen > 25 && (l0 < 3 || t0 < 3 || l1 > N - 4 || t1 > N - 4);
  if (rim && M.half < 45 && M.tries < 6) { look(M.at, M.half * 1.8f); return true; }
  float m = 2 * M.half / N; Vec2 lo{M.at.x + (float(l0) - N / 2) * m, M.at.y - (float(t1 + 1) - N / 2) * m}, hi{M.at.x + (float(l1 + 1) - N / 2) * m, M.at.y - (float(t0) - N / 2) * m};
  if (seen > 25 && !rim && M.tries < 6 && std::max(hi.x - lo.x, hi.y - lo.y) < M.half * .8f && M.half > 1.2f) { look((lo + hi) * .5f, std::max(1.f, std::max(hi.x - lo.x, hi.y - lo.y) * .7f)); return true; }
  lo = under(lo, i.z); hi = under(hi, i.z); Vec2 k = M.raw ? Vec2{1, 1} : i.scale; if (M.raw) { Bounds q = bounds(i); fprintf(M.f, "%.2f %.2f %.2f %.2f\t", q.lo.x - i.pos.x, q.lo.y - i.pos.y, q.hi.x - i.pos.x, q.hi.y - i.pos.y); } if (seen > 25) fprintf(M.f, "%s\t%.3f\t%.3f\t%.3f\t%.3f%s\n", M.all[M.k].second.c_str(), double((lo.x - i.pos.x) / k.x), double((lo.y - i.pos.y) / k.y), double((hi.x - i.pos.x) / k.x), double((hi.y - i.pos.y) / k.y), rim ? "\tCUT" : ""); else fprintf(M.f, "%s\tNOTHING\n", M.all[M.k].second.c_str());
  fflush(M.f); M.k++; M.step = 2; return true;
}
#endif
