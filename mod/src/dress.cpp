// Scenery that goes with a ground, put along its top at the press of a button.
#include "editor.h"
#include <algorithm>
#include <cmath>
#include <random>

bool inside(const std::vector<GroundPoint>& p, Vec2 w);
namespace {
struct Garden { const char* ground; std::vector<const char*> grows; };
const Garden GARDENS[] = {
  {"Enchanted forest", {"Bushes", "Ferns", "Orange mushrooms"}}, {"Mossy ground", {"Ferns", "Bushes", "Orange mushrooms"}}, {"Deep forest", {"Swamp plants", "Tall grass", "Ferns"}}, {"Deep forest, retro", {"Curly ferns", "Papyrus", "Swamp plants"}},
  {"Moss cave", {"Broad leaves", "Moss plants", "Cave plants"}}, {"Emerald cave", {"Glowing mushrooms", "Cave plants"}}, {"Castle siege", {"Weapons", "Bushes"}}, {"Forge", {"Purple rocks", "Bones"}}, {"Lava rock", {"Purple rocks", "Bones"}},
  {"Labyrinth", {"Ruin details", "Weapons"}}, {"Snowy mountain", {"Trunks", "Bones"}}, {"Snowy stone", {"Trunks", "Bones"}}, {"Mountain cave", {"Skulls", "Bones"}}, {"Land of the Dead", {"Coffins and bones", "Skulls", "Cactus"}}, {"Dead jail", {"Coffins and bones", "Bones"}}, {"Dark rock", {"Coffins and bones", "Crypts"}},
  {"Cake", {"Sweets factory", "Party props"}}, {"Dragon ground", {"Dojo props", "Skulls"}}, {"Slippery ice", {"Fruit icebergs", "Strawberries"}}, {"Oven ground", {"Kitchen props", "Spice pots"}}, {"Seabed", {"Corals", "Reef rocks", "Big corals"}}, {"Underwater, retro", {"Corals", "Red coral", "Big corals"}},
  {"Reef", {"Corals", "Reef rocks", "Big corals"}}, {"Submarine base", {"Submarine props", "Machines"}}, {"Submarine crates", {"Submarine props", "Machines"}}, {"Machine room", {"Machines", "Bones"}}, {"Ruins", {"Ruin details", "Swamp bushes"}}, {"Swamp", {"Swamp bushes", "Swamp plants"}},
  {"Going down", {"Swamp bushes", "Beanstalk"}}, {"Old mossy wall", {"Swamp bushes", "Ferns"}}, {"Grassy rock", {"Ferns", "Broad leaves"}}, {"Bright moss", {"Broad leaves", "Moss plants"}}, {"Ice", {"Fruit icebergs", "Strawberries"}}, {"Hut", {"Papyrus", "Curly ferns"}}, {"Pink stone", {"Feathers", "Broad leaves"}},
  // walls behind
  {"Forest cave", {"Ferns", "Bushes", "Orange mushrooms"}}, {"Moss rock", {"Moss plants", "Broad leaves"}}, {"Grassy wall", {"Ferns", "Broad leaves", "Curly ferns"}}, {"Grassy rock wall", {"Ferns", "Broad leaves", "Curly ferns"}}, {"Ruin wall", {"Swamp bushes", "Ferns"}},
  {"Labyrinth wall", {"Weapons", "Skulls"}}, {"Stone wall", {"Purple rocks", "Bones"}}, {"Jail wall", {"Coffins and bones", "Bones"}}, {"Coffins", {"Coffins and bones", "Skulls"}}, {"Metal wall", {"Submarine props", "Machines"}}, {"Dojo wall", {"Dojo props"}}, {"Coral", {"Corals", "Reef rocks", "Big corals"}},
  {"Snow rock", {"Trunks", "Bones"}}, {"Ice wall", {"Fruit icebergs", "Strawberries"}}, {"Biscuit", {"Strawberries", "Party props"}}, {"Cream", {"Strawberries", "Party props"}}, {"Chocolate", {"Strawberries", "Party props"}}, {"Waffle", {"Strawberries", "Party props"}}};
constexpr float SUNK = .25f, TALLEST = 4.5f;
}

bool Editor::dresses(const Item& g) const { return g.ground && g.points.size() > 2 && g.closed && catalog_.find(g.ref) && std::any_of(std::begin(GARDENS), std::end(GARDENS), [&](const Garden& d) { return catalog_.find(g.ref)->name == d.ground; }); }
bool Editor::dressed(int ground) const { auto d = dressed_.find(ground); return d != dressed_.end() && std::any_of(d->second.begin(), d->second.end(), [&](int id) { return level_.find(id); }); }
void Editor::undress(int ground) { if (auto d = dressed_.find(ground); d != dressed_.end()) { std::erase_if(level_.items, [&](const Item& i) { return std::find(d->second.begin(), d->second.end(), i.id) != d->second.end(); }); dressed_.erase(d); } }

void Editor::dress(int ground) {
  undress(ground); const Item* g = level_.find(ground); if (!g || !dresses(*g)) return; const Item on = *g; const std::string name = catalog_.find(on.ref)->name;
  const Garden* d = std::find_if(std::begin(GARDENS), std::end(GARDENS), [&](const Garden& q) { return name == q.ground; });
  static std::mt19937 dice{std::random_device{}()}; auto roll = [&](float lo, float hi) { return std::uniform_real_distribution<float>(lo, hi)(dice); };
  std::vector<Vec2> spots; size_t n = on.points.size();
  for (size_t k = 0; k < n && spots.size() < 150; k++) {
    Vec2 a = on.points[k].at, b = on.points[(k + 1) % n].at; if (a.x > b.x) std::swap(a, b); float wide = b.x - a.x; if (wide < 1.5f || std::fabs(b.y - a.y) > wide) continue;
    if (Vec2 m = (a + b) * .5f; inside(on.points, {m.x, m.y + .05f})) continue; // the underside
    for (float x = a.x + roll(.8f, 3.f); x < b.x - .7f && spots.size() < 150; x += roll(1.8f, 6.f)) {
      float y = a.y + (b.y - a.y) * (x - a.x) / wide; bool buried = false;
      for (auto& o : level_.items) if (o.id != ground && dresses(o) && std::fabs(o.z - on.z) < 1 && inside(o.points, {x, y + .6f})) buried = true;
      if (!buried) spots.push_back({x, y});
    }
  }
  std::vector<int>& mine = dressed_[ground];
  for (Vec2 p : spots) {
    size_t which = std::min(d->grows.size() - 1, size_t(roll(0, 1) * roll(.4f, 1) * float(d->grows.size()))); const Entry* e = catalog_.named(d->grows[which]); if (!e) continue; // the first kinds more often
    Item i = make(*e, {p.x, p.y + .5f}); i.z = on.z - .3f - roll(0, .15f); // just behind it, wherever it stands
     i.flip = roll(0, 1) < .5f; i.scale = i.scale * roll(.8f, 1.15f); if (e->pictures > 1) i.set("/AtlasIndex", int(roll(0, .999f) * float(e->pictures)));
    int id = level_.add(i).id; mine.push_back(id); rooting_.push_back({id, p, 0});
  }
  ui_.noise(Sound::Place); say(mine.empty() ? "There is no room on top of it" : "Press it again for another try. Ctrl+Z takes it away");
}

/** Gets a plant's foot into the ground at `y`, once the game shows it and its size is known. */
Editor::Foot Editor::foot(Item& i, float y) {
  Vec2 mid, half; if (!stage_ || !stage_->measured(i) || !stage_->box(i, mid, half) || half.y < .01f) return Foot::Unknown;
  if (const Entry* e = catalog_.find(i.ref); e && std::max(half.x, half.y) < .3f && e->first >= 0 && picture(i) != e->first) { i.set("/AtlasIndex", e->first); return Foot::Other; } // a crumb of the set: rather its best picture
  float small = std::min({1.f, TALLEST / (2 * half.y), 7 / (2 * half.x)}); i.scale = i.scale * small; i.pos.y = y - std::min(SUNK, half.y * small * .4f) - (mid.y - half.y) * small; return Foot::Down; // small things hardly sink in
}
bool Editor::stands(const Item& i) const {
  static const std::set<std::string> HANG{"Spider webs", "Wall plants", "Ruin details"}; const Entry* e = i.ground ? nullptr : catalog_.find(i.ref); return e && e->group == "Scenery" && !HANG.count(e->name);
}
void Editor::root(float dt) {
  if (!stage_ || stage_->state() != Stage::Editing) return; // opening can take long
  std::erase_if(rooting_, [&](Rooting& r) {
    Item* i = level_.find(r.id); if (!i || (r.waited += dt) > 6) return true; if (r.waited < .2f) return false;
    Item was = *i; Foot did = foot(*i, r.at.y); if (did == Foot::Unknown) return false; if (Item* k = kept_.find(r.id); k && *k == was) *k = *i; // part of the same step for undo
    if (did == Foot::Other) r.waited = -.3f; return did == Foot::Down;
  });
}
