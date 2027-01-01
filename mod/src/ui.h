// Immediate-mode widgets drawn with the game's menu art. Sizes are in units of 1/720 of the screen height.
#pragma once
#include <map>
#include <cmath>
#include <functional>
#include "colour.h"
#include "gfx.h"
#include "sound.h"

struct Input {
  float x = 0, y = 0, wheel = 0;
  bool down = false, pressed = false, released = false;       // left button
  bool rdown = false, rpressed = false, mdown = false, mpressed = false, dbl = false;
  bool ctrl = false, shift = false, alt = false, reach = false; // reach: X is held, for locked objects
  std::vector<int> keys;       // virtual keys pressed since the last frame
  std::string typed;
  bool board = false;          // a key went down since the last frame
  uint16_t pad = 0;            // gamepad buttons held, as XInput numbers them
  bool key(int vk) const { for (int k : keys) if (k == vk) return true; return false; }
};

/** Goes a little too far and comes back. 0 to 1. */
inline float outBack(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; float u = t - 1; return 1 + 2.2f * u * u * u + 1.2f * u * u; }
inline float outCubic(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; float u = 1 - t; return 1 - u * u * u; }

enum class Icon { Left, Right, Up, Down, Reset, Play, None };

class Ui {
public:
  explicit Ui(Gfx& g) : g(g) {}
  void begin(const Input& in, float dt);
  void end();
  /** Parchment window. Blocks the mouse from reaching the level below it. */
  void panel(Rect r, const std::string& title = "");
#ifdef PANELS
  std::map<std::string, Rect> spots; // where the last buttons were, for tests that press them by name
#endif
  bool button(const std::string& id, Rect r, const std::string& label, bool active = false, bool enabled = true);
  /** A place to click that draws nothing. Call it before what lies on top of it, which then gets its own clicks. */
  bool area(const std::string& id, Rect r);
  /** True once when pressed, then repeats while held if `repeat`. */
  bool iconButton(const std::string& id, Rect r, Icon icon, bool repeat = false, bool enabled = true);
  bool held(const std::string& id) const { return hot_ == id && in.down; }
  bool checkbox(const std::string& id, Rect r, const std::string& label, bool& v);
  bool slider(const std::string& id, Rect r, float& v, float lo, float hi);
  bool textField(const std::string& id, Rect r, std::string& v, const std::string& hint = "", size_t max = 60);
  /** A number: drag sideways to change it, click to type it. True while it changes. */
  bool number(const std::string& id, Rect r, float& v, float perUnit, float lo, float hi, const char* format = "%.2f");
  /** A swatch that opens the colour window beside it. True while the colour changes; its top byte stays. 28 units high. `id` must say whose colour it is, not only which. (picker.cpp) */
  bool colour(const std::string& id, Rect r, uint32_t& c);
  /** Shows the colour window, if it is open. After all panels, before keys and mouse get to the level. True when `recent` changed. */
  bool picker();
  std::vector<uint32_t> recent;
  /** While a colour is dragged. */
  bool picking() const;
  /** While a colour is taken from the game's picture: dropped() wants the pixels around dropAt(), in pixels of the screen. */
  bool dropping() const { return picker_.open && picker_.dropping; }
  Vec2 dropAt() const;
  void dropped(int x, int y, const uint32_t* pixels);
  void label(const std::string& s, float x, float y, float size = 15, uint32_t color = INK, float align = 0);
  /** Label made up to a fifth smaller to fit in `w`, or shortened with ".." when that is not enough. */
  void labelFit(const std::string& s, float x, float y, float w, float size, uint32_t color, float align = 0);
  /** Words to click, underlined under the mouse. Fits like labelFit. */
  bool link(const std::string& id, const std::string& s, float x, float y, float w, float size, uint32_t color, float align = 0);
  /** Scrollable area; `body(y)` draws rows from y down and returns the content height. */
  void scroll(const std::string& id, Rect r, const std::function<float(float)>& body);
  /** A window that comes in from `from` and leaves the same way as soon as it is no longer drawn. `draw` says whether it drew all of itself. */
  void layer(const std::string& id, Vec2 from, float scale, const std::function<bool()>& draw);
  /** Where a layer goes when it leaves. */
  void leaveTo(const std::string& id, Vec2 to) { layers_[id].from = to; }
  /** Shows the layers that are leaving. After everything else. */
  void rest();
  bool moving() const { for (auto& [k, l] : layers_) if (l.t > 0) return true; return false; }
  /** Drops what it keeps on the graphics card. */
  void release() { layers_.clear(); }
  /** 0 to 1, gliding towards `on`. */
  float glow(const std::string& id, bool on, float speed = 14);
  /** A part of a scrolled list that opens and closes. Returns its height now. */
  float fold(const std::string& id, bool on, float y, const std::function<float(float)>& body);
  /** Lets the rows of a list come in again, one after the other. */
  void replay(const std::string& list) { born_[list] = time_; }
  struct Row { Ui& ui; ~Row() { ui.g.pop(); ui.inRow_ = false; } };
  /** Draw a row while this lives. */
  [[nodiscard]] Row row(const std::string& list, float y);
  /** Coloured paper, and a circle that grows. */
  void burst(float x, float y, int count, float power = 1);
  void ring(float x, float y, uint32_t color, float size = 40);
  /** Letters that bob while something is going on: when it ends in "...". */
  void note(const std::string& s, float x, float y, float size, uint32_t color);
  /** Draws bigger or smaller around the middle of `r` until g.pop(). */
  void grow(Rect r, float scale, float alpha = 1, float angle = 0) { g.push(Pose::of({(r.x + r.w / 2) * s, (r.y + r.h / 2) * s}, scale, {}, alpha, angle)); }
  float time() const { return time_; }
  void tip(const std::string& s) { tip_ = s; }
  /** For what lies at the bottom from `y` on, tips show above it. */
  void tipAbove(float y) { tipTop_ = y; }
  bool hover(Rect r) const { return !blocked_ && r.has(in.x, in.y) && (!clipped_ || clip_.has(in.x, in.y)); }
  /** Keeps clicks here from the level behind, for buttons that stand on no panel. */
  void cover(Rect r) { if (r.has(in.x, in.y)) over_ = true; }
  bool overPanel() const { return over_ || blocked_; }
  bool typing() const { return !focus_.empty() || (picker_.open && picker_.rgb != picker_.base); } // or a chosen colour still has to get to its owner
  void focus(const std::string& id) { focus_ = id; blink_ = 0; }
  bool focused(const std::string& id) const { return focus_ == id; }
  void scrollTo(const std::string& id, float y) { scroll_[id] = shown_[id] = y; }
  void unfocus() { focus_.clear(); }
  float w() const { return g.width() / s; }
  float h() const { return 720; }
  void noise(Sound n, float pitch = 1, float loud = 1) { if (sounds) sounds->play(n, pitch, loud); }
  Sounds* sounds = nullptr;
  Gfx& g;
  Input in;     // already in UI units
  float s = 1;  // pixels per unit
  float dt = 0;

private:
  Rect px(Rect r) const { return {r.x * s, r.y * s, r.w * s, r.h * s}; }
  struct State { float over = 0, on = 0, x = 1, v = 0, turn = 0; uint32_t seen = 0; };
  struct Layer { float t = 0, age = 0, scale = 1; Vec2 from; uint32_t seen = 0; Film shown, next; };
  struct Paper { Vec2 at, go; float turn, spin, size, age, life; uint32_t c; };
  struct Ring { Vec2 at; float age, size; uint32_t c; };
  struct Picker { // `base` is the colour its owner has, `rgb` the one chosen here; the owner takes it over the next time it is drawn
    bool open = false, dropping = false, taking = false, sampled = false, typing = false, all = false, closing = false, news = false; std::string id, hex; Rect from{}, at{}; uint32_t old = 0, base = 0, rgb = 0, before = 0, seen = 0, pixels[121] = {}; Hsv hsv; Vec2 spot; float waited = 0;
  };
  Picker picker_; bool blocked_ = false; // blocked_: the mouse belongs to the colour window
  bool covered() const; void shut(); void pickerWindow(); void drop();
  State& state(const std::string& id, bool on);
  void ease(float& v, float to, float speed) const { v += (to - v) * (1 - std::exp(-dt * speed)); if (std::fabs(to - v) < .002f) v = to; }
  void spring(State& a, float to) const;
  /** How far a button has come in, when its window has just opened. */
  float arrived(Rect r) const;
  Pose pose(const Layer& l) const;
  std::map<std::string, State> states_; std::map<std::string, Layer> layers_; std::map<std::string, float> born_, shown_, heights_;
  std::vector<Paper> papers_; std::vector<Ring> rings_;
  uint32_t frame_ = 1; float time_ = 0, age_ = 9, tipAge_ = 0; bool inRow_ = false, stirred_ = false; Vec2 mouse_; std::string pointed_;
  void point(const std::string& id, bool over);
  float tipTop_ = 0; std::string hot_, focus_, marked_, tip_; // marked_: the text box whose whole text is selected
  std::map<std::string, float> scroll_;
  float hold_ = 0, blink_ = 0, grab_ = 0, grabbed_ = 0;
  bool dragged_ = false, whole_ = false; // whole_: the first key replaces the number that was there
  std::string text_, was_;
  bool over_ = false, clipped_ = false;
  Rect clip_{};
};
