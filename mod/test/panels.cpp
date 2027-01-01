// Draws the editor's own panels in a hidden window, without the game, and tries them with a made-up mouse. See panels.mjs.
#include <fstream>
#include <sstream>
#define private public
#include "../src/editor.h"
#include "../src/sign.h"
#undef private
#include <cstdarg>
void logf(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); }
namespace bridge { // a game in which nothing happens
void mayBeLost(bool) {} bool lost() { return false; }
void runClock(double, bool) {} void endRunClock() {}
std::vector<std::pair<std::string, Vec2>> cast() { return {}; } bool supported() { return true; } bool started() { return true; } bool install() { return true; } Camera camera() { return {}; } float viewSlope() { return .5773f; } float viewAspect() { return 1.78f; } int activeViews() { return 1; } void holdCamera(const Camera&) {} void freeCamera() {}
void still(bool) {} void noPauseMenu(bool) {} void minds() {} bool gifts() { return true; } bool cheers() { return true; } void murphyLeaves() {} void pace(float) {} void hush(bool, bool) {} void park(Vec2) {} float slowest = 0; void loadLevel(const std::string&) {} void stayIn(const std::string&) {} void recap(const char*) {} bool leftLevel() { return false; } void goals(int, int, int, int) {} bool gaveUp() { return false; } Teensies teensies() { return {}; } Haul haul() { return {}; } bool restarting() { return false; } Exit exits() { return Exit::None; } bool musicMuted() { return false; } float effectsVolume() { return 0; } void allowSaving(bool) {} bool saveLoaded() { return true; } bool reloadSave() { return false; } Title title() { return Title::No; } void pressContinue() {} unsigned loads() { return 0; } const std::string& level() { static std::string s; return s; }
void swapFiles(std::string (*)(const std::string&)) {}
void onPause(bool (*)(uint32_t)) {}
void onPainting(void (*)(const char*, bool)) {}
bool givePicture(const char*, const char*) { return true; }
bool paused() { return false; } bool openPacks(const std::vector<std::string>&) { return true; } void keepFiles(bool) {} void startsHere() {}
std::vector<Vec2> players() { return {}; }
bool Phantoms::shadowed() { return false; }
bool Phantoms::playing() { return true; }
unsigned pauseSteps() { return 0; }
void songs(std::vector<SongSpot>) {}
std::vector<Runner> runners() { return {}; } bool Phantoms::begin() { return true; } bool Phantoms::add(const Track&) { return true; } void Phantoms::show(int, const Track&, double) {} bool Phantoms::end() { return true; }
bool setPicture(void*, unsigned) { return true; } std::vector<Object> objects() { return {}; } std::vector<Object> everything() { return {}; } std::vector<void*> spawned(const std::string&) { return {}; } void move(void*, Vec2, float, float) {} void banish(void*, bool) {} std::vector<Vec2> joined() { return {}; } int rankZone(void*, unsigned) { return -1; } double runClock() { return 0; } void setScale(void*, Vec2) {} void setFlip(void*, bool) {} void remove(void*) {} void* spawn(const std::string&) { return nullptr; }
std::vector<Ground> grounds() { return {}; } int covers(void*, Vec2, float, bool (*)(const std::string&, Vec2)) { return -1; } bool setPoints(void*, const std::vector<Vec2>&) { return true; } bool reshape(void*, std::vector<Vec2>, bool) { return true; } void moveDepth(void*, float) {}
}
int wmain(int argc, wchar_t** argv) {
  if (argc < 4) return 1; // the game's folder, a script, a folder for the pictures
  const int W = getenv("PANELS_W") ? atoi(getenv("PANELS_W")) : 1920, H = getenv("PANELS_H") ? atoi(getenv("PANELS_H")) : 1080;
  HWND w = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, W, H, nullptr, nullptr, nullptr, nullptr);
  D3DPRESENT_PARAMETERS p{}; p.Windowed = 1; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.BackBufferWidth = W; p.BackBufferHeight = H; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.hDeviceWindow = w;
  IDirect3DDevice9* dev = nullptr; IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
  if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &p, &dev))) { puts("no device"); return 1; }
  auto save = reinterpret_cast<HRESULT(WINAPI*)(LPCWSTR, int, IDirect3DSurface9*, const void*, const void*)>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryA("d3dx9_43.dll"), "D3DXSaveSurfaceToFileW")));
  static Editor e(argv[1]); if (!e.catalog_.open(argv[1])) { puts("no archive"); return 1; } e.page_ = Editor::Page::None; e.cam_ = {0, 0, 30}; e.settings_ = Value::object(); e.dirty_ = false;
  Input in; bool mood = false, full = false; int bad = 0;
  auto frame = [&](const wchar_t* shot) {
    dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff3a5a88, 1, 0); if (!e.gfx_.begin(dev)) { puts("cannot draw"); bad++; return; } e.ui_.begin(in, 1 / 60.f);
    if (e.watching_) { e.watchStep(1 / 60.f); e.watchBar(); e.ui_.rest(); }
    else if (full) { e.online_.poll(); e.mindPacks(); e.open_ = true; e.overlay(); e.topBar(); if (e.page_ == Editor::Page::None) { e.palette(); if (!e.chosen_.empty()) e.inspector(); if (e.gridList_) e.gridList(); if (e.timed()) e.timeline(); else e.reel_ = {}; } else e.gridList_ = false; e.statusBar(); e.pages(); if (e.page_ == Editor::Page::None) e.mouse(); e.toast(1 / 60.f); }
    else { e.overlay(); if (mood) { Rect r{e.ui_.w() - 330, 54, 324, 624}; e.ui_.panel(r); e.moodPage(r); } else e.inspector(); e.statusBar(); }
    e.carry(); if (!e.ui_.in.down && !e.ui_.typing()) e.remember();
    e.ui_.end(); e.gfx_.end(); in.pressed = in.released = false; in.wheel = 0; in.keys.clear(); in.typed.clear();
    if (shot) { IDirect3DSurface9* b; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b); printf("%ls %s\n", shot, save && SUCCEEDED(save(shot, 1, b, nullptr, nullptr)) ? "saved" : "failed"); b->Release(); }
  };
  auto frames = [&](int n) { while (n--) frame(nullptr); };
  FILE* f = _wfopen(argv[2], L"rb"); if (!f) return 1; std::string all; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f))) all.append(buf, n); fclose(f);
  std::istringstream lines(all); std::string line; float s = H / 720.f;
  while (std::getline(lines, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back(); std::istringstream q(line); std::string c; q >> c; if (c.empty() || c[0] == '/') continue;
    std::string rest; float x = 0, y = 0;
    if (c == "clear") { e.level_ = e.kept_ = Level{}; e.undo_.clear(); e.chosen_.clear(); mood = false; }
    else if (c == "add") { q >> x >> y >> std::ws; std::getline(q, rest); const Entry* t = e.catalog_.named(rest.c_str()); if (!t) { for (auto& k : e.catalog_.entries()) if (k.file.find(rest) != std::string::npos) t = &k; } if (!t) { printf("no thing %s\n", rest.c_str()); bad++; continue; } Item i = e.make(*t, {x, y}); if (i.ground) i.points = {{{x, y}}, {{x + 8, y}}, {{x + 8, y - 4}}, {{x, y - 4}}}; e.numberTeensies({e.level_.add(i).id}); e.chosen_ = {e.level_.items.back().id}; e.kept_ = e.level_; e.point_ = -1; e.ui_.scrollTo("inspect", 0); frames(40); }
    else if (c == "press") { int k; std::string with; q >> k >> with; auto was = e.stage_->state_; e.stage_->state_ = Stage::Editing; e.ui_.in.keys = {k}; e.ui_.in.ctrl = with == "ctrl"; e.keys(); e.ui_.in.keys.clear(); e.ui_.in.ctrl = false; e.carry(); e.remember(); e.stage_->state_ = was; frames(10); } // through the keys of the editor, needs full
    else if (c == "sheet") { // one picture as large as fits
      q >> rest; std::string p; q >> p; dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff3a5a88, 1, 0); e.gfx_.begin(dev); const Texture& t = e.gfx_.texture(p); const float k = 1080.f / std::max(1.f, float(std::max(t.w, t.h))); e.gfx_.image(t, {0, 0, float(t.w) * k, float(t.h) * k}, {0, 0, t.w, t.h}); e.gfx_.end(); IDirect3DSurface9* b; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b); save((std::wstring(argv[3]) + L"\\" + std::wstring(rest.begin(), rest.end()) + L".jpg").c_str(), 1, b, nullptr, nullptr); b->Release(); }
    else if (c == "pictures") { // pictures of the game by path, side by side, into one shot
      q >> rest; dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff3a5a88, 1, 0); e.gfx_.begin(dev); std::string p; float px = 10, py = 10; while (q >> p) { const Texture& t = e.gfx_.texture(p); float k = 300.f / std::max(1.f, std::max(float(t.w), float(t.h))); e.gfx_.image(t, {px, py, float(t.w) * k, float(t.h) * k}, {0, 0, t.w, t.h}); printf("%s %d x %d\n", p.c_str(), int(t.w), int(t.h)); if ((px += 310) > float(W) - 300) px = 10, py += 310; }
      e.gfx_.end(); IDirect3DSurface9* b; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b); save((std::wstring(argv[3]) + L"\\" + std::wstring(rest.begin(), rest.end()) + L".jpg").c_str(), 1, b, nullptr, nullptr); b->Release();
    }
    else if (c == "counter") { int a, b; float hop = 0; q >> a >> b >> hop; auto old = e.ui_.w(); (void)old; e.gfx_.begin(dev); e.ui_.begin(in, 1 / 60.f); e.teensyCount(a, b, 1, hop); e.ui_.end(); e.gfx_.end(); IDirect3DSurface9* t; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &t); save((std::wstring(argv[3]) + L"\\counter.jpg").c_str(), 1, t, nullptr, nullptr); t->Release(); }
    else if (c == "listing") { std::string t; std::getline(q, t); Value::parse(t, e.listed_); e.listNote_.clear(); }
    else if (c == "accounts") { e.accounts_ = true; e.who_ = "Somebody"; }
    else if (c == "guest") { e.guest_ = true; e.page_ = Editor::Page::None; }
    else if (c == "teensies") { int k; q >> k; e.roomFor(k); }
    else if (c == "hold") { q >> in.reach; frames(5); }
    else if (c == "lock") { int id; q >> id; e.level_.find(id)->locked = true; }
    else if (c == "shown") { Level l; const bool on = e.previewed(l); printf("shown %.3f:", double(e.reel_.at)); if (!on) printf(" at rest"); else for (auto& p : l.find(e.chosen_[0])->points) printf(" %.2f,%.2f", double(p.at.x), double(p.at.y)); puts(""); }
    else if (c == "reel") { printf("reel %.3f going %d span %.2f from %.2f mine %d\n", double(e.reel_.at), e.reel_.going, double(e.reel_.span), double(e.reel_.from), e.reel_.mine); }
    else if (c == "shift") { q >> in.shift; }
    else if (c == "load") { std::string p, why; q >> p; std::ifstream f(p, std::ios::binary); std::string t((std::istreambuf_iterator<char>(f)), {}); Level l; if (l.load(t, why)) e.level_ = l; else printf("load: %s\n", why.c_str()); }
    else if (c == "steps") { for (auto& i : e.level_.items) if (i.motion.kind == Motion::Steps) { printf("steps %d after %d open %d round %.2f:", i.id, i.motion.after, e.stride_ + 1, double(i.motion.length())); for (auto& s : i.motion.steps) printf(" [%d %.2f,%.2f %.2fs t%.0f z%.2f %.2f %.2f]", s.kind, double(s.to.x), double(s.to.y), double(s.seconds), double(s.turn), double(s.size), double(s.in), double(s.out)); Level l; std::string why; const bool ok = l.load(e.level_.save(), why); for (auto& s : i.motion.steps) if (!s.shape.empty()) { printf(" {"); for (Vec2 v : s.shape) printf("%.2f,%.2f ", double(v.x), double(v.y)); printf("}"); } printf(" base %.2f,%.2f a%.2f n%d%s", double(i.centre().x), double(i.centre().y), double(i.angle), int(i.points.size()), e.reel_.start ? " START" : ""); printf(" %s\n", ok && l.items == e.level_.items ? "kept" : "LOST"); } }
    else if (c == "dragw") { Vec2 a, b; q >> a.x >> a.y >> b.x >> b.y; for (int k = 0; k < 12; k++) { Vec2 p = e.screen(a + (b - a) * (float(std::clamp(k - 1, 0, 10)) / 10)); in.x = p.x * s; in.y = p.y * s; in.down = true; in.pressed = k == 1; if (!k) in.down = false; frames(1); } in.down = in.pressed = false; in.released = true; frames(20); }
    else if (c == "dblw") { q >> x >> y; Vec2 p = e.screen({x, y}); in.x = p.x * s; in.y = p.y * s; frames(2); in.down = in.pressed = true; frames(1); in.down = false; frames(2); in.down = in.pressed = in.dbl = true; frames(1); in.dbl = false; frames(1); in.down = false; frames(10); }
    else if (c == "wheel") { q >> in.x >> in.y >> in.wheel; in.x *= s; in.y *= s; frames(1); in.wheel = 0; frames(30); }
    else if (c == "veiled") { printf("chosen"); for (int id : e.chosen_) printf(" %d", id); printf(" | hidden"); for (auto& i : e.level_.items) if (e.tucked(i)) printf(" %d", i.id); printf(" | locked"); for (auto& i : e.level_.items) if (i.locked) printf(" %d", i.id); printf(" | folded"); for (int id : e.folded_) printf(" %d", id); puts(""); }
    else if (c == "chosen") { printf("chosen"); for (int id : e.chosen_) printf(" %d", id); puts(""); }
    else if (c == "sizes") { // drags the lower right corner of every kind of trigger, plain, turned, flipped, tiny and large: the corner follows and the upper left one stays
      const auto had = e.grips_; e.grips_ = Editor::Grips::Usual; const float zoom = e.cam_.z; int done = 0; for (auto& k : e.catalog_.entries()) if (k.area && (k.family || k.uses > 30)) for (int way = 0; way < 6; way++) {
        e.level_.items.clear(); Item n = e.make(k, {3, 2}); if (n.scale.x > 6) n.scale = {5, 4}; if (way == 1) n.angle = .6f; if (way == 2) n.flip = true; if (way == 3) n.scale = {.4f, .3f}; if (way == 4) n.scale = {9, 2}; if (way == 5) n.scale = {6, 6}; const int id = e.level_.add(n).id; e.chosen_ = {id}; e.cam_.x = 3; e.cam_.y = 2; frames(2);
        auto was = e.box(*e.level_.find(id)); const Vec2 from = was.point(1, -1), by = way == 5 ? Vec2{-4, 5} : Vec2{2.5f, -1.5f}; for (int t = 0; t < 8; t++) { Vec2 p = e.screen(from + by * (float(std::clamp(t - 1, 0, 6)) / 6)); in.x = p.x * s; in.y = p.y * s; in.down = t > 0; in.pressed = t == 1; frames(1); } in.down = false; in.released = true; frames(2);
        auto now = e.box(*e.level_.find(id)); const float slip = (now.point(1, -1) - from - by).length(), stay = (now.point(-1, 1) - was.point(-1, 1)).length(); done++; if (slip > .06f || stay > .02f) { bad++; printf("sizes: %s, way %d: the corner is %.2f off, the other moved %.2f\n", k.name.c_str(), way, double(slip), double(stay)); } }
      e.grips_ = had; e.cam_.z = zoom; printf("sizes: %d corners dragged\n", done); }
    else if (c == "sel") { int id; q >> id; e.chosen_ = {id}; frames(40); }
    else if (c == "point") q >> e.point_;
    else if (c == "motion") { auto& m = e.level_.items.back().motion; q >> m.kind >> m.to.x >> m.to.y >> m.seconds >> m.offset >> m.waits; }
    else if (c == "link") { int a, b; q >> a >> b; e.level_.find(a)->links.push_back(b); }
    else if (c == "mood") { mood = true; frames(40); }
    else if (c == "over") { q >> x >> y; printf("over %g %g: takes %d;", double(x), double(y), e.pick({x, y}, false)); for (auto& i : e.level_.items) { float size = 0; if (e.hits(i, {x, y}, size)) printf(" %d %s %s", i.id, i.name.c_str(), size >= Editor::VAST ? "large" : size >= Editor::ROOM ? "zone" : size >= Editor::LOOSE ? "box" : "picture"); } puts(""); }
    else if (c == "map") { int id = 0; float wide = 1; q >> id >> wide; const Item* i = e.level_.find(id); if (!i) continue; const Editor::Bounds b = e.bounds(*i); const Vec2 m = (b.lo + b.hi) * .5f, h = (b.hi - b.lo) * (.75f * wide); printf("map %s %.1f x %.1f\n", i->name.c_str(), double(h.x * 2), double(h.y * 2)); for (int r = 0; r < 21; r++) { std::string t; for (int k = 0; k < 50; k++) { float size = 0; const Vec2 p{m.x + h.x * (float(k) / 24.5f - 1), m.y - h.y * (float(r) / 10 - 1)}; const bool hit = e.hits(*i, p, size); t += !hit ? '.' : size < Editor::LOOSE ? '#' : '+'; } puts(t.c_str()); } }
    else if (c == "at") { q >> in.x >> in.y; in.x *= s; in.y *= s; frames(20); }
    else if (c == "click" || c == "clickw") { q >> in.x >> in.y; if (c == "clickw") { Vec2 p = e.screen({in.x, in.y}); in.x = p.x; in.y = p.y; } in.x *= s; in.y *= s; frames(2); in.down = in.pressed = true; frames(2); in.down = false; in.released = true; frames(30); }
    else if (c == "rclick") { q >> in.x >> in.y; in.x *= s; in.y *= s; frames(2); in.rdown = in.rpressed = true; frames(1); in.rdown = in.rpressed = false; frames(20); }
    else if (c == "drag") { q >> in.x >> in.y >> x >> y; in.x *= s; in.y *= s; frames(2); in.down = in.pressed = true; frames(2); for (int k = 0; k < 10; k++) { in.x += (x * s - in.x) / float(10 - k); in.y += (y * s - in.y) / float(10 - k); frames(1); } in.down = false; in.released = true; frames(30); }
    else if (c == "push") { std::string id; q >> id; auto p = e.ui_.spots.find(id); if (p == e.ui_.spots.end()) { printf("no button %s\n", id.c_str()); continue; } const Rect r = p->second; in.x = (r.x + r.w / 2) * s; in.y = (r.y + r.h / 2) * s; frames(2); in.down = in.pressed = true; frames(2); in.down = false; in.released = true; frames(30); }
    else if (c == "marks") { q >> rest; if (auto* r = e.catalog_.recipe(e.level_.items.back().ref)) for (auto& [k, m] : r->parts.marks) if (k.find(rest) != std::string::npos) { const Value* v = e.catalog_.stock(e.level_.items.back().ref, "~" + k); printf("mark %s %s\n", k.c_str(), v ? v->dump().c_str() : "?"); } }
    else if (c == "linked") { q >> e.who_; e.accounts_ = true; }
    else if (c == "talk") printf("talk: %d \"%s\" of %d\n", int(e.said_["comments"].items().size()), e.saidText_.c_str(), e.detail_["comments"].i());
    else if (c == "typing") { q >> std::ws; std::getline(q, in.typed); frames(20); }
    else if (c == "type") { q >> std::ws; std::getline(q, in.typed); frames(1); in.keys = {VK_RETURN}; frames(20); }
    else if (c == "olds") { q >> x; e.older_.clear(); FILETIME t; GetSystemTimeAsFileTime(&t); for (int k = 1; k < 5; k++) { Store::Entry o; o.time = (uint64_t(t.dwHighDateTime) << 32 | t.dwLowDateTime) - uint64_t(k) * 1500000000; e.older_.push_back(o); } e.ui_.scrollTo("about", x); frames(40); }
    else if (c == "scroll") { q >> x; e.ui_.scrollTo(mood ? "mood" : "inspect", x); frames(20); }
    else if (c == "all") { q >> e.showSettings_; frames(30); }
    else if (c == "server") { std::string to, me; q >> to >> me; e.settings_.at("server") = to; e.settings_.at("id") = me; e.goBrowse(); for (int k = 0; k < 40; k++) { Sleep(20); frames(2); } } // a level server on this PC, and who to be
    else if (c == "key") { int k; q >> k; in.keys = {k}; frames(1); in.keys.clear(); frames(40); }
    else if (c == "account") { std::string t; q >> e.who_ >> t; e.online_.signIn(t); }
    else if (c == "look") { // looks on at made-up runs that go to the right and jump: how many
      int k; q >> k; std::vector<Editor::Run> runs; for (int j = 0; j < k; j++) { Replay r; r.ms = uint32_t(20000 + j * 1500); Track t; for (uint32_t i = 0; i < r.ms * 60 / 1000; i++) { Pose60 p; p.x = float(i) * (.12f - float(j) * .012f); p.y = std::fabs(std::sin(float(i) * .05f + float(j))) * 3; t.poses.push_back(p); } r.tracks.push_back(t); runs.push_back({j ? "Player " + std::to_string(j) : "", r}); }
      e.page_ = Editor::Page::None; e.open_ = false; e.stage_->state_ = Stage::Playing; e.raceNobody(); for (auto& r : runs) e.raceWith(r.run, r.name); e.watching_ = true; e.watchAt_ = 0; e.watchRuns_ = e.watchPaused_ = e.watchOff_ = false; e.watched_ = 0; frames(60);
    }
    else if (c == "looking") printf("looking %d at %.2f of %.2f, with %d, speed %g, paused %d, skipped %d, view %.1f %.1f\n", e.watching_, e.watchAt_, e.watchEnd(), e.watched_, double(e.watchSpeed_), e.watchPaused_, e.watchOff_, double(e.cam_.x), double(e.cam_.y));
    else if (c == "ticked") { printf("ticked"); for (auto& t : e.ticked_) printf(" %s/%d", t.who.c_str(), int(t.list)); puts(""); }
    else if (c == "racing") { e.connect(); e.pick_ = e.ticked_; e.chooseRival(e.detail_["id"].str()); for (int k = 0; k < 60; k++) { Sleep(20); frames(2); } for (auto& r : e.racing_) printf("racing '%s' %u\n", r.name.c_str(), r.ms); printf("said: %s; after 42 s%s\n", e.message_.c_str(), e.beaten(42).c_str()); }
    else if (c == "dirty") e.dirty_ = true;
    else if (c == "finish") { q >> x; Replay run; Track t; t.knobs = {{1, false}, {2, true}}; for (int k = 0; k < int(x * 60); k++) { Pose60 p; p.x = float(k) * .1f; p.knobs = {0x3f800000, uint32_t(k / 9)}; t.poses.push_back(p); } run.ms = uint32_t(std::llround(double(x) * 1000)); run.tracks = {t}; Stage::Haul h; int whole = 0; if (q >> h.lums >> whole) h.all = whole; else h.lums = -1; e.finishedOnline(e.detail_["id"].str(), x, 0, run, h); frames(40); }
    else if (c == "picks") { q >> std::ws; std::getline(q, rest); e.settings_.at("pickFolder") = rest; } // where the file picker starts
    else if (c == "pickrace") e.pick_ = {{e.me_, "", e.list_}}; // as Race on one's own row of the open list
    else if (c == "rival") { e.connect(); e.chooseRival(e.detail_["id"].str()); for (int k = 0; k < 40; k++) { Sleep(20); frames(2); } if (e.racing_.empty()) puts("rival nobody"); for (size_t k = 0; k < e.racing_.size(); k++) printf("rival '%s' %u ms, %u tracks\n", e.racing_[k].name.c_str(), e.racing_[k].ms, unsigned(e.stage_->race.rivals()[k].tracks.size())); }
    else if (c == "wall") { std::string to; q >> to; if (!to.empty()) e.gallery_.install(std::wstring(to.begin(), to.end())); for (int k = 0; k < 40; k++) { Sleep(20); frames(2); } printf("wall:"); for (auto& w : e.gallery_.works()) printf(" [%s '%s' by %s, %s%s]", w.id.c_str(), w.name.c_str(), w.by.c_str(), w.key.c_str(), GetFileAttributesW(e.wallFile(w.key).c_str()) == INVALID_FILE_ATTRIBUTES ? ", no picture" : ""); printf(" %s\n", e.message_.c_str()); } // the levels that hang in the gallery; first with a folder to keep them in
    else if (c == "visit" || c == "left" || c == "late") { // opens the page of a level; leaves one that was played from the list; hears of a finished one, all by number
      std::string id; q >> id; Value l = Value::object({{"id", id}, {"name", "Level " + id}, {"author", "x"}, {"rev", 1}}); if (c == "visit") e.openDetails(l); else if (c == "late") e.fetchTimes(id); else { e.detail_ = l; e.level_.online = id; e.visiting_ = true; e.endVisit(); } frames(1); }
    else if (c == "board") printf("page %s shows %s\n", e.detail_["id"].str().c_str(), e.times_.isNull() ? "nothing" : e.times_["times"].items().empty() ? "nobody" : e.times_["times"].items()[0]["name"].str().c_str());
    else if (c == "times") { std::string t; std::getline(q, t); Value::parse(t, e.times_); e.timesOf_ = e.detail_["id"].str(); e.timesNote_.clear(); e.accounts_ = e.categories_ = e.ghosts_ = true; frames(60); } // what the server would say
    else if (c == "version") printf("version %d\n", e.version_);
    else if (c == "market") { q >> std::ws; std::getline(q, rest); e.folder_ = std::wstring(rest.begin(), rest.end()); SetCurrentDirectoryW(e.folder_.c_str()); e.market_.game_ = e.folder_; e.catalog_.openPacks(e.folder_); } // a folder with a pretend GitHub in LevelEditor\market
    else if (c == "needs") { int k; q >> k; std::vector<std::string> m = e.missing(e.level_); printf("needs"); for (auto& t : m) printf(" %s", t.c_str()); puts(""); e.askPacks(m, [] { puts("goes on"); }, k); frames(60); }
    else if (c == "packs") { printf("packs"); for (auto& p : e.catalog_.packs()) printf(" %s/%u%s", p.id.c_str(), unsigned(p.things.size()), p.own ? "/own" : ""); printf(" | page %d | %s | share: %s\n", int(e.page_), e.message_.c_str(), e.ownAssets().c_str()); }
    else if (c == "allset") { q >> e.settingSearch_; e.showSettings_ = true; frames(20); e.ui_.scrollTo("inspect", 9999); frames(60); }
    else if (c == "overdue") { q >> x; e.level_.items[0].pos.x += x; frames(2); e.stage_->state_ = Stage::Editing; e.unsaved_ = 179.99f; e.keepSaved(.02f); e.stage_->state_ = Stage::Off; printf("late: file %d dirty %d older %d\n", !e.file_.empty(), e.dirty_, int(e.store_.older(e.file_).size())); }
    else if (c == "wait") { for (int k = 0; k < 40; k++) { Sleep(20); frames(2); } }
    else if (c == "page") { int n; q >> n; e.levels_ = e.store_.list(); e.page_ = Editor::Page(n); if (n == 5) e.goLevelPage(); if (n == 21) { e.page_ = Editor::Page::Browse; e.openAssets(); } frames(60); }
    else if (c == "imported") { for (int k = 0; k < 1200; k++) { { auto& i = e.import_.state(); std::lock_guard g(i.lock); if (!i.busy) break; } Sleep(50); } frames(60); }
    else if (c == "time") { LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); frames(60); QueryPerformanceCounter(&b); printf("%.1f ms a frame\n", double(b.QuadPart - a.QuadPart) * 1000 / double(f.QuadPart) / 60); }
    else if (c == "shot") { q >> rest; frame((std::wstring(argv[3]) + L"\\" + std::wstring(rest.begin(), rest.end()) + L".jpg").c_str()); }
    else if (c == "dump") { const Item& i = *e.level_.find(e.chosen_[0]); printf("%s undo %u:", i.name.c_str(), unsigned(e.undo_.size())); for (auto& [k, v] : i.settings) printf(" %s=%s", k.c_str(), v.dump().c_str()); printf(" z=%g m=%d,%g,%g w%d\n", double(i.z), i.motion.kind, double(i.motion.seconds), double(i.motion.offset), i.motion.waits); }
    else if (c == "undo") e.undo(false);
    else if (c == "where") for (auto& i : e.level_.items) { printf("%s %.2f,%.2f z %.1f turn %.0f size %.2f,%.2f", i.name.c_str(), double(i.pos.x), double(i.pos.y), double(i.z), double(i.angle * 57.29578f), double(i.scale.x), double(i.scale.y)); for (auto& p : i.points) printf(" (%.2f,%.2f)", double(p.at.x), double(p.at.y)); puts(""); }
    else if (c == "both") { e.chosen_.clear(); for (auto& i : e.level_.items) e.chosen_.push_back(i.id); frames(40); }
    // The whole editor, with its own folder for what it saves: argv[4]
    else if (c == "full") { if (argc < 5) { puts("needs a folder"); return 1; } full = true; e.store_ = Store(argv[4]); e.readPresets(); e.group_ = "Presets"; e.cook_ = std::make_unique<Cook>(e.catalog_); e.stage_ = std::make_unique<Stage>(*e.cook_, argv[4]); frames(60); }
    else if (c == "stamp") { q >> std::ws; std::getline(q, rest); bool found = false; for (auto* v : {&e.own_}) for (auto& k : *v) if (!found && k.name == rest) { found = true; e.usePreset(k); break; } if (!found) { printf("no preset %s\n", rest.c_str()); bad++; } frames(10); }
    else if (c == "turn") { // looks from the side, and checks that places and spots on the screen still belong together
      e.cam_.depth = 0; q >> e.turnTo_ >> e.tiltTo_ >> e.cam_.depth; e.solid_ = e.turnTo_ != 0 || e.tiltTo_ != 0; for (int k = 0; k < 90; k++) { frames(1); e.camera(); } float worst = 0;
      for (float back : {-20.f, -3.f, 0.f, 2.f}) if (float z = back + e.cam_.depth; true) for (float px : {-6.f, 0.f, 7.f}) for (float py : {-4.f, 0.f, 5.f}) { Vec2 p{px, py}, a = e.screen(p, z), b = e.under(e.world(a.x, a.y), z); worst = std::max(worst, (b - p).length()); }
      printf("turned %.2f %.2f, off by %.5f\n", double(e.cam_.turn), double(e.cam_.tilt), double(worst)); if (worst > .01f) bad++; }
    else if (c == "fill") { int n; q >> n; std::vector<const Entry*> some; for (auto& k : e.catalog_.entries()) if (k.kind == Entry::Object && (k.offered() || rand() % 40 == 0)) some.push_back(&k);  for (int k = 0; k < n; k++) e.level_.add(e.make(*some[size_t(k * 7) % some.size()], {float(k % 100) * 3 - 150, float(k / 100) * 3 - 60})); e.kept_ = e.level_; frames(60); }
    else if (c == "signs") for (auto& k : e.catalog_.entries()) { if (e.catalog_.unseen(k)) printf("sign %s|%s|%s\n", symbol(k.name, k.file).c_str(), k.name.c_str(), k.file.c_str()); }
    else if (c == "esc") { e.cancel(); frames(5); }
    else if (c == "every") { e.chosen_.clear(); for (auto& i : e.level_.items) e.chosen_.push_back(i.id); frames(30); }
    else if (c == "find") { e.search_.clear(); q >> e.search_; frames(20); }
    else if (c == "say") printf("%s | page %d, %u things, %u about to be placed, %u undo steps, %u own presets\n", e.message_.c_str(), int(e.page_), unsigned(e.level_.items.size()), unsigned(e.stamp_.size()), unsigned(e.undo_.size()), unsigned(e.own_.size()));
    else if (c == "send") { e.level_.cleared = "0123456789abcdef"; e.level_.time = 20; e.send(""); frames(60); } // shares the open level, without a picture
    else if (c == "things") for (auto& i : e.level_.items) { printf("  %d %s at %g %g group %d wait %d links", i.id, i.name.c_str(), double(i.centre().x), double(i.centre().y), i.group, i.motion.waits); for (int k : i.links) printf(" %d", k); if (i.parent) printf(" on %d%s turned %.0f", i.parent, i.leaves ? "!" : "", double(i.angle * 57.3f)); puts(""); }
    else { printf("unknown: %s\n", line.c_str()); bad++; }
  }
  fflush(stdout); TerminateProcess(GetCurrentProcess(), UINT(bad)); // no goodbye to the graphics card
}

