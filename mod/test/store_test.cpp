// The settings must never be lost: not when another program holds the file, not when they were never read, not when they are broken.
#include <windows.h>
#include <cstdio>
#include "../src/store.h"
int wmain(int, wchar_t** a) {
  int bad = 0; auto check = [&](const char* what, bool ok) { printf("%s %s\n", ok ? "ok " : "BAD", what); bad += !ok; };
  const std::wstring game = std::wstring(a[1]) + L"\\", file = game + L"LevelEditor\\settings.json"; auto text = [&] { std::string t; Store::read(file, t); return t; };
  const Value one = Value::object({{"id", "one"}}), two = Value::object({{"id", "two"}});
  { Store s(game); s.saveSettings(two); check("nothing is saved before the first look", text().empty()); check("begins with none", s.settings().find("id") == nullptr); s.saveSettings(one); check("then saves", text().find("one") != std::string::npos); }
  { Store s(game); s.settings(false); s.saveSettings(two); check("a glance is not a look", text().find("one") != std::string::npos); }
  { HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr); Store s(game); s.settings(); CloseHandle(h); s.saveSettings(two); check("a file that is held stays as it is", text().find("one") != std::string::npos); check("and is read later", s.settings()["id"].str() == "one"); }
  { Store::write(file, "{\"id\": \"on"); Store s(game); s.settings(); s.saveSettings(two); std::string t; Store::read(game + L"LevelEditor\\settings.broken.json", t); check("broken ones are kept aside", t == "{\"id\": \"on" && text().find("two") != std::string::npos); }
  { Store s(game); Level l; l.name = "Mine"; std::wstring f; std::string why; Level was; auto age = [&] { HANDLE h = CreateFileW(f.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr); FILETIME t; GetSystemTimeAsFileTime(&t); uint64_t n = (uint64_t(t.dwHighDateTime) << 32 | t.dwLowDateTime) - 6000000000ull; t = {DWORD(n), DWORD(n >> 32)}; SetFileTime(h, nullptr, nullptr, &t); CloseHandle(h); };
    check("a new level gets a file", s.save(l, f) && !f.empty()); l.author = "one"; age(); s.save(l, f, false, true); l.author = "two"; age(); for (int k = 0; k < 9; k++) { l.author += "."; s.save(l, f, false, false); }
    auto v = s.older(f); check("saving by itself does not push out older versions", v.size() == 1 && s.open(v[0].file, was, why) && was.author.empty()); check("but the newest is in the file", s.open(f, was, why) && was.author == l.author); }
  { Store s(game); Level l, m; std::string why; std::wstring f, g; l.name = "zz Hub"; l.hub = "0a1b2c3d"; l.under = "ffffffff"; l.about = "says \"hub\": \"11111111\""; check("a hub is under no other hub", m.load(l.save(), why) && m.hub == l.hub && m.under.empty() && m.about == l.about); s.save(l, f); Level u; u.name = "zz Under"; u.under = l.hub; u.online = "7-abcdef"; check("a level keeps its hub", m.load(u.save(), why) && m == u && u.save().find("\"hub\"") == std::string::npos); s.save(u, g);
    int seen = 0; for (auto& e : s.list()) { if (e.file == f) seen += e.hub == "0a1b2c3d" && e.under.empty() && e.online.empty(); if (e.file == g) seen += e.hub.empty() && e.under == "0a1b2c3d" && e.online == "7-abcdef"; } check("the list knows hubs and what is under them", seen == 2); check("a hub needs no finish", l.shareable() && !u.shareable()); }
  printf("%d bad\n", bad); return bad != 0;
}
