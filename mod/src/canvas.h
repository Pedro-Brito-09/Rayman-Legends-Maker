// Pictures put together from the game's own textures: read, cut out, layered and written back as a texture.
#pragma once
#include <functional>
#include "archive.h"
#include "geom.h"

using Outline = std::vector<Vec2>;
struct Colour { float r, g, b, a = 1; };

class Canvas {
public:
  Canvas() = default;
  Canvas(int w, int h) : w_(w), h_(h), px_(size_t(w) * h, Colour{0, 0, 0, 0}) {}
  /** A texture of the game: DXT1, 3 or 5. False if it is another kind or damaged. */
  bool read(const Bytes& cooked);
  /** As a texture the game loads: DXT5 with smaller copies. The sides have to be powers of two. `alone`: it is not repeated, so nothing of one side may show at the other, where the game smooths it. */
  Bytes cook(bool alone = false) const;
  /** The same picture at another size. */
  Canvas sized(int w, int h) const;
  int width() const { return w_; }
  int height() const { return h_; }
  /** Colours are multiplied by their alpha. */
  Colour& at(int x, int y) { return px_[size_t(y) * w_ + x]; }
  const Colour& at(int x, int y) const { return px_[size_t(y) * w_ + x]; }

  struct Place { Vec2 centre, scale{1, 1}; float angle = 0, alpha = 1; };
  /** Draws the part of `from` between two corners. Its middle comes to `to.centre`. */
  void draw(const Canvas& from, Vec2 low, Vec2 high, const Place& to);
  /** Fills outlines, together one shape. The colour may depend on the place. */
  void fill(const std::vector<Outline>& shape, const std::function<Colour(Vec2)>& colour);
  /** Leaves only what is inside the outlines. */
  void cut(const std::vector<Outline>& shape);
  void recolour(const std::function<Colour(Colour, Vec2)>& f);
  /** The shape of this picture grown by `by` in one colour, faded over `soft`. */
  Canvas grown(float by, float soft, Colour c) const;
  /** Puts another of the same size on top. */
  void over(const Canvas& top, int dx = 0, int dy = 0);

private:
  std::vector<float> covered(const std::vector<Outline>& shape) const;
  Colour smooth(float x, float y) const;
  int w_ = 0, h_ = 0; std::vector<Colour> px_;
};
