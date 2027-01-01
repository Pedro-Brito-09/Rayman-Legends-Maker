// Rescue rooms in the editor: the rows of a rescue door, its entrance and the ritual, and what the check-up says about them.
#include <cstring>
#include "cook.h"
#include "editor.h"
#include "kinds.h"

namespace {
constexpr uint32_t SOFT = 0xff7a5030, WARN = 0xffa02818;
constexpr const char* IN_AIR = "73231736/ritualType";
/** The doors of the cages are seen from the side: their opening faces left, and right when mirrored. */
bool sideways(const std::string& file) { return file.find("/cagedoor") != std::string::npos; }
}

/** An entrance that looks like this door, a bit further on, and the way to it. */
void Editor::addEntrance(int door) {
  const Item* d = level_.find(door); const Entry* e = d ? catalog_.find(d->ref) : nullptr; if (!e) return; if (level_.items.size() >= 5000) return say("The level is full");
  std::string f = e->file.substr(e->file.rfind('/')); if (size_t k = f.rfind(".tpl"); k != std::string::npos) f.insert(k, "_noreturn"); const Entry* in = nullptr; const std::string dir = e->file.substr(0, e->file.rfind('/'));
  for (auto& k : catalog_.entries()) if (k.family && !strcmp(k.family, "Rescue entrance") && (!in || k.file == dir + f)) in = &k; if (!in) return;
  Item n = make(*in, d->pos + Vec2{25, 0}); n.z = d->z; if (sideways(e->file)) n.flip = !d->flip; const int id = level_.add(std::move(n)).id; level_.find(door)->links.push_back(id); select(id, false); ui_.noise(Sound::Place); say("Drag it into the hidden room. Players arrive here");
}

/** What is wrong with the rescue rooms, for the check-up. */
void Editor::rescueDoubts(std::vector<Doubt>& out) const {
  if (!cook_) return; auto name = [&](const Item& i) { const Entry* e = catalog_.find(i.ref); return !i.name.empty() ? i.name : e ? e->title() : std::string("An object"); }; std::set<int> led;
  for (auto& i : level_.items) if (cook_->rescueDoor(i)) { const auto w = cook_->wayOf(i, level_); if (w.entrance) led.insert(w.entrance); else out.push_back({name(i) + " leads nowhere: add its entrance in its panel", i.id}); }
  for (auto& i : level_.items) if (const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); e && e->family && !strcmp(e->family, "Rescue entrance") && !led.count(i.id)) out.push_back({"Nobody arrives at " + name(i) + ": link a Rescue door to it with L", i.id});
  for (auto& r : cook_->rescues(level_)) { const Item& i = *level_.find(r.ritual); if (!r.teensy) out.push_back({name(i) + " has nobody to rescue: add a cage next to it", i.id}); if (!r.door) out.push_back({name(i) + " has no way back: add a Rescue door", i.id}); }
}

/** The rows of a rescue door, an entrance or the ritual. True when something else got selected. */
bool Editor::inspectRescue(Item& i, float x, float& y, float w) {
  const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); if (!e || !cook_) return false; const bool door = cook_->rescueDoor(i), rite = Cook::ritual(e->file), looks = e->family && !strncmp(e->family, "Rescue", 6); if (!door && !rite && !looks) return false;
  auto note = [&](const char* s, uint32_t c = SOFT) { ui_.label(s, x, y + 6, 12, c); y += 18; };
  auto go = [&](const char* id, const char* what, int to, const char* tip) { const Item* k = level_.find(to); if (!k) return false; const Entry* q = catalog_.find(k->ref); ui_.label(what, x, y + 8, 13); y += 20; const Rect r{x, y, w, 28}; const bool hit = ui_.button(id, r, !k->name.empty() ? k->name : q ? q->title() : "It"); if (ui_.hover(r)) ui_.tip(tip); y += 36; if (hit) select(to, false); return hit; };
  if (looks) {
    std::vector<std::pair<int, const char*>> rows; int now = -1; for (int k = 0; k < int(std::size(KINDS)); k++) if (!strcmp(KINDS[k].family, e->family) && catalog_.kind(KINDS[k].file)) { rows.push_back({k, KINDS[k].name + strlen(e->family) + 2}); if (e->file.ends_with(KINDS[k].file)) now = k; }
    ui_.label("How it looks", x, y + 8, 13); y += 20; if (const int k = pickRow("doorlook", x, y, w, rows, now, "Doors from all worlds"); k >= 0 && k != now) { turnInto(i, KINDS[k].file); opened_.clear(); }
  }
  if (sideways(e->file)) { note(door ? "Players must come from the side of its" : "Players come out on the side of its"); note(door ? "opening: its back hurts. H turns it" : "opening. H turns it"); y += 4; }
  if (door) {
    const auto way = cook_->wayOf(i, level_); if (way.entrance) { if (go("toentrance", "It leads to", way.entrance, "Where players arrive in the hidden room. Click to go there")) return true; }
    else { note("It leads nowhere yet", WARN); if (ui_.button("entrance+", {x, y, w, 28}, "Add its entrance")) { addEntrance(i.id); return true; } if (ui_.hover({x, y, w, 28})) ui_.tip("The place in the hidden room where players arrive. Drag it where the room is"); y += 36; }
    if (way.checkpoint) { if (go("tocheckpoint", "Who dies later starts at", way.checkpoint, "After a rescue players come back next to the door, and this checkpoint counts from then on. It is the closest one, or the one this door is linked to")) return true; } else { note("After the rescue players come back"); note("next to it, and start here if they die"); y += 4; }
    return false;
  }
  if (!rite) { const Item* from = nullptr; for (auto& k : level_.items) if (cook_->rescueDoor(k) && cook_->wayOf(k, level_).entrance == i.id) { from = &k; break; } if (from) return go("todoor", "Players come from", from->id, "The door that leads here. Click to go there"); note("No door leads here yet. Link a", WARN); note("Rescue door to it", WARN); y += 4; return false; }
  ui_.label("The rescue", x, y + 10, 15); y += 26;
  for (auto& r : cook_->rescues(level_)) if (r.ritual == i.id) {
    if (r.teensy) { if (go("toteensy", "Who is rescued", r.teensy, "The closest Teensy, or the one this is linked to. Click to choose if it is a King or a Queen")) return true; } else { note("Nobody to rescue: put a cage next to it", WARN); y += 4; }
    if (r.door) { if (go("todoor", "Players come back at", r.door, "The door they came in by, or the one this is linked to")) return true; } else { note("No way back: add a Rescue door", WARN); y += 4; }
  }
  ui_.label("Where they celebrate", x, y + 8, 13); y += 20; if (const int k = choose("rite", x, y, w, {"On the ground", "In the air"}, valueOf(i, IN_AIR) != 0, "On the ground they stand in a row below it. In the air they float here, for rooms without a floor"); k >= 0) i.set(IN_AIR, k); y += 4;
  return false;
}
