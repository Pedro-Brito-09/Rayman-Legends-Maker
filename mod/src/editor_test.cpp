// Test builds obey LevelEditor/test.txt: one command per line, run once, then the file is removed.
#ifdef EDITOR_TEST
int testPad = -1; bool testPlays = false, testKeys[256] = {};
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <cstdio>
#include <deque>
#include <sstream>
#include "editor.h"
struct Meter : IUnknown { virtual HRESULT WINAPI GetPeakValue(float* v) = 0; };  // IAudioMeterInformation, which this compiler only half knows
void Editor::takeShot(IDirect3DDevice9* dev) {
  if (!shot_.empty()) {
    using Save = HRESULT(WINAPI*)(const char*, int, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*);
    static Save save = reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("d3dx9_43.dll"), "D3DXSaveSurfaceToFileA")));
    IDirect3DSurface9* s = nullptr; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s);
    if (save && s) logf("shot %s %08lx", shot_.c_str(), save(shot_.c_str(), 1, s, nullptr, nullptr)); if (s) s->Release(); shot_.clear();
  }
}
static bool watching;
static void watch(IDirect3DDevice9* dev, const char* when) {
  static IDirect3DSurface9 *small, *mem; static std::string seen; IDirect3DSurface9* b = nullptr; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b);
  if (!small) { dev->CreateRenderTarget(8, 8, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &small, nullptr); dev->CreateOffscreenPlainSurface(8, 8, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, nullptr); }
  int sum = 0; if (small && mem && b) { dev->StretchRect(b, nullptr, small, nullptr, D3DTEXF_LINEAR); dev->GetRenderTargetData(small, mem); D3DLOCKED_RECT r; if (SUCCEEDED(mem->LockRect(&r, nullptr, D3DLOCK_READONLY))) { for (int y = 0; y < 8; y++) for (int x = 0; x < 32; x++) sum += static_cast<uint8_t*>(r.pBits)[y * r.Pitch + x]; mem->UnlockRect(); } }
  if (b) b->Release();
  auto* f = static_cast<uint32_t*>(bridge::anything("uifadescreen")); char t[200]; snprintf(t, 200, "%s light %d fade %x%s", when, sum / 256 / 16 * 16, f ? f[3] : 0, bridge::views().c_str()); if (seen != t) { seen = t; logf("%s", t); }
}
void Editor::testCommands(IDirect3DDevice9* dev) {
  if (watching) ::watch(dev, "w");
  static std::deque<std::string> queue; static int hold; static DWORD until, last; DWORD now = GetTickCount();
  if (now - last > 100) {
    last = now; std::wstring file = folder_ + L"\\LevelEditor\\test.txt";
    if (FILE* f = _wfopen(file.c_str(), L"rb")) { std::string all; char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f))) all.append(b, n); fclose(f); DeleteFileW(file.c_str()); std::istringstream lines(all); std::string line; while (std::getline(lines, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); queue.push_back(line); } }
  }
  if (benchFrame(dev) || measureFrame(dev) || monkeyFrame()) return;
  static DWORD runs, seen, hops; static float runTo, stood; static std::string path; // runs to an x, jumps when something is in the way, and tells every place it was at
  if (runs) { auto p = bridge::joined(); testPlays = true; for (bool& k : testKeys) k = false; if (now - seen > 90) { seen = now; char b[40]; snprintf(b, sizeof b, p.empty() ? " gone" : " %.2f/%.2f", p.empty() ? 0 : p[0].x, p.empty() ? 0 : p[0].y); path += b; if (!p.empty()) { if (std::fabs(p[0].x - stood) < .1f && now - hops > 900) hops = now; stood = p[0].x; } if (path.size() > 110) { logf("path%s", path.c_str()); path.clear(); } }
    testKeys[0x44] = true; testKeys[0x4c] = now - hops < 450; if (now > runs || (!p.empty() && p[0].x > runTo)) { testKeys[0x44] = testKeys[0x4c] = false; runs = 0; until = now + 300; logf("path%s", path.c_str()); path.clear(); } else return; }
  static bool going; static float goal; static DWORD late;
  if (going) { // walks the first player to an x
    auto p = bridge::joined(); const float d = p.empty() ? 0 : goal - p[0].x; for (bool& k : testKeys) k = false;
    if (p.empty() || std::fabs(d) < .4f || now > late) { going = false; until = now + 700; logf("walked to %.2f", p.empty() ? 0 : p[0].x); } else { testKeys[d > 0 ? 0x44 : 0x41] = true; testKeys[0x10] = std::fabs(d) > 9; }
    return;
  }
  if (hold > 0) { hold--; return; }
  while (!queue.empty() && now >= until) {
    std::istringstream w(queue.front()); std::string c; w >> c; if (c != "info" && c != "ready" && c != "end" && c != "walk") logf("> %s", queue.front().c_str()); queue.pop_front();
    float x = 0, y = 0; if (c != "end") faking_ = true;
    if (c == "shot") { w >> std::ws; std::getline(w, shot_); return; }
    else if (c == "monkey") { std::string s; std::getline(w, s); monkeyStart(s); return; }
    else if (c == "watch") watching = !watching;
    else if (c == "speed") { w >> x; bridge::speed(x); }
    else if (c == "hold") { bridge::Camera k; if (w >> k.x >> k.y >> k.z) bridge::holdCamera(k); else bridge::freeCamera(); }
    else if (c == "gallery") { // every thing of a group, on shelves
      w >> std::ws; float lift = 0; w >> lift >> std::ws; std::string g; std::getline(w, g); if (!ready()) continue;
      Level l; l.name = "Gallery " + g; l.mood.sky = 0xff6a87a8; int n = 0; const Entry* floor = catalog_.named(g == "Ground" ? "Forge" : "Enchanted forest");
      auto place = [&](const Entry& e, Vec2 at) { Item i = make(e, at); if (i.ground) { i.closed = true; i.points = {{at + Vec2{-4, 6}}, {at + Vec2{4, 6}}, {at + Vec2{4, 1}}, {at + Vec2{-4, 1}}}; } l.add(i); };
      for (auto& e : catalog_.entries()) if (e.group == g) { Vec2 at{float(n % 7) * 13, -float(n / 7) * 13}; if (n % 7 == 0) { Item f = make(*floor, {}); f.points = {{at + Vec2{-7, 0}}, {at + Vec2{85, 0}}, {at + Vec2{85, -2}}, {at + Vec2{-7, -2}}}; l.add(f); } place(e, at + Vec2{0, lift}); n++; }
      place(*catalog_.named("Start"), {-5, 2}); level_ = kept_ = l; page_ = Page::None; open_ = true; cam_ = {39, 6 - float((n - 1) / 7) * 6.5f, 62}; startEditing();
    }
    else if (c == "each") { // every picture of some scenery sets, a row per set: each <between> name|name
      float by = 6; w >> by >> std::ws; std::string t; std::getline(w, t); if (!ready()) continue; std::istringstream names(t); std::string one; Level l; l.name = "Each"; l.mood.sky = 0xff6a87a8; int row = 0;
      l.add(make(*catalog_.named("Start"), {-500, 500})); while (std::getline(names, one, '|')) { if (auto* e = catalog_.named(one.c_str())) for (int k = 0; k < std::max(1, e->pictures); k++) { Item i = make(*e, {float(k) * by, -float(row) * by}); i.z = 0; if (e->kind == Entry::Scenery) i.set("/AtlasIndex", k); l.add(i); } row++; }
      level_ = kept_ = l; page_ = Page::None; open_ = true; startEditing();
    }
    else if (c == "bench") { w >> std::ws; std::string t; std::getline(w, t); if (!ready()) { logf("not ready"); continue; } benchStart(t); return; }
    else if (c == "measure") { w >> std::ws; std::string t; std::getline(w, t); if (!ready()) { logf("not ready"); continue; } measureStart(t); return; }
    else if (c == "pictures") wantPictures_ = true;
    else if (c == "music") { w >> level_.music; }

    else if (c == "recap") { level_.recap.clear(); w >> level_.recap; }
    else if (c == "startat") { w >> x >> y; for (auto& i : level_.items) if (auto* e = catalog_.find(i.ref); e && e->name == "Start") i.pos = {x, y}; }
    else if (c == "scene") { std::string s; w >> s; bridge::stayIn(s); bridge::loadLevel(s); } // any scene of the game, as it is
    else if (c == "prove") { level_.cleared = level_.fingerprint(); level_.time = 42; }
    else if (c == "cost") { logf("cost: %.2f ms on average, %.2f at most, over %d frames", costN_ ? cost_ / costN_ : 0, costMost_, costN_); cost_ = costMost_ = 0; costN_ = 0; }
    else if (c == "meter") { // the loudest the game's own output got since the last time it was asked
      static Meter* m = [] { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); IMMDeviceEnumerator* e = nullptr; IMMDevice* d = nullptr; void* q = nullptr; if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&e))) && SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d))) { IAudioSessionManager* all = nullptr; IAudioSessionControl* own = nullptr; if (SUCCEEDED(d->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&all))) && SUCCEEDED(all->GetAudioSessionControl(nullptr, 0, &own))) own->QueryInterface(GUID{0xc02216f6, 0x8c67, 0x4b5b, {0x9d, 0x00, 0xd0, 0x08, 0xe7, 0x3e, 0x00, 0x64}}, &q); } return static_cast<Meter*>(q); }();
      static int left = 0; static float top = 0; if (!left) { w >> x; left = std::max(1, int(x * 60)); top = 0; } float v = 0; if (m) m->GetPeakValue(&v); top = std::max(top, v); if (--left) { queue.push_front("meter"); return; } logf("meter %.4f, effects volume %.2f, music %d", double(top), double(bridge::effectsVolume()), !bridge::musicMuted());
    }
    else if (c == "noise") { int k = 0; w >> k; sounds_.play(Sound(k)); }
    else if (c == "late") { w >> x; late_ = size_t(x); }
    else if (c == "taken") { // the run so far: how big, how it was recorded, and into which file of the ghosts
      std::string to; w >> to; Replay r = stage_->race.taken(stage_->clock()); LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); std::string s = r.pack(); QueryPerformanceCounter(&b); logf("taken: %.2f s, %u tracks, %u bytes, %.0f a minute, packed in %.1f ms", r.ms / 1000., unsigned(r.tracks.size()), unsigned(s.size()), r.ms ? double(s.size()) * 60000 / r.ms : 0., double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart));
      for (auto& t : r.tracks) logf("  track from %u, %u poses, %u values, costume %08x", t.start, unsigned(t.poses.size()), unsigned(t.knobs.size()), t.costume); if (!to.empty()) keepRun(to, r);
    }
    else if (c == "against") { std::string n, b; size_t most = 4; w >> n >> most; if (!most) most = 4; Replay r; if (Store::read(runFile(n), b) && Replay::unpack(b, r)) { if (r.tracks.size() > most) r.tracks.resize(most); logf("against %u ms", r.ms); raceWith(std::move(r), n); } else logf("no such run"); }
    else if (c == "phantoms") { bridge::logPhantoms(); for (auto& r : stage_->race.rivals()) for (auto& t : r.tracks) { size_t k = size_t(std::max(0., stage_->clock() * Replay::RATE - t.start)); if (k < t.poses.size()) logf("  should be at %.3f %.3f doing %08x", t.poses[k].x, t.poses[k].y, t.poses[k].action); } }
    else if (c == "haul") { auto b = bridge::haul(); auto h = stage_->haul(); logf("haul: the game says %d lums, %d freed; this run %d lums, all %d", b.lums, b.freed, h.lums, h.all); }
    else if (c == "visit") { std::string id; int p = 0; w >> id >> p; if (ready()) { connect(); fetchLevel(id, p != 0); } }
    else if (c == "chosen") { std::string t; for (int i : chosen_) t += " " + std::to_string(i); logf("chosen:%s", t.c_str()); }
    else if (c == "clock") logf("clock %.3f, count %.2f, held %d, pause steps %u, players %u; %s", double(stage_->playTime()), stage_->countdown(), stage_->holding(), bridge::pauseSteps(), unsigned(bridge::players().size()), stage_->waiting().c_str());
    else if (c == "won") { w >> x; if (detail_["id"].str() == level_.online) page_ = Page::Details; finishedOnline(level_.online, x, visitRev_); }
    else if (c == "countplay") { visiting_ = true; play(false); } // as an online level begins; leave it with F2, never finish it
    else if (c == "back") { backToGame(); }
    else if (c == "packget") { std::string id; w >> id; auto& s = market_.state(); std::lock_guard<std::mutex> hold(s.lock); for (auto& o : s.offers) if (o.id == id) getting_.push_back(o); } else if (c == "packdrop") { std::string id; w >> id; market_.drop(id); } else if (c == "market") openAssets();
    else if (c == "whose") { std::string f; w >> f; bridge::whose(f); }
    else if (c == "packs") { std::string t; for (auto& p : catalog_.packs()) t += " " + p.id; auto& s = market_.state(); std::lock_guard<std::mutex> hold(s.lock); logf("PACKS%s | mounted %d offers %u busy %d page %d missing %u | %s", t.c_str(), packsOpen_, unsigned(s.offers.size()), s.working || s.made, int(page_), unsigned(missing(level_).size()), message_.c_str()); }
    else if (c == "open") { w >> std::ws; std::string t; std::getline(w, t); levels_ = store_.list(); for (auto& e : levels_) if (e.name == t && ready()) { openLevel(e.file); break; } }
    else if (c == "sky") { unsigned v = 0, l = 0; w >> std::hex >> v >> l; level_.mood.sky = v | 0xff000000; if (l) level_.mood.light = l | 0xff000000; }
    else if (c == "fx") { std::string k; float v = 0; w >> k >> v; auto& m = level_.mood; if (k == "glow") m.glow = v; if (k == "tv") m.oldTv = v != 0; if (k == "sat") m.saturation = v; if (k == "blur") m.blur = v; }
    else if (c == "watchmusic") bridge::watchMusic();
    else if (c == "again") bridge::musicAgain();
    else if (c == "players") bridge::musicState();
    else if (c == "musicvolume") { w >> x; bridge::musicVolume(x); }
    else if (c == "shift") { std::string n; Vec2 d; w >> n >> d.x >> d.y; for (auto& o : bridge::objects()) if (o.name == n) bridge::move(o.at, o.pos + d, o.z, o.angle); }
    else if (c == "who") { for (auto& o : bridge::objects()) if (o.name == "rayman") logf("rayman at %.2f %.2f", o.pos.x, o.pos.y); }
    else if (c == "states") { for (auto& o : bridge::objects()) if (int id = Cook::idOf(o.name)) if (const Item* i = level_.find(id); i && !i->parent) { std::string t; for (int k : {0xc, 0x10, 0x48, 0x4c, 0x50}) { char b[12]; snprintf(b, 12, " %x", *reinterpret_cast<uint32_t*>(static_cast<char*>(o.at) + k)); t += b; } logf("  %s %s at %.1f %.1f:%s", o.name.c_str(), i->name.c_str(), double(o.pos.x), double(o.pos.y), t.c_str()); } }
    else if (c == "held") { std::map<std::string, Vec2> at; for (auto& o : bridge::objects()) at[o.name] = o.pos; auto spot = [&](const Item& i) { for (const char* e : {"", "g", "s"}) if (auto k = at.find(Cook::liveName(i.id) + e); k != at.end()) return std::optional<Vec2>(k->second); return std::optional<Vec2>(); };
      for (auto& i : level_.items) if (const Item* p = i.parent ? level_.find(i.parent) : nullptr) { auto a = spot(i), b = spot(*p); if (!a || !b) { logf("  %d %s on %s: %s gone", i.id, i.name.c_str(), p->name.c_str(), a ? "parent" : b ? "child" : "both"); continue; } const Vec2 was = i.centre() - p->centre(), is = *a - *b; logf("  %d %s on %s: parent %.2f %.2f child %.2f %.2f apart %.2f was %.2f turned %.0f", i.id, i.name.c_str(), p->name.c_str(), double(b->x), double(b->y), double(a->x), double(a->y), double(is.length()), double(was.length()), double(std::remainder(std::atan2(is.y, is.x) - std::atan2(was.y, was.x), 6.2831853f) * 57.29578f)); } }
    else if (c == "poses") { const float t = float(bridge::runClock()); for (auto& i : level_.items) if (i.motion.kind == Motion::Steps) { const auto p = i.motion.pose(t); bool any = false; for (auto& o : bridge::objects()) for (const char* e : {"", "g", "m"}) if (o.name == Cook::liveName(i.id) + e) { any = true; const Vec2 k = o.scale; logf("pose %.2f %d%s %s: at %.2f %.2f want %.2f %.2f | turn %.1f want %.1f | size %.2f %.2f want %.2f", double(t), i.id, e, i.name.c_str(), double(o.pos.x - i.centre().x), double(o.pos.y - i.centre().y), double(p.at.x), double(p.at.y), double((o.angle - (*e ? 0 : i.angle)) * 57.29578f), double(p.turn), double(k.x), double(k.y), double(p.size)); } if (!any) logf("pose %d is not there", i.id); } }
    else if (c == "bent") { std::string t; char b[120]; for (auto& g : bridge::grounds()) for (auto& o : bridge::objects()) if (o.at == g.at) for (auto& i : level_.items) if (i.motion.shapes() && o.name == Cook::liveName(i.id)) { Vec2 lo = g.points[0], hi = lo; for (Vec2 p : g.points) lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; const auto want = i.motion.pose(float(bridge::runClock())).shape; float top = -1e9f; for (size_t k = 0; k < i.points.size(); k++) top = std::max(top, i.points[k].at.y + (k < want.size() ? want[k].y : 0)); snprintf(b, sizeof b, " %d: %.2f wide %.2f high top %.2f", i.id, double(hi.x - lo.x), double(hi.y - lo.y), double(top)); t += b; } std::string who; for (auto& o : bridge::objects()) if (o.name == "rayman") { snprintf(b, sizeof b, "rayman %.2f %.2f", double(o.pos.x), double(o.pos.y)); who = b; } logf("bent %.2f %s |%s", bridge::runClock(), who.c_str(), t.c_str()); }
    else if (c == "depths") { for (auto& i : level_.items) for (auto& o : bridge::objects()) if (o.name == Cook::liveName(i.id) || o.name == Cook::liveName(i.id) + "g") logf("depth %s %s want %.3f is %.3f%s", o.name.c_str(), i.name.c_str(), double(i.z), double(o.z), std::fabs(o.z - i.z) < .01f ? "" : " WRONG"); }
    else if (c == "movers") { std::string s; char t[60]; for (auto& i : level_.items) if (i.motion.kind) for (auto& o : bridge::objects()) if (o.name == Cook::liveName(i.id) + "m") { snprintf(t, 60, " %d:%.2f,%.2f", i.id, double(o.pos.x - i.centre().x), double(o.pos.y - i.centre().y)); s += t; } for (auto& i : level_.items) if (!i.ground && !i.motion.kind) for (auto& o : bridge::objects()) if (o.name == Cook::liveName(i.id)) { snprintf(t, 60, " | %d:%.2f,%.2f,%.2f", i.id, double(o.pos.x - i.pos.x), double(o.pos.y - i.pos.y), double(o.angle)); s += t; } logf("movers %.3f clock %.3f%s", double(stage_->playTime()), bridge::runClock(), s.c_str()); }
    else if (c == "runat") { w >> x; bridge::runClock(double(x), true); }
    else if (c == "nodes") bridge::nodes();
    else if (c == "view") { // where the game's camera goes for so many frames
      static int left = 0; static bridge::Camera lo, hi; bridge::Camera k = bridge::camera(); if (!left) { w >> x; left = std::max(1, int(x)); lo = hi = k; } lo.x = std::min(lo.x, k.x); lo.y = std::min(lo.y, k.y); lo.z = std::min(lo.z, k.z); hi.x = std::max(hi.x, k.x); hi.y = std::max(hi.y, k.y); hi.z = std::max(hi.z, k.z);
      if (--left) { queue.push_front("view"); return; } logf("view x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f, now %.2f %.2f %.2f", lo.x, hi.x, lo.y, hi.y, lo.z, hi.z, k.x, k.y, k.z);
    }
    else if (c == "walk") { // to the right with D until there
      static bool going; static DWORD began; w >> x; float at = x; for (auto& o : bridge::objects()) if (o.name == "rayman") at = o.pos.x; testPlays = true; if (!going) { going = true; began = now; } bool on = at < x - .4f && now - began < 15000; testKeys[0x44] = on; if (on) { queue.push_front("walk " + std::to_string(x)); return; } going = false; logf("walked to %.2f", at);
    }
    else if (c == "lookat") { // the online level with this id and run files of ours, each 0.4 s behind the one before: looks on
      if (!ready()) { logf("not ready"); continue; } std::string id, f; w >> id; std::vector<Run> runs; while (w >> f) { std::string b; Replay r; if (!Store::read(store_.runs() + std::wstring(f.begin(), f.end()), b) || !Replay::unpack(b, r)) { logf("no run %s", f.c_str()); continue; } for (auto& t : r.tracks) t.start += uint32_t(24 * runs.size()); r.ms += uint32_t(400 * runs.size()); runs.push_back({"Ghost " + std::to_string(runs.size() + 1), r}); }
      connect(); fetchLevel(id, true, runs);
    }
    else if (c == "lookhere") { // the open level with run files of ours
      std::string f; std::vector<Run> runs; while (w >> f) { std::string b; Replay r; if (!Store::read(store_.runs() + std::wstring(f.begin(), f.end()), b) || !Replay::unpack(b, r)) { logf("no run %s", f.c_str()); continue; } runs.push_back({"Ghost", r}); } visiting_ = true; startWatching(runs);
    }
    else if (c == "skipto") { w >> x; watchTo(double(x)); }
    else if (c == "cutghosts") bridge::Phantoms::end(); // as the game does
    else if (c == "hushed") bridge::logHushed();
    else if (c == "looking") { logf("looking %d at %.2f of %.2f, stage %d, with %d, speed %g, paused %d, view %.1f %.1f %.1f", watching_, watchAt_, watching_ ? watchEnd() : 0, int(stage_->state()), watched_, double(watchSpeed_), watchPaused_, double(cam_.x), double(cam_.y), double(cam_.z)); }
    else if (c == "second") { // keys for a second player, 31 hex on: join, menu, back, left, right, up, down, jump, hit. In memory only, the game's settings stay
      int* k = reinterpret_cast<int*>(*reinterpret_cast<char**>(reinterpret_cast<char*>(GetModuleHandleW(nullptr)) + 0xae1674) + 0xcb4); std::string s; for (int i = 0; i < 13; i++) { char b[12]; snprintf(b, 12, " %x", k[i * 4 + 2]); s += b; k[(13 + i) * 4] = 0; k[(13 + i) * 4 + 1] = 0; k[(13 + i) * 4 + 2] = 0x31 + i; k[(13 + i) * 4 + 3] = 0; } logf("first player's keys%s", s.c_str()); }
    else if (c == "spots") { std::string s; char b[40]; for (auto& p : bridge::players()) { snprintf(b, 40, " (%.2f %.2f)", double(p.x), double(p.y)); s += b; } logf("spots%s", s.c_str()); }
    else if (c == "press") { testPlays = true; for (bool& k : testKeys) k = false; std::string k; while (w >> k) testKeys[std::stoi(k, nullptr, 16) & 255] = true; } // keys to hold in the game, none lets go. Also works behind other windows
    else if (c == "end") logf("END");
    else if (c == "real") faking_ = false;
    else if (c == "wait") { w >> x; until = now + DWORD(x * 1000); return; }
    else if (c == "ready") { static DWORD since; if (!since) since = now; if (stage_ && stage_->state() != Stage::Editing && stage_->state() != Stage::Playing && now - since < 20000) { queue.push_front("ready"); hold = 5; return; } if (shooting_ && now - since < 170000) { queue.push_front("ready"); hold = 5; return; } since = 0; }
    else if (c == "key") { std::string k; while (w >> k) { if (k == "ctrl") fake_.ctrl = true; else if (k == "shift") fake_.shift = true; else if (k == "alt") fake_.alt = true; else if (k == "reach") fake_.reach = true; else if (k == "up") fake_.reach = fake_.ctrl = fake_.shift = fake_.alt = false; else fake_.keys.push_back(k.size() == 1 ? k[0] : int(strtol(k.c_str(), nullptr, 16))); } hold = 1; return; }
    else if (c == "type") { w >> std::ws; std::getline(w, fake_.typed); hold = 1; return; }
    else if (c == "wheel") { w >> fake_.wheel; hold = 1; return; }
    else if (c == "at" || c == "click" || c == "down" || c == "up" || c == "dbl" || c == "right") { // places in units of 1/720 of the height, or "w x y" in level metres
      std::string a; if (w >> a) { if (a == "w") { w >> x >> y; Vec2 p = screen({x, y}); x = p.x; y = p.y; } else { x = strtof(a.c_str(), nullptr); w >> y; } fake_.x = x * ui_.s; fake_.y = y * ui_.s; }
      if (c == "click" || c == "dbl") { queue.push_front("up"); queue.push_front("down"); if (c == "dbl") queue.push_front("double"); }
      if (c == "down") fake_.down = fake_.pressed = true; if (c == "up") { fake_.down = false; fake_.released = true; }
      if (c == "right") { fake_.rdown = fake_.rpressed = true; queue.push_front("rup"); }
      hold = 1; return;
    }
    else if (c == "double") fake_.dbl = true;
    else if (c == "rup") { fake_.rdown = false; hold = 1; return; }
    else if (c == "do") { w >> std::ws; std::string t; std::getline(w, t); const Entry* e = catalog_.named(t.c_str()); if (!e) for (auto& k : catalog_.entries()) if (k.name == t) { e = &k; break; } if (e) usePalette(*e); else logf("no such thing"); }
    else if (c == "preset") { w >> std::ws; std::string t; std::getline(w, t); bool found = false; for (auto* v : {&own_}) for (auto& p : *v) if (!found && p.name == t) { found = true; usePreset(p); break; } if (!found) logf("no such preset"); }
    else if (c == "new") { int n = 0; w >> n >> std::ws; std::string t; std::getline(w, t); if (ready()) { open_ = true; newLevel(n, t); } }
    else if (c == "import") { std::string s; w >> s; if (!ready()) continue; open_ = true; import_.open(folder_, {folder_ + L"\\patch_PC.ipk", s, "", true}); importing_ = true; }
    else if (c == "imported") { bool done; { auto& s = import_.state(); std::lock_guard g(s.lock); done = s.done; if (done) logf("import: %d objects, %d ground %s", s.report.objects, s.report.grounds, s.error.c_str()); } if (done) openImport(); else { queue.push_front("imported"); hold = 5; return; } }
    else if (c == "page") { int n = 0; w >> n; page_ = Page(n); levels_ = store_.list(); }
    else if (c == "group") { w >> std::ws; std::getline(w, group_); }
    else if (c == "cam") { w >> cam_.x >> cam_.y >> cam_.z; }
    else if (c == "grow") { int id = 0; float x = 1, y = 1; w >> id >> x >> y; if (Item* i = level_.find(id)) resize(*i, {x, y}); }
    else if (c == "dress") { int id = 0; w >> id; dress(id); for (int k : dressed_[id]) if (Item* i = level_.find(k)) logf("dressed %d with %d: %s z %.2f", id, k, catalog_.find(i->ref)->name.c_str(), i->z); }
    else if (c == "picked") { std::string t; for (int k : chosen_) t += " " + std::to_string(k); logf("picked%s", t.c_str()); Vec2 at = world(ui_.in.x, ui_.in.y); for (auto& i : level_.items) if (!i.ground) { float size = 0; const bool hit = hits(i, at, size); const Box b = box(i); if (hit || i.name == "Snow") logf("  %s hit %d size %g box %.1f %.1f half %.1f %.1f room %d hover %d name %d", i.name.c_str(), hit, double(size), double(b.at.x), double(b.at.y), double(b.half.x), double(b.half.y), room_, hover_, nameAt()); } }
    else if (c == "pick") { Vec2 p; w >> p.x >> p.y; LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); const int id = pick(p, false); QueryPerformanceCounter(&b); const Item* i = level_.find(id); logf("pick %.1f %.1f: %d %s, %.3f ms", double(p.x), double(p.y), id, i ? i->name.c_str() : "nothing", double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart)); }
    else if (c == "clickat") { Vec2 p; w >> p.x >> p.y; p = screen(p, 0); logf("spot %.0f %.0f", double(p.x), double(p.y)); }
    else if (c == "drawn") { // what covers a grid of points around the selection: # its picture, + only its box
      const Item* i = only(); if (i) { const Bounds b = bounds(*i); const Box b_ = box(*i); const Vec2 m = (b.lo + b.hi) * .5f, h = (b.hi - b.lo) * .7f + Vec2{1, 1}; logf("drawn %d %s", i->id, i->name.c_str()); for (int y = 0; y < 21; y++) { std::string t; for (int x = 0; x < 70; x++) { const Vec2 p{m.x + h.x * (float(x) / 34.5f - 1), m.y - h.y * (float(y) / 10 - 1)}; float size = 0; const bool hit = hits(*i, p, size); t += i->ground ? shows(*i, b_, p, .02f) == 1 ? '#' : hit ? '+' : '.' : hit ? size < LOOSE || size >= VAST ? '#' : '+' : '.'; } logf("  %s", t.c_str()); } } }
    else if (c == "sel") { int id = 0; w >> id; select(id, false); }
    else if (c == "set") { std::string k; w >> k; Item* i = only(); if (i) { if (k == "motion") { w >> i->motion.kind >> i->motion.to.x >> i->motion.to.y >> i->motion.seconds >> i->motion.offset >> i->motion.waits; } else if (k == "at") { w >> i->pos.x >> i->pos.y; } else if (k == "parent") { w >> i->parent >> i->leaves; } else if (k == "link") { int id = 0; w >> id; i->links.push_back(id); } else { w >> x; i->set(k, x); } } }
    else if (c == "items") for (auto& i : level_.items) { Vec2 a{}, b{}; bool ok = stage_->box(i, a, b); logf("item %d %s%s at %.2f %.2f points %u live %d middle %.2f %.2f half %.2f %.2f", i.id, i.name.c_str(), selected(i.id) ? " [selected]" : "", i.centre().x, i.centre().y, unsigned(i.points.size()), ok, a.x, a.y, b.x, b.y); }
    else if (c == "count") { int spawned = 0; for (auto& o : bridge::objects()) spawned += o.piece != nullptr; logf("count: %u objects, %d added", unsigned(bridge::objects().size()), spawned); }
    else if (c == "info") logf("state %d open %d page %d tool %d items %u undo %u cam %g %g %g level %s message '%s'", int(stage_ ? stage_->state() : 0), open_, int(page_), int(tool_), unsigned(level_.items.size()), unsigned(undo_.size()), cam_.x, cam_.y, cam_.z, bridge::level().c_str(), message_.c_str());
    else if (c == "list") { std::string f; w >> f; for (auto& o : bridge::objects()) if (f.empty() || o.name.find(f) != std::string::npos) logf("object %d '%s' at %.2f %.2f z %.2f angle %.2f scale %.2f %.2f flip %d box %.1f %.1f %.1f %.1f", int(o.kind), o.name.c_str(), o.pos.x, o.pos.y, o.z, o.angle, o.scale.x, o.scale.y, o.flip, o.lo.x, o.lo.y, o.hi.x, o.hi.y); }
    else if (c == "cast") bridge::logCast();
    else if (c == "hang") { std::string id, file, name; w >> id >> file >> std::ws; std::getline(w, name); std::string b; store_.read(folder_ + L"\\LevelEditor\\" + std::wstring(file.begin(), file.end()), b); hangUp(Value::object({{"id", id}, {"name", name}, {"author", "Tester"}, {"pic", file}}), b); }
    else if (c == "walkto") { w >> goal; going = testPlays = true; late = now + 25000; return; }
    else if (c == "pad") { std::string k; w >> k; testPad = k.empty() ? -1 : std::stoi(k, nullptr, 16); }
    else if (c == "free") { testPlays = faking_ = false; testPad = -1; } // gives the keyboard and the mouse back
    else if (c == "forms") bridge::tellForms();
    else if (c == "form") { int n; w >> n; bridge::tryForm(n); }
    else if (c == "me") { auto p = bridge::joined(); logf("player at %.2f %.2f, camera at %.2f", p.empty() ? 0 : p[0].x, p.empty() ? 0 : p[0].y, bridge::camera().x); }
    else if (c == "goto") { std::string id; w >> id; gallery_.comeBackTo(id); }
    else if (c == "unhang") { std::string id; w >> id; takeDown(id); }
    else if (c == "failnext") { Stage::failNext = true; }
    else if (c == "slowpc") { w >> Stage::slowPc; }
    else if (c == "comeback") { w >> x >> y; hubs_.push_back({level_, 0, false, false, {x, y}}); backToHub(); } // as after a level under a hub
    else if (c == "run") { w >> runTo >> x; runs = now + DWORD(x * 1000); hops = 0; return; }
    else if (c == "warp") { w >> x >> y; bridge::park({x, y}); }
    else if (c == "wide") { std::string f; w >> f; for (auto& o : bridge::everything()) if (f.empty() || o.name.find(f) != std::string::npos) { std::string in; for (auto& p : bridge::everything()) if (p.at == o.piece) in = p.name; logf("wide %d '%s' in '%s' at %.2f %.2f z %.2f angle %.2f flip %d on %d box %.1f %.1f %.1f %.1f", int(o.kind), o.name.c_str(), in.c_str(), o.pos.x, o.pos.y, o.z, o.angle, o.flip, o.on, o.lo.x, o.lo.y, o.hi.x, o.hi.y); } }
    else if (c == "load") { std::string p; w >> p; bridge::loadLevel(p); }
    else logf("unknown command");
  }
}
#endif
