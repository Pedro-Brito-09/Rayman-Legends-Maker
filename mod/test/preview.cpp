// Draws the UI in a hidden window and saves a picture, so the look can be checked without the game.
#include "../src/ui.h"
int wmain(int argc, wchar_t** argv) {
  if (argc < 3) return 1;
  GameFiles files; files.open(argv[1]);
  HWND w = CreateWindowA("STATIC", "", WS_OVERLAPPEDWINDOW, 0, 0, 1536, 853, nullptr, nullptr, nullptr, nullptr);
  D3DPRESENT_PARAMETERS p{}; p.Windowed = 1; p.SwapEffect = D3DSWAPEFFECT_DISCARD; p.BackBufferWidth = 1536; p.BackBufferHeight = 853; p.BackBufferFormat = D3DFMT_X8R8G8B8; p.hDeviceWindow = w;
  IDirect3DDevice9* dev = nullptr; IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
  if (FAILED(d3d->CreateDevice(0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &p, &dev))) { puts("no device"); return 1; }
  Gfx g(files); Ui ui(g); Input in; in.x = 260; in.y = 300;
  dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0xff1a3366, 1, 0);
  if (!g.begin(dev)) { puts("begin failed"); return 1; }
  ui.begin(in, .016f);
  ui.panel({20, 20, 330, 330}, "Level editor");
  ui.label("Point", 50, 100); ui.iconButton("a", {150, 82, 36, 36}, Icon::Left); ui.label("5 of 13", 230, 100, 15, INK, .5f); ui.iconButton("b", {274, 82, 36, 36}, Icon::Right);
  ui.label("Height", 50, 150); ui.iconButton("c", {150, 132, 36, 36}, Icon::Down); ui.label("-1.50", 230, 150, 15, INK, .5f); ui.iconButton("d", {274, 132, 36, 36}, Icon::Up);
  ui.iconButton("e", {50, 190, 36, 36}, Icon::Reset); ui.button("f", {100, 192, 100, 32}, "Play"); ui.button("g", {210, 192, 100, 32}, "Select", true);
  bool v = true; float k = .4f; std::string t; ui.checkbox("h", {50, 236, 120, 24}, "Snap to grid", v); ui.slider("i", {190, 236, 120, 24}, k, 0, 1); ui.textField("j", {50, 270, 260, 28}, t, "Search objects");
  ui.panel({400, 20, 860, 60}); ui.tip("Undo (Ctrl+Z)");
  ui.end(); g.end();
  using Save = HRESULT(WINAPI*)(LPCWSTR, int, IDirect3DSurface9*, const void*, const void*);
  auto save = reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(LoadLibraryA("d3dx9_43.dll"), "D3DXSaveSurfaceToFileW")));
  IDirect3DSurface9* back; dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back);
  printf("%s\n", save && SUCCEEDED(save(argv[2], 3, back, nullptr, nullptr)) ? "saved" : "save failed");
}
