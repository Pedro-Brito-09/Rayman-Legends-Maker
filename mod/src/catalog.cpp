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
  always_.open(folder + L"\\persistentLoading_PC.ipk");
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
  // One per line: name and the four sides of what shows, measured in the game.
  for (const char* p = boxesText; p < boxesTextEnd - 1;) {
    const char* e = static_cast<const char*>(memchr(p, '\n', size_t(boxesTextEnd - p))); if (!e) break; const char* t = static_cast<const char*>(memchr(p, '\t', size_t(e - p)));
    float v[4]; if (t && sscanf(t, "%f %f %f %f", v, v + 1, v + 2, v + 3) == 4) { std::string name(p, t); for (auto& q : entries_) if (q.tested() && q.name == name && q.kind != Entry::Ground && q.kind != Entry::Line) { q.sized = true; q.lo = {v[0], v[1]}; q.hi = {v[2], v[3]}; } }
    p = e + 1;
  }
  return !entries_.empty();
}
const Entry* Catalog::named(const char* name) const { for (auto& e : entries_) if (!e.group.empty() && e.name == name) return &e; return nullptr; }
const Entry* Catalog::kind(const char* file) const { for (auto& e : entries_) if (e.family && e.file.ends_with(file)) return &e; return nullptr; }
const Entry* Catalog::find(const std::string& ref) const { auto i = byRef_.find(ref); return i == byRef_.end() ? nullptr : &entries_[i->second]; }

const Value* Catalog::scene(const std::string& path) {
  if (auto s = scenes_.find(path); s != scenes_.end()) return &s->second;
  Bytes b; Value v;
  if (!archive_.read("cache/itf_cooked/pc/" + path + ".ckd", b) || !codec_->read(b, "scene", v)) return nullptr;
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
