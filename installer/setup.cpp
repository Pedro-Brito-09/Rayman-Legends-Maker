// The installer: finds the game, gets the newest version of the mod from GitHub and puts it there. Holds no copy of the mod itself.
// setup.exe /install "folder"   does it without a window; the exit code is 0 if that worked.
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <string>
#include <thread>
#include <vector>
#include "../mod/src/release.h"

namespace {
enum { FOLDER = 100, BROWSE, INSTALL, REMOVE, CLOSE, NOTE, BAR }; constexpr UINT DONE = WM_APP + 1, PART = WM_APP + 2;
constexpr const wchar_t* NAME = L"Rayman Legends Maker";
HWND window, folderBox, note, bar, installButton, removeButton; HFONT normal, big; int dpi = 96; bool busy = false, failed = false; std::string newestVersion;
int px(int v) { return MulDiv(v, dpi, 96); }
std::wstring wide(const std::string& s, UINT page = CP_UTF8) { std::wstring w(size_t(MultiByteToWideChar(page, 0, s.data(), int(s.size()), nullptr, 0)), 0); MultiByteToWideChar(page, 0, s.data(), int(s.size()), w.data(), int(w.size())); return w; }
bool there(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
bool isGame(const std::wstring& f) { return !f.empty() && there(f + L"\\Rayman Legends.exe"); }

std::wstring registry(HKEY root, const wchar_t* key, const wchar_t* name) { wchar_t b[MAX_PATH * 2]; DWORD n = sizeof b; return RegGetValueW(root, key, name, RRF_RT_REG_SZ, nullptr, b, &n) ? L"" : b; }
/** Asks Steam's own files and Ubisoft Connect where the game is: it may be in a library on any disk. */
std::wstring findGame() {
  for (std::wstring steam : {registry(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"), registry(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath")}) {
    if (steam.empty()) continue; for (auto& c : steam) if (c == L'/') c = L'\\'; std::vector<std::wstring> all{steam}; std::string text;
    if (FILE* f = _wfopen((steam + L"\\steamapps\\libraryfolders.vdf").c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) && text.size() < (1u << 20)) text.append(b, n); fclose(f); }
    for (size_t at = 0; (at = text.find("\"path\"", at)) != std::string::npos;) { size_t a = text.find('"', at + 6), e = a == std::string::npos ? a : text.find('"', a + 1); if (e == std::string::npos) break; std::string p; for (size_t k = a + 1; k < e; k++) { p += text[k]; if (text[k] == '\\' && k + 1 < e && text[k + 1] == '\\') k++; } all.push_back(wide(p)); at = e + 1; }
    for (auto& lib : all) if (std::wstring g = lib + L"\\steamapps\\common\\Rayman Legends"; isGame(g)) return g;
  }
  for (const wchar_t* key : {L"SOFTWARE\\WOW6432Node\\Ubisoft\\Launcher\\Installs\\410", L"SOFTWARE\\Ubisoft\\Launcher\\Installs\\410"}) { std::wstring g = registry(HKEY_LOCAL_MACHINE, key, L"InstallDir"); for (auto& c : g) if (c == L'/') c = L'\\'; while (!g.empty() && g.back() == L'\\') g.pop_back(); if (isGame(g)) return g; }
  return L"";
}
bool mayWrite(const std::wstring& folder) { const std::wstring t = folder + L"\\leveleditor.tmp"; HANDLE h = CreateFileW(t.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr); if (h == INVALID_HANDLE_VALUE) return false; CloseHandle(h); return true; }
std::string install(const std::wstring& game, std::string& version, const std::function<void(float)>& progress) {
  release::Found f; Bytes dll; std::string bad = release::newest(f); if (bad.empty()) { version = f.version; bad = release::get(f, dll, progress); } return bad.empty() ? release::put(game, dll) : bad;
}

std::wstring folder() { wchar_t b[MAX_PATH * 2] = {}; GetWindowTextW(folderBox, b, MAX_PATH * 2); std::wstring f = b; while (!f.empty() && (f.back() == L'\\' || f.back() == L' ')) f.pop_back(); return f; }
void tell(const std::string& s, bool bad = false) { failed = bad; SetWindowTextW(note, wide(s).c_str()); InvalidateRect(note, nullptr, TRUE); }
/** Says what is in the folder, and which buttons make sense. */
void look(bool quiet = false) {
  const std::wstring f = folder(); const bool game = isGame(f); const std::string have = game ? release::installed(f) : ""; const bool mine = !have.empty() && have != "?";
  EnableWindow(installButton, game && have != "?" && !busy); EnableWindow(removeButton, mine && !busy); SetWindowTextW(installButton, mine ? !newestVersion.empty() && !release::newer(newestVersion, have) ? L"Install again" : L"Update" : L"Install"); if (quiet) return;
  const std::string news = newestVersion.empty() ? "" : " The newest is " + newestVersion + ".";
  if (f.empty()) tell("The game was not found. Press Browse and choose its folder."); else if (!game) tell("\"Rayman Legends.exe\" is not in this folder.", true); else if (have == "?") tell("Another mod in this folder uses the name dinput8.dll. The two cannot be used together.", true);
  else if (mine) tell(!newestVersion.empty() && !release::newer(newestVersion, have) ? "Version " + have + " is installed. That is the newest." : "Version " + have + " is installed." + news); else tell("The game was found. The mod is not installed yet." + news);
}
struct Result { std::string bad, version; bool found; };
void work(const std::wstring& game) {
  busy = true; look(true); tell("Getting the newest version from GitHub..."); SendMessageW(bar, PBM_SETPOS, 0, 0); ShowWindow(bar, SW_SHOW);
  std::thread([game] { auto* r = new Result{"", "", false}; r->bad = install(game, r->version, [](float p) { PostMessageW(window, PART, WPARAM(p * 1000), 0); }); PostMessageW(window, DONE, 0, reinterpret_cast<LPARAM>(r)); }).detach();
}
void start(const wchar_t* what) {
  const std::wstring f = folder(); if (!isGame(f)) return look(); const bool remove = !wcscmp(what, L"/remove");
  if (remove && MessageBoxW(window, L"Remove the level editor from the game?\n\nYour levels stay in the folder LevelEditor.", NAME, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
  if (!mayWrite(f)) { // starts over as administrator
    wchar_t me[MAX_PATH]; GetModuleFileNameW(nullptr, me, MAX_PATH); const std::wstring args = std::wstring(what) + L"-now \"" + f + L"\""; if (reinterpret_cast<INT_PTR>(ShellExecuteW(window, L"runas", me, args.c_str(), nullptr, SW_SHOWNORMAL)) > 32) DestroyWindow(window); else tell("Windows does not let this program write into the game's folder.", true); return;
  }
  if (!remove) return work(f);
  if (release::installed(f) == "?" || !DeleteFileW((f + L"\\dinput8.dll").c_str())) return tell("Cannot remove it. Close the game and try again.", true);
  release::tidy(f); look(true); tell("Removed. Your levels are still in the folder LevelEditor.");
}
void browse() {
  IFileOpenDialog* d = nullptr; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return; d->SetOptions(FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"The folder with \"Rayman Legends.exe\"");
  IShellItem* i = nullptr; PWSTR p = nullptr; if (SUCCEEDED(d->Show(window)) && SUCCEEDED(d->GetResult(&i)) && SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) { SetWindowTextW(folderBox, p); CoTaskMemFree(p); } if (i) i->Release(); d->Release();
}
LRESULT CALLBACK onMessage(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_COMMAND: if (LOWORD(w) == FOLDER && HIWORD(w) == EN_CHANGE) look(); else if (HIWORD(w) == BN_CLICKED) switch (LOWORD(w)) { case BROWSE: browse(); break; case INSTALL: start(L"/install"); break; case REMOVE: start(L"/remove"); break; case CLOSE: case IDCANCEL: if (!busy) DestroyWindow(h); break; } return 0;
    case PART: SendMessageW(bar, PBM_SETPOS, w, 0); return 0;
    case DONE: { auto* r = reinterpret_cast<Result*>(l); if (r->found) { newestVersion = r->version; if (!busy) look(); } else { busy = false; ShowWindow(bar, SW_HIDE); if (r->bad.empty()) newestVersion = r->version; look(true); if (r->bad.empty()) tell("Version " + r->version + " is installed. Start the game from Steam and press F2. From now on the mod updates itself."); else tell(r->bad + ".", true); } delete r; return 0; }
    case WM_CTLCOLORSTATIC: SetBkMode(HDC(w), TRANSPARENT); if (HWND(l) == note && failed) SetTextColor(HDC(w), RGB(176, 32, 16)); return LRESULT(GetSysColorBrush(COLOR_WINDOW));
    case WM_CLOSE: if (!busy) DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
HWND make(const wchar_t* kind, const wchar_t* text, DWORD style, int x, int y, int w, int h, int id, HFONT f = nullptr) { HWND c = CreateWindowExW(!wcscmp(kind, L"EDIT") ? WS_EX_CLIENTEDGE : 0, kind, text, WS_CHILD | WS_VISIBLE | style, px(x), px(y), px(w), px(h), window, HMENU(INT_PTR(id)), GetModuleHandleW(nullptr), nullptr); SendMessageW(c, WM_SETFONT, WPARAM(f ? f : normal), TRUE); return c; }
}

int WINAPI wWinMain(HINSTANCE me, HINSTANCE, PWSTR, int) {
  int n = 0; PWSTR* args = CommandLineToArgvW(GetCommandLineW(), &n); const std::wstring what = n > 1 ? args[1] : L""; std::wstring at = n > 2 ? args[2] : L"";
  if (what == L"/install") { std::string v; if (at.empty()) at = findGame(); if (!isGame(at)) return 2; return install(at, v, {}).empty() ? 0 : 1; }
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); INITCOMMONCONTROLSEX all{sizeof all, ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES}; InitCommonControlsEx(&all);
  HDC dc = GetDC(nullptr); dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(nullptr, dc); auto font = [&](int size, int weight) { return CreateFontW(-px(size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI"); }; normal = font(14, FW_NORMAL); big = font(24, FW_SEMIBOLD);
  WNDCLASSW c{}; c.lpfnWndProc = onMessage; c.hInstance = me; c.hIcon = LoadIconW(me, MAKEINTRESOURCEW(1)); c.hCursor = LoadCursorW(nullptr, IDC_ARROW); c.hbrBackground = GetSysColorBrush(COLOR_WINDOW); c.lpszClassName = L"RaymanLegendsMakerSetup"; RegisterClassW(&c);
  const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX; RECT r{0, 0, px(560), px(292)}; AdjustWindowRect(&r, style, FALSE); const int w = r.right - r.left, h = r.bottom - r.top;
  window = CreateWindowExW(0, c.lpszClassName, L"Rayman Legends Maker Setup", style, (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, me, nullptr);
  make(L"STATIC", NAME, 0, 24, 18, 512, 34, 0, big); make(L"STATIC", L"Level editor and online levels, inside the game", 0, 24, 54, 512, 22, 0); make(L"STATIC", L"Game folder", 0, 24, 94, 300, 20, 0);
  folderBox = make(L"EDIT", findGame().c_str(), WS_TABSTOP | ES_AUTOHSCROLL, 24, 116, 408, 27, FOLDER); make(L"BUTTON", L"Browse...", WS_TABSTOP, 440, 116, 96, 27, BROWSE);
  note = make(L"STATIC", L"", 0, 24, 156, 512, 44, NOTE); bar = make(PROGRESS_CLASSW, L"", 0, 24, 206, 512, 12, BAR); SendMessageW(bar, PBM_SETRANGE32, 0, 1000); ShowWindow(bar, SW_HIDE);
  installButton = make(L"BUTTON", L"Install", WS_TABSTOP | BS_DEFPUSHBUTTON, 24, 238, 150, 34, INSTALL); removeButton = make(L"BUTTON", L"Remove", WS_TABSTOP, 184, 238, 110, 34, REMOVE); make(L"BUTTON", L"Close", WS_TABSTOP, 426, 238, 110, 34, CLOSE);
  if (!at.empty()) SetWindowTextW(folderBox, at.c_str()); look(); ShowWindow(window, SW_SHOW); if (what == L"/install-now") start(L"/install"); else if (what == L"/remove-now") start(L"/remove");
  std::thread([] { release::Found f; if (release::newest(f).empty()) PostMessageW(window, DONE, 0, reinterpret_cast<LPARAM>(new Result{"", f.version, true})); }).detach();
  MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(window, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
  return 0;
}
