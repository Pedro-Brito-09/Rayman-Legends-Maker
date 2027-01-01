// 2D drawing over the finished game picture, using art and lettering from the player's own archives.
#pragma once
#include <d3d9.h>
#include <map>
#include <string>
#include <vector>
#include "archive.h"
#include "geom.h"

struct Texture { IDirect3DTexture9* t = nullptr; float w = 0, h = 0; explicit operator bool() const { return t != nullptr; } };

constexpr uint32_t WHITE = 0xffffffff, INK = 0xff4a2a12, SHADE = 0x66000000, GOLD = 0xffffc93c, RED = 0xffd8402c;
inline uint32_t fade(uint32_t c, float a) { return (c & 0xffffff) | uint32_t((c >> 24) * a) << 24; }

/** Where things are drawn: scaled and turned around a point, moved, and see-through. In pixels. */
struct Pose {
  float a = 1, b = 0, c = 0, d = 1, x = 0, y = 0, alpha = 1;
  Vec2 operator()(Vec2 p) const { return {a * p.x + c * p.y + x, b * p.x + d * p.y + y}; }
  static Pose of(Vec2 centre, float scale, Vec2 move = {}, float alpha = 1, float angle = 0);
  Pose then(const Pose& o) const;          // this one first, `o` on top
};
/** What was drawn in a frame, to show it once more while it leaves. */
class Film {
public:
  Film() = default; Film(const Film&) = delete; Film& operator=(const Film&) = delete; ~Film() { clear(); }
  void clear() { for (auto* t : held_) t->Release(); held_.clear(); parts_.clear(); }
  void swap(Film& o) { parts_.swap(o.parts_); held_.swap(o.held_); }
  bool empty() const { return parts_.empty(); }
private:
  friend class Gfx;
  struct Part { IDirect3DTexture9* t; Vec2 p[4], uv[4]; uint32_t c[4]; Rect clip; bool clipped; };
  std::vector<Part> parts_; std::vector<IDirect3DTexture9*> held_;
};

class Gfx {
public:
  explicit Gfx(GameFiles& files) : files_(files) {}
  /** Saves the game's drawing state. Every other call must sit between begin and end. */
  bool begin(IDirect3DDevice9* dev);
  /** The device to load textures with, also before anything was drawn. */
  void on(IDirect3DDevice9* dev) { if (dev != dev_) { release(); dev_ = dev; } }
  void end();
  /** Drops everything on the graphics card. Call before the device resets. */
  void release();
  /** A copy of what is on the screen so far, in one of two places. Call right after begin(). Empty if that fails. */
  const Texture& grab(int which); const Texture& grabbed(int which) const { return grabs_[which]; }

  /** Texture from the archives, by cooked path without ".ckd". Loaded once; empty if missing. */
  const Texture& texture(const std::string& path);
  /** Whether a texture of the archives shows at a spot; it repeats outside 0 to 1. True when it cannot be read. */
  bool solid(const std::string& path, Vec2 uv);
  /** A picture file in memory, such as PNG. The caller releases it. */
  Texture decode(const Bytes& file);
  /** What is in such a file. */
  bool pixels(const Bytes& file, class Canvas& out);
  /** The same with `background` made see-through. */
  Texture decodeCut(const Bytes& file, uint32_t background, std::vector<uint8_t>* solid = nullptr);
  void image(const Texture& t, Rect dst, Rect src, uint32_t color = WHITE, float angle = 0, bool flipX = false);
  /** Stretches the middle of `src` and keeps its borders `m` source pixels wide, drawn at `scale`. */
  void slices(const Texture& t, Rect dst, Rect src, float mx, float my, float scale, uint32_t color = WHITE);
  void fill(Rect r, uint32_t color);
  /** Runs from colour to colour, clockwise from the top left corner. Only even if they change in one direction. */
  void gradient(Rect r, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3);
  void line(Vec2 a, Vec2 b, float width, uint32_t color);
  void circle(Vec2 c, float r, uint32_t color);
  /** The round part in the middle of a picture. */
  void disc(const Texture& t, Vec2 c, float r, uint32_t color = WHITE);
  void triangle(Vec2 a, Vec2 b, Vec2 c, uint32_t color);
  float textWidth(const std::string& s, float size);
  /** `size` is the height of a capital line in pixels. align: 0 left, 0.5 centre, 1 right. y is the middle of the line. */
  void text(const std::string& s, float x, float y, float size, uint32_t color = WHITE, float align = 0);
  void clip(const Rect* r);
  /** Everything until pop is drawn this way. They nest. */
  void push(const Pose& p) { poses_.push_back(p.then(poses_.empty() ? Pose{} : poses_.back())); }
  void pop() { poses_.pop_back(); }
  /** Everything until endLayer goes through `p`, and is kept in `film` as it was before that. Layers do not nest. */
  void beginLayer(const Pose& p, Film* film);
  void endLayer();
  void play(const Film& film, const Pose& p);
  float width() const { return w_; }
  float height() const { return h_; }

private:
  Texture grabs_[2];
  struct Vertex { float x, y, z, rhw; uint32_t c; float u, v; };
  struct Glyph { float x, y, w, h, ox, oy, step; };
  void quad(IDirect3DTexture9* t, const Vec2 p[4], const Vec2 uv[4], const uint32_t colors[4]);
  void quad(IDirect3DTexture9* t, const Vec2 p[4], const Vec2 uv[4], uint32_t color) { const uint32_t c[4] = {color, color, color, color}; quad(t, p, uv, c); }
  void flush();
  void scissor(const Rect* r);
  bool loadFont();

  GameFiles& files_;
  IDirect3DDevice9* dev_ = nullptr;
  IDirect3DStateBlock9* saved_ = nullptr;
  IDirect3DSurface9 *target_ = nullptr, *depth_ = nullptr;
  IDirect3DTexture9* bound_ = nullptr;
  Texture white_, font_;
  std::map<uint32_t, Glyph> glyphs_;
  bool fontTried_ = false;
  std::map<std::string, Texture> textures_; std::map<std::string, std::vector<uint8_t>> masks_;
  std::vector<Vertex> batch_;
  float w_ = 0, h_ = 0;
  std::vector<Pose> poses_; Pose layer_; bool inLayer_ = false; Film* film_ = nullptr; Rect clip_{}; bool clipped_ = false;
};
