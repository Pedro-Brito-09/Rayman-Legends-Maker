// Checks the colour conversions, then plays with the colour window in a hidden window as a player would, and saves pictures of it.
// Arguments: the game's folder, and a folder for the pictures (optional).
#include <functional>
#include "../src/photo.h"
#include "../src/ui.h"
void logf(const char*, ...) {}
static int bad = 0;
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); bad++; } } while (0)

static void conversions() {
  int off = 0; for (uint32_t c = 0; c < 1u << 24; c++) off += toRgb(toHsv(c)) != c; CHECK(off == 0);
  Hsv blue{.6f, .7f, .8f}; Hsv grey = toHsv(0x808080, blue), black = toHsv(0, blue); CHECK(grey.h == blue.h && grey.s == 0); CHECK(black.h == blue.h && black.s == blue.s && black.v == 0); CHECK(toRgb({1, 1, 1}) == 0xff0000); CHECK(toHsv(0xff0000, {1, 1, 1}).h == 1);
  uint32_t c = 0; auto reads = [&](const char* t, uint32_t want, bool brief = false) { c = 1; return readHex(t, c, brief) && c == want; };
  CHECK(reads("#FF8800", 0xff8800)); CHECK(reads("ff8800", 0xff8800)); CHECK(reads(" #Ff-88 00; ", 0xff8800)); CHECK(reads("color: ff8800", 0xff8800)); CHECK(reads("#112233#445566", 0x445566)); CHECK(reads("#11223344", 0x112233)); CHECK(reads("#f80", 0xff8800, true));
  CHECK(!readHex("#f80", c, false)); CHECK(!readHex("", c, true)); CHECK(!readHex("hello", c, true)); CHECK(!readHex("#12345", c, true)); CHECK(tidyHex("zz12x") == "#12"); CHECK(hexOf(0xff00ab12) == "#00AB12");
}

int wmain(int argc, wchar_t** argv) {
  conversions(); if (argc < 2) return bad != 0;
  GameFiles files; files.open(argv[1]);
  HWND w = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, 1536, 864, nullptr, nullptr, nullptr, nullptr);
  D3DPRESENT_PARAMETERS pp{}; pp.Windowed = 1; pp.SwapEffect = D3DSWAPEFFECT_DISCARD; pp.BackBufferWidth = 1536; pp.BackBufferHeight = 864; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.hDeviceWindow = w;
  IDirect3DDevice9* dev = nullptr; IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
  if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dev))) { puts("no device"); return 1; }
  Gfx g(files); Ui ui(g); Dropper dropper; Input in;
  // A pretend editor: a panel with four colours, a level behind it, and undo steps as in Editor::remember.
  uint32_t sky = 0xff1b3565, light = 0xff808080, tint = 0xffffff; int owner = 7, steps = 0, clicks = 0, writes = 0, news = 0; bool page = true, escaped = false; float extra = 0; uint32_t kept[3] = {sky, light, tint};
  auto frame = [&] {
    dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff3a6ea5, 1, 0); D3DRECT spot{300, 300, 420, 420}; dev->Clear(1, &spot, D3DCLEAR_TARGET, 0xffe0a040, 1, 0); D3DRECT dot{350, 350, 351, 351}; dev->Clear(1, &dot, D3DCLEAR_TARGET, 0xff12ab34, 1, 0);
    if (ui.dropping()) { if (dropper.came()) ui.dropped(dropper.x, dropper.y, dropper.pixels); Vec2 at = ui.dropAt(); if (ui.dropping()) dropper.ask(dev, int(at.x), int(at.y)); }
    if (!g.begin(dev)) { puts("begin failed"); exit(1); }
    ui.begin(in, .016f); g.fill({340, 340, 30, 30}, 0xffff00ff); // a mark of the editor over the level
    if (page) ui.layer("side", {340, 0}, 1, [&] {
      float x = ui.w() - 308; ui.panel({ui.w() - 330, 54, 324, 624});
      ui.scroll("mood", {x - 6, 108, 292, 550}, [&](float y) {
        ui.label("Sky", x, y + 10); writes += ui.colour("sky", {x, y + 22, 274, 28}, sky); y += 60; ui.label("Light (middle grey is normal)", x, y + 10); writes += ui.colour("light", {x, y + 22, 274, 28}, light); y += 60;
        uint32_t c = tint, was = c; ui.label("Tint", x, y + 10); if (ui.colour("tint" + std::to_string(owner), {x, y + 22, 274, 28}, c) && c != was) tint = c, writes++; y += 60 + extra;
        return y + 900 - 108;
      }); return true; });
    news += ui.picker(); escaped = ui.in.key(VK_ESCAPE) && !ui.typing(); clicks += ui.in.pressed && !ui.overPanel();
    if (!ui.in.down && !ui.typing() && (kept[0] != sky || kept[1] != light || kept[2] != tint)) { steps++; kept[0] = sky; kept[1] = light; kept[2] = tint; }
    ui.rest(); ui.end(); g.end(); in.pressed = in.released = in.rpressed = in.dbl = false; in.keys.clear(); in.typed.clear(); in.wheel = 0;
  };
  auto run = [&](int n) { while (n--) frame(); };
  auto at = [&](float x, float y) { in.x = x * 1.2f; in.y = y * 1.2f; }; auto down = [&](float x, float y) { at(x, y); in.down = in.pressed = true; frame(); }; auto up = [&] { in.down = false; in.released = true; frame(); frame(); };
  auto click = [&](float x, float y) { at(x, y); frame(); down(x, y); up(); }; auto key = [&](int k) { in.keys.push_back(k); frame(); }; auto type = [&](const char* t) { for (; *t; t++) { in.typed = *t; in.keys.push_back(toupper(*t)); frame(); } };
  auto shot = [&](const wchar_t* name) {
    if (argc < 3) return; using Save = HRESULT(WINAPI*)(LPCWSTR, int, IDirect3DSurface9*, const void*, const void*); static auto save = reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryA("d3dx9_43.dll"), "D3DXSaveSurfaceToFileW")));
    IDirect3DSurface9* back; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back); if (!save || FAILED(save((std::wstring(argv[2]) + L"\\" + name).c_str(), 3, back, nullptr, nullptr))) puts("save failed"); back->Release();
  };
  const float X = ui.w() ? 0 : 1280, S = X - 308 + 100, SKY = 144, LIGHT = 204, TINT = 264; // the middle of the swatches
  auto window = [&](float swatch) { return Vec2{X - 308 - 274 - 22 + 21, std::max(54.f, swatch - 352 * .4f) + 28}; }; // the corner of its square
  run(40); CHECK(writes == 0); shot(L"0-closed.png");

  // Opening and closing changes nothing.
  click(S, SKY); run(40); at(900, 400); run(5); shot(L"1-open.png"); CHECK(sky == 0xff1b3565); key(VK_ESCAPE); CHECK(!escaped); run(30); CHECK(sky == 0xff1b3565 && writes == 0 && steps == 0 && news == 0); key(VK_ESCAPE); CHECK(escaped);
  // One drag over the square, ending far outside it, is one step.
  click(S, SKY); run(30); Vec2 q = window(SKY); down(q.x + 20, q.y + 100); for (int k = 0; k < 20; k++) { at(q.x + 20 + 30 * float(k), q.y + 100 - 20 * float(k)); frame(); CHECK(ui.picking()); } frame(); CHECK(sky == 0xff0062ff || (sky & 0xff) == 0xff); CHECK(steps == 0 && writes > 5); shot(L"2-drag.png"); up(); CHECK(steps == 1 && clicks == 0); uint32_t strong = sky;
  // To grey and back: the hue stays.
  auto to = [&](float dx, float dy) { down(q.x + 90, q.y + 70); at(q.x + dx, q.y + dy); frame(); up(); };
  to(-40, 70); CHECK((sky & 0xff) == (sky >> 16 & 0xff) && sky != 0xff000000); to(400, -50); CHECK(sky == strong); to(90, 300); CHECK(sky == 0xff000000); to(400, -50); CHECK(sky == strong); CHECK(steps == 5);
  // The hue strip.
  down(q.x + 212, q.y); frame(); at(q.x + 212, q.y + 47); frame(); frame(); CHECK((sky >> 8 & 0xff) == 0xff && (sky & 0xff) < 12); up(); CHECK(steps == 6);
  // Undo from outside while it is open is taken over, not written back.
  int w0 = writes; sky = 0xff204060; kept[0] = sky; run(5); CHECK(sky == 0xff204060 && writes == w0);
  // Typing. Keys stay away from the editor.
  click(q.x + 170, q.y + 165); run(8); CHECK(ui.typing()); shot(L"3-typing.png"); type("fzf88"); CHECK(sky == 0xff204060); type("00"); frame(); CHECK(sky == 0xffff8800 && steps == 6); key(VK_RETURN); run(3); CHECK(!ui.typing() && steps == 7 && ui.dropping() == false);
  click(q.x + 170, q.y + 165); type("123456"); frame(); CHECK(sky == 0xff123456); key(VK_ESCAPE); CHECK(!escaped); run(2); CHECK(sky == 0xffff8800 && steps == 7); // Esc: as before the typing, and the window stays
  click(q.x + 170, q.y + 165); type("0af"); key(VK_RETURN); run(3); CHECK(sky == 0xff00aaff && steps == 8);
  // The patch with the old colour, and a preset.
  click(q.x + 72, q.y + 166); run(2); CHECK(sky == 0xff1b3565); click(q.x + 10, q.y + 202); run(2); CHECK(sky == 0xffffffff);
  // A click beside it closes it and does nothing else.
  click(300, 500); run(2); CHECK(clicks == 0 && news == 1 && ui.recent.size() == 1 && ui.recent[0] == 0xffffff); click(300, 500); CHECK(clicks == 1); clicks = 0;
  // Another swatch opens straight away; a second click closes.
  click(S, LIGHT); run(30); Vec2 l = window(LIGHT); at(l.x + 100, l.y + 100); click(S, TINT); run(30); l = window(TINT); down(l.x + 180, l.y + 5); up(); CHECK(tint != 0xffffff && light == 0xff808080 && tint >> 24 == 0); click(S, TINT); run(30); uint32_t t0 = tint; down(l.x + 50, l.y + 70); up(); CHECK(tint == t0 && clicks == 1); clicks = 0;
  // Something else gets selected in the middle of a drag: it is not touched.
  click(S, TINT); run(30); down(l.x + 100, l.y + 40); at(l.x + 60, l.y + 80); frame(); owner = 8; tint = 0x334455; kept[2] = tint; run(3); CHECK(tint == 0x334455 && !ui.picking()); up(); CHECK(tint == 0x334455);
  // The page goes away in the middle of typing.
  click(S, SKY); run(30); q = window(SKY); click(q.x + 170, q.y + 165); CHECK(ui.typing()); page = false; run(2); CHECK(!ui.typing()); page = true; run(30); clicks = 0; down(q.x + 50, q.y + 70); up(); CHECK(clicks == 1); clicks = 0;
  // The wheel does not reach the panel or the level through it; scrolling the swatch out of sight closes it.
  click(S, SKY); run(30); at(q.x + 60, q.y + 60); in.wheel = -5; frame(); run(20); down(q.x + 60, q.y + 70); CHECK(ui.picking()); up(); at(S, 500); in.wheel = -9; frame(); run(40); down(q.x + 60, q.y + 70); CHECK(!ui.picking()); up(); in.wheel = 9; at(S, 500); frame(); run(40); clicks = 0;
  // From the level: the game's own pixel under the editor's mark.
  uint32_t before = sky; click(S, SKY); run(30); steps = 0; click(q.x + 70, q.y + 266); CHECK(ui.dropping()); at(350.5f / 1.2f, 350.5f / 1.2f); run(20); shot(L"4-dropper.png"); down(350.5f / 1.2f, 350.5f / 1.2f); for (int k = 0; k < 60 && ui.dropping(); k++) frame(); CHECK(!ui.dropping()); run(2); up(); run(20); CHECK(sky == 0xff12ab34 && steps == 1 && clicks == 0 && sky != before); at(700, 600); run(10); shot(L"5-after.png");
  click(q.x + 70, q.y + 266); CHECK(ui.dropping()); at(2, 2); run(10); key(VK_ESCAPE); CHECK(!ui.dropping() && !escaped); click(q.x + 70, q.y + 266); at(S, 500); run(3); shot(L"6-dropper-panel.png"); click(S, 500); CHECK(!ui.dropping() && sky == 0xff12ab34); 
  click(q.x + 210, q.y + 266); run(20); down(q.x + 60, q.y + 70); CHECK(!ui.picking()); up(); // Done
  for (int k = 0; k < 14; k++) { click(S, SKY); run(3); click(q.x + 10 + 23 * float(k % 10), q.y + (k < 10 ? 202.f : 60.f + 3 * float(k))); key(VK_ESCAPE); run(3); } CHECK(ui.recent.size() <= 10); click(S, SKY); run(30); at(700, 600); run(5); shot(L"7-recent.png");
  dropper.release(); ui.release(); g.release(); puts(bad ? "picker: FAILED" : "picker: all good"); return bad != 0;
}
