// Shows a few states to an imitation Discord; presence.mjs is that Discord and checks what comes.
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include "../src/presence.h"
void logf(const char* f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); puts(""); fflush(stdout); }
int main(int, char** v) {
  std::string name = v[1]; { Presence p("123456789012345678", std::wstring(name.begin(), name.end()));
    p.show("In the level editor", "Building a level", 1700000000); ::Sleep(1500);
    for (int k = 0; k < 40; k++) { p.show("Playing number " + std::to_string(k), "x", 1700000000); ::Sleep(25); } // only the last one is worth sending
    p.show("Playing \"Quo\\te\" \xc3\xa9\xff " + std::string(300, 'a') + "\xc3\xa9", "", 1700000001); ::Sleep(5000);
    p.show("Playing after a restart of Discord", "by me", 1700000002); ::Sleep(20000); // the other side hangs up once
    p.hide(); ::Sleep(1500); p.show("Back", "", 1700000003); ::Sleep(1500);
  } ::Sleep(800); return 0;
}
