#include "picture.h"
#include <windows.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <cstring>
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
Bytes filled(const char* t, const std::string& tga, const std::string& fcg, double w, double h) {
  Bytes b; while (*t) { switch (*t) {
    case 'T': called(b, tga); break; case 'F': called(b, fcg); break; case 'K': big(b, stringId(tga)); break; case 'W': real(b, w); break; case 'H': real(b, h); break;
    case 'R': real(b, w / 2); break; case 'U': real(b, h / 2); break; case 'L': real(b, -w / 2); break; case 'D': real(b, -h / 2); break;
    case 'z': b.insert(b.end(), size_t(digit(t[1]) * 16 + digit(t[2])), 0); t += 3; continue; default: b.push_back(uint8_t(digit(t[0]) * 16 + digit(t[1]))); t += 2; continue; } t++; } return b;
}
template <class T> struct Held { T* p = nullptr; ~Held() { if (p) p->Release(); } T* operator->() const { return p; } };
}
bool picture::image(const std::wstring& f) { return f.size() > 4 && !_wcsicmp(f.c_str() + f.size() - 4, L".png"); }
void picture::make(const Canvas& shot, const std::string& id, std::vector<pack::Blob>& out) {
  const double w = shot.width(), h = shot.height(), most = std::max(w, h) / 100, k = std::min(8., std::max(1., most)) / most / 100; const std::string at = "world/pictures/" + id, cooked = "cache/itf_cooked/pc/";
  auto put = [&](const std::string& name, Bytes b) { out.push_back({cooked + name + ".ckd", uint32_t(b.size()), 0, nullptr, {}, std::move(b)}); };
  put(at + ".tga", shot.sized(side(int(w)), side(int(h))).cook()); put(at + ".fcg", filled(PICTURE_STYLE, at + ".tga", at + ".fcg", w * k, h * k)); put(at + ".isc", filled(PICTURE_SCENE, at + ".tga", at + ".fcg", w * k, h * k)); put("atlascontainer", filled(PICTURE_OUTLINE, at + ".tga", at + ".fcg", w * k, h * k));
}
std::string picture::convert(const std::wstring& file, const std::string& id, std::vector<pack::Blob>& out) {
  const std::string bad = "Windows cannot read this picture. Save it again as .png"; const bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); struct End { bool on; ~End() { if (on) CoUninitialize(); } } end{ready};
  Held<IWICImagingFactory> make; Held<IWICBitmapDecoder> from; Held<IWICBitmapFrameDecode> one; Held<IWICFormatConverter> as; UINT w = 0, h = 0;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, reinterpret_cast<void**>(&make.p))) || FAILED(make->CreateDecoderFromFilename(file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &from.p)) || FAILED(from->GetFrame(0, &one.p)) || FAILED(one->GetSize(&w, &h)) || !w || !h) return bad;
  if (w > MOST || h > MOST || double(w) * h > AREA) return "This picture is too large. 2048 x 2048 is the most that is used";
  if (FAILED(make->CreateFormatConverter(&as.p)) || FAILED(as->Initialize(one.p, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return bad;
  try {
    Bytes px(size_t(w) * h * 4); if (FAILED(as->CopyPixels(nullptr, w * 4, UINT(px.size()), px.data()))) return bad; Canvas c(static_cast<int>(w), static_cast<int>(h)); bool seen = false;
    for (size_t k = 0; k < size_t(w) * h; k++) { const uint8_t* p = &px[k * 4]; const float a = p[3] / 255.f; seen |= p[3] > 5; c.at(int(k % w), int(k / w)) = {p[2] / 255.f * a, p[1] / 255.f * a, p[0] / 255.f * a, a}; } if (!seen) return "This picture is see-through everywhere"; Bytes().swap(px);
    picture::make(c, id, out); return "";
  } catch (const std::bad_alloc&) { return "There is not enough memory for this picture. Make it smaller"; }
}
