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
  printf("%d bad\n", bad); return bad != 0;
}
