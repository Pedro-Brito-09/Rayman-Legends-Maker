#include "presence.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
#include "bridge.h"
#include "value.h"

namespace {
enum Kind : uint32_t { Hello, Frame, Close, Ping, Pong };
/** Discord refuses a text that is too long or not proper UTF-8. */
std::string proper(const std::string& s) {
  std::string o;
  for (size_t k = 0; k < s.size();) {
    const uint8_t c = uint8_t(s[k]); size_t n = c < 0x80 ? 1 : c >= 0xc2 && c < 0xe0 ? 2 : c >= 0xe0 && c < 0xf0 ? 3 : c >= 0xf0 && c < 0xf5 ? 4 : 0; bool good = n && k + n <= s.size();
    for (size_t i = 1; good && i < n; i++) good = (uint8_t(s[k + i]) & 0xc0) == 0x80;
    if (!good) { n = 1; o += '?'; } else if (c >= 32 && c != 127) { if (o.size() + n > 120) break; o.append(s, k, n); }
    k += n;
  }
  while (o.size() < 2) o += ' ';
  return o;
}
struct Line {
  HANDLE h = INVALID_HANDLE_VALUE; std::string in; bool refused = false; int number = 0;
  ~Line() { shut(); }
  bool up() const { return h != INVALID_HANDLE_VALUE; }
  void shut() { if (up()) CloseHandle(h); h = INVALID_HANDLE_VALUE; in.clear(); }
  bool say(Kind kind, const std::string& text) {
    uint32_t head[2] = {kind, uint32_t(text.size())}; std::string all(reinterpret_cast<char*>(head), 8); all += text; DWORD n = 0;
    if (up() && WriteFile(h, all.data(), DWORD(all.size()), &n, nullptr) && n == all.size()) return true;
    shut(); return false;
  }
  /** Reads what has come, without waiting. The answers themselves do not matter, only whether Discord greeted us. */
  bool hear(bool& greeted) {
    DWORD there = 0; if (!up() || !PeekNamedPipe(h, nullptr, 0, nullptr, &there, nullptr)) { shut(); return false; }
    while (there) { char b[4096]; DWORD n = 0; if (!ReadFile(h, b, std::min<DWORD>(there, sizeof b), &n, nullptr) || !n) { shut(); return false; } in.append(b, n); there -= std::min(there, n); }
    while (in.size() >= 8) {
      uint32_t head[2]; memcpy(head, in.data(), 8); if (head[1] > 1u << 20) { shut(); return false; } if (in.size() < 8 + head[1]) break;
      const std::string text = in.substr(8, head[1]); in.erase(0, 8 + head[1]);
      if (head[0] == Close) { logf("discord: refused"); refused = true; shut(); return false; }
      if (head[0] == Ping && !say(Pong, text)) return false;
      if (head[0] == Frame) { Value v; if (Value::parse(text, v)) { if (v["evt"].str() == "READY") greeted = true; else if (v["evt"].str() == "ERROR") logf("discord: %s", v["data"]["message"].str().substr(0, 200).c_str());
#ifdef EDITOR_TEST
        else if (v["cmd"].str() == "SET_ACTIVITY") logf("discord shows: %s | %s | %s | since %s", v["data"]["name"].str().c_str(), v["data"]["details"].str().c_str(), v["data"]["state"].str().c_str(), v["data"]["timestamps"]["start"].dump().c_str());
#endif
        } }
    }
    return true;
  }
  bool open(const std::wstring& pipe, const std::string& app) {
    for (int k = 0; k < 10; k++) {
      h = CreateFileW((pipe + std::to_wstring(k)).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr); if (!up()) continue;
      bool greeted = false; if (say(Hello, Value::object({{"v", 1}, {"client_id", app}}).dump())) for (int i = 0; i < 50 && hear(greeted) && !greeted; i++) ::Sleep(100);
      if (greeted) return true;
      shut(); if (refused) return false;
    }
    return false;
  }
  bool activity(const std::string& what) { // `what` is ready JSON, or null to show nothing
    return say(Frame, "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(GetCurrentProcessId()) + ",\"activity\":" + what + "},\"nonce\":\"" + std::to_string(++number) + "\"}");
  }
};
}

struct Presence::Box { std::string app; std::wstring pipe; std::mutex lock; std::string want; bool started = false; std::atomic<bool> over = false; };
Presence::Presence(const std::string& app, const std::wstring& pipe) : box_(std::make_shared<Box>()) { box_->app = app; box_->pipe = pipe; }
Presence::~Presence() { box_->over = true; }
void Presence::hide() { std::lock_guard<std::mutex> hold(box_->lock); box_->want.clear(); }
void Presence::show(const std::string& details, const std::string& state, long long since) {
  Value a = Value::object({{"details", proper(details)}}); if (!state.empty()) a.at("state") = proper(state); a.at("instance") = false;
  std::string text = a.dump(); text.insert(text.size() - 1, ",\"created_at\":" + std::to_string(since * 1000) + ",\"timestamps\":{\"start\":" + std::to_string(since) + "}"); // too big numbers for a Value. Discord shows only one game per person, and of several it takes the one created last. Without this Rayman Control Panel, which tells Discord about the same game, stays on top
  std::lock_guard<std::mutex> hold(box_->lock); box_->want = text; if (box_->started) return;
  box_->started = true;
  std::thread([box = box_] {
    Line line; std::string shown; ULONGLONG retry = 0, last = 0;
    for (; !box->over; ::Sleep(250)) {
      std::string want; { std::lock_guard<std::mutex> hold(box->lock); want = box->want; }
      const ULONGLONG now = GetTickCount64(); bool greeted = false;
      if (line.up() && !line.hear(greeted)) { shown.clear(); retry = now + 15000; continue; }
      if (want.empty()) { if (line.up()) { line.activity("null"); ::Sleep(200); line.shut(); shown.clear(); } continue; }
      if (!line.up()) { if (now < retry) continue; if (!line.open(box->pipe, box->app)) { retry = GetTickCount64() + (line.refused ? 600000 : 15000); line.refused = false; continue; } logf("discord: connected"); shown.clear(); last = 0; }
      if (want == shown || (last && now - last < 4000)) continue; // Discord takes five in twenty seconds
      if (line.activity(want)) shown = want, last = GetTickCount64(); else retry = now + 15000;
    }
    if (line.up()) { line.activity("null"); ::Sleep(200); }
  }).detach();
}
