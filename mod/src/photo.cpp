#include "photo.h"
#include <algorithm>

namespace {
constexpr UINT W = 480, H = 270;
struct Buffer : IUnknown { virtual void* WINAPI data() = 0; virtual DWORD WINAPI size() = 0; }; // ID3DXBuffer
using Save = HRESULT(WINAPI*)(Buffer**, int, IDirect3DSurface9*, const PALETTEENTRY*, const RECT*);
}

std::string takePhoto(IDirect3DDevice9* dev, const RECT* part) {
  HMODULE m = GetModuleHandleA("d3dx9_43.dll"); auto save = m ? reinterpret_cast<Save>(reinterpret_cast<void*>(GetProcAddress(m, "D3DXSaveSurfaceToFileInMemory"))) : nullptr;
  IDirect3DSurface9 *back = nullptr, *big = nullptr, *small = nullptr, *read = nullptr; std::string out; if (!save || FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return out;
  D3DSURFACE_DESC d; back->GetDesc(&d); LONG w = LONG(std::min(d.Width, d.Height * 16 / 9)), h = LONG(std::min(d.Height, d.Width * 9 / 16)), x = (LONG(d.Width) - w) / 2, y = (LONG(d.Height) - h) / 2; RECT from{x, y, x + w, y + h}; if (part) from = *part;
  // In two steps, so that fine detail does not break up.
  if (SUCCEEDED(dev->CreateRenderTarget(W * 2, H * 2, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &big, nullptr)) && SUCCEEDED(dev->CreateRenderTarget(W, H, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &small, nullptr))
      && SUCCEEDED(dev->CreateOffscreenPlainSurface(W, H, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &read, nullptr)) && SUCCEEDED(dev->StretchRect(back, &from, big, nullptr, D3DTEXF_LINEAR))
      && SUCCEEDED(dev->StretchRect(big, nullptr, small, nullptr, D3DTEXF_LINEAR)) && SUCCEEDED(dev->GetRenderTargetData(small, read))) {
    Buffer* b = nullptr; if (SUCCEEDED(save(&b, 1, read, nullptr, nullptr)) && b) { out.assign(static_cast<const char*>(b->data()), b->size()); b->Release(); }
  }
  for (auto s : {back, big, small, read}) if (s) s->Release();
  return out;
}
void Dropper::ask(IDirect3DDevice9* dev, int px, int py) {
  IDirect3DSurface9* back = nullptr; if (waiting_ || FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return;
  if (!copy_) dev->CreateRenderTarget(SIDE, SIDE, D3DFMT_X8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &copy_, nullptr); if (!read_) dev->CreateOffscreenPlainSurface(SIDE, SIDE, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &read_, nullptr);
  D3DSURFACE_DESC d; back->GetDesc(&d); LONG w = LONG(d.Width), h = LONG(d.Height), l = px - SIDE / 2, t = py - SIDE / 2; RECT from{std::max(0L, l), std::max(0L, t), std::min(w, l + SIDE), std::min(h, t + SIDE)}; part_ = {from.left - l, from.top - t, from.right - l, from.bottom - t};
  if (copy_ && read_ && from.right > from.left && from.bottom > from.top && SUCCEEDED(dev->StretchRect(back, &from, copy_, &part_, D3DTEXF_NONE)) && SUCCEEDED(dev->GetRenderTargetData(copy_, read_))) { waiting_ = true; tries_ = 0; x = px; y = py; }
  back->Release();
}
bool Dropper::came() {
  if (!waiting_) return false;
  D3DLOCKED_RECT r; HRESULT ok = read_->LockRect(&r, nullptr, D3DLOCK_READONLY | (++tries_ < 60 ? D3DLOCK_DONOTWAIT : 0)); if (ok == D3DERR_WASSTILLDRAWING) return false;
  waiting_ = false; if (FAILED(ok)) return false;
  for (int v = 0; v < SIDE; v++) for (int u = 0; u < SIDE; u++) pixels[v * SIDE + u] = u >= part_.left && u < part_.right && v >= part_.top && v < part_.bottom ? reinterpret_cast<uint32_t*>(static_cast<uint8_t*>(r.pBits) + v * r.Pitch)[u] & 0xffffff : 0;
  read_->UnlockRect(); return true;
}
void Dropper::release() { if (copy_) copy_->Release(); if (read_) read_->Release(); copy_ = read_ = nullptr; waiting_ = false; }
void Photos::came(const std::string& key, const std::string& file) { coming_--; if (auto i = all_.find(key); i != all_.end() && file.size() < (1u << 20)) i->second.file.assign(file.begin(), file.end()); }
void Photos::put(const std::string& key, const std::string& file) { Photo& p = all_[key]; if (p.texture.t) p.texture.t->Release(); p.texture = {}; p.asked = true; p.used = GetTickCount(); p.file.assign(file.begin(), file.end()); }
void Photos::tidy() {
  if (all_.size() < 60) return; DWORD now = GetTickCount();
  for (auto i = all_.begin(); i != all_.end();) if (now - i->second.used > 5000 && (i->second.texture || !i->second.asked)) { if (i->second.texture.t) i->second.texture.t->Release(); i = all_.erase(i); } else ++i;
}
void Photos::release() { for (auto i = all_.begin(); i != all_.end();) if (i->second.texture) { i->second.texture.t->Release(); i = all_.erase(i); } else ++i; }
