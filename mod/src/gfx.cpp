#include "gfx.h"
#include "canvas.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstring>

namespace {
// The game's device is Direct3D 9Ex, which has no managed textures, so everything lives in the default pool.
using CreateTexture = HRESULT(WINAPI*)(IDirect3DDevice9*, const void*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, DWORD, DWORD, D3DCOLOR, void*, PALETTEENTRY*, IDirect3DTexture9**);
CreateTexture createTexture() {
  static CreateTexture f = [] { HMODULE m = GetModuleHandleA("d3dx9_43.dll"); if (!m) m = LoadLibraryA("d3dx9_43.dll"); return m ? reinterpret_cast<CreateTexture>(reinterpret_cast<void*>(GetProcAddress(m, "D3DXCreateTextureFromFileInMemoryEx"))) : nullptr; }();
  return f;
}
constexpr UINT DEFAULT = UINT(-1);
constexpr const char* FONT = "enginedata/misc/fonts/font02";
constexpr float FONT_BASE = 92, FONT_CAP = 72;
}

bool Gfx::begin(IDirect3DDevice9* dev) {
  on(dev);
  IDirect3DSurface9* back = nullptr;
  if (FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
  D3DSURFACE_DESC d; back->GetDesc(&d); w_ = float(d.Width); h_ = float(d.Height);
  if (!saved_ && FAILED(dev->CreateStateBlock(D3DSBT_ALL, &saved_))) { back->Release(); return false; }
  saved_->Capture();
  dev->GetRenderTarget(0, &target_); dev->GetDepthStencilSurface(&depth_);
  if (FAILED(dev->BeginScene())) { back->Release(); end(); return false; }
  dev->SetRenderTarget(0, back); back->Release();
  for (DWORD i = 1; i < 4; i++) dev->SetRenderTarget(i, nullptr);
  dev->SetDepthStencilSurface(nullptr);
  D3DVIEWPORT9 v{0, 0, d.Width, d.Height, 0, 1}; dev->SetViewport(&v);
  dev->SetVertexShader(nullptr); dev->SetPixelShader(nullptr);
  dev->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
  const DWORD rs[][2] = {{D3DRS_ZENABLE, 0}, {D3DRS_ZWRITEENABLE, 0}, {D3DRS_STENCILENABLE, 0}, {D3DRS_ALPHATESTENABLE, 0}, {D3DRS_ALPHABLENDENABLE, 1},
    {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA}, {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SEPARATEALPHABLENDENABLE, 0},
    {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FOGENABLE, 0}, {D3DRS_LIGHTING, 0}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD},
    {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_SRGBWRITEENABLE, 0}, {D3DRS_SCISSORTESTENABLE, 0}, {D3DRS_CLIPPLANEENABLE, 0}, {D3DRS_CLIPPING, 1}, {D3DRS_WRAP0, 0}};
  for (auto& r : rs) dev->SetRenderState(D3DRENDERSTATETYPE(r[0]), r[1]);
  const DWORD ts[][2] = {{D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_COLORARG2, D3DTA_DIFFUSE}, {D3DTSS_ALPHAOP, D3DTOP_MODULATE},
    {D3DTSS_ALPHAARG1, D3DTA_TEXTURE}, {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE}, {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, 0}, {D3DTSS_RESULTARG, D3DTA_CURRENT}};
  for (auto& t : ts) dev->SetTextureStageState(0, D3DTEXTURESTAGESTATETYPE(t[0]), t[1]);
  dev->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE); dev->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  const DWORD ss[][2] = {{D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_MINFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR},
    {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR}, {D3DSAMP_SRGBTEXTURE, 0}, {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_MAXMIPLEVEL, 0}};
  for (auto& s : ss) dev->SetSamplerState(0, D3DSAMPLERSTATETYPE(s[0]), s[1]);
  if (!white_) {
    if (SUCCEEDED(dev->CreateTexture(1, 1, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &white_.t, nullptr))) {
      D3DLOCKED_RECT r; white_.t->LockRect(0, &r, nullptr, 0); *static_cast<uint32_t*>(r.pBits) = WHITE; white_.t->UnlockRect(0); white_.w = white_.h = 1;
    }
  }
  bound_ = nullptr; batch_.clear(); poses_.clear(); inLayer_ = clipped_ = false; film_ = nullptr;
  return true;
}

void Gfx::end() {
  flush();
  dev_->EndScene();
  if (target_) { dev_->SetRenderTarget(0, target_); target_->Release(); target_ = nullptr; }
  dev_->SetDepthStencilSurface(depth_);
  if (depth_) { depth_->Release(); depth_ = nullptr; }
  if (saved_) saved_->Apply();
}
const Texture& Gfx::grab(int which) {
  Texture& t = grabs_[which]; flush(); IDirect3DSurface9 *back = nullptr, *to = nullptr; if (FAILED(dev_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return t;
  if (!t.t && SUCCEEDED(dev_->CreateTexture(UINT(w_), UINT(h_), 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &t.t, nullptr))) t.w = w_, t.h = h_;
  if (t.t && SUCCEEDED(t.t->GetSurfaceLevel(0, &to))) { dev_->StretchRect(back, nullptr, to, nullptr, D3DTEXF_NONE); to->Release(); } back->Release(); return t;
}
void Gfx::release() {
  for (auto& t : grabs_) { if (t.t) t.t->Release(); t = {}; }
  if (saved_) { saved_->Release(); saved_ = nullptr; }
  for (auto& [k, t] : textures_) if (t.t) t.t->Release();
  textures_.clear(); glyphs_.clear(); font_ = {}; fontTried_ = false;
  if (white_.t) white_.t->Release();
  white_ = {}; dev_ = nullptr;
}

const Texture& Gfx::texture(const std::string& path) {
  auto [it, fresh] = textures_.try_emplace(path);
  if (!fresh) return it->second;
  Bytes b;
  if (!files_.read(path + ".ckd", b)) return it->second;
  size_t at = 0;
  while (at + 128 < b.size() && at < 256 && memcmp(&b[at], "DDS ", 4)) at++;
  Texture t; D3DSURFACE_DESC d;
  if (at < 256 && at + 128 < b.size() && createTexture() && SUCCEEDED(createTexture()(dev_, &b[at], UINT(b.size() - at), DEFAULT, DEFAULT, DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_DEFAULT, DWORD(DEFAULT), DWORD(DEFAULT), 0, nullptr, nullptr, &t.t)) && SUCCEEDED(t.t->GetLevelDesc(0, &d))) { t.w = float(d.Width); t.h = float(d.Height); it->second = t; }
  return it->second;
}

bool Gfx::solid(const std::string& path, Vec2 uv) {
  constexpr UINT SIDE = 256; auto [it, fresh] = masks_.try_emplace(path); auto& m = it->second;
  if (fresh) {
    Bytes b; IDirect3DTexture9* t = nullptr; D3DLOCKED_RECT r; size_t at = 0; if (files_.read(path + ".ckd", b)) while (at + 128 < b.size() && at < 256 && memcmp(&b[at], "DDS ", 4)) at++;
    if (at < 256 && at + 128 < b.size() && createTexture() && SUCCEEDED(createTexture()(dev_, &b[at], UINT(b.size() - at), SIDE, SIDE, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, 5, 1, 0, nullptr, nullptr, &t))) { // 5: every pixel counts
      if (SUCCEEDED(t->LockRect(0, &r, nullptr, D3DLOCK_READONLY))) { m.resize(SIDE * SIDE); for (UINT y = 0; y < SIDE; y++) for (UINT x = 0; x < SIDE; x++) m[y * SIDE + x] = static_cast<uint8_t*>(r.pBits)[y * UINT(r.Pitch) + x * 4 + 3]; t->UnlockRect(0); }
      t->Release();
    }
  }
  if (m.empty()) return true; auto spot = [](float v) { return std::min(SIDE - 1, UINT((v - std::floor(v)) * float(SIDE))); }; return m[spot(uv.y) * SIDE + spot(uv.x)] > 50;
}
Texture Gfx::decode(const Bytes& b) {
  Texture t; D3DSURFACE_DESC d;
  if (!b.empty() && createTexture() // -2: keep the size, even if it is no power of two
     && SUCCEEDED(createTexture()(dev_, b.data(), UINT(b.size()), UINT(-2), UINT(-2), 1, 0, D3DFMT_UNKNOWN, D3DPOOL_DEFAULT, DWORD(DEFAULT), DWORD(DEFAULT), 0, nullptr, nullptr, &t.t)) && SUCCEEDED(t.t->GetLevelDesc(0, &d))) { t.w = float(d.Width); t.h = float(d.Height); }
  return t;
}
bool Gfx::pixels(const Bytes& b, Canvas& out) {
  IDirect3DTexture9* t = nullptr; D3DLOCKED_RECT r; D3DSURFACE_DESC d; if (b.empty() || !dev_ || !createTexture() || FAILED(createTexture()(dev_, b.data(), UINT(b.size()), UINT(-2), UINT(-2), 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, 1, 1, 0, nullptr, nullptr, &t))) return false;
  t->GetLevelDesc(0, &d); const bool ok = SUCCEEDED(t->LockRect(0, &r, nullptr, D3DLOCK_READONLY));
  if (ok) { out = Canvas(int(d.Width), int(d.Height)); for (UINT y = 0; y < d.Height; y++) for (UINT x = 0; x < d.Width; x++) { const uint8_t* p = static_cast<uint8_t*>(r.pBits) + y * UINT(r.Pitch) + x * 4; out.at(int(x), int(y)) = {float(p[2]) / 255, float(p[1]) / 255, float(p[0]) / 255, 1}; } t->UnlockRect(0); }
  t->Release(); return ok;
}
void Gfx::flush() {
  if (batch_.empty()) return;
  dev_->SetTexture(0, bound_);
  dev_->DrawPrimitiveUP(D3DPT_TRIANGLELIST, UINT(batch_.size() / 3), batch_.data(), sizeof(Vertex));
  batch_.clear();
}
Texture Gfx::decodeCut(const Bytes& b, uint32_t back, std::vector<uint8_t>* solid) {
  Texture t; IDirect3DTexture9* mem = nullptr; D3DSURFACE_DESC d;
  if (b.empty() || !createTexture() || FAILED(createTexture()(dev_, b.data(), UINT(b.size()), UINT(-2), UINT(-2), 5, 0, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, 1, 1, 0, nullptr, nullptr, &mem))) return t; // 1: no filter, the smaller sizes are made below
  std::vector<uint32_t> big; UINT levels = mem->GetLevelCount();
  for (UINT n = 0; n < levels; n++) {
    D3DLOCKED_RECT r; mem->GetLevelDesc(n, &d); if (FAILED(mem->LockRect(n, &r, nullptr, 0))) break;
    std::vector<uint32_t> now(size_t(d.Width) * d.Height);
    for (UINT y = 0; y < d.Height; y++) { auto row = reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(r.pBits) + long(y) * r.Pitch); for (UINT x = 0; x < d.Width; x++) {
      int sum[4] = {};
      if (n == 0) { // how far a pixel is from the background says how solid it is; then the background is taken out of its colour
        uint32_t c = row[x]; int away = 0; for (int s : {0, 8, 16}) away = std::max(away, std::abs(int(c >> s & 255) - int(back >> s & 255))); float a = std::clamp((float(away) - 10) / 50, 0.f, 1.f); sum[3] = int(a * 255);
        for (int s = 0; s < 3; s++) { float v = float(c >> s * 8 & 255), w = float(back >> s * 8 & 255); sum[s] = a > 0 ? int(std::clamp((v - (1 - a) * w) / a, 0.f, 255.f)) : 0; }
      } else {
        for (UINT k = 0; k < 4; k++) { uint32_t c = big[size_t(y * 2 + k / 2) * d.Width * 2 + x * 2 + k % 2]; int a = int(c >> 24); sum[3] += a; for (int s = 0; s < 3; s++) sum[s] += int(c >> s * 8 & 255) * a; }
        for (int s = 0; s < 3; s++) sum[s] = sum[3] ? sum[s] / sum[3] : 0; sum[3] /= 4;
      }
      row[x] = now[size_t(y) * d.Width + x] = uint32_t(sum[3]) << 24 | uint32_t(sum[2]) << 16 | uint32_t(sum[1]) << 8 | uint32_t(sum[0]);
    } }
    mem->UnlockRect(n); if (solid && n == 0) { solid->resize(now.size()); for (size_t k = 0; k < now.size(); k++) (*solid)[k] = uint8_t(now[k] >> 24); } big = std::move(now);
  }
  mem->GetLevelDesc(0, &d);
  if (SUCCEEDED(dev_->CreateTexture(d.Width, d.Height, levels, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &t.t, nullptr))) { if (FAILED(dev_->UpdateTexture(mem, t.t))) { t.t->Release(); t.t = nullptr; } else { t.w = float(d.Width); t.h = float(d.Height); } }
  mem->Release(); return t;
}
Pose Pose::of(Vec2 o, float k, Vec2 m, float alpha, float angle) { float co = cosf(angle) * k, si = sinf(angle) * k; return {co, si, -si, co, o.x + m.x - co * o.x + si * o.y, o.y + m.y - si * o.x - co * o.y, alpha}; }
Pose Pose::then(const Pose& o) const { Vec2 t = o({x, y}); return {o.a * a + o.c * b, o.b * a + o.d * b, o.a * c + o.c * d, o.b * c + o.d * d, t.x, t.y, alpha * o.alpha}; }
void Gfx::beginLayer(const Pose& p, Film* film) { layer_ = p; inLayer_ = true; film_ = film; if (film) film->clear(); }
void Gfx::endLayer() { inLayer_ = false; film_ = nullptr; }
void Gfx::play(const Film& f, const Pose& p) {
  layer_ = p; inLayer_ = true; const Film::Part* was = nullptr;
  for (auto& q : f.parts_) { if (!was ? q.clipped : q.clipped != was->clipped || memcmp(&q.clip, &was->clip, sizeof(Rect))) clip(q.clipped ? &q.clip : nullptr); quad(q.t, q.p, q.uv, q.c); was = &q; }
  if (was && was->clipped) clip(nullptr);
  inLayer_ = false;
}
void Gfx::quad(IDirect3DTexture9* t, const Vec2 from[4], const Vec2 uv[4], const uint32_t colors[4]) {
  if (!t) return;
  Vec2 p[4] = {from[0], from[1], from[2], from[3]}; uint32_t c[4] = {colors[0], colors[1], colors[2], colors[3]};
  if (!poses_.empty()) { const Pose& m = poses_.back(); for (auto& q : p) q = m(q); for (auto& k : c) k = fade(k, std::clamp(m.alpha, 0.f, 1.f)); }
  if (film_) { film_->parts_.push_back({t, {p[0], p[1], p[2], p[3]}, {uv[0], uv[1], uv[2], uv[3]}, {c[0], c[1], c[2], c[3]}, clip_, clipped_}); if (std::find(film_->held_.begin(), film_->held_.end(), t) == film_->held_.end()) { t->AddRef(); film_->held_.push_back(t); } }
  if (inLayer_) { for (auto& q : p) q = layer_(q); for (auto& k : c) k = fade(k, std::clamp(layer_.alpha, 0.f, 1.f)); }
  if (t != bound_ || batch_.size() > 9000) { flush(); bound_ = t; }
  for (int i : {0, 1, 2, 0, 2, 3}) batch_.push_back({p[i].x - .5f, p[i].y - .5f, 0, 1, c[i], uv[i].x, uv[i].y});
}
void Gfx::image(const Texture& t, Rect d, Rect s, uint32_t color, float angle, bool flip) {
  if (!t) return;
  float u0 = s.x / t.w, u1 = (s.x + s.w) / t.w, v0 = s.y / t.h, v1 = (s.y + s.h) / t.h;
  if (flip) std::swap(u0, u1);
  Vec2 c{d.x + d.w / 2, d.y + d.h / 2}, p[4] = {{-d.w / 2, -d.h / 2}, {d.w / 2, -d.h / 2}, {d.w / 2, d.h / 2}, {-d.w / 2, d.h / 2}}, uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
  float co = angle ? cosf(angle) : 1, si = angle ? sinf(angle) : 0;
  for (auto& q : p) q = {c.x + q.x * co - q.y * si, c.y + q.x * si + q.y * co};
  quad(t.t, p, uv, color);
}
void Gfx::slices(const Texture& t, Rect d, Rect s, float mx, float my, float scale, uint32_t color) {
  float bx = std::min(mx * scale, d.w / 2), by = std::min(my * scale, d.h / 2);
  float dx[4] = {d.x, d.x + bx, d.x + d.w - bx, d.x + d.w}, dy[4] = {d.y, d.y + by, d.y + d.h - by, d.y + d.h};
  float sx[4] = {s.x, s.x + mx, s.x + s.w - mx, s.x + s.w}, sy[4] = {s.y, s.y + my, s.y + s.h - my, s.y + s.h};
  for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++)
    if (dx[i + 1] > dx[i] && dy[j + 1] > dy[j]) image(t, {dx[i], dy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j]}, {sx[i], sy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]}, color);
}
void Gfx::fill(Rect r, uint32_t c) { image(white_, r, {0, 0, 1, 1}, c); }
void Gfx::gradient(Rect r, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) { Vec2 p[4] = {{r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}}, uv[4] = {}; const uint32_t c[4] = {c0, c1, c2, c3}; quad(white_.t, p, uv, c); }
void Gfx::line(Vec2 a, Vec2 b, float width, uint32_t c) {
  float dx = b.x - a.x, dy = b.y - a.y, l = hypotf(dx, dy); if (l < .01f) return;
  float nx = -dy / l * width / 2, ny = dx / l * width / 2;
  Vec2 p[4] = {{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}}, uv[4] = {};
  quad(white_.t, p, uv, c);
}
void Gfx::triangle(Vec2 a, Vec2 b, Vec2 c, uint32_t color) { Vec2 p[4] = {a, b, c, c}, uv[4] = {}; quad(white_.t, p, uv, color); }
void Gfx::circle(Vec2 c, float r, uint32_t color) {
  const int n = r > 12 ? 28 : 14;
  for (int i = 0; i < n; i++) { float a = 6.2831853f * i / n, b = 6.2831853f * (i + 1) / n; triangle(c, {c.x + cosf(a) * r, c.y + sinf(a) * r}, {c.x + cosf(b) * r, c.y + sinf(b) * r}, color); }
}
void Gfx::disc(const Texture& t, Vec2 c, float r, uint32_t color) {
  const int n = 48; auto at = [&](int i, float k) { float a = 6.2831853f * float(i % n) / n; return Vec2{cosf(a) * k, sinf(a) * k}; };
  for (int i = 0; i < n; i++) { Vec2 a = at(i, 1), b = at(i + 1, 1), p[4] = {c, {c.x + a.x * r, c.y + a.y * r}, {c.x + b.x * r, c.y + b.y * r}, {c.x + b.x * r, c.y + b.y * r}}, uv[4] = {{.5f, .5f}, {.5f + a.x / 2, .5f + a.y / 2}, {.5f + b.x / 2, .5f + b.y / 2}, {.5f + b.x / 2, .5f + b.y / 2}}; quad(t.t, p, uv, color); }
}
void Gfx::clip(const Rect* r) {
  auto through = [](const Pose& m, Rect q) { Vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f}; for (Vec2 p : {Vec2{q.x, q.y}, {q.x + q.w, q.y}, {q.x, q.y + q.h}, {q.x + q.w, q.y + q.h}}) { p = m(p); lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}; hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)}; } return Rect{lo.x, lo.y, hi.x - lo.x, hi.y - lo.y}; };
  clipped_ = r != nullptr; if (!r) return scissor(nullptr);
  Rect q{r->x, r->y, std::max(0.f, r->w), std::max(0.f, r->h)}; if (!poses_.empty()) q = through(poses_.back(), q); clip_ = q; if (inLayer_) q = through(layer_, q); scissor(&q);
}
void Gfx::scissor(const Rect* r) {
  flush();
  dev_->SetRenderState(D3DRS_SCISSORTESTENABLE, r != nullptr);
  if (r) { RECT q{LONG(std::max(0.f, r->x)), LONG(std::max(0.f, r->y)), LONG(std::min(w_, r->x + r->w)), LONG(std::min(h_, r->y + r->h))}; if (q.right < q.left) q.right = q.left; if (q.bottom < q.top) q.bottom = q.top; dev_->SetScissorRect(&q); }
}

bool Gfx::loadFont() {
  if (fontTried_) return bool(font_);
  fontTried_ = true;
  Bytes b;
  if (!files_.read(std::string(FONT) + ".tfn.ckd", b)) return false;
  static const char ext[] = ".tga";
  size_t p = 0;
  while (p + 4 < b.size() && memcmp(&b[p], ext, 4)) p++;
  p += 12; // extension, path hash, flags
  auto u32 = [&](size_t o) { return o + 4 <= b.size() ? uint32_t(b[o]) << 24 | b[o + 1] << 16 | b[o + 2] << 8 | b[o + 3] : 0u; };
  uint32_t n = u32(p); p += 4;
  if (n > 5000 || p + n * 44 > b.size()) return false;
  for (; n; n--, p += 44) { auto f = [&](int i) { return float(int32_t(u32(p + 4 * i))); }; glyphs_[u32(p + 4)] = {f(2), f(3), f(4), f(5), f(6), f(7), f(8)}; }
  font_ = texture(std::string(FONT) + "_0.tga");
  return bool(font_);
}
float Gfx::textWidth(const std::string& s, float size) {
  if (!loadFont()) return 0;
  float w = 0;
  for (unsigned char c : s) { auto g = glyphs_.find(c); if (g != glyphs_.end()) w += g->second.step; }
  return w * size / FONT_CAP;
}
void Gfx::text(const std::string& s, float x, float y, float size, uint32_t color, float align) {
  if (!loadFont()) return;
  float k = size / FONT_CAP; x -= textWidth(s, size) * align; y -= (FONT_BASE - FONT_CAP / 2) * k;
  for (unsigned char c : s) {
    auto it = glyphs_.find(c); if (it == glyphs_.end()) continue;
    const Glyph& g = it->second;
    if (g.w > 0 && c != ' ') image(font_, {x + g.ox * k, y + g.oy * k, g.w * k, g.h * k}, {g.x, g.y, g.w, g.h}, color);
    x += g.step * k;
  }
}
