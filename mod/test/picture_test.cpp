// A player's .png as scenery: made, put into the archive, and used by a level. Run by pictures.mjs in a folder that borrows the game's archives.
#include <windows.h>
#include <cstdio>
#include "../src/cook.h"
#include "../src/picture.h"
void logf(const char*, ...) {}
static int bad; static void ok(bool b, const char* what) { printf("%s  %s\n", b ? "ok " : "BAD", what); bad += !b; }
int wmain(int n, wchar_t** a) {
  if (n < 2) return 2; const std::wstring dir = a[1]; if (n > 3) { std::vector<pack::Blob> all; const std::string why = picture::convert(a[2], "leaf", all); printf("%s\n", why.c_str()); if (!why.empty()) return 1; return pack::write(a[3], all) ? 0 : 1; }
  auto make = [&](const wchar_t* file, const char* id) { std::vector<pack::Blob> all; std::string why = picture::convert(dir + L"\\" + file, id, all); if (!why.empty()) return why; if (!pack::write(dir + L"\\t.ipk", all)) return std::string("cannot write"); PackReport r; Pack p; p.id = id; p.name = id; p.own = true; why = pack::make(dir, {{dir + L"\\t.ipk", p}}, "", r); return why.empty() ? pack::swap(dir) : why; };
  ok(make(L"leaf.png", "my-leaf").empty(), "a picture is put in"); ok(make(L"grey.png", "my-grey").empty(), "another is put in next to it"); ok(make(L"leaf.png", "my-leaf").empty(), "the first can be put in again"); ok(!make(L"text.png", "my-text").empty(), "a file that is no picture is not"); ok(!make(L"clear.png", "my-clear").empty(), "an empty picture is not");
  Catalog c; ok(c.open(dir), "the game opens"); c.openPacks(dir); ok(c.packs().size() == 2, "both are there"); const Entry* e = c.find("world/pictures/my-leaf.isc#f0"); ok(e && e->kind == Entry::Scenery && e->pack == "my-leaf" && e->name == "my-leaf", "it is scenery in the palette"); if (!e) return 1;
  Level l; auto add = [&](const Entry* x, Vec2 at) -> Item& { Item i; i.id = int(l.items.size()) + 1; i.ref = x->ref; i.pos = at; l.items.push_back(i); return l.items.back(); }; add(c.named("Start"), {0, 1}); Item& i = add(e, {12, 7}); i.scale = {2, 3}; i.angle = .5f;
  Level round; std::string why; ok(round.load(l.save(), why) && round.items.size() == 2, "a level keeps it when it is saved"); for (bool play : {true, false}) { Cook k(c); Bytes out; Value v; ok(k.level(l, play, nullptr, out) && c.codec().read(out, "scene", v), play ? "the level is made to play" : "and to edit"); int found = 0; for (auto& f : v["FRISE"].items()) if (f["ConfigName"]["file"].str() == "my-leaf.fcg") { found++; ok(std::fabs(f["POS2D"][0].f() - 12) < .01f && std::fabs(f["SCALE"][1].f() - 3) < .01f && f["PointsList"]["LocalPoints"].size() == 2, "it stands where it was put"); } ok(found == 1, "it is in the scene once"); }
  printf("%d bad\n", bad); return bad;
}
