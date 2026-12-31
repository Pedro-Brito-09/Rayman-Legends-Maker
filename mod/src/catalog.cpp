#include "catalog.h"
#include "kinds.h"
#include <algorithm>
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
  always_.open(folder + L"\\persistentLoading_PC.ipk"); patch_.open(folder + L"\\patch_PC.ipk");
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
  auto join = [&](const char* family, const char* file, const char* name, bool first) { for (auto& e : entries_) if (e.kind == Entry::Object && !e.family && e.file.ends_with(file)) { e.family = family; e.first_ = first; e.name = name; if (first) e.group = "Logic"; return; } };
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
bool Entry::point() const { return family && (!strcmp(family, "Relay") || !strcmp(family, "Hide when close") || !strcmp(family, "Camera shake")); }
const Entry* Catalog::named(const char* name) const { for (auto& e : entries_) if (!e.group.empty() && e.name == name) return &e; return nullptr; }
const Entry* Catalog::kind(const char* file) const { for (auto& e : entries_) if (e.family && e.file.ends_with(file)) return &e; return nullptr; }
const Entry* Catalog::find(const std::string& ref) const { auto i = byRef_.find(ref); return i == byRef_.end() ? nullptr : &entries_[i->second]; }

const Value* Catalog::scene(const std::string& path) {
  if (auto s = scenes_.find(path); s != scenes_.end()) return &s->second;
  Bytes b; Value v;
  const std::string file = "cache/itf_cooked/pc/" + path + ".ckd"; if (!(archive_.read(file, b) || always_.read(file, b) || patch_.read(file, b)) || !codec_->read(b, "scene", v)) return nullptr;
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
  if (i == recipes_.end()) { auto r = std::make_unique<Recipe>(); if (read(file, r->file)) r->parts = codec_->parts(r->file); if (r->parts.of.empty()) r.reset(); i = recipes_.emplace(file, std::move(r)).first; }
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
    if (!scene) return nullptr;
    bool ground = *p == 'f'; if (ground) p++;
    char* e; unsigned long n = strtoul(p, &e, 10); if (e == p) return nullptr;
    found = &(*scene)[ground ? "FRISE" : "ACTORS"][size_t(n)]; if (found->isNull()) return nullptr;
    scene = ground ? nullptr : found->find("SCENE"); p = *e == '/' ? e + 1 : e;
    if (*e && *e != '/') return nullptr;
  }
  if (!found) return nullptr;
  out = *found; return &out;
}
