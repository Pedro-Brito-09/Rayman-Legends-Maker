// Screenshots of levels: takes one of the game's own picture, and keeps those of other levels that came from the server.
#pragma once
#include <map>
#include "gfx.h"

/** The game's picture so far, 480 by 270, as a JPEG file. Empty if that fails. Call before the editor draws. */
std::string takePhoto(IDirect3DDevice9* dev, const RECT* part = nullptr); // part: this one of the screen instead of its middle

/** Reads the colours of the game's picture around a point without making the game wait: they come a few frames after they were asked for. */
class Dropper {
public:
  static constexpr int SIDE = 11;
  /** Around this pixel of the screen. Call before the editor draws. Does nothing while another answer is on its way. */
  void ask(IDirect3DDevice9* dev, int x, int y);
  /** True once when an answer is there. */
  bool came();
  int x = 0, y = 0; uint32_t pixels[SIDE * SIDE] = {}; // black beyond the edges of the screen
  /** Call before the device resets. */
  void release();
private:
  IDirect3DSurface9 *copy_ = nullptr, *read_ = nullptr; RECT part_{}; bool waiting_ = false; int tries_ = 0;
};

class Photos {
public:
  /** The picture named `key`, or null while there is none. `ask` is called if it should be fetched; answer with came(). */
  template <class Ask> const Texture* get(Gfx& g, const std::string& key, Ask ask) {
    Photo& p = all_[key]; p.used = GetTickCount();
    if (!p.file.empty()) { p.texture = g.decode(p.file); p.file.clear(); }
    if (!p.asked && coming_ < 4) { p.asked = true; coming_++; ask(); }
    return p.texture ? &p.texture : nullptr;
  }
  /** Gives a picture that was just taken, in place of the one there was. */
  void put(const std::string& key, const std::string& file);
  /** `file` is empty if it could not be had. */
  void came(const std::string& key, const std::string& file);
  /** Lets go of pictures not seen for a while. Not between begin and end of drawing. */
  void tidy();
  /** Call before the device resets. */
  void release();

private:
  struct Photo { Texture texture; Bytes file; bool asked = false; DWORD used = 0; };
  std::map<std::string, Photo> all_;
  int coming_ = 0;
};
