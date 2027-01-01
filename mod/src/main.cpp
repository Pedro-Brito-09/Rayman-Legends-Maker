// Loads with the game as dinput8.dll, passes DirectInput through, and hooks Direct3D 9 and the window.
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <share.h>
#include <thread>
#include "bridge.h"
#include "doors.h"
#include "editor.h"
#include "version.h"

#ifdef EDITOR_TEST
extern int testPad; extern bool testPlays; extern bool testKeys[256]; // in tests the game hears these keys, not the keyboard
#endif
namespace {
std::wstring folder;     // the game's folder
Editor* editor;
IDirect3DDevice9* device;
HWND window; WNDPROC windowProc; bool leftEarly = false;
Input pending;           // collected between frames
std::recursive_mutex inputLock; // SetCapture and others re-enter the window procedure

template <class T> T swapSlot(void** slot, T replacement) {
  DWORD old; T before = reinterpret_cast<T>(*slot);
  if (reinterpret_cast<void*>(before) == reinterpret_cast<void*>(replacement)) return nullptr;
  VirtualProtect(slot, 4, PAGE_READWRITE, &old); *slot = reinterpret_cast<void*>(replacement); VirtualProtect(slot, 4, old, &old);
  return before;
}
void** vtable(void* o) { return *static_cast<void***>(o); }

/** Whether the press at `pending` is the second of a double click. The game's window does not ask Windows to say so. */
bool twice(bool told) {
  static LONG last = 0; static float x = 0, y = 0; static bool first = false; LONG now = GetMessageTime();
  bool yes = told || (first && DWORD(now - last) <= GetDoubleClickTime() && std::fabs(pending.x - x) <= 8 && std::fabs(pending.y - y) <= 8);
  last = now; x = pending.x; y = pending.y; first = !yes;
#ifdef EDITOR_TEST
  logf("press at %.0f %.0f time %ld double %d", double(x), double(y), now, yes);
#endif
  return yes;
}

LRESULT CALLBACK onMessage(HWND h, UINT m, WPARAM w, LPARAM l) {
  // The game crashes when the player switches to another program before it has started. It is told once it has.
  if (m == WM_ACTIVATEAPP) { leftEarly = !w && !bridge::started(); if (leftEarly) return 0; }
  bool eat = false;
  if (editor) {
    std::lock_guard<std::recursive_mutex> hold(inputLock);
    bool open = editor->open();
    pending.ctrl = GetKeyState(VK_CONTROL) < 0; pending.shift = GetKeyState(VK_SHIFT) < 0; pending.alt = GetKeyState(VK_MENU) < 0; pending.reach = GetKeyState('X') < 0 && !pending.ctrl;
    auto mouse = [&] { pending.x = float(short(LOWORD(l))); pending.y = float(short(HIWORD(l))); };
    switch (m) {
      case WM_KEYDOWN: case WM_SYSKEYDOWN:
        pending.board = true; if (open || w == VK_F2 || (w == Editor::SUITCASE && !(l & (1 << 30)) && editor->takesSuitcase())) pending.keys.push_back(int(w));
        eat = w == VK_F2 || (w == Editor::SUITCASE && editor->takesSuitcase()) || (open && editor->wantsKeys()); break;
      case WM_CHAR: if (open) { if (w >= 32 && w < 127) pending.typed += char(w); eat = editor->wantsKeys(); } break;
      case WM_MOUSEMOVE: mouse(); break;
      case WM_LBUTTONDBLCLK: case WM_LBUTTONDOWN: mouse(); pending.dbl |= twice(m == WM_LBUTTONDBLCLK); pending.down = pending.pressed = true; if (open) SetCapture(h); eat = open; break;
      case WM_LBUTTONUP: mouse(); if (pending.down) pending.released = true; pending.down = false; if (open) ReleaseCapture(); eat = open; break;
      case WM_RBUTTONDOWN: mouse(); pending.rdown = pending.rpressed = true; eat = open; break;
      case WM_RBUTTONUP: mouse(); pending.rdown = false; eat = open; break;
      case WM_MBUTTONDOWN: mouse(); pending.mdown = pending.mpressed = true; eat = open; break;
      case WM_MBUTTONUP: mouse(); pending.mdown = false; eat = open; break;
      case WM_MOUSEWHEEL: pending.wheel += float(GET_WHEEL_DELTA_WPARAM(w)) / WHEEL_DELTA; eat = open; break;
      case WM_KILLFOCUS: pending.down = pending.rdown = pending.mdown = false; break;
      case WM_SETCURSOR: if (open && LOWORD(l) == HTCLIENT) { SetCursor(LoadCursor(nullptr, IDC_ARROW)); return TRUE; } break;
    }
  }
  return eat ? 0 : CallWindowProcW(windowProc, h, m, w, l);
}

std::atomic<uint16_t> padButtons[4]; // what is held on each gamepad

void drawFrame(IDirect3DDevice9* dev) {
  if (!editor || dev != device) return;
  if (leftEarly && bridge::started()) { leftEarly = false; CallWindowProcW(windowProc, window, WM_ACTIVATEAPP, FALSE, 0); }
  Input in;
  { std::lock_guard<std::recursive_mutex> hold(inputLock); in = pending; pending.keys.clear(); pending.board = false; pending.typed.clear(); pending.wheel = 0; pending.pressed = pending.released = pending.rpressed = pending.mpressed = pending.dbl = false; }
  for (auto& p : padButtons) in.pad |= p;
  RECT r{}; GetClientRect(window, &r);
  editor->frame(dev, in, float(r.right), float(r.bottom));
}

HRESULT(WINAPI* realPresent)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
HRESULT WINAPI onPresent(IDirect3DDevice9* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e) { drawFrame(d); return realPresent(d, a, b, c, e); }
HRESULT(WINAPI* realReset)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
HRESULT WINAPI onReset(IDirect3DDevice9* d, D3DPRESENT_PARAMETERS* p) { if (editor && d == device) editor->deviceLost(); HRESULT r = realReset(d, p); logf("reset %ux%u -> %08lx", p->BackBufferWidth, p->BackBufferHeight, r); return r; }

HRESULT(WINAPI* realPresentEx)(IDirect3DDevice9Ex*, const RECT*, const RECT*, HWND, const RGNDATA*, DWORD);
HRESULT WINAPI onPresentEx(IDirect3DDevice9Ex* d, const RECT* a, const RECT* b, HWND c, const RGNDATA* e, DWORD f) { drawFrame(d); return realPresentEx(d, a, b, c, e, f); }
HRESULT(WINAPI* realResetEx)(IDirect3DDevice9Ex*, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*);
HRESULT WINAPI onResetEx(IDirect3DDevice9Ex* d, D3DPRESENT_PARAMETERS* p, D3DDISPLAYMODEEX* m) { if (editor && d == device) editor->deviceLost(); HRESULT r = realResetEx(d, p, m); logf("resetEx %ux%u -> %08lx", p->BackBufferWidth, p->BackBufferHeight, r); return r; }

void deviceReady(IDirect3DDevice9* made, HWND w, const D3DPRESENT_PARAMETERS* p, bool ex) {
  device = made;
  logf("device ready, %s, window %p, %ux%u", ex ? "9Ex" : "9", static_cast<void*>(w), p->BackBufferWidth, p->BackBufferHeight);
  if (auto f = swapSlot(&vtable(device)[17], onPresent)) realPresent = f;
  if (auto f = swapSlot(&vtable(device)[16], onReset)) realReset = f;
  if (ex) {
    if (auto f = swapSlot(&vtable(device)[121], onPresentEx)) realPresentEx = f;
    if (auto f = swapSlot(&vtable(device)[132], onResetEx)) realResetEx = f;
  }
  if (editor) return;
  editor = new Editor(folder); editor->lookForUpdate();
  window = p->hDeviceWindow ? p->hDeviceWindow : w;
  windowProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(onMessage)));
}
/** Checks the game version and installs the game hooks, once. */
bool ready() {
  static bool ok = [] {
    if (!bridge::supported()) {
      logf("unknown game version: the mod stays off");
      std::thread([] { MessageBoxW(nullptr, L"The level editor does not know this version of Rayman Legends, so it stays off. The game itself works as usual.\n\nIt works with the newest Steam and Ubisoft Connect versions. Let Steam or Ubisoft Connect check the game's files, then add your other mods again.\n\nIf that does not help, send us LevelEditor\\log.txt from the game's folder.\n\nTo stop seeing this, delete dinput8.dll from the game's folder.", L"Rayman Legends level editor", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND | MB_TOPMOST); }).detach();
      return false;
    }
    if (!bridge::install()) { logf("could not hook the game: the mod stays off"); return false; }
    Doors::install(folder);
    return true;
  }();
  return ok;
}

HRESULT(WINAPI* realCreateDevice)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
HRESULT WINAPI onCreateDevice(IDirect3D9* o, UINT a, D3DDEVTYPE t, HWND w, DWORD flags, D3DPRESENT_PARAMETERS* p, IDirect3DDevice9** out) {
  HRESULT r = realCreateDevice(o, a, t, w, flags, p, out);
  if (SUCCEEDED(r) && out && *out) deviceReady(*out, w, p, false);
  return r;
}
HRESULT(WINAPI* realCreateDeviceEx)(IDirect3D9Ex*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, D3DDISPLAYMODEEX*, IDirect3DDevice9Ex**);
HRESULT WINAPI onCreateDeviceEx(IDirect3D9Ex* o, UINT a, D3DDEVTYPE t, HWND w, DWORD flags, D3DPRESENT_PARAMETERS* p, D3DDISPLAYMODEEX* m, IDirect3DDevice9Ex** out) {
  HRESULT r = realCreateDeviceEx(o, a, t, w, flags, p, m, out);
  if (SUCCEEDED(r) && out && *out) deviceReady(*out, w, p, true);
  return r;
}
using Create9 = IDirect3D9*(WINAPI*)(UINT);
Create9 realCreate9;
IDirect3D9* WINAPI onCreate9(UINT v) {
  IDirect3D9* d = realCreate9(v);
  if (d && ready()) if (auto f = swapSlot(&vtable(d)[16], onCreateDevice)) realCreateDevice = f;
  return d;
}
// The game looks up Direct3DCreate9Ex by name and only falls back to Direct3DCreate9.
using Create9Ex = HRESULT(WINAPI*)(UINT, IDirect3D9Ex**);
Create9Ex realCreate9Ex;
HRESULT WINAPI onCreate9Ex(UINT v, IDirect3D9Ex** out) {
  HRESULT r = realCreate9Ex(v, out);
  if (SUCCEEDED(r) && out && *out && ready()) if (auto f = swapSlot(&vtable(*out)[20], onCreateDeviceEx)) realCreateDeviceEx = f;
  return r;
}
FARPROC(WINAPI* realGetProcAddress)(HMODULE, LPCSTR);
FARPROC WINAPI onGetProcAddress(HMODULE m, LPCSTR name) {
  FARPROC f = realGetProcAddress(m, name);
  if (!f || reinterpret_cast<uintptr_t>(name) < 0x10000 || strcmp(name, "Direct3DCreate9Ex")) return f;
  realCreate9Ex = reinterpret_cast<Create9Ex>(reinterpret_cast<void*>(f));
  return reinterpret_cast<FARPROC>(reinterpret_cast<void*>(onCreate9Ex));
}

// The game reads keyboard and mouse through DirectInput and grabs the mouse for itself.
// We keep the mouse shared, and hide both from the game while the editor is open. Before a run begins it only hears Esc.
HRESULT(WINAPI* realState)(IDirectInputDevice8W*, DWORD, void*);
HRESULT WINAPI onState(IDirectInputDevice8W* d, DWORD size, void* data) {
  HRESULT r = realState(d, size, data);
  if (SUCCEEDED(r) && editor && (editor->open() || editor->holding())) { auto b = static_cast<uint8_t*>(data); const uint8_t esc = size == 256 && !editor->open() ? b[DIK_ESCAPE] : uint8_t(0); memset(data, 0, size); if (esc) b[DIK_ESCAPE] = esc; }
  return r;
}
HRESULT(WINAPI* realData)(IDirectInputDevice8W*, DWORD, DIDEVICEOBJECTDATA*, DWORD*, DWORD);
HRESULT WINAPI onData(IDirectInputDevice8W* d, DWORD size, DIDEVICEOBJECTDATA* data, DWORD* count, DWORD flags) {
  HRESULT r = realData(d, size, data, count, flags);
  if (SUCCEEDED(r) && count && editor) { if (editor->open()) *count = 0; else if (editor->holding() && data) { DWORD n = 0; for (DWORD k = 0; k < *count; k++) if (data[k].dwOfs == DIK_ESCAPE || !(data[k].dwData & 0x80)) data[n++] = data[k]; *count = n; } }
  return r;
}
HRESULT(WINAPI* realLevel)(IDirectInputDevice8W*, HWND, DWORD);
HRESULT WINAPI onLevel(IDirectInputDevice8W* d, HWND w, DWORD flags) { return realLevel(d, w, (flags & ~DWORD(DISCL_EXCLUSIVE)) | DISCL_NONEXCLUSIVE); }
HRESULT(WINAPI* realCreateInput)(IDirectInput8W*, REFGUID, IDirectInputDevice8W**, IUnknown*);
HRESULT WINAPI onCreateInput(IDirectInput8W* o, REFGUID id, IDirectInputDevice8W** out, IUnknown* outer) {
  HRESULT r = realCreateInput(o, id, out, outer);
  if (FAILED(r) || !out || !*out) return r;
  if (auto f = swapSlot(&vtable(*out)[9], onState)) realState = f;
  if (auto f = swapSlot(&vtable(*out)[10], onData)) realData = f;
  if (auto f = swapSlot(&vtable(*out)[13], onLevel)) realLevel = f;
  return r;
}

// It asks Windows for keys and XInput for gamepads.
bool editing() { return editor && editor->open(); }
bool deaf(int k) { return editor && (editor->open() || (k == Editor::SUITCASE && editor->takesSuitcase()) || (k != VK_ESCAPE && editor->holding())); }
SHORT(WINAPI* realKey)(int); SHORT(WINAPI* realAsyncKey)(int); DWORD(WINAPI* realPad)(DWORD, void*);
SHORT WINAPI onKey(int k) {
  if (k == VK_RETURN && editor && editor->pressing()) return SHORT(0xff80);
#ifdef EDITOR_TEST
  if (testPlays) return SHORT(testKeys[k & 255] && !(editor && editor->holding() && k != VK_ESCAPE) ? 0xff80 : 0);
#endif
  return deaf(k) ? SHORT(0) : realKey(k); }
SHORT WINAPI onAsyncKey(int k) {
  if (k == VK_RETURN && editor && editor->pressing()) return SHORT(0xff80);
#ifdef EDITOR_TEST
  if (testPlays) return SHORT(testKeys[k & 255] && !(editor && editor->holding() && k != VK_ESCAPE) ? 0xff80 : 0);
#endif
  return deaf(k) ? SHORT(0) : realAsyncKey(k); }
DWORD WINAPI onPad(DWORD index, void* state) { DWORD r = realPad(index, state);
#ifdef EDITOR_TEST
  static const bool from = [] { if (GetFileAttributesW((folder + L"\\LevelEditor\\testpad").c_str()) != INVALID_FILE_ATTRIBUTES) testPad = 0; logf("the game asks for gamepads"); return true; }(); (void)from;
  if (testPad >= 0 && index == 0 && state) { static DWORD packet; memset(state, 0, 16); *static_cast<DWORD*>(state) = ++packet; static_cast<uint16_t*>(state)[2] = uint16_t(testPad); r = 0; }
#endif
if (index < 4) padButtons[index] = !r && state ? reinterpret_cast<uint16_t*>(state)[2] : uint16_t(0); if (!r && state && index < 4 && editor && editor->takesSuitcase()) static_cast<uint16_t*>(state)[2] &= uint16_t(~Editor::SUITCASE_PAD); if (!r && state && editor && (editor->open() || editor->holding())) { const uint16_t start = editing() ? 0 : padButtons[index & 3] & 0x10; memset(static_cast<char*>(state) + 4, 0, 12); memcpy(static_cast<char*>(state) + 4, &start, 2); } return r; } // after the packet number come the buttons and sticks

/** Points one imported function of the exe at ours. `name` may be an ordinal. */
void* hookImport(const char* dll, const char* name, void* ours) {
  auto base = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
  auto d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
  for (; d->Name; d++) {
    if (_stricmp(reinterpret_cast<char*>(base + d->Name), dll) || !d->OriginalFirstThunk) continue;
    auto names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->OriginalFirstThunk), slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + d->FirstThunk);
    for (; names->u1.AddressOfData; names++, slots++)
      if (reinterpret_cast<uintptr_t>(name) < 0x10000 ? IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && IMAGE_ORDINAL(names->u1.Ordinal) == reinterpret_cast<uintptr_t>(name) : !IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal) && !strcmp(reinterpret_cast<char*>(reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData)->Name), name)) return swapSlot(reinterpret_cast<void**>(&slots->u1.Function), ours);
  }
  return nullptr;
}
}

void logf(const char* format, ...) {
  static std::mutex lock; static FILE* f = nullptr;
  std::lock_guard<std::mutex> hold(lock);
  if (!f) { CreateDirectoryW((folder + L"\\LevelEditor").c_str(), nullptr); f = _wfsopen((folder + L"\\LevelEditor\\log.txt").c_str(), L"w", _SH_DENYNO); if (!f) return; }
  SYSTEMTIME t; GetLocalTime(&t); fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
  va_list a; va_start(a, format); vfprintf(f, format, a); va_end(a); fputc('\n', f); fflush(f);
}

extern "C" HRESULT WINAPI DirectInput8Create(HINSTANCE i, DWORD v, REFIID id, void** out, IUnknown* outer) {
  using F = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, void**, IUnknown*);
  static F real = [] { wchar_t p[MAX_PATH]; GetSystemDirectoryW(p, MAX_PATH); HMODULE m = LoadLibraryW((std::wstring(p) + L"\\dinput8.dll").c_str()); return m ? reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(m, "DirectInput8Create"))) : nullptr; }();
  if (!real) return E_FAIL;
  HRESULT r = real(i, v, id, out, outer);
  if (SUCCEEDED(r) && out && *out && bridge::supported()) if (auto f = swapSlot(&vtable(*out)[3], onCreateInput)) realCreateInput = f;
  return r;
}

// The archive of the asset packs has one name for the game and another in its folder.
decltype(&CreateFileA) realCreateFile; decltype(&GetFileAttributesA) realAttributes; decltype(&GetFileAttributesExA) realAttributesEx;
HANDLE WINAPI onCreateFile(LPCSTR f, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES a, DWORD how, DWORD flags, HANDLE like) { if (bridge::wantsPacks(f)) return CreateFileW((folder + L"\\RL_Maker.ipk").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, a, OPEN_EXISTING, flags, like); return realCreateFile(f, access, share, a, how, flags, like); }
DWORD WINAPI onAttributes(LPCSTR f) { return bridge::wantsPacks(f) ? GetFileAttributesW((folder + L"\\RL_Maker.ipk").c_str()) : realAttributes(f); }
BOOL WINAPI onAttributesEx(LPCSTR f, GET_FILEEX_INFO_LEVELS level, LPVOID out) { return bridge::wantsPacks(f) ? GetFileAttributesExW((folder + L"\\RL_Maker.ipk").c_str(), level, out) : realAttributesEx(f, level, out); }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, void*) {
  if (why == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(h);
    wchar_t p[MAX_PATH]; GetModuleFileNameW(h, p, MAX_PATH); folder = p; folder.resize(folder.find_last_of(L'\\'));
    realCreate9 = reinterpret_cast<Create9>(hookImport("d3d9.dll", "Direct3DCreate9", reinterpret_cast<void*>(onCreate9)));
    realGetProcAddress = reinterpret_cast<decltype(realGetProcAddress)>(hookImport("KERNEL32.dll", "GetProcAddress", reinterpret_cast<void*>(onGetProcAddress)));
    realKey = reinterpret_cast<decltype(realKey)>(hookImport("USER32.dll", "GetKeyState", reinterpret_cast<void*>(onKey)));
    realAsyncKey = reinterpret_cast<decltype(realAsyncKey)>(hookImport("USER32.dll", "GetAsyncKeyState", reinterpret_cast<void*>(onAsyncKey)));
    realPad = reinterpret_cast<decltype(realPad)>(hookImport("XINPUT1_3.dll", MAKEINTRESOURCEA(2), reinterpret_cast<void*>(onPad)));
    auto sameFor = [](const char* name, auto& real, auto* ours) { real = reinterpret_cast<std::remove_reference_t<decltype(real)>>(hookImport("KERNEL32.dll", name, reinterpret_cast<void*>(ours))); }; sameFor("CreateFileA", realCreateFile, onCreateFile); sameFor("GetFileAttributesA", realAttributes, onAttributes); sameFor("GetFileAttributesExA", realAttributesEx, onAttributesEx);
    logf("level editor " EDITOR_VERSION " loaded%s", realKey && realAsyncKey && realPad ? "" : ", but the input hooks are incomplete");
  }
  return TRUE;
}
