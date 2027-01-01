#include "catalog.h"
#include "kinds.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const char layoutText[], layoutTextEnd[], catalogText[], catalogTextEnd[], boxesText[], boxesTextEnd[];
#define EMBED(name, path) __asm__(".section .rdata\n.globl _" name "\n_" name ":\n.incbin \"" path "\"\n.byte 0\n.globl _" name "End\n_" name "End:\n.text\n")
EMBED("layoutText", LAYOUT_FILE);
EMBED("catalogText", CATALOG_FILE);
EMBED("boxesText", BOXES_FILE);

bool Catalog::open(const std::wstring& folder) {
  if (!archive_.open(folder + L"\\Bundle_PC.ipk")) return false;
  always_.open(folder + L"\\persistentLoading_PC.ipk"); // never patch_PC.ipk: that one is a mod's, and not everybody has it
  codec_ = std::make_unique<SceneCodec>(std::string(layoutText, layoutTextEnd - 1));
  if (!codec_->error().empty()) return false;
  // One thing per line: kind, group, name, ref, template file, uses, pictures, usual scale; separated by tabs. Some scenery also says which picture and scale it starts with, and flat things which pictures they are made of. A small l or s can be made longer.
  for (const char* p = catalogText; p < catalogTextEnd - 1;) {
    const char* e = static_cast<const char*>(memchr(p, '\n', size_t(catalogTextEnd - p))); if (!e) break;
    std::string part[11]; int n = 0;
    for (const char* q = p; q < e; q++) if (*q == '\t') { if (++n > 10) break; } else if (*q != '\r') part[n] += *q;
    if (n >= 7) { byRef_.emplace(part[3], entries_.size()); entries_.push_back({part[0] == "G" ? Entry::Ground : part[0] == "L" || part[0] == "l" ? Entry::Line : part[0] == "S" || part[0] == "s" ? Entry::Scenery : Entry::Object, part[1], part[2], part[3], part[4], atoi(part[5].c_str()), atoi(part[6].c_str()), strtof(part[7].c_str(), nullptr), !part[8].empty() ? atoi(part[8].c_str()) : -1, !part[9].empty() ? strtof(part[9].c_str(), nullptr) : 1, false, {}}); entries_.back().stretch = part[0] == "l" || part[0] == "s"; entries_.back().also = part[10]; }
    p = e + 1;
  }
  for (auto& e : entries_) tested_ += e.tested(); // the ones pictures are taken of
  auto join = [&](const char* family, const char* file, const char* name, bool first) { for (auto& e : entries_) if (e.kind == Entry::Object && !e.family && e.file.ends_with(file)) { e.family = family; e.first_ = first; e.name = name; if (first && strncmp(family, "Rescue", 6) && strcmp(family, "Dark Rayman")) e.group = "Logic"; return; } };
  const char* last = ""; for (auto& k : KINDS) { join(k.family, k.file, k.name, strcmp(last, k.family) != 0); last = k.family; }
  bool first = true; for (auto& k : NOISES) { join("Sound zone", k.file, k.name, first); first = false; }
  for (auto& e : entries_) if (e.name == "Defeat trigger") e.group.clear(); // it cannot set anything off
  for (auto& e : entries_) { // read from the templates of the game: nearly all are two metres wide and tall
    auto is = [&](const char* t) { return e.file.size() >= strlen(t) && e.file.compare(e.file.size() - strlen(t), std::string::npos, t) == 0; }; auto in = [&](const char* t) { return e.file.find(t) != std::string::npos; };
    if (in("/music_trees/") && !in("_shooterauto") && !is("/music_cage_stop.tpl") && !is("/music_moray_stop.tpl") && !is("/music_jun_shooter_guardian_outro.tpl")) { if (in("/music_") && e.file.rfind("/music_") == e.file.rfind('/')) e.area = true; if (e.file.rfind("/triggermusic_") != std::string::npos) e.area = true; e.from = {-.75f, -.75f}; e.to = {.75f, 1.25f}; continue; }
    e.from = {-1, -1}; e.to = {1, 1}; for (const char* t : {"/trigger_box.tpl", "/trigger_box_once.tpl", "/trigger_box_openonce.tpl", "/trigger_box_closeonce.tpl", "/trigger_box_openclose.tpl", "/trigger_box_openclose_multiplayer.tpl", "/trigger_box_hit.tpl", "/trigger_box_hit_once.tpl", "/trigger_box_once_resetoncheckpoint.tpl", "/trigger_box_startexitritual.tpl", "/lastplayertrigger_box.tpl", "/cameradetector.tpl", "/cameradetector_open.tpl", "/cameradetector_close.tpl", "/cameradetector_once.tpl", "/trigger_noenemies_nophantom.tpl", "/trigger_box_automurphyactivation.tpl", "/raymantomurphy_trigger_box_leavezone.tpl", "/raymantomurphy_trigger_box_once.tpl", "/shootercameramodifier.tpl"}) e.area |= is(t);
    e.area |= in("/trigger_box_phantomfaction_") || in("/triggerbusreverb_") || in("/triggersound_discover_") || in("_shooterauto");
  }
  // One per line: name and the four sides of what shows, measured in the game.
  for (const char* p = boxesText; p < boxesTextEnd - 1;) {
    const char* e = static_cast<const char*>(memchr(p, '\n', size_t(boxesTextEnd - p))); if (!e) break; const char* t = static_cast<const char*>(memchr(p, '\t', size_t(e - p)));
    float v[4]; if (t && sscanf(t, "%f %f %f %f", v, v + 1, v + 2, v + 3) == 4) { std::string name(p, t); for (auto& q : entries_) if (q.tested() && q.name == name && q.kind != Entry::Ground && q.kind != Entry::Line) { q.sized = true; q.lo = {v[0], v[1]}; q.hi = {v[2], v[3]}; } }
    p = e + 1;
  }
  return !entries_.empty();
}
void Catalog::openPacks(const std::wstring& folder) {
  packs_ = pack::read(folder); mods_.close(); if (!packs_.empty()) mods_.open(folder + L"\\" + pack::FILE_NAME);
  for (auto& e : entries_) if (!e.pack.empty() && !e.gone) { e.gone = true; byRef_.erase(e.ref); }
  auto ours = [&](const std::string& ref) { return !has(ref.substr(0, ref.find('#'))); }; std::erase_if(examples_, [&](auto& x) { return x.second.isNull() || ours(x.first); }); std::erase_if(recipes_, [&](auto& x) { return ours(x.first); }); std::erase_if(unseen_, [&](auto& x) { return ours(x.first); }); std::erase_if(marks_, [](auto& x) { return !x.first->pack.empty(); });
  std::erase_if(scenes_, [&](auto& x) { return ours(x.first); }); std::erase_if(recent_, [&](auto& x) { return !scenes_.count(x); });
  for (auto& p : packs_) for (auto& t : p.things) {
    if (byRef_.count(t.ref) || t.kind == 'M' || t.kind == 'N') continue; Entry n{t.kind == 'G' ? Entry::Ground : t.kind == 'L' ? Entry::Line : t.kind == 'S' ? Entry::Scenery : Entry::Object, "", t.name, t.ref, t.file, 0, t.pictures, t.size, -1, 1, false, {}}; n.pack = p.id;
    size_t k = 0; while (k < entries_.size() && !(entries_[k].gone && entries_[k].ref == t.ref)) k++; byRef_[t.ref] = k; if (k < entries_.size()) entries_[k] = n; else entries_.push_back(n);
  }
}
bool Entry::point() const { return file.ends_with("/chesttrajectorynode.tpl") || file.ends_with("logicactor/bouncetarget.tpl") || (family && (!strcmp(family, "Relay") || !strcmp(family, "Chest intro") || !strcmp(family, "Hide when close") || !strcmp(family, "Camera shake"))); }
const Entry* Catalog::named(const char* name) const { for (auto& e : entries_) if (!e.group.empty() && e.name == name) return &e; return nullptr; }
const Entry* Catalog::kind(const char* file) const { for (auto& e : entries_) if (e.family && e.file.ends_with(file)) return &e; return nullptr; }
const Entry* Catalog::find(const std::string& ref) const { auto i = byRef_.find(ref); return i == byRef_.end() ? nullptr : &entries_[i->second]; }

/** Paintings were first copied from two scenes that only a mod's patch_PC.ipk has, and levels name the frame by that. These are the same parts out of the game's own archive. */
bool Catalog::standIn(const std::string& path, Value& out) {
  const std::string in = "world/home/paintings_and_notifications/"; if (path == in + "dlc/dlcadventure.isc") { const Value* s = scene(in + "jungle/jungle.isc"); if (s) out = *s; return s != nullptr; }
  if (path != in + "painting_levels/painting_deadland.isc") return false;
  auto take = [&](const std::string& from, const char* is, const char* name, Vec2 at, Vec2 size, float z, float turn) { const Value* s = scene(in + from); if (s) for (auto& a : (*s)["ACTORS"].items()) if (a["USERFRIENDLY"].str() == is) { Value v = a; v.at("USERFRIENDLY") = name; v.at("POS2D") = Value::array({at.x, at.y}); v.at("SCALE") = Value::array({size.x, size.y}); v.at("RELATIVEZ") = z; v.at("ANGLE") = turn; return v; } return Value(); };
  const std::string rock = "musical/painting_castlerock/painting_castlerock.isc"; const Value picture = take("jungle_retro/jungle_retro.isc", "Painting", "painting", {.0058f, .1039f}, {3.9635f, 3.786f}, 0, 0), shade = take(rock, "focus", "focus", {-.0993f, .022f}, {.7508f, .8974f}, .009f, 4.712389f), row = take(rock, "difficulty", "difficulty", {-.0933f, -1.6723f}, {1, 1}, .016f, 0);
  Value frame = take(rock, "frame_verticalmusical", "frame_horizontal", {-.0692f, .1039f}, {5.7f, 4.9f}, .01f, 0); if (picture.isNull() || shade.isNull() || row.isNull() || frame.isNull()) return false;
  for (auto& c : frame.at("COMPONENTS").items()) if (c["$class"].str() == "7b48a9ae") { c.at("spriteIndex") = 1; c.at("PrimitiveParameters").at("colorFog") = Value::array({.3113f, .3113f, .3113f, .4745f}); }
  Value none = row; none.at("USERFRIENDLY") = "none"; const Value* s = scene(in + rock); if (!s) return false; out = *s; out.at("FRISE") = Value::array(); out.at("ACTORS") = Value::array({none, none, none, none, picture, shade, none, frame, none, row}); return true; // each at its number, as levels keep the frame by that
}
const Value* Catalog::scene(const std::string& path) {
  if (auto s = scenes_.find(path); s != scenes_.end()) return &s->second;
  Bytes b; Value v; const unsigned long long now = (unsigned long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); if (auto m = missed_.find(path); m != missed_.end() && now < m->second) return nullptr;
  const std::string file = "cache/itf_cooked/pc/" + path + ".ckd"; if (!standIn(path, v)) {
    const bool got = archive_.read(file, b) || always_.read(file, b) || mods_.read(file, b); if (!got && !has(path) && !mods_.entries().count(file)) return nullptr;
    if (!got || !codec_->read(b, "scene", v)) { trouble_ = path + (got ? " cannot be understood: " + codec_->error() : " cannot be read"); missed_[path] = now + 2000; return nullptr; }
  }
  missed_.erase(path);
  if (recent_.size() >= 6) { scenes_.erase(recent_[0]); recent_.erase(recent_.begin()); }
  recent_.push_back(path);
  return &scenes_.emplace(path, std::move(v)).first->second;
}
bool Catalog::unseen(const Entry& e) {
  if (e.kind != Entry::Object) return false; if (auto i = unseen_.find(e.ref); i != unseen_.end()) return i->second;
  bool& out = unseen_[e.ref]; out = false; const Value* v = example(e.ref); if (!v || v->find("SCENE")) return false;
  for (auto& part : (*v)["COMPONENTS"].items()) {
    const std::string& is = part["$class"].str(); if (part.find("PrimitiveParameters") && is != "966b519d") return false; // 966b519d plays effects, and music trees have it too
    for (const char* own : {"61e0f003", "8f11dedf", "b18f28f", "394ed704", "1bed5bfd"}) if (is == own) return false; // blocks, stacks of them, touch platforms and spikes draw themselves another way
  }
  return out = true;
}
const Catalog::Recipe* Catalog::recipe(const std::string& ref) {
  const Entry* e = find(ref); std::string file = e ? e->file : std::string(); if (file.empty()) if (const Value* v = example(ref)) file = (*v)["LUA"]["dir"].str() + (*v)["LUA"]["file"].str();
  if (!file.ends_with(".tpl")) return nullptr; auto i = recipes_.find(file);
  if (i == recipes_.end()) { auto r = std::make_unique<Recipe>(); if (!read(file, r->file)) return nullptr; r->parts = codec_->parts(r->file); if (r->parts.of.empty()) r.reset(); i = recipes_.emplace(file, std::move(r)).first; }
  return i->second.get();
}
const Value* Catalog::stock(const std::string& ref, const std::string& where) {
  size_t p = where.find('/'); const Value* at = nullptr; if (p == std::string::npos) return nullptr;
  if (where[0] == '~') { const Recipe* r = recipe(ref); if (!r || !r->parts.marks.count(where.substr(1))) return nullptr; auto k = r->parts.of.find(where.substr(1, p - 1)); if (k != r->parts.of.end()) at = &k->second; }
  else if (const Value* e = example(ref)) { if (!p) at = e; else for (auto& c : (*e)["COMPONENTS"].items()) if (c["$class"].str() == where.substr(0, p)) { at = &c; break; } }
  while (at && p != std::string::npos) { const size_t e = where.find('/', p + 1); const std::string key = where.substr(p + 1, e == std::string::npos ? e : e - p - 1); p = e; if (at->isArray()) { const size_t n = strtoul(key.c_str(), nullptr, 10); at = n < at->size() ? &at->items()[n] : nullptr; } else at = at->find(key); }
  return at;
}
const Value* Catalog::example(const std::string& ref) {
  if (auto i = examples_.find(ref); i != examples_.end()) return i->second.isNull() ? nullptr : &i->second;
  Value& out = examples_[ref];
  size_t hash = ref.find('#'); if (hash == std::string::npos) return nullptr;
  const Value *scene = this->scene(ref.substr(0, hash)), *found = nullptr;
  for (const char* p = ref.c_str() + hash + 1; *p;) {
    if (!scene) { if (missed_.count(ref.substr(0, hash))) examples_.erase(ref); return nullptr; }
    bool ground = *p == 'f'; if (ground) p++;
    char* e; unsigned long n = strtoul(p, &e, 10); if (e == p) return nullptr;
    found = &(*scene)[ground ? "FRISE" : "ACTORS"][size_t(n)]; if (found->isNull()) return nullptr;
    scene = ground ? nullptr : found->find("SCENE"); p = *e == '/' ? e + 1 : e;
    if (*e && *e != '/') return nullptr;
  }
  if (!found) return nullptr;
  out = *found; return &out; // what is not there stays remembered as that, but not what only could not be read just now
}
