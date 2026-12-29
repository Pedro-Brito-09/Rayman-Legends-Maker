#include "replay.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

namespace {
constexpr uint8_t VERSION = 1;
constexpr float TURN = 512, KNOB = 256, SPEED = 64; // steps in one radian, in one unit of an animation value, and in one of those that are speeds, which go up to 17
/** The animation values every playable character has, so that a file need not name them. Only add at the end. */
constexpr struct { uint32_t id; bool whole; } KNOWN[] = {
#include "knobs.inc"
};
constexpr size_t KNOWN_COUNT = std::size(KNOWN);

// Every bit is guessed from what came before in the same place, and costs less the better the guess: the range coder of LZMA with finer odds.
struct Bit { uint16_t p = 32768; uint8_t n = 0; void saw(bool one) { int rate = n < 5 ? n + 2 : 7; if (n < 255) n++; if (one) p -= p >> rate; else p += (65535 - p) >> rate; } }; // p: how likely a zero is
constexpr uint32_t TOP = 1u << 24;
class Writer {
public:
  static constexpr bool reading = false;
  std::string out;
  void bit(Bit& b, bool& v) { uint32_t at = split(b); if (v) { low_ += at; range_ -= at; } else range_ = at; b.saw(v); while (range_ < TOP) { range_ <<= 8; shift(); } }
  void raw(uint32_t& v, int bits) { for (int k = bits - 1; k >= 0; k--) { range_ >>= 1; if (v >> k & 1) low_ += range_; while (range_ < TOP) { range_ <<= 8; shift(); } } }
  void end() { for (int k = 0; k < 5; k++) shift(); while (out.size() > 1 && out.back() == 0) out.pop_back(); } // the reader sees zeros after the end
  bool ok() const { return true; }
private:
  uint32_t split(const Bit& b) const { return (range_ >> 16) * std::clamp<uint32_t>(b.p, 32, 65504); }
  void shift() { if (uint32_t(low_) < 0xff000000u || low_ >> 32) { char carry = char(low_ >> 32); if (started_) out += char(held_ + carry); started_ = true; for (; more_; more_--) out += char(0xff + carry); held_ = uint8_t(low_ >> 24); } else more_++; low_ = uint32_t(low_) << 8; }
  uint64_t low_ = 0; uint32_t range_ = 0xffffffff; uint8_t held_ = 0; size_t more_ = 0; bool started_ = false;
};
class Reader {
public:
  static constexpr bool reading = true;
  Reader(const std::string& s, size_t from) : s_(s), at_(from) { for (int k = 0; k < 4; k++) code_ = code_ << 8 | next(); }
  void bit(Bit& b, bool& v) { uint32_t at = (range_ >> 16) * std::clamp<uint32_t>(b.p, 32, 65504); v = code_ >= at; if (v) { code_ -= at; range_ -= at; } else range_ = at; b.saw(v); while (range_ < TOP) { range_ <<= 8; code_ = code_ << 8 | next(); } }
  void raw(uint32_t& v, int bits) { v = 0; for (int k = 0; k < bits; k++) { range_ >>= 1; bool one = code_ >= range_; if (one) code_ -= range_; v = v << 1 | one; while (range_ < TOP) { range_ <<= 8; code_ = code_ << 8 | next(); } } }
  bool ok() const { return past_ < 16; } // long after the end: not one of our files
private:
  uint8_t next() { if (at_ < s_.size()) return uint8_t(s_[at_++]); past_++; return 0; }
  const std::string& s_; size_t at_; uint32_t code_ = 0, range_ = 0xffffffff; int past_ = 0;
};

/** A whole number that is mostly near zero. */
struct Number {
  Bit zero[3], sign[3], size[3][32], high[32][4]; int last = 0; // how big the one before was: 0, 1 or 2
  template <class C> void code(C& c, int32_t& v) {
    bool none = v == 0; c.bit(zero[last], none); if (none) { v = 0; last = 0; return; }
    bool minus = v < 0; c.bit(sign[last], minus); uint32_t m = C::reading ? 0 : minus ? 0u - uint32_t(v) : uint32_t(v); int n = 0; if (!C::reading) while (n < 31 && m >> (n + 1)) n++;
    for (int k = 0;; k++) { if (k == 31) { n = 31; break; } bool more = k < n; c.bit(size[last][k], more); if (!more) { n = k; break; } }
    if (C::reading) m = 1;
    for (int k = n - 1, d = 0; k >= 0; k--, d++) { // the first two bits below the highest are guessed, the rest is noise
      bool b = m >> k & 1; if (d < 2) { c.bit(high[n][d ? 2 + ((C::reading ? m : m >> (k + 1)) & 1) : 0], b); if (C::reading) m = m << 1 | b; }
      else { uint32_t rest = m & ((k == 31 ? 0u : 1u << (k + 1)) - 1); c.raw(rest, k + 1); if (C::reading) m = (m << (k + 1)) | rest; break; }
    }
    if (C::reading) v = int32_t(minus ? 0u - m : m); last = n ? 2 : 1;
  }
};
int32_t steps(float v, float fine) { return int32_t(std::lround(std::clamp(double(v) * fine, -5e8, 5e8))); }
uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
float real(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
bool sane(float f, float most) { return std::isfinite(f) && std::fabs(f) < most; }
/** The nearest step, but something that is not zero never becomes zero: animations ask whether a value is above it. */
int32_t knobSteps(float f, float fine) { int32_t s = steps(f, fine); return s ? s : f > 1e-5f ? 1 : f < -1e-5f ? -1 : 0; }
/** In whole numbers, so that every PC gets the same. */
int32_t length(int32_t x, int32_t y) { uint64_t n = uint64_t(int64_t(x) * x) + uint64_t(int64_t(y) * y), r = 0; for (uint64_t b = 1ull << 31; b; b >>= 1) if ((r | b) * (r | b) <= n) r |= b; if (n - r * r > r) r++; return int32_t(std::min<uint64_t>(r, 1000000000)); }
int32_t less(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
int32_t plus(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

/** What a value will be next, from its last ones. Several rules guess, and the one that was right the most of late counts. */
struct Guess {
  static constexpr int RULES = 5; int64_t past[5] = {}; int32_t rule[RULES] = {}; uint32_t wrong[RULES] = {1, 0, 1, 1, 1};
  int32_t now() const { return int32_t(past[0]); }
  int32_t next() { const auto& p = past; auto third = [](int64_t d, int n) { return d >= 0 ? (d + n / 2) / n : -((-d + n / 2) / n); }; int64_t g[RULES] = {p[0], 2 * p[0] - p[1], p[0] + third(p[0] - p[3], 3), 3 * p[0] - 3 * p[1] + p[2], p[0] + third(p[0] - p[2], 2) + third(p[0] - p[1] - p[2] + p[3], 2)}; int best = 0; for (int k = 0; k < RULES; k++) { rule[k] = int32_t(std::clamp<int64_t>(g[k], -1000000000, 1000000000)); if (wrong[k] < wrong[best]) best = k; } return rule[best]; } // stays, goes on, goes on evenly, bends, bends evenly
  void was(int32_t v) { for (int k = 0; k < RULES; k++) { uint64_t off = uint64_t(std::llabs(int64_t(rule[k]) - v)); wrong[k] += uint32_t(std::min<uint64_t>(off, 1000) * 64) - wrong[k] / 8; } for (int k = 4; k; k--) past[k] = past[k - 1]; past[0] = v; }
};
/** A place on one axis. */
struct Path { Guess guess; Number n; template <class C> int32_t code(C& c, int32_t v) { int32_t g = guess.next(), d = C::reading ? 0 : less(v, g); n.code(c, d); v = plus(g, d); guess.was(v); return v; } };
/** A 32-bit number that is one of a few. */
struct Word {
  std::vector<uint32_t> seen{0}; std::map<uint32_t, Number> next; uint32_t now = 0; Bit same;
  template <class C> uint32_t code(C& c, uint32_t v) {
    bool s = v == now; c.bit(same, s); if (s) return now; auto at = std::find(seen.begin(), seen.end(), v); int32_t k = int32_t(at - seen.begin()); next[now].code(c, k);
    if (k < 0 || size_t(k) >= seen.size()) { c.raw(v, 32); if (seen.size() < 4096) seen.push_back(v); } else v = seen[size_t(k)];
    return now = v;
  }
};
struct Dial { // one animation value
  Bit moved[3][2], simple; Bit odd[2]; Number number; Guess guess; float fine = KNOB; uint32_t kept = 0; bool strange = false; int was = 0;
  template <class C> uint32_t code(C& c, uint32_t v, bool whole, bool acted, const int32_t* told = nullptr) { // told: what it should be, going by others
    if (whole) {
      bool m = v != kept; c.bit(moved[was][acted], m); was = m ? 2 : was ? was - 1 : 0; if (!m) return kept;
      bool toggles = kept < 2 && v == (kept ^ 1); c.bit(simple, toggles); if (toggles) return kept ^= 1; int32_t d = less(int32_t(v), int32_t(kept)); number.code(c, d); return kept = uint32_t(plus(int32_t(kept), d));
    }
    bool o = !C::reading && !sane(real(v), 1e6f); c.bit(odd[strange], o); strange = o; if (o) { c.raw(v, 32); return v; }
    int32_t s = C::reading ? 0 : knobSteps(real(v), fine), g = guess.next(), d; if (told) g = *told; d = less(s, g); bool m = d != 0; c.bit(moved[was][acted], m); was = m ? 2 : was ? was - 1 : 0; if (m) { number.code(c, d); s = plus(g, d); } else s = g;
    guess.was(s); return bits(float(s) / fine);
  }
};

/** Goes through a recording, writing or reading it. False if that makes no sense. */
template <class C> bool go(C& c, Replay& r) {
  uint32_t n = uint32_t(r.tracks.size()); size_t all = 0; c.raw(n, 3); if (n < 1 || n > Replay::MOST) return false; if (C::reading) r.tracks.resize(n);
  for (Track& t : r.tracks) {
    uint32_t count = uint32_t(t.poses.size()), knobs = uint32_t(t.knobs.size()); c.raw(t.costume, 32); c.raw(t.start, 17); c.raw(count, 17); if (count < 1 || count > Replay::LONGEST || t.start > Replay::LONGEST || (all += count) > Replay::LONGEST) return false;
    bool usual = !C::reading && knobs == KNOWN_COUNT; for (size_t k = 0; usual && k < KNOWN_COUNT; k++) usual = t.knobs[k] == Knob{KNOWN[k].id, KNOWN[k].whole}; uint32_t u = usual; c.raw(u, 1);
    if (u) { if (C::reading) for (auto& k : KNOWN) t.knobs.push_back({k.id, k.whole}); }
    else { c.raw(knobs, 7); if (C::reading) t.knobs.resize(knobs); for (Knob& k : t.knobs) { uint32_t w = k.whole; c.raw(k.id, 32); c.raw(w, 1); k.whole = w; } }
    knobs = uint32_t(t.knobs.size()); if (C::reading) t.poses.reserve(std::min<uint32_t>(count, 4096));
    Path x, y, z, angle; Bit flips[2], sized; Word action; std::vector<Dial> dials(knobs); bool flip = false; uint32_t sx = bits(1), sy = bits(1);
    if (u) for (int k : {0, 1, 2, 7, 8}) dials[size_t(k)].fine = SPEED;
    for (uint32_t k = 0; k < count; k++) {
      if (C::reading) { t.poses.emplace_back(); t.poses.back().knobs.resize(knobs); } Pose60& p = t.poses[k];
      p.x = float(x.code(c, steps(p.x, Replay::FINE))) / Replay::FINE; p.y = float(y.code(c, steps(p.y, Replay::FINE))) / Replay::FINE; p.z = float(z.code(c, steps(p.z, Replay::FINE))) / Replay::FINE; p.angle = float(angle.code(c, steps(p.angle, TURN))) / TURN;
      bool turned = p.flip != flip; c.bit(flips[k > 0], turned); p.flip = flip = flip != turned;
      bool resized = bits(p.sx) != sx || bits(p.sy) != sy; c.bit(sized, resized); if (resized) { sx = bits(p.sx); sy = bits(p.sy); c.raw(sx, 32); c.raw(sy, 32); } p.sx = real(sx); p.sy = real(sy);
      uint32_t before = action.now; p.action = action.code(c, p.action); bool acted = p.action != before; for (uint32_t i = u; i < knobs; i++) p.knobs[i] = dials[i].code(c, p.knobs[i], t.knobs[i].whole, acted);
      if (u) { int32_t speed = length(dials[1].guess.now(), dials[2].guess.now()); p.knobs[0] = dials[0].code(c, p.knobs[0], false, acted, &speed); } // the first is how fast it goes all in all, the next two are along the ground and away from it
      if (!c.ok() || (C::reading && !(sane(p.x, 1e6f) && sane(p.y, 1e6f) && sane(p.z, 1e6f) && sane(p.angle, 1e4f) && sane(p.sx, 1e3f) && sane(p.sy, 1e3f)))) return false;
    }
  }
  return true;
}
}

std::string Replay::pack() const {
  Replay r = *this; Writer w; for (Track& t : r.tracks) for (Pose60& p : t.poses) { p.knobs.resize(t.knobs.size()); if (!sane(p.sx, 1e3f)) p.sx = 1; if (!sane(p.sy, 1e3f)) p.sy = 1; for (float* f : {&p.x, &p.y, &p.z, &p.angle}) if (!sane(*f, f == &p.angle ? 1e4f : 1e6f)) *f = 0; }
  if (!go(w, r)) return ""; w.end(); std::string head = {'R', 'G', char(VERSION)}; for (int k = 0; k < 4; k++) head += char(ms >> (k * 8)); return head + w.out;
}
Replay Replay::rounded() const { Replay r = *this; Writer w; go(w, r); return r; }
bool Replay::unpack(const std::string& f, Replay& out) {
  if (f.size() < 8 || f[0] != 'R' || f[1] != 'G' || uint8_t(f[2]) != VERSION) return false; Replay r; for (int k = 0; k < 4; k++) r.ms |= uint32_t(uint8_t(f[size_t(3 + k)])) << (k * 8);
  Reader c(f, 7); if (!go(c, r)) return false; out = std::move(r); return true;
}
