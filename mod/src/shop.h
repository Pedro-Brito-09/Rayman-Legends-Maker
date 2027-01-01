// For making files the game loads out of its own ones: reads its scenes, writes ours to where it looks for loose files.
#pragma once
#include <windows.h>
#include <string>
#include "catalog.h"

/** The game's archives and scene layout. Only keep one while something is being made. */
struct Shop {
  std::wstring game; Catalog catalog; GameFiles files; bool ok;
  explicit Shop(const std::wstring& folder) : game(folder) { ok = catalog.open(game); files.open(game); }
  bool read(const std::string& path, Value& v) { Bytes b; return ok && (catalog.standIn(path, v) || (files.read(path + ".ckd", b) && catalog.codec().read(b, "scene", v))); }
  bool save(const Value& v, const std::string& name) { Bytes b; return catalog.codec().write(v, "scene", b) && write(game, std::wstring(name.begin(), name.end()), b.data(), b.size()); }
  /** The folder of our own files, with a \ at its end. */
  static std::wstring folder(const std::wstring& game) { return game + L"\\cache\\itf_cooked\\pc\\world\\leveleditor\\"; }
  static bool write(const std::wstring& game, const std::wstring& name, const void* data, size_t size) {
    std::wstring at = game; for (const wchar_t* p : {L"\\cache", L"\\itf_cooked", L"\\pc", L"\\world", L"\\leveleditor"}) { at += p; CreateDirectoryW(at.c_str(), nullptr); }
    FILE* f = _wfopen((at + L"\\" + name).c_str(), L"wb"); if (!f) return false; bool ok = fwrite(data, 1, size, f) == size; return (fclose(f) == 0) && ok;
  }
};
inline Value* called(Value& scene, const char* name) { for (auto& a : scene.at("ACTORS").items()) if (a["USERFRIENDLY"].str() == name) return &a; return nullptr; }
inline Value* part(Value& actor, const char* kind) { for (auto& c : actor.at("COMPONENTS").items()) if (c["$class"].str() == kind) return &c; return nullptr; }
