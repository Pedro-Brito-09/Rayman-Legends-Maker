// painting_test <game folder> <out.ckd> <seconds file>: draws the painting's sheet from the player's own archives.
#include <windows.h>
#include <cstdio>
#include "../src/painting.h"
int wmain(int, wchar_t** a) {
  GameFiles files; files.open(a[1]); Canvas sheet; ULONGLONG t = GetTickCount64(); if (!paintSheet([&](const std::string& p, Bytes& b) { return files.read(p, b); }, sheet)) { puts("BAD a texture is missing"); return 1; }
  Bytes b = sheet.cook(); printf("%d x %d, %zu bytes, %llu ms\n", sheet.width(), sheet.height(), b.size(), GetTickCount64() - t); FILE* f = _wfopen(a[2], L"wb"); fwrite(b.data(), 1, b.size(), f); fclose(f); Canvas again; return again.read(b) ? 0 : 1;
}
