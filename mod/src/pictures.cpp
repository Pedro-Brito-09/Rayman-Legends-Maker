#include "pictures.h"
#include "bridge.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>

bool Pictures::find(const std::string& ref, Rect& at) const {
  auto i = cells_.find(ref); if (i == cells_.end() || !sheet_) return false;
  at = {float(i->second % ACROSS * CELL), float(i->second / ACROSS * CELL), float(CELL), float(CELL)}; return true;
}
bool Pictures::ready(Gfx& g) {
  if (tried_) return bool(sheet_);
  tried_ = true; cells_.clear(); things_ = 0;
  std::ifstream list(std::wstring(file_ + L".txt").c_str()); std::string line;
  while (std::getline(list, line)) if (size_t s = line.find(' '); s != std::string::npos) { int n = atoi(line.c_str()); if (line[0] == '-') things_ = size_t(atoi(line.c_str() + s)); else if (n >= 0 && n < ACROSS * DOWN) cells_[line.substr(s + 1)] = n; }
  std::ifstream in(std::wstring(file_ + L".png").c_str(), std::ios::binary); Bytes b((std::istreambuf_iterator<char>(in)), {});
  if (!cells_.empty() && b.size() < (32u << 20)) { sheet_ = g.decode(b); cut_ = g.decodeCut(b, PAPER, &solid_); }
  return bool(sheet_);
}
bool Pictures::shows(const Rect& c, Vec2 at, float slack) const {
  if (!cut_ || solid_.size() != size_t(cut_.w) * size_t(cut_.h)) return false; const float r = std::min(slack * c.w, 24.f), x = at.x * c.w, y = at.y * c.h;
  for (int j = std::max(1, int(std::floor(y - r))); j <= std::min(int(c.h) - 2, int(std::floor(y + r))); j++) for (int i = std::max(1, int(std::floor(x - r))); i <= std::min(int(c.w) - 2, int(std::floor(x + r))); i++) {
    const float dx = std::max({float(i) - x, x - float(i) - 1, 0.f}), dy = std::max({float(j) - y, y - float(j) - 1, 0.f}); if (dx * dx + dy * dy <= r * r && solid_[size_t(int(c.y) + j) * size_t(cut_.w) + size_t(int(c.x) + i)] > 70) return true; }
  return false;
}
void Pictures::drop() { if (all_) all_->Release(); if (half_) half_->Release(); if (read_) read_->Release(); all_ = half_ = read_ = nullptr; taken_.clear(); }
bool Pictures::begin(IDirect3DDevice9* dev) {
  drop(); dev_ = dev;
  if (SUCCEEDED(dev->CreateRenderTarget(CELL * ACROSS, CELL * DOWN, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &all_, nullptr)) && SUCCEEDED(dev->CreateRenderTarget(CELL * 4, CELL * 4, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &half_, nullptr)) && SUCCEEDED(dev->CreateOffscreenPlainSurface(CELL * 4, CELL * 4, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &read_, nullptr))) return true;
  drop(); return false;
}
bool Pictures::look(uint32_t back, Rect& part) {
  IDirect3DSurface9* s = nullptr; if (!half_ || FAILED(dev_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &s))) return false;
  D3DSURFACE_DESC d; s->GetDesc(&d); LONG h = LONG(std::min(d.Width, d.Height)), x0 = (LONG(d.Width) - h) / 2, y0 = (LONG(d.Height) - h) / 2; RECT from{x0, y0, x0 + h, y0 + h};
  dev_->StretchRect(s, &from, half_, nullptr, D3DTEXF_LINEAR); s->Release();
  D3DLOCKED_RECT r; if (FAILED(dev_->GetRenderTargetData(half_, read_)) || FAILED(read_->LockRect(&r, nullptr, D3DLOCK_READONLY))) return false;
  const int n = CELL * 4; std::vector<int> across(n), down(n); int seen = 0;
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { const uint8_t* p = static_cast<uint8_t*>(r.pBits) + y * r.Pitch + x * 4; if (std::abs(p[0] - int(back & 255)) + std::abs(p[1] - int(back >> 8 & 255)) + std::abs(p[2] - int(back >> 16 & 255)) > 45) { across[size_t(x)]++; down[size_t(y)]++; seen++; } }
  read_->UnlockRect(); if (seen < 40) return false;
  // Lone specks at the rim do not count.
  auto span = [&](const std::vector<int>& v, float& a, float& w) { int lo = 0, hi = n - 1, few = seen / 200, sum = 0; while (lo < hi && (sum += v[size_t(lo)]) <= few) lo++; sum = 0; while (hi > lo && (sum += v[size_t(hi)]) <= few) hi--; a = float(lo) / float(n); w = float(hi - lo + 1) / float(n); };
  span(across, part.x, part.w); span(down, part.y, part.h); return true;
}
void Pictures::take(const std::string& ref) {
  if (!all_ || taken_.size() >= size_t(ACROSS * DOWN)) return;
  IDirect3DSurface9* back = nullptr; if (FAILED(dev_->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return;
  D3DSURFACE_DESC d; back->GetDesc(&d); LONG h = LONG(std::min(d.Width, d.Height)), x = (LONG(d.Width) - h) / 2, y = (LONG(d.Height) - h) / 2, n = LONG(taken_.size());
  // In two steps, so that fine detail does not break up.
  RECT from{x, y, x + h, y + h}, to{n % ACROSS * CELL, n / ACROSS * CELL, 0, 0}; to.right = to.left + CELL; to.bottom = to.top + CELL;
  dev_->StretchRect(back, &from, half_, nullptr, D3DTEXF_LINEAR); back->Release();
  IDirect3DSurface9* q = nullptr; RECT two{0, 0, CELL * 2, CELL * 2};
  if (SUCCEEDED(dev_->CreateRenderTarget(CELL * 2, CELL * 2, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &q, nullptr))) { dev_->StretchRect(half_, nullptr, q, &two, D3DTEXF_LINEAR); dev_->StretchRect(q, nullptr, all_, &to, D3DTEXF_LINEAR); q->Release(); }
  taken_.push_back(ref);
}
bool Pictures::finish(size_t things) {
  using Save = HRESULT(WINAPI*)(const wchar_t*, int, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*); HMODULE m = GetModuleHandleA("d3dx9_43.dll");
  auto save = m ? reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(m, "D3DXSaveSurfaceToFileW"))) : nullptr;
  IDirect3DSurface9* mem = nullptr; bool ok = false;
  if (all_ && save && SUCCEEDED(dev_->CreateOffscreenPlainSurface(CELL * ACROSS, CELL * DOWN, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &mem, nullptr))) {
    D3DLOCKED_RECT r; std::string list; int empty = 0;
    if (SUCCEEDED(dev_->GetRenderTargetData(all_, mem)) && SUCCEEDED(mem->LockRect(&r, nullptr, D3DLOCK_READONLY))) {
      for (size_t k = 0; k < taken_.size(); k++) { // a picture of one flat colour shows nothing
        int other = 0; auto at = [&](int x, int y) { return static_cast<uint8_t*>(r.pBits) + (int(k) / ACROSS * CELL + y) * r.Pitch + (int(k) % ACROSS * CELL + x) * 4; }; const uint8_t* a = at(1, 1);
        for (int y = 0; y < CELL; y += 2) for (int x = 0; x < CELL; x += 2) { const uint8_t* b = at(x, y); other += std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]) > 24; }
        if (other > 12) list += std::to_string(k) + " " + taken_[k] + "\n"; else empty++;
      }
      mem->UnlockRect(); logf("pictures: %u taken, %d empty", unsigned(taken_.size()), empty);
      ok = !list.empty() && SUCCEEDED(save(std::wstring(file_ + L".png").c_str(), 3, mem, nullptr, nullptr));
      if (ok) { std::ofstream out(std::wstring(file_ + L".txt").c_str(), std::ios::binary); out << "- " << things << "\n" << list; ok = out.good(); }
    }
    mem->Release();
  }
  drop(); if (ok) release(); return ok;
}
