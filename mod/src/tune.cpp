#define INITGUID
#include "tune.h"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace {
constexpr int HZ = 48000, LONGEST = 360, SONG = 10; constexpr double LOUD = -16, TOP = .94; // as in sounds.mjs
template <class T> struct Held { T* p = nullptr; ~Held() { if (p) p->Release(); } T** operator&() { return &p; } T* operator->() const { return p; } explicit operator bool() const { return p; } };
/** From one rate to 48000 a second: each new sample from the old ones around it. */
std::vector<float> even(const std::vector<float>& in, int hz) {
  if (hz == HZ) return in; constexpr int WIDE = 16, FINE = 256; const double step = double(hz) / HZ, cut = std::min(1., 1 / step); const size_t n = in.size() / 2, out = size_t(double(n) / step); const int reach = int(std::ceil(WIDE / cut));
  std::vector<float> shape(size_t(reach * FINE) + 2); for (size_t k = 0; k < shape.size(); k++) { const double x = double(k) / FINE, a = 3.14159265358979 * x * cut, w = x / reach; shape[k] = w >= 1 ? 0.f : float(cut * (x < 1e-9 ? 1 : std::sin(a) / a) * (.42 + .5 * std::cos(3.14159265358979 * w) + .08 * std::cos(6.28318530717959 * w))); }
  std::vector<float> r(out * 2); for (size_t k = 0; k < out; k++) { const double at = double(k) * step; const long long mid = (long long)(at); float l = 0, q = 0; for (long long j = std::max(0ll, mid - reach + 1); j <= mid + reach && j < (long long)(n); j++) { const double d = std::fabs(double(j) - at) * FINE; const size_t i = size_t(d); if (i + 1 >= shape.size()) continue; const float w = shape[i] + (shape[i + 1] - shape[i]) * float(d - double(i)); l += in[size_t(j) * 2] * w; q += in[size_t(j) * 2 + 1] * w; } r[2 * k] = l; r[2 * k + 1] = q; } return r;
}
}

bool tune::audio(const std::wstring& f) { const size_t dot = f.rfind(L'.'); if (dot == std::wstring::npos) return false; for (const wchar_t* e : {L".mp3", L".wav", L".ogg", L".flac"}) if (!_wcsicmp(f.c_str() + dot, e)) return true; return false; }

std::string tune::cook(const float* s, size_t n, Bytes& out) {
  const double seconds = double(n) / HZ; if (seconds < .05) return "There is no sound in it"; if (seconds > LONGEST) return "It is longer than " + std::to_string(LONGEST / 60) + " minutes"; const bool song = seconds >= SONG; const size_t ch = song ? 2 : 1, all = n * ch; std::vector<float> x(all); for (size_t k = 0; k < n; k++) if (song) { x[2 * k] = s[2 * k]; x[2 * k + 1] = s[2 * k + 1]; } else x[k] = (s[2 * k] + s[2 * k + 1]) / 2;
  const size_t w = std::min(all, size_t(HZ * ch * 4 / 10)); std::vector<double> parts; double top = 0, most = 0, sum = 0; int heard = 0; for (size_t at = 0; at < all; at += w) { double e = 0; size_t k = at; for (; k < std::min(all, at + w); k++) { e += double(x[k]) * x[k]; top = std::max(top, std::fabs(double(x[k]))); } if (k - at > w / 2) parts.push_back(e / double(k - at)); }
  if (!(top >= .001)) return "It is silent"; for (double e : parts) most = std::max(most, e); for (double e : parts) if (e > most * .01) sum += e, heard++; const double loud = std::sqrt(sum / std::max(1, heard)), gain = std::min(std::pow(10., LOUD / 20) / loud, TOP / top); // pauses do not count
  out.assign(0x4c + all * 2, 0); auto u32 = [&](size_t o, uint32_t v) { for (size_t k = 0; k < 4; k++) out[o + k] = uint8_t(v >> (8 * k)); }; auto u16 = [&](size_t o, uint32_t v) { out[o] = uint8_t(v); out[o + 1] = uint8_t(v >> 8); }; out[3] = 11; memcpy(&out[4], "RAKI", 4); memcpy(&out[12], "Win pcm ", 8); u32(0x14, 0x4c); u32(0x18, 0x4c); u32(0x1c, 2); u32(0x20, song ? 3 : 0); memcpy(&out[0x24], "fmt ", 4); u32(0x28, 0x3c); u32(0x2c, 16); memcpy(&out[0x30], "data", 4); u32(0x34, 0x4c); u32(0x38, uint32_t(all * 2));
  u16(0x3c, 1); u16(0x3e, uint32_t(ch)); u32(0x40, HZ); u32(0x44, uint32_t(HZ * 2 * ch)); u16(0x48, uint32_t(2 * ch)); u16(0x4a, 16); for (size_t k = 0; k < all; k++) { const long v = std::lround(double(x[k]) * gain * 32768); u16(0x4c + 2 * k, uint32_t(uint16_t(int16_t(std::clamp(v, -32768l, 32767l))))); } return "";
}

/** All of it: pairs of left and right, 48000 a second. */
static std::string decode(const std::wstring& file, std::vector<float>& s) {
  const std::string bad = "Windows cannot read this sound. Save it as .mp3 or .wav and try again"; const bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); struct End { bool on; ~End() { if (on) CoUninitialize(); } } end{ready};
  HMODULE plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), rw = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!plat || !rw) return "This Windows has no parts to read sounds with (Media Feature Pack)";
  auto get = [](HMODULE m, const char* n) { return reinterpret_cast<void*>(GetProcAddress(m, n)); }; auto start = reinterpret_cast<HRESULT(WINAPI*)(ULONG, DWORD)>(get(plat, "MFStartup")); auto stop = reinterpret_cast<HRESULT(WINAPI*)()>(get(plat, "MFShutdown")); auto type = reinterpret_cast<HRESULT(WINAPI*)(IMFMediaType**)>(get(plat, "MFCreateMediaType")); auto open = reinterpret_cast<HRESULT(WINAPI*)(LPCWSTR, IMFAttributes*, IMFSourceReader**)>(get(rw, "MFCreateSourceReaderFromURL"));
  if (!start || !stop || !type || !open || FAILED(start(MF_VERSION, MFSTARTUP_LITE))) return bad; struct Down { HRESULT(WINAPI* f)(); ~Down() { f(); } } down{stop};
  std::vector<float> all; int hz = 0; {
    Held<IMFSourceReader> r; if (FAILED(open(file.c_str(), nullptr, &r))) return bad; const DWORD first = DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM); r->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS), FALSE); if (FAILED(r->SetStreamSelection(first, TRUE))) return bad;
    Held<IMFMediaType> want, is; if (FAILED(type(&want))) return bad; want->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); want->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_Float); if (FAILED(r->SetCurrentMediaType(first, nullptr, want.p)) || FAILED(r->GetCurrentMediaType(first, &is))) return bad;
    UINT32 ch = 0, rate = 0, bits = 0; is->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch); is->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate); is->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits); if (!ch || ch > 8 || rate < 8000 || rate > 384000 || bits != 32) return bad; hz = int(rate);
    for (;;) {
      DWORD flags = 0; Held<IMFSample> s; if (FAILED(r->ReadSample(first, 0, nullptr, &flags, nullptr, &s))) return bad; if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)) break; if (!s) continue; Held<IMFMediaBuffer> b; BYTE* d = nullptr; DWORD n = 0; if (FAILED(s->ConvertToContiguousBuffer(&b)) || FAILED(b->Lock(&d, nullptr, &n))) return bad;
      for (size_t k = 0; (k + ch) * 4 <= n; k += ch) { float v[8]; memcpy(v, d + k * 4, ch * 4); all.push_back(v[0]); all.push_back(v[ch > 1 ? 1 : 0]); } b->Unlock(); if (all.size() / 2 > size_t(hz) * (LONGEST + 1)) return "It is longer than " + std::to_string(LONGEST / 60) + " minutes";
    }
  }
  for (float& v : all) if (!std::isfinite(v)) v = 0; s = even(all, hz); return "";
}
std::string tune::convert(const std::wstring& file, Bytes& out) { std::vector<float> s; const std::string bad = decode(file, s); return bad.empty() ? cook(s.data(), s.size() / 2, out) : bad; }
std::string tune::shrink(const std::wstring& file, const std::wstring& to) {
  std::vector<float> s; if (const std::string wrong = decode(file, s); !wrong.empty()) return wrong; const std::string bad = "It is too large to send, and Windows cannot make it smaller. Save it as .mp3 and try again";
  const bool ready = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)); struct End { bool on; ~End() { if (on) CoUninitialize(); } } end{ready}; HMODULE plat = LoadLibraryExW(L"mfplat.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), rw = LoadLibraryExW(L"mfreadwrite.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!plat || !rw) return bad;
  auto get = [](HMODULE m, const char* n) { return reinterpret_cast<void*>(GetProcAddress(m, n)); }; auto start = reinterpret_cast<HRESULT(WINAPI*)(ULONG, DWORD)>(get(plat, "MFStartup")); auto stop = reinterpret_cast<HRESULT(WINAPI*)()>(get(plat, "MFShutdown")); auto type = reinterpret_cast<HRESULT(WINAPI*)(IMFMediaType**)>(get(plat, "MFCreateMediaType")); auto sample = reinterpret_cast<HRESULT(WINAPI*)(IMFSample**)>(get(plat, "MFCreateSample")); auto memory = reinterpret_cast<HRESULT(WINAPI*)(DWORD, IMFMediaBuffer**)>(get(plat, "MFCreateMemoryBuffer")); auto open = reinterpret_cast<HRESULT(WINAPI*)(LPCWSTR, IMFByteStream*, IMFAttributes*, IMFSinkWriter**)>(get(rw, "MFCreateSinkWriterFromURL"));
  if (!start || !stop || !type || !sample || !memory || !open || FAILED(start(MF_VERSION, MFSTARTUP_LITE))) return bad; struct Down { HRESULT(WINAPI* f)(); ~Down() { f(); } } down{stop};
  Held<IMFSinkWriter> w; Held<IMFMediaType> out, in; DWORD at = 0; if (FAILED(open(to.c_str(), nullptr, nullptr, &w)) || FAILED(type(&out)) || FAILED(type(&in))) return bad;
  for (auto* t : {out.p, in.p}) { t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio); t->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2); t->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, HZ); } out->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3); out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 40000); out->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 1);
  in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4); in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, HZ * 4); if (FAILED(w->AddStream(out.p, &at)) || FAILED(w->SetInputMediaType(at, in.p, nullptr)) || FAILED(w->BeginWriting())) return bad;
  for (size_t k = 0, n = s.size() / 2; k < n; k += HZ) {
    const size_t c = std::min(n - k, size_t(HZ)); Held<IMFMediaBuffer> b; Held<IMFSample> x; BYTE* d = nullptr; if (FAILED(memory(DWORD(c * 4), &b)) || FAILED(b->Lock(&d, nullptr, nullptr))) return bad; for (size_t j = 0; j < c * 2; j++) { const int16_t v = int16_t(std::clamp(std::lround(double(s[k * 2 + j]) * 32767), -32768l, 32767l)); memcpy(d + j * 2, &v, 2); }
    b->Unlock(); b->SetCurrentLength(DWORD(c * 4)); if (FAILED(sample(&x)) || FAILED(x->AddBuffer(b.p))) return bad; x->SetSampleTime(LONGLONG(k) * 10000000 / HZ); x->SetSampleDuration(LONGLONG(c) * 10000000 / HZ); if (FAILED(w->WriteSample(at, x.p))) return bad;
  }
  return FAILED(w->Finalize()) ? bad : "";
}
