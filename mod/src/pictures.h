// Small pictures of everything in the main palette. They are taken in the player's own game and stay on that computer.
#pragma once
#include <map>
#include "catalog.h"
#include "gfx.h"

class Pictures {
public:
  static constexpr uint32_t PAPER = 0xffffd596; // what they are taken in front of
  static constexpr int CELL = 96, ACROSS = 16, DOWN = 32;
  explicit Pictures(const std::wstring& gameFolder) : file_(gameFolder + L"\\LevelEditor\\pictures") {}
  /** True once pictures exist. Reads them the first time. */
  bool ready(Gfx& g);
  /** True when the pictures were taken for a palette of another size, so that newer things have none. */
  bool old(size_t things) const { return things != things_; }
  /** Where in sheet() a thing's picture is. False if it has none, for example because it is invisible. */
  bool find(const std::string& ref, Rect& at) const;
  const Texture& sheet() const { return sheet_; }
  /** The same without its background. */
  const Texture& cut() const { return cut_; }

  /** Whether something shows at this spot of a thing's picture, or within `slack` of it; across and down from 0 to 1. */
  bool shows(const Rect& cell, Vec2 at, float slack) const;

  /** Taking new ones: begin, then take once per thing with the thing in the middle of the finished game picture, then finish. */
  bool begin(IDirect3DDevice9* dev);
  void take(const std::string& ref);
  /** The part of the middle square that is not `background`, from 0 to 1. False if there is nothing to see. */
  bool look(uint32_t background, Rect& part);
  bool finish(size_t things);
  void drop();
  /** Call before the device resets. */
  void release() { drop(); if (sheet_.t) sheet_.t->Release(); if (cut_.t) cut_.t->Release(); sheet_ = cut_ = {}; tried_ = false; }

private:
  std::wstring file_;
  Texture sheet_, cut_; std::vector<uint8_t> solid_; // how solid each pixel of cut_ is
  bool tried_ = false; size_t things_ = 0; // how many the palette had when they were taken
  std::map<std::string, int> cells_;
  std::vector<std::string> taken_;
  IDirect3DDevice9* dev_ = nullptr;
  IDirect3DSurface9 *all_ = nullptr, *half_ = nullptr, *read_ = nullptr;
};
