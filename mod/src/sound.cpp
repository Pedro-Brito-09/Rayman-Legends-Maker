#include "sound.h"
#include <windows.h>
#include <xaudio2.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <mutex>
#include <thread>
#include "bridge.h"

namespace {
#define MENU "sound/400_ui/410_menu/"
#define HUD "sound/400_ui/420_hud/"
#define PAD "sound/400_ui/430_drc/"
#define RECAP "sound/400_ui/470_scorerecap/"
/** `loud`: how strong its loudest moment is made, because the recordings differ a lot. */
constexpr struct { const char* file; float loud; } LIST[] = {
  {MENU "ui_menu_move", .035f}, {MENU "ui_menu_checkbox", .075f}, {MENU "ui_menu_validate", .13f}, {MENU "ui_menu_back", .085f}, {MENU "ui_menu_checkbox", .085f}, {MENU "ui_menu_pause_appear", .085f}, {MENU "ui_menu_pause_disappear", .085f}, {PAD "sfx_drc_menu_swipe_01", .07f}, {HUD "sfx_dialogballon_appear", .1f},
  {MENU "ui_menu_suitcase_open", .07f}, {MENU "ui_menu_suitcase_close", .07f}, {PAD "sfx_hud_drc_select_friend_letter_01", .035f}, {PAD "sfx_drc_menu_snap_01", .06f}, {PAD "sfx_challenge_hud_pop_big", .11f}, {PAD "sfx_challenge_hud_pop_little", .1f}, {HUD "sfx_timeattack_timericon_disappear", .09f},
  {PAD "sfx_challenge_hud_pop_little", .04f}, {RECAP "sfx_scorerecap_reward_disappear_fast", .1f}, {HUD "sfx_hud_ingame_score_increase", .045f}, {HUD "sfx_endofmap_gauge_stop_04", .15f}, {HUD "sfx_challenge_confetti_only", .14f}, {"sound/400_ui/460_jingle/jng_yeah_01", .16f}, {"sound/400_ui/460_jingle/jng_mapending_cheers", .16f}, {HUD "vox_teensycounter_increase_02", .1f}, {PAD "sfx_hud_drc_send_invit", .13f},
  {HUD "sfx_challenge_countdown_3", .13f}, {HUD "sfx_challenge_countdown_2", .13f}, {HUD "sfx_challenge_countdown_1", .13f}, {HUD "sfx_challenge_countdown_go", .16f}};
static_assert(std::size(LIST) == size_t(Sound::COUNT));

struct Clip { std::vector<int16_t> pcm; int channels = 0; float hz = 0, gain = 0; };

/** A cooked .wav: its header, then plain samples or Microsoft's ADPCM. */
bool decode(const Bytes& b, Clip& c) {
  auto u16 = [&](size_t o) { return o + 2 <= b.size() ? uint32_t(b[o] | b[o + 1] << 8) : 0u; }; auto u32 = [&](size_t o) { return u16(o) | u16(o + 2) << 16; }; auto s16 = [&](size_t o) { return int(int16_t(u16(o))); };
  if (b.size() < 0x60 || memcmp(&b[4], "RAKI", 4) || memcmp(&b[0x24], "fmt ", 4) || memcmp(&b[0x30], "data", 4)) return false;
  size_t f = u32(0x28), d = u32(0x34), n = u32(0x38); uint32_t tag = u16(f), block = u16(f + 12); c.channels = int(u16(f + 2)); c.hz = float(u32(f + 4));
  if (d > b.size() || n > b.size() - d || c.channels < 1 || c.channels > 2 || c.hz < 8000 || c.hz > 96000) return false;
  size_t ch = size_t(c.channels);
  if (tag == 1) { for (size_t o = d; o + 2 * ch <= d + n; o += 2) c.pcm.push_back(int16_t(s16(o))); c.pcm.resize(c.pcm.size() / ch * ch); }
  else if (tag == 2 && block > 7 * ch) {
    static const int STEP[] = {230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230}, A[] = {256, 512, 0, 192, 240, 460, 392}, B[] = {0, -256, 0, 64, 0, -208, -232};
    for (size_t at = d; at + block <= d + n; at += block) {
      struct { int kind, step, one, two; } v[2]; size_t o = at;
      for (size_t k = 0; k < ch; k++) v[k].kind = std::min<int>(b[o++], 6);
      for (size_t k = 0; k < ch; k++, o += 2) v[k].step = s16(o); for (size_t k = 0; k < ch; k++, o += 2) v[k].one = s16(o); for (size_t k = 0; k < ch; k++, o += 2) v[k].two = s16(o);
      for (size_t k = 0; k < ch; k++) c.pcm.push_back(int16_t(v[k].two)); for (size_t k = 0; k < ch; k++) c.pcm.push_back(int16_t(v[k].one));
      size_t k = 0; for (; o < at + block; o++) for (int q : {b[o] >> 4, b[o] & 15}) {
        auto& s = v[k]; int x = std::clamp(((s.one * A[s.kind] + s.two * B[s.kind]) >> 8) + (q > 7 ? q - 16 : q) * s.step, -32768, 32767); s.two = s.one; s.one = x; s.step = std::clamp(s.step * STEP[q] >> 8, 16, 1 << 20); c.pcm.push_back(int16_t(x)); k = (k + 1) % ch;
      }
    }
  }
  return !c.pcm.empty();
}
/** The strongest twentieth of a second, and the highest peak. */
void measure(const Clip& c, float& loud, float& peak) {
  size_t ch = size_t(c.channels), n = c.pcm.size() / ch, w = std::min(n, size_t(c.hz / 20)); double run = 0, best = 0; int top = 1;
  for (size_t k = 0; k < n; k++) { double x = c.pcm[k * ch]; run += x * x; if (k >= w) { double y = c.pcm[(k - w) * ch]; run -= y * y; } best = std::max(best, run); for (size_t q = 0; q < ch; q++) top = std::max(top, std::abs(int(c.pcm[k * ch + q]))); }
  loud = std::max(.001f, float(std::sqrt(best / double(std::max<size_t>(1, w))) / 32768)); peak = float(top) / 32768;
}
}

struct Sounds::Player {
  struct Order { int sound; float pitch, volume; };
  std::vector<Bytes> files; std::mutex lock; std::vector<Order> orders; HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr); bool dead = false;
  void run();
};

void Sounds::Player::run() {
  auto quit = [&](const char* why, HRESULT r) { logf("no editor sounds: %s (%08lx)", why, static_cast<unsigned long>(r)); std::lock_guard g(lock); dead = true; };
  HRESULT r = CoInitializeEx(nullptr, COINIT_MULTITHREADED); HMODULE m = LoadLibraryExW(L"xaudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!m) m = LoadLibraryExW(L"xaudio2_8.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  using Create = HRESULT(WINAPI*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR); auto create = m ? reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(m, "XAudio2Create"))) : nullptr;
  if (!create) return quit("XAudio2 is missing", r);
  IXAudio2* audio = nullptr; IXAudio2MasteringVoice* master = nullptr; if (FAILED(r = create(&audio, 0, XAUDIO2_DEFAULT_PROCESSOR))) return quit("XAudio2 does not start", r); if (FAILED(r = audio->CreateMasteringVoice(&master))) return quit("no sound device", r);
  std::vector<Clip> clips(files.size());
  for (size_t k = 0; k < files.size(); k++) { Clip& c = clips[k]; if (!decode(files[k], c)) { if (!files[k].empty()) logf("sound %s cannot be read", LIST[k].file); c.pcm.clear(); continue; } float loud, peak; measure(c, loud, peak); c.gain = std::min(1.5f * LIST[k].loud / loud, .9f / peak);
#ifdef EDITOR_TEST
    logf("sound %d %s: %.2f s, peak %.2f, loud %.3f, gain %.2f", int(k), strrchr(LIST[k].file, '/') + 1, double(c.pcm.size() / size_t(c.channels)) / double(c.hz), double(peak), double(loud), double(c.gain));
#endif
  }
  files.clear();
  struct Voice { IXAudio2SourceVoice* v = nullptr; unsigned long since = 0; }; Voice voices[2][8]; // one and two channels
  for (;;) {
    WaitForSingleObject(wake, INFINITE); std::vector<Order> now; { std::lock_guard g(lock); now.swap(orders); }
    for (auto& o : now) {
      const Clip& c = clips[size_t(o.sound)]; if (c.pcm.empty()) continue; Voice* pick = nullptr;
      for (auto& v : voices[c.channels - 1]) {
        if (!v.v) { WAVEFORMATEX f{}; f.wFormatTag = WAVE_FORMAT_PCM; f.nChannels = WORD(c.channels); f.nSamplesPerSec = 48000; f.wBitsPerSample = 16; f.nBlockAlign = WORD(2 * c.channels); f.nAvgBytesPerSec = 48000u * f.nBlockAlign; if (FAILED(audio->CreateSourceVoice(&v.v, &f, 0, 4))) { v.v = nullptr; break; } pick = &v; break; }
        XAUDIO2_VOICE_STATE s; v.v->GetState(&s, XAUDIO2_VOICE_NOSAMPLESPLAYED); if (!s.BuffersQueued) { pick = &v; break; } if (!pick || v.since < pick->since) pick = &v; // all busy: the oldest gives way
      }
      if (!pick) continue; pick->v->Stop(); pick->v->FlushSourceBuffers(); pick->since = GetTickCount();
      XAUDIO2_BUFFER b{}; b.Flags = XAUDIO2_END_OF_STREAM; b.AudioBytes = UINT32(c.pcm.size() * 2); b.pAudioData = reinterpret_cast<const BYTE*>(c.pcm.data());
      pick->v->SetVolume(c.gain * o.volume); pick->v->SetFrequencyRatio(std::clamp(o.pitch * c.hz / 48000, .25f, 4.f)); if (SUCCEEDED(pick->v->SubmitSourceBuffer(&b))) pick->v->Start();
    }
  }
}

void Sounds::load(GameFiles& files) {
  if (p_) return; p_ = new Player; for (auto& l : LIST) { Bytes b; if (!files.read(std::string(l.file) + ".wav.ckd", b)) { logf("sound %s is missing", l.file); b.clear(); } p_->files.push_back(std::move(b)); }
  std::thread([p = p_] { p->run(); }).detach();
}
void Sounds::play(Sound s, float pitch, float loud) {
  if (!p_ || volume <= 0 || loud <= 0) return;
  unsigned long now = GetTickCount(); if (now - last_[int(s)] < 45) return; last_[int(s)] = now;
#ifdef EDITOR_TEST
  logf("plays %s at %.2f, volume %.2f", strrchr(LIST[int(s)].file, '/') + 1, double(pitch), double(volume * loud));
#endif
  { std::lock_guard g(p_->lock); if (p_->dead || p_->orders.size() > 20) return; p_->orders.push_back({int(s), pitch, std::min(1.f, volume) * loud}); } SetEvent(p_->wake);
}
