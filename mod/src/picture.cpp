#include "picture.h"
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include "canvas.h"
#include "picture_parts.h"
#include "scene.h"

namespace {
constexpr int SIDE = 2048, SMALL = 64; constexpr UINT MOST = 8192; constexpr double AREA = 4e7; // as in pictures.mjs
int side(int n) { return std::min(SIDE, std::max(SMALL, 1 << std::max(0, int(std::ceil(std::log2(double(n)) - .25))))); }
void big(Bytes& b, uint32_t v) { for (int i = 3; i >= 0; i--) b.push_back(uint8_t(v >> (8 * i))); }
void real(Bytes& b, double v) { const float f = float(v); uint32_t u; memcpy(&u, &f, 4); big(b, u); }
void called(Bytes& b, const std::string& p) { const size_t c = p.rfind('/') + 1; big(b, uint32_t(c)); b.insert(b.end(), p.begin(), p.begin() + c); big(b, uint32_t(p.size() - c)); b.insert(b.end(), p.begin() + c, p.end()); big(b, stringId(p)); }
int digit(char c) { return c <= '9' ? c - '0' : c - 'a' + 10; }
/** Fills the gaps of picture_parts.h. */
Bytes filled(const char* t, const std::map<char, Bytes>& gaps) {
  Bytes b; while (*t) { if (*t == 'z') { b.insert(b.end(), size_t(digit(t[1]) * 16 + digit(t[2])), 0); t += 3; } else if (*t >= 'A' && *t <= 'Z') { const Bytes& g = gaps.at(*t++); b.insert(b.end(), g.begin(), g.end()); } else { b.push_back(uint8_t(digit(t[0]) * 16 + digit(t[1]))); t += 2; } } return b;
}
/** Leaves out corners that are less than `far2` / 100 cells squared away from a line between others. */
void fewer(const std::vector<std::pair<int, int>>& p, size_t a, size_t b, double far2, std::vector<char>& keep) {
  if (b < a + 2) return; const double dx = p[b % p.size()].first - p[a].first, dy = p[b % p.size()].second - p[a].second, l = dx * dx + dy * dy; double most = -1; size_t at = a;
  for (size_t k = a + 1; k < b; k++) { const double x = p[k].first - p[a].first, y = p[k].second - p[a].second, c = x * dy - y * dx, d = l > 0 ? c * c / l : x * x + y * y; if (d > most) { most = d; at = k; } } if (most * 100 <= far2) return; keep[at] = 1; fewer(p, a, at, far2, keep); fewer(p, at, b, far2, keep);
}
template <class T> struct Held { T* p = nullptr; ~Held() { if (p) p->Release(); } T* operator->() const { return p; } };
}
bool picture::image(const std::wstring& f) { return f.size() > 4 && !_wcsicmp(f.c_str() + f.size() - 4, L".png"); }
bool picture::known(const std::wstring& f) { for (const wchar_t* e : {L".png", L".jpg", L".jpeg", L".bmp", L".webp", L".gif"}) if (f.size() > wcslen(e) && !_wcsicmp(f.c_str() + f.size() - wcslen(e), e)) return true; return false; }
struct Com { const bool on = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); ~Com() { if (on) CoUninitialize(); } };
std::string picture::save(const std::wstring& from, const std::wstring& to) {
  const std::string bad = "Windows cannot read this picture. Save it as .png"; Com com; Held<IWICImagingFactory> make; Held<IWICBitmapDecoder> in; Held<IWICBitmapFrameDecode> one; Held<IWICFormatConverter> as; Held<IWICStream> file; Held<IWICBitmapEncoder> out; Held<IWICBitmapFrameEncode> page; UINT w = 0, h = 0; WICPixelFormatGUID kind = GUID_WICPixelFormat32bppBGRA;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateDecoderFromFilename(from.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &in.p)) || FAILED(in->GetFrame(0, &one.p)) || FAILED(one->GetSize(&w, &h)) || !w || !h || FAILED(make->CreateFormatConverter(&as.p)) || FAILED(as->Initialize(one.p, kind, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return bad; if (w > MOST || h > MOST || double(w) * h > AREA) return "This picture is too large. 2048 x 2048 is the most that is used";
  if (FAILED(make->CreateStream(&file.p)) || FAILED(file->InitializeFromFilename(to.c_str(), GENERIC_WRITE)) || FAILED(make->CreateEncoder(GUID_ContainerFormatPng, nullptr, &out.p)) || FAILED(out->Initialize(file.p, WICBitmapEncoderNoCache)) || FAILED(out->CreateNewFrame(&page.p, nullptr)) || FAILED(page->Initialize(nullptr)) || FAILED(page->SetSize(w, h)) || FAILED(page->SetPixelFormat(&kind))) return "This picture cannot be saved as .png"; return FAILED(page->WriteSource(as.p, nullptr)) || FAILED(page->Commit()) || FAILED(out->Commit()) ? bad : "";
}
Bytes picture::thumb(const std::wstring& path) {
  constexpr int W = 256, H = 128; constexpr double SEEN = H * 1.75; Com com; Held<IWICImagingFactory> make; Held<IWICBitmapDecoder> in; Held<IWICBitmapFrameDecode> one; Held<IWICFormatConverter> as; Held<IWICBitmapScaler> less; UINT w = 0, h = 0;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &in.p)) || FAILED(in->GetFrame(0, &one.p)) || FAILED(one->GetSize(&w, &h)) || !w || !h || w > 16384 || h > 16384 || double(w) * h > 2 * AREA) return {};
  const double k = std::min({(SEEN - 8) / w, double(H - 8) / h, 2.}); const int tw = std::max(1, int(w * k * W / SEEN)), th = std::max(1, int(h * k)); if (FAILED(make->CreateFormatConverter(&as.p)) || FAILED(as->Initialize(one.p, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || FAILED(make->CreateBitmapScaler(&less.p)) || FAILED(less->Initialize(as.p, UINT(tw), UINT(th), WICBitmapInterpolationModeFant))) return {};
  Bytes px(size_t(tw) * th * 4); if (FAILED(less->CopyPixels(nullptr, UINT(tw * 4), UINT(px.size()), px.data()))) return {}; Canvas c(W, H); for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) { const uint8_t* p = &px[size_t(y * tw + x) * 4]; c.at((W - tw) / 2 + x, (H - th) / 2 + y) = {p[2] / 255.f, p[1] / 255.f, p[0] / 255.f, p[3] / 255.f}; } const Bytes b = c.cook(); return Bytes(b.begin() + 0x34, b.end());
}
std::vector<Vec2> picture::shape(const Canvas& shot) {
  const int w = shot.width(), h = shot.height(), top = std::max(w, h), gw = std::max(8, (w * 96 + top / 2) / top), gh = std::max(8, (h * 96 + top / 2) / top); std::vector<int> area(size_t(gw * gh), 0); // in whole numbers, so that pictures.mjs gets the same
  auto cell = [&](int x, int y) { return size_t(y * gw + x); }; std::vector<char> full(size_t(gw * gh), 0);
  for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) { const int x0 = int(int64_t(x) * w / gw), y0 = int(int64_t(y) * h / gh), x1 = std::max(x0 + 1, int(int64_t(x + 1) * w / gw)), y1 = std::max(y0 + 1, int(int64_t(y + 1) * h / gh)); int seen = 0; for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) seen += shot.at(i, j).a > .5f; full[cell(x, y)] = seen * 2 >= (x1 - x0) * (y1 - y0); }
  int best = 0, most = 0, n = 0; for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) if (full[cell(x, y)] && !area[cell(x, y)]) { int size = 0; n++; std::vector<std::pair<int, int>> todo{{x, y}}; area[cell(x, y)] = n; while (!todo.empty()) { const auto [i, j] = todo.back(); todo.pop_back(); size++; const int next[4][2] = {{i + 1, j}, {i - 1, j}, {i, j + 1}, {i, j - 1}}; for (auto& q : next) if (q[0] >= 0 && q[1] >= 0 && q[0] < gw && q[1] < gh && full[cell(q[0], q[1])] && !area[cell(q[0], q[1])]) { area[cell(q[0], q[1])] = n; todo.push_back({q[0], q[1]}); } } if (size > most) { most = size; best = n; } }
  if (most < 6) return {{-.5f, -.5f}, {-.5f, .5f}, {.5f, .5f}, {.5f, -.5f}}; auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < gw && y < gh && area[cell(x, y)] == best; };
  int x = 0, y = 0; while (!in(x, y)) if (++x == gw) x = 0, y++; const int sx = x, sy = y; int d = 0; std::vector<std::pair<int, int>> p; static constexpr int GO[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}}; // along the edge, with the inside on the right
  do { if (p.empty() || p.size() < 2 || (p[p.size() - 1].first - p[p.size() - 2].first) * (y - p.back().second) != (p[p.size() - 1].second - p[p.size() - 2].second) * (x - p.back().first)) p.push_back({x, y}); else p.back() = {x, y}; x += GO[d][0]; y += GO[d][1]; const int lx = x - (d == 0 || d == 1 ? 0 : 1), ly = y - (d == 1 || d == 2 ? 0 : 1), rx = x - (d == 0 || d == 3 ? 0 : 1), ry = y - (d == 0 || d == 1 ? 0 : 1); if (!in(rx, ry)) d = (d + 1) % 4; else if (in(lx, ly)) d = (d + 3) % 4; } while (x != sx || y != sy);
  size_t other = 0; double away = -1; for (size_t k = 1; k < p.size(); k++) { const double i = p[k].first - p[0].first, j = p[k].second - p[0].second; if (i * i + j * j > away) { away = i * i + j * j; other = k; } } std::vector<char> keep;
  for (double far2 = 100; ; far2 *= 2) { keep.assign(p.size(), 0); keep[0] = keep[other] = 1; fewer(p, 0, other, far2, keep); fewer(p, other, p.size(), far2, keep); if (std::count(keep.begin(), keep.end(), 1) <= 28) break; }
  std::vector<Vec2> out; for (size_t k = 0; k < p.size(); k++) if (keep[k]) out.push_back({float(double(p[k].first) / gw - .5), float(.5 - double(p[k].second) / gh)}); return out.size() < 3 ? std::vector<Vec2>{{-.5f, -.5f}, {-.5f, .5f}, {.5f, .5f}, {.5f, -.5f}} : out;
}
std::vector<picture::Corner> picture::corners(const std::string& t) {
  std::vector<Corner> p; for (size_t i = 0; i < t.size();) { int v[2]; for (int k = 0; k < 2; k++) { const size_t from = i; int n = 0; while (i < t.size() && i < from + 4 && t[i] >= '0' && t[i] <= '9') n = n * 10 + t[i++] - '0'; if (i == from || n > 1000) return {}; v[k] = n; if (k == 0 && (i >= t.size() || t[i++] != ',')) return {}; } p.push_back({v[0], v[1]}); if (i < t.size() && (t[i++] != ' ' || i == t.size())) return {}; } return p;
}
std::string picture::written(const std::vector<Corner>& p) { std::string t; for (auto& [x, y] : p) t += (t.empty() ? "" : " ") + std::to_string(x) + "," + std::to_string(y); return t; }
std::string picture::wrong(const std::vector<Corner>& p) { // like wrongBox() in pictures.mjs
  const size_t n = p.size(); if (n < 3) return "A hitbox needs at least three points"; if (n > CORNERS) return "A hitbox can have up to " + std::to_string(CORNERS) + " points"; auto side = [](Corner a, Corner b, Corner c) { const long long v = (long long)(b.first - a.first) * (c.second - a.second) - (long long)(b.second - a.second) * (c.first - a.first); return v > 0 ? 1 : v < 0 ? -1 : 0; };
  auto within = [](Corner a, Corner b, Corner c) { return std::min(a.first, b.first) <= c.first && c.first <= std::max(a.first, b.first) && std::min(a.second, b.second) <= c.second && c.second <= std::max(a.second, b.second); }; const char* crossing = "The lines of a hitbox cannot cross or touch each other";
  for (size_t i = 0; i < n; i++) { const Corner a = p[i], b = p[(i + 1) % n], c = p[(i + 2) % n]; if (a == b || (side(a, b, c) == 0 && (long long)(a.first - b.first) * (c.first - b.first) + (long long)(a.second - b.second) * (c.second - b.second) > 0)) return crossing; for (size_t j = i + 2; j < n; j++) { if (i == 0 && j == n - 1) continue; const Corner q = p[j], r = p[(j + 1) % n]; const int s = side(a, b, q), t = side(a, b, r), u = side(q, r, a), v = side(q, r, b); if ((s != t && u != v && s * t <= 0 && u * v <= 0) || (!s && within(a, b, q)) || (!t && within(a, b, r)) || (!u && within(q, r, a)) || (!v && within(q, r, b))) return crossing; } } return "";
}
std::vector<size_t> picture::topOf(const std::vector<Vec2>& p) { size_t a = 0, b = 0; for (size_t i = 1; i < p.size(); i++) { if (p[i].x < p[a].x || (p[i].x == p[a].x && p[i].y > p[a].y)) a = i; if (p[i].x > p[b].x || (p[i].x == p[b].x && p[i].y > p[b].y)) b = i; } std::vector<size_t> top; for (size_t i = a; ; i = (i + 1) % p.size()) { top.push_back(i); if (i == b) return top; } }
std::vector<Vec2> picture::placed(const std::vector<Corner>& p) { long long turn = 0; std::vector<Vec2> out; for (size_t i = 0; i < p.size(); i++) { const Corner &a = p[i], &b = p[(i + 1) % p.size()]; turn += (long long)a.first * b.second - (long long)b.first * a.second; out.push_back({float(a.first / 1000. - .5), float(.5 - a.second / 1000.)}); } if (turn < 0) std::reverse(out.begin(), out.end()); return out; } // clockwise, or its inside is the outside
Canvas picture::part(const Canvas& all, const Strip& f, int n) { if (!f.on()) return all; const int w = std::max(1, all.width() / f.across), h = std::max(1, all.height() / f.down), x = n % f.across * w, y = n / f.across * h; Canvas c(w, h); for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (x + i < all.width() && y + j < all.height()) c.at(i, j) = all.at(x + i, y + j); return c; }
/** The pictures of a film as one texture: each in a field of its own with room around it, so that none shows at the edge of another. Like filmOf() in pictures.mjs. */
static Canvas film(const Canvas& all, const Strip& f, const std::string& tga, Bytes& outline) {
  const Canvas one = picture::part(all, f, 0); int cw = side(one.width()), ch = side(one.height()), gx = 1, gy = 1; while (gx * gy < f.count) (gx * cw <= gy * ch ? gx : gy) *= 2; while (gx * cw > SIDE) cw /= 2; while (gy * ch > SIDE) ch /= 2; const int px = std::max(1, cw / 32), py = std::max(1, ch / 32);
  Canvas c(gx * cw, gy * ch); big(outline, 0); big(outline, 1); big(outline, stringId(tga)); big(outline, 12); big(outline, uint32_t(f.count));
  for (int n = 0; n < f.count; n++) { const Canvas s = picture::part(all, f, n).sized(cw - 2 * px, ch - 2 * py); const int x = n % gx * cw + px, y = n / gx * ch + py; for (int j = 0; j < s.height(); j++) for (int i = 0; i < s.width(); i++) c.at(x + i, y + j) = s.at(i, j); big(outline, uint32_t(n)); big(outline, 2); for (double v : {double(x) / c.width(), double(y) / c.height(), double(x + s.width()) / c.width(), double(y + s.height()) / c.height()}) real(outline, v); }
  big(outline, 0); return c;
}
std::string picture::texture(const std::wstring& file, Bytes& out) { Canvas c; if (const std::string bad = read(file, c); !bad.empty()) return bad; out = c.sized(side(c.width()), side(c.height())).cook(true); return ""; }
static Canvas cropped(const Canvas& c, int x, int y, int w, int h) { Canvas o(w, h); for (int j = 0; j < h && y + j < c.height(); j++) for (int i = 0; i < w && x + i < c.width(); i++) o.at(i, j) = c.at(x + i, y + j); return o; }
/** The strips and corners of a sheet as the game wants them: half of the texture each. Like edgesOf() in pictures.mjs. */
static Canvas edges(const Canvas& sheet, const Edge& e) {
  const int w = side(e.w), h = side(8 * e.h); Canvas out(w, h); const Canvas a = cropped(sheet, 0, 0, e.w, 4 * e.h).sized(w, h / 2), b = cropped(sheet, 0, 4 * e.h, 2 * e.h, 4 * e.h).sized(w, h / 2); for (int y = 0; y < h / 2; y++) for (int x = 0; x < w; x++) { out.at(x, y) = a.at(x, y); out.at(x, y + h / 2) = b.at(x, y); } return out;
}
void picture::make(const Canvas& whole, const std::string& id, std::vector<pack::Blob>& out, char kind, const std::string& hitbox, const Strip& move, bool moves, const Edge& edge) {
  const bool edged = kind == 'G' && edge.on() && edge.fits(whole.width(), whole.height()); const Canvas inside = edged ? cropped(whole, edge.left(), 0, whole.width() - edge.left(), edge.fill) : Canvas(); const Canvas& sheet = edged ? inside : whole;
  const bool runs = move.on() && kind != 'G'; const Canvas first = runs ? part(sheet, move, 0) : Canvas(); const Canvas& shot = runs ? first : sheet;
  const double w = shot.width(), h = shot.height(), most = std::max(w, h) / 100, k = std::min(8., std::max(1., most)) / most / 100, W = w * k, H = h * k; const std::string at = "world/pictures/" + id, cooked = "cache/itf_cooked/pc/";
  auto put = [&](const std::string& name, Bytes b) { out.push_back({cooked + name + ".ckd", uint32_t(b.size()), 0, nullptr, {}, std::move(b)}); };
  std::map<char, Bytes> gaps; called(gaps['T'], at + ".tga"); called(gaps['F'], at + ".fcg"); called(gaps['O'], at + ".tpl"); big(gaps['K'], stringId(at + ".tga")); for (auto& [c, v] : std::map<char, double>{{'W', W}, {'H', H}, {'R', W / 2}, {'U', H / 2}, {'L', -W / 2}, {'D', -H / 2}, {'I', -W}, {'J', -H}, {'M', 2 * W}, {'N', 2 * H}, {'P', -2 * W}, {'Q', -2 * H}, {'S', 2 * W + 4 * H}}) real(gaps[c], v);
  if (runs) { Bytes outline; put(at + ".tga", film(sheet, move, at + ".tga", outline).cook(true)); put("atlascontainer", outline); } else put(at + ".tga", shot.sized(side(int(w)), side(int(h))).cook(kind != 'G')); if (edged) { called(gaps['E'], at + "_edge.tga"); real(gaps['A'], edge.tall); real(gaps['B'], double(edge.tall) * edge.w / edge.h); real(gaps['C'], edge.feet / 100.); put(at + "_edge.tga", edges(whole, edge).cook()); put(at + ".fcg", filled(EDGE_STYLE, gaps)); put(at + ".isc", filled(GROUND_SCENE, gaps)); return; }
  if (kind == 'G') { put(at + ".fcg", filled(GROUND_STYLE, gaps)); put(at + ".isc", filled(GROUND_SCENE, gaps)); return; }
  big(gaps['Y'], runs ? 0 : 0xffffffff); if (kind == 'S' && (runs || moves)) { big(gaps['X'], 0xd98); put(at + ".tpl", filled(PLAIN_TEMPLATE, gaps)); put(at + ".isc", filled(PLAIN_SCENE, gaps)); return; }
  if (kind == 'S') { put(at + ".fcg", filled(PICTURE_STYLE, gaps)); put(at + ".isc", filled(PICTURE_SCENE, gaps)); put("atlascontainer", filled(PICTURE_OUTLINE, gaps)); return; }
  const auto own = corners(hitbox); std::vector<Vec2> p = wrong(own).empty() ? placed(own) : shape(shot); if (kind == 'P') { std::vector<Vec2> top; for (size_t i : topOf(p)) top.push_back(p[i]); p = top; } else p.push_back(p[0]); // of a platform only the top
  big(gaps['V'], uint32_t(p.size())); for (auto& q : p) { real(gaps['V'], q.x); real(gaps['V'], q.y); } big(gaps['X'], uint32_t(0xee4 + 8 * (int(p.size()) - 9))); called(gaps['G'], std::string("gamematerial/") + (kind == 'D' ? "danger_spike" : kind == 'B' ? "ground_bounce" : kind == 'P' ? "basicground_nosolid" : "basicground") + ".gmt"); put(at + ".tpl", filled(OBJECT_TEMPLATE, gaps)); put(at + ".isc", filled(OBJECT_SCENE, gaps));
}
std::string picture::read(const std::wstring& file, Canvas& out) {
  const std::string bad = "Windows cannot read this picture. Save it again as .png"; const bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); struct End { bool on; ~End() { if (on) CoUninitialize(); } } end{ready};
  Held<IWICImagingFactory> make; Held<IWICBitmapDecoder> from; Held<IWICBitmapFrameDecode> one; Held<IWICFormatConverter> as; UINT w = 0, h = 0;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &from.p)) || FAILED(from->GetFrame(0, &one.p)) || FAILED(one->GetSize(&w, &h)) || !w || !h) return bad;
  if (w > MOST || h > MOST || double(w) * h > AREA) return "This picture is too large. 2048 x 2048 is the most that is used";
  if (FAILED(make->CreateFormatConverter(&as.p)) || FAILED(as->Initialize(one.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return bad;
  try {
    Bytes px(size_t(w) * h * 4); if (FAILED(as->CopyPixels(nullptr, w * 4, UINT(px.size()), px.data()))) return bad; Canvas c(static_cast<int>(w), static_cast<int>(h)); bool seen = false;
    for (size_t k = 0; k < size_t(w) * h; k++) { const uint8_t* p = &px[k * 4]; const float a = p[3] / 255.f; seen |= p[3] > 5; c.at(int(k % w), int(k / w)) = {p[2] / 255.f * a, p[1] / 255.f * a, p[0] / 255.f * a, a}; } if (!seen) return "This picture is see-through everywhere"; Bytes().swap(px);
    out = std::move(c); return "";
  } catch (const std::bad_alloc&) { return "There is not enough memory for this picture. Make it smaller"; }
}
std::string picture::convert(const std::wstring& file, const std::string& id, std::vector<pack::Blob>& out, char kind, const std::string& hitbox, const Strip& film, bool moves, const Edge& edge) {
  Canvas c; const std::string bad = read(file, c); if (!bad.empty()) return bad; if (kind == 'G' && edge.on() && !edge.fits(c.width(), c.height())) return "The sheet with the edges has another size than it should have. Make it again"; try { make(c, id, out, kind, hitbox, film, moves, edge); return ""; } catch (const std::bad_alloc&) { return "There is not enough memory for this picture. Make it smaller"; }
}

/** All pictures of an animated .gif, each as it looks on the screen: the file only holds what changes. */
static std::string moving(const std::wstring& file, std::vector<Canvas>& out, int& rate) {
  const std::string bad = "Windows cannot read this .gif"; Held<IWICImagingFactory> make; Held<IWICBitmapDecoder> in; UINT count = 0; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &in.p)) || FAILED(in->GetFrameCount(&count)) || !count) return bad;
  auto number = [](IWICMetadataQueryReader* q, const wchar_t* name) { PROPVARIANT v; PropVariantInit(&v); int n = 0; if (q && SUCCEEDED(q->GetMetadataByName(name, &v))) n = v.vt == VT_UI2 ? v.uiVal : v.vt == VT_UI1 ? v.bVal : 0; PropVariantClear(&v); return n; };
  Held<IWICMetadataQueryReader> whole; in->GetMetadataQueryReader(&whole.p); const int W = number(whole.p, L"/logscrdesc/Width"), H = number(whole.p, L"/logscrdesc/Height"); if (W < 1 || H < 1 || W > 4096 || H > 4096) return "This .gif is too large"; if (count > 2000) return "This .gif has too many pictures";
  const UINT every = (count + Strip::MOST - 1) / Strip::MOST; Canvas now(W, H), before; double time = 0;
  for (UINT k = 0; k < count; k++) {
    Held<IWICBitmapFrameDecode> one; Held<IWICFormatConverter> as; Held<IWICMetadataQueryReader> q; UINT w = 0, h = 0; if (FAILED(in->GetFrame(k, &one.p)) || FAILED(one->GetSize(&w, &h)) || FAILED(make->CreateFormatConverter(&as.p)) || FAILED(as->Initialize(one.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) || w > 4096 || h > 4096) return bad;
    one->GetMetadataQueryReader(&q.p); const int x0 = number(q.p, L"/imgdesc/Left"), y0 = number(q.p, L"/imgdesc/Top"), gone = number(q.p, L"/grctlext/Disposal"), wait = number(q.p, L"/grctlext/Delay"); time += wait < 2 ? 10 : wait; if (gone == 3) before = now;
    Bytes px(size_t(w) * h * 4); if (FAILED(as->CopyPixels(nullptr, w * 4, UINT(px.size()), px.data()))) return bad; for (int y = 0; y < int(h) && y0 + y < H; y++) for (int x = 0; x < int(w) && x0 + x < W; x++) if (const uint8_t* p = &px[(size_t(y) * w + size_t(x)) * 4]; p[3] > 127) now.at(x0 + x, y0 + y) = {p[2] / 255.f, p[1] / 255.f, p[0] / 255.f, 1};
    if (k % every == 0) out.push_back(now); if (gone == 3) now = before; else if (gone == 2) for (int y = y0; y < std::min(H, y0 + int(h)); y++) for (int x = x0; x < std::min(W, x0 + int(w)); x++) now.at(x, y) = {0, 0, 0, 0};
  }
  rate = std::clamp(int(std::lround(100. * double(out.size()) / time)), 1, Strip::FAST); return "";
}
/** Saves a picture as .png. Com has to be there. */
static std::string store(const Canvas& out, const std::wstring& to) {
  Bytes px(size_t(out.width()) * out.height() * 4); for (int y = 0; y < out.height(); y++) for (int x = 0; x < out.width(); x++) { const Colour& c = out.at(x, y); uint8_t* p = &px[(size_t(y) * out.width() + x) * 4]; auto b = [&](float v) { return uint8_t(std::clamp(c.a > 0 ? v / c.a : 0.f, 0.f, 1.f) * 255 + .5f); }; p[0] = b(c.b); p[1] = b(c.g); p[2] = b(c.r); p[3] = uint8_t(std::clamp(c.a, 0.f, 1.f) * 255 + .5f); }
  Held<IWICImagingFactory> make; Held<IWICStream> file; Held<IWICBitmapEncoder> as; Held<IWICBitmapFrameEncode> page; WICPixelFormatGUID kind = GUID_WICPixelFormat32bppBGRA; if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateStream(&file.p)) || FAILED(file->InitializeFromFilename(to.c_str(), GENERIC_WRITE)) || FAILED(make->CreateEncoder(GUID_ContainerFormatPng, nullptr, &as.p)) || FAILED(as->Initialize(file.p, WICBitmapEncoderNoCache)) || FAILED(as->CreateNewFrame(&page.p, nullptr)) || FAILED(page->Initialize(nullptr)) || FAILED(page->SetSize(UINT(out.width()), UINT(out.height()))) || FAILED(page->SetPixelFormat(&kind)) || FAILED(page->WritePixels(UINT(out.height()), UINT(out.width() * 4), UINT(px.size()), px.data())) || FAILED(page->Commit()) || FAILED(as->Commit())) return "The pictures cannot be saved as .png";
  return "";
}
/** One length of a strip, once for each time it is repeated on the sheet: `w` by `h`, with a little room above and below so that strips do not show in each other. */
static Canvas lying(const Canvas& c, int w, int h) { const int gap = std::max(1, h / 32), tall = h - 2 * gap, often = std::max(1, int(std::lround(double(w) * c.height() / (double(c.width()) * tall)))), one = std::max(1, w / often); const Canvas s = c.sized(one, tall); Canvas out(w, h); for (int y = 0; y < tall; y++) for (int x = 0; x < w; x++) out.at(x, y + gap) = s.at(x % one, y); return out; }
/** Where a long strip can be cut so that it goes on with its own beginning: between `from` and `to`, the place that looks most like the start. */
static int cutOf(const Canvas& c, int from, int to, int seam) {
  const int w = c.width(), h = c.height(); double least = 1e30; int best = from; for (int k = from; k <= to; k++) { double off = 0; int seen = 0; auto pair = [&](int a, int b) { for (int x = 0; x < seam; x += 2) for (int y = 0; y < h; y += 2) if (a + x < w && b + x < w) { const Colour &p = c.at(a + x, y), &q = c.at(b + x, y); off += std::fabs(p.r - q.r) + std::fabs(p.g - q.g) + std::fabs(p.b - q.b) + std::fabs(p.a - q.a); seen++; } }; pair(0, k); pair(k, 2 * k); if (seen && off / seen < least - 1e-6) { least = off / seen; best = k; } } return best;
}
/** Both halves of a strip, `half` wide each (0: choose it). The game ends a wall after any half and squeezes short walls into one, so halves are short, and both begin and end alike: a corner fits either. */
static Canvas halves(const Canvas& c, int& half, int h) {
  const int gap = std::max(1, h / 32), tall = h - 2 * gap, wide = std::max(1, int(std::lround(double(c.width()) * tall / c.height()))); const bool open = !half; if (open && wide <= 2 * h) half = std::max(h / 2, wide); Canvas out(1, 1);
  if (half && wide * 4 <= half * 5) { const Canvas one = lying(c, half, h); out = Canvas(2 * half, h); for (int y = 0; y < h; y++) for (int x = 0; x < 2 * half; x++) out.at(x, y) = one.at(x % half, y); return out; }
  const Canvas s = c.sized(wide, tall); const int seam = std::max(1, h / 4), k = open ? cutOf(s, h, std::max(h, std::min(2 * h, wide / 2)), seam) : cutOf(s, std::max(1, half * 4 / 5), std::min(half * 5 / 4, wide), seam); if (open) half = k; const bool more = 2 * k <= wide; auto mix = [](const Colour& a, const Colour& b, float t) { return Colour{a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t}; };
  Canvas a(k, tall), b(k, tall); for (int y = 0; y < tall; y++) for (int x = 0; x < k; x++) a.at(x, y) = x < seam && k + x < wide ? mix(s.at(k + x, y), s.at(x, y), float(x) / float(seam)) : s.at(x, y); for (int y = 0; y < tall; y++) for (int x = 0; x < k; x++) b.at(x, y) = !more ? a.at(x, y) : k - 1 - x < seam ? mix(a.at(x, y), s.at(k + x, y), float(k - 1 - x) / float(seam)) : s.at(k + x, y);
  if (k != half) { a = a.sized(half, tall); b = b.sized(half, tall); } out = Canvas(2 * half, h); for (int y = 0; y < tall; y++) for (int x = 0; x < half; x++) { out.at(x, y + gap) = a.at(x, y); out.at(half + x, y + gap) = b.at(x, y); } return out;
}
std::string picture::ground(const Edges& from, const std::wstring& to, Edge& edge) {
  Com com; edge = {}; try {
    Canvas fill, t, s, b; if (std::string bad = read(from.fill, fill); !bad.empty()) return bad; for (auto& [f, c, what] : {std::tuple<const std::wstring*, Canvas*, const char*>{&from.top, &t, "top"}, {&from.side, &s, "sides"}, {&from.bottom, &b, "bottom"}}) if (!f->empty()) if (std::string bad = read(*f, *c); !bad.empty()) return std::string("The picture for the ") + what + ": " + bad; if (from.top.empty()) return "Choose a picture for the top first";
    if (std::max(fill.width(), fill.height()) > SIDE) { const double k = double(SIDE) / std::max(fill.width(), fill.height()); fill = fill.sized(std::max(1, int(fill.width() * k)), std::max(1, int(fill.height() * k))); }
    const int h = std::clamp(t.height(), 32, 256) & ~1; int half = 0; const Canvas up = halves(t, half, h); Edge e; e.w = 2 * half; e.h = h; e.tall = float(std::lround(std::clamp(from.tall, .2f, 8.f) * 10)) / 10; e.fill = fill.height(); e.feet = std::clamp(from.feet, 0, 100);
    const Canvas wall = from.side.empty() ? up : halves(s, half, h), down = from.bottom.empty() ? wall : halves(b, half, h); const Canvas* strips[4] = {&up, &wall, &wall, &down}; Canvas out(e.left() + fill.width(), std::max(8 * h, fill.height()));
    for (int n = 0; n < 4; n++) for (int y = 0; y < h; y++) for (int x = 0; x < e.w; x++) out.at(x, n * h + y) = n == 3 ? strips[n]->at(e.w - 1 - x, h - 1 - y) : strips[n]->at(x, y); // the bottom as it looks in a level
    struct Turn { int in, out, x, y; }; static constexpr Turn TURNS[] = {{2, 0, 0, 4}, {0, 1, 1, 4}, {0, 2, 0, 5}, {1, 0, 1, 5}, {2, 3, 0, 6}, {3, 1, 1, 6}, {3, 2, 0, 7}, {1, 3, 1, 7}}; static constexpr Vec2 ALONG[] = {{1, 0}, {0, -1}, {0, 1}, {-1, 0}}; // round the ground clockwise: along the top, down the right wall, up the left one, back along the bottom
    for (auto& q : TURNS) for (int y = 0; y < h; y++) for (int x = 0; x < h; x++) { const Vec2 p{float(x) + .5f - float(h) / 2, float(h) / 2 - float(y) - .5f}; auto see = [&](int n, float start) { const Vec2 d = ALONG[n]; const float along = p.x * d.x + p.y * d.y + start, out_ = p.y * d.x - p.x * d.y; int u = int(std::floor(along)) % half; if (u < 0) u += half; return strips[n]->at(u, std::clamp(int(std::floor(float(h) / 2 - out_)), 0, h - 1)); };
      const Vec2 a = ALONG[q.in], o = ALONG[q.out]; const float soft = std::max(1.f, float(h) / 24), k = std::clamp((p.x * (a.x + o.x) + p.y * (a.y + o.y)) / (2 * soft) + .5f, 0.f, 1.f); const Colour c = see(q.in, float(h) / 2), g = see(q.out, -float(h) / 2); out.at(q.x * h + x, q.y * h + y) = {c.r + (g.r - c.r) * k, c.g + (g.g - c.g) * k, c.b + (g.b - c.b) * k, c.a + (g.a - c.a) * k}; }
    for (int y = 0; y < fill.height(); y++) for (int x = 0; x < fill.width(); x++) out.at(e.left() + x, y) = fill.at(x, y); if (std::string bad = store(out, to); !bad.empty()) return bad; edge = e; return "";
  } catch (const std::bad_alloc&) { return "There is not enough memory for these pictures. Make them smaller"; }
}
std::string picture::sheet(const std::vector<std::wstring>& files, const std::wstring& to, Strip& film) {
  Com com; std::vector<Canvas> all; film = {}; int rate = 12; if (files.size() > size_t(Strip::MOST)) return "An object can have up to " + std::to_string(Strip::MOST) + " pictures"; try {
    for (auto& f : files) { if (files.size() == 1 && f.size() > 4 && !_wcsicmp(f.c_str() + f.size() - 4, L".gif")) { if (const std::string bad = moving(f, all, rate); !bad.empty()) return bad; } else { Canvas c; if (const std::string bad = read(f, c); !bad.empty()) return bad; all.push_back(std::move(c)); } } if (all.empty()) return "There is no picture in it";
    const int n = int(all.size()); int w = 1, h = 1, across = 1; for (auto& c : all) { w = std::max(w, c.width()); h = std::max(h, c.height()); } while (across * across < n) across++; const int down = (n + across - 1) / across; const double k = std::min({1., 4096. / (w * across), 4096. / (h * down)}); const int cw = std::max(1, int(w * k)), ch = std::max(1, int(h * k)); Canvas out(cw * across, ch * down);
    for (int i = 0; i < n; i++) { Canvas& c = all[size_t(i)]; if (k < 1) c = c.sized(std::max(1, int(c.width() * k)), std::max(1, int(c.height() * k))); const int x0 = i % across * cw + (cw - c.width()) / 2, y0 = i / across * ch + (ch - c.height()) / 2; for (int y = 0; y < c.height(); y++) for (int x = 0; x < c.width(); x++) out.at(x0 + x, y0 + y) = c.at(x, y); c = Canvas(); }
    if (const std::string bad = store(out, to); !bad.empty()) return bad;
    film.count = n; film.across = across; film.down = down; film.rate = rate; if (n < 2) film = {}; return "";
  } catch (const std::bad_alloc&) { return "There is not enough memory for these pictures. Make them smaller"; }
}
