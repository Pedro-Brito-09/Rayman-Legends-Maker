// Goes through paintings with a made-up game and a made-up server. Run by paintings.mjs.
#include <fstream>
#include <sstream>
#define private public
#include "../src/editor.h"
#include "../src/poster.h"
#undef private
#include <cstdarg>
void logf(const char* f, ...) { va_list a; va_start(a, f); printf("   "); vprintf(f, a); va_end(a); puts(""); }
static std::vector<bridge::Object> things; static Vec2 player{-50, 0}; static bool left_ = false, quit_ = false;
namespace bridge {
void runClock(double, bool) {} void endRunClock() {} std::vector<std::pair<std::string, Vec2>> cast() { return {{"rayman", player}}; } Camera camera() { return {}; } float viewSlope() { return .5773f; } float viewAspect() { return 1.78f; } int activeViews() { return 1; } void holdCamera(const Camera&) {} void freeCamera() {}
void still(bool) {} void pace(float) {} void hush(bool, bool) {} void park(Vec2) {} float slowest = 0; void loadLevel(const std::string&) {} void stayIn(const std::string&) {} void recap(const char*) {} bool leftLevel() { bool l = left_; left_ = false; return l; } void goals(int, int, int, int) {} bool gaveUp() { return quit_; } Teensies teensies() { return {}; } Haul haul() { return {}; } bool restarting() { return false; } Exit exits() { return Exit::None; } bool musicMuted() { return false; } float effectsVolume() { return 0; } void allowSaving(bool) {} unsigned loads() { return 0; } const std::string& level() { static std::string s; return s; }
void swapFiles(std::string (*)(const std::string&)) {} void onPause(bool (*)(uint32_t)) {} void onPainting(void (*)(const char*, bool)) {} bool givePicture(const char*, const char*) { return true; } bool paused() { return false; } std::vector<Vec2> players() { return {player}; }
bool Phantoms::playing() { return true; } unsigned pauseSteps() { return 0; } void songs(std::vector<SongSpot>) {} std::vector<Runner> runners() { return {}; } bool Phantoms::begin() { return true; } bool Phantoms::add(const Track&) { return true; } void Phantoms::show(int, const Track&, double) {} bool Phantoms::end() { return true; }
std::vector<Object> objects() { return things; } void move(void*, Vec2, float, float) {} void banish(void*, bool) {} double runClock() { return 0; } void setScale(void*, Vec2) {} void setFlip(void*, bool) {} void remove(void*) {} void* spawn(const std::string&) { return nullptr; }
std::vector<Ground> grounds() { return {}; } int covers(void*, Vec2, float, bool (*)(const std::string&, Vec2)) { return -1; } bool setPoints(void*, const std::vector<Vec2>&) { return true; } bool reshape(void*, std::vector<Vec2>, bool) { return true; } void moveDepth(void*, float) {}
}
// The scenes of the game are not needed here.
#define LEVEL "_ZN4Cook5levelERK5LevelbPK4Vec2RSt6vectorIhSaIhEERKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE"
extern "C" bool __thiscall levelMade(void*, const Level*, bool, const Vec2*, Bytes* out, const std::string*) __asm__("___wrap_" LEVEL); bool __thiscall levelMade(void*, const Level*, bool, const Vec2*, Bytes* out, const std::string*) { *out = {1}; return true; }

static int bad = 0; static void check(const char* what, bool ok) { printf("%s %s\n", ok ? "ok " : "BAD", what); bad += !ok; }
static void archive(const std::wstring& file, const std::string& name, const Bytes& data) {
  Bytes h; auto u = [&](uint32_t v) { for (int i = 3; i >= 0; i--) h.push_back(uint8_t(v >> (8 * i))); }; for (uint32_t v : {0x50ec12bau, 5u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}) u(v);
  u(1); u(uint32_t(data.size())); u(0); u(0); u(0); u(0); u(0); u(uint32_t(name.size())); h.insert(h.end(), name.begin(), name.end()); u(0); u(0); u(0); for (int i = 0; i < 4; i++) h[size_t(12 + i)] = uint8_t(h.size() >> (24 - 8 * i));
  FILE* f = _wfopen(file.c_str(), L"wb"); fwrite(h.data(), 1, h.size(), f); fwrite(data.data(), 1, data.size(), f); fclose(f);
}
int wmain(int, wchar_t** argv) { // an empty folder, the address of the server
  setvbuf(stdout, nullptr, _IONBF, 0); const std::wstring dir = argv[1], at = argv[2]; const std::string server(at.begin(), at.end());
  Canvas skull(64, 64); skull.fill({{{8, 8}, {56, 8}, {56, 56}, {8, 56}}}, [](Vec2) { return Colour{1, .9f, .7f}; }); archive(dir + L"\\Bundle_PC.ipk", "cache/itf_cooked/pc/world/home/actor/difficultyindicator/animation/difficultyindicator_a1.tga.ckd", skull.cook());
  HWND w = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, 1280, 720, nullptr, nullptr, nullptr, nullptr); D3DPRESENT_PARAMETERS p{}; p.Windowed = 1; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.BackBufferWidth = 1280; p.BackBufferHeight = 720; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.hDeviceWindow = w;
  IDirect3DDevice9* dev = nullptr; IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION); if (!d3d || FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &p, &dev))) { puts("no device"); return 1; }
  static Editor e(dir); check("the editor is ready", e.ready()); e.settings_ = Value::object({{"server", server}, {"id", "0123456789abcdef0123456789abcdef"}, {"presence", 0}}); e.store_.saveSettings(e.settings_);

  const Entry* kind = e.catalog_.named("Painting"); check("the palette has it", kind && kind->painting()); if (!kind) return 1;
  { Item i = e.make(*kind, {}); i.set(Cook::PAINTING, "good"); e.cook_->paintings["good"] = "hung_x.tga"; // what the pictures of a painting become
    auto path = [](const char* d, const char* f) { return Value::object({{"dir", d}, {"file", f}, {"flags", 2}}); }; const char* L = "world/home/paintings_and_notifications/painting_levels/textures/jungle/"; const char* F = "world/home/paintings_and_notifications/painting_levels/frames/";
    auto set = [&](const char* d) { return Value::object({{"diffuse", path(d, "a.tga")}, {"back_light", path(d, "a_bl.tga")}, {"normal", path("", "")}}); };
    Value t = Value::object({{"COMPONENTS", Value::array({Value::object({{"$class", "62a12110"}, {"subAnimInfo", Value::object({{"animPackage", Value::object({{"textureBank", Value::array({Value::object({{"textureSet", set(L)}}), Value::object({{"textureSet", set(F)}})})}})}})}})})}}); e.cook_->repaint(t, i);
    const Value& bank = t["COMPONENTS"][0]["subAnimInfo"]["animPackage"]["textureBank"]; check("its picture is replaced", bank[0]["textureSet"]["diffuse"]["file"].str() == "hung_x.tga" && bank[0]["textureSet"]["diffuse"]["dir"].str() == "world/leveleditor/" && bank[0]["textureSet"]["diffuse"]["flags"].i() == 2); check("its glow is gone", bank[0]["textureSet"]["back_light"]["file"].str().empty()); check("its frame stays", bank[1]["textureSet"]["diffuse"]["file"].str() == "a.tga"); check("one texture counted", e.cook_->repainted == 1); e.cook_->paintings.clear();
    i.set(Cook::PAINTING, "../../me"); check("no other address can be asked for", Cook::leadsTo(i).empty()); i.set(Cook::PAINTING, Value(5)); check("a number is no id", Cook::leadsTo(i).empty()); }

  auto step = [&](int n = 1) { while (n--) { Input in; e.step(dev, in, 1280, 720); Sleep(5); } };
  auto until = [&](const std::function<bool()>& f) { for (int k = 0; k < 1500 && !f(); k++) step(); return f(); };
  auto running = [&] { e.stage_->state_ = Stage::Playing; e.stage_->wait_ = Stage::Wait::Over; things = {{&things, bridge::Kind::Actor, "rayman", player, 0, 0, {1, 1}, false, {}, {}, nullptr, true}}; for (auto& i : e.level_.items) if (kind->ref == i.ref) things.push_back({&things, bridge::Kind::Actor, Cook::liveName(i.id), i.pos, 0, 0, {1, 1}, false, i.pos - Vec2{3, 3}, i.pos + Vec2{3, 3}, nullptr, true}); player = {-50, 0}; step(3); };
  auto own = [&](const char* to, bool counts) { e.level_ = Level{}; e.level_.name = "Mine"; Item i = e.make(*kind, {10, 0}); i.set(Cook::PAINTING, to); if (counts) i.set(Cook::COUNTS, Value(true)); e.level_.add(i); e.kept_ = e.level_; e.undo_ = {Level{}}; e.dirty_ = true; e.visiting_ = e.guest_ = false; e.file_ = L"mine.json"; e.page_ = Editor::Page::None; e.open_ = true; e.stage_->state_ = Stage::Editing; };
  auto into = [&](Vec2 at) { player = at; step(3); };

  { own("good", false); check("the picture arrives", until([&] { return e.cook_->paintings.count("good") > 0; })); check("its difficulty is the one of the votes", e.hung_["good"].hard == 4); check("its name", e.hung_["good"].name == "Far away"); Bytes b; std::ifstream f((dir + L"\\cache\\itf_cooked\\pc\\world\\leveleditor\\" + std::wstring(e.cook_->paintings["good"].begin(), e.cook_->paintings["good"].end()) + L".ckd").c_str(), std::ios::binary); b.assign(std::istreambuf_iterator<char>(f), {}); Canvas c; check("the texture can be read", c.read(b) && c.width() == 512 && c.height() == 512); const Colour l = c.width() ? c.at(120, 214) : Colour{}, r = c.width() ? c.at(392, 214) : Colour{}; check("it shows the level's picture", l.r > .7f && l.b < .3f && r.b > .7f && r.r < .3f); check("four skulls are lit", c.width() && c.at(330, 400).r > .8f && c.at(404, 400).r < .5f); }
  { own("gone", false); check("a level that is gone is known", until([&] { auto h = e.hung_.find("gone"); return h != e.hung_.end() && h->second.state == Editor::Hung::Gone; })); bool said = false; for (auto& d : e.doubts()) said |= d.text.find("not there") != std::string::npos; check("and doubted", said); }
  { auto exits = [&] { for (auto& t : e.problems()) if (t.rfind("No exit", 0) == 0) return false; return true; }; own("good", false); check("one that does not count is no exit", !exits()); own("good", true); check("one that counts is an exit", exits()); own("", true); check("not without a level", !exits()); bool said = false; for (auto& d : e.doubts()) said |= d.text.find("leads nowhere") != std::string::npos; check("and it leads nowhere", said); }

  own("good", false); e.play(false); running(); into({10, 0}); check("off to the other level", until([&] { return e.visiting_; })); check("which begins", e.level_.name == "Far away" && e.stage_->state() == Stage::Starting && e.level_.online == "good" && !e.open_); check("without finishing this one", e.back_ && !e.back_->level.proven() && e.back_->dirty);
  running(); left_ = true; quit_ = true; step(2); quit_ = false; check("back afterwards", e.level_.name == "Mine" && !e.back_ && !e.visiting_ && e.open_ && e.dirty_ && e.file_ == L"mine.json" && e.undo_.size() == 1 && !e.guest_); check("still not finished", !e.level_.proven());

  own("good", true); e.play(false); running(); Sleep(30); into({10, 0}); check("off again", until([&] { return e.visiting_; })); check("this time it is finished", e.back_ && e.back_->level.proven() && e.back_->level.time > 0);
  running(); into({5, 5}); check("a painting in there leads on", until([&] { return e.level_.name == "Farther"; })); check("still away", e.back_ && e.back_->level.name == "Mine"); check("finishing by painting counts there", e.settings_["done"].find("good") != nullptr);
  running(); e.toggle(); check("F2 leads all the way back", e.level_.name == "Mine" && e.open_ && !e.back_ && e.level_.proven());

  own("gone", false); e.play(false); running(); into({10, 0}); check("a level that is gone", until([&] { return e.messageBad_; })); check("changes nothing", e.stage_->state() == Stage::Playing && e.level_.name == "Mine" && !e.visiting_); const int asked = e.enterAsk_; step(20); check("and is not asked for again and again", e.enterAsk_ == asked); into({-50, 0}); into({10, 0}); check("only when gone into again", e.enterAsk_ == asked + 1);
  own("gone", true); e.play(false); running(); Sleep(30); into({10, 0}); check("one that counts still finishes", until([&] { return e.open_; }) && e.level_.proven() && e.level_.name == "Mine");
  own("good", false); e.play(false); running(); into({10, 0}); e.toggle(); check("F2 while it is fetched", !e.visiting_ && e.open_); step(100); check("ends it", !e.visiting_ && e.level_.name == "Mine");
  own("good", false); player = {10, 0}; e.play(false); e.stage_->state_ = Stage::Playing; running(); player = {10, 0}; e.stage_->inside_ = -1; step(20); check("who begins in front of one stays", !e.visiting_ && e.stage_->state() == Stage::Playing);
  printf("%d bad\n", bad); fflush(stdout); TerminateProcess(GetCurrentProcess(), UINT(bad != 0)); return 0;
}
