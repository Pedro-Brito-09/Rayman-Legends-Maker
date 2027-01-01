// The page where ground gets its edges: a picture for the top, the sides and the bottom, which picture::ground() puts on one sheet with corners. The sheet is what is added and shared.
#include <algorithm>
#include <cmath>
#include <mutex>
#include <thread>
#include "canvas.h"
#include "editor.h"
#include "picture.h"
namespace {
constexpr uint32_t BROWN = 0xff7a5030; constexpr const char* PARTS[] = {"top", "side", "bottom"};
std::wstring edgeFolder(const std::wstring& folder) { return folder + L"\\.edges"; }
uint64_t changed(const std::wstring& file) { WIN32_FILE_ATTRIBUTE_DATA d; return GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &d) ? uint64_t(d.ftLastWriteTime.dwHighDateTime) << 32 | d.ftLastWriteTime.dwLowDateTime : 0; }
}
/** The sheet, made or read in the background. `of`: what it was made of. */
struct Editor::Sheet { std::mutex lock; bool busy = true, shown = false; std::string bad, file, key, of; Edge edge; float w = 1, h = 1; };

const Value& Editor::edgesSaid() { return settings_["pictureEdges"][Market::ownId(shareFrom_).c_str()]; }
void Editor::keepEdges(const Value& v) { if (!settings_["pictureEdges"].isObject()) settings_.at("pictureEdges") = Value::object(); settings_.at("pictureEdges").at(Market::ownId(shareFrom_).c_str()) = v; store_.saveSettings(settings_); }
std::wstring Editor::edgeSheet() const { const std::string own = Market::ownId(shareFrom_); return edgeFolder(market_.folder()) + L"\\" + std::wstring(own.begin(), own.end()) + L"-sheet.png"; }
bool Editor::hasEdges() { return shareKind_ == 'G' && !edgesSaid()["top"].str().empty(); }
/** Makes the sheet if it is not there yet or something about it changed. True when it can be used: `edge` then says what is where on it. */
bool Editor::readEdges(Edge& edge, std::string& bad) {
  edge = {}; bad.clear(); if (!hasEdges()) return true; const Value& v = edgesSaid(); const bool own = !v["own"].str().empty(); const std::wstring to = edgeSheet(), from = market_.folder() + L"\\" + shareFrom_; if (sheetSeen_ + 1000 < GetTickCount64() || sheetOf_ != shareFrom_) { sheetSeen_ = GetTickCount64(); sheetOf_ = shareFrom_; sheetTime_ = changed(own ? to : from); }
  const std::string of = Market::ownId(shareFrom_) + "|" + (own ? v["own"].str() : v["top"].str() + "|" + v["side"].str() + "|" + v["bottom"].str()) + "|" + std::to_string(sheetTime_); bool again = !shareSheet_; if (!again) { std::lock_guard<std::mutex> hold(shareSheet_->lock); again = !shareSheet_->busy && shareSheet_->of != of; }
  if (again) {
    shareSheet_ = std::make_shared<Sheet>(); static int count; shareSheet_->key = "ground " + std::to_string(++count); shareSheet_->of = of; picture::Edges e; e.fill = from; for (auto& [part, f] : {std::pair<const char*, std::wstring*>{"top", &e.top}, {"side", &e.side}, {"bottom", &e.bottom}}) if (const std::string n = v[part].str(); !n.empty()) *f = edgeFolder(market_.folder()) + L"\\" + std::wstring(n.begin(), n.end());
    std::thread([job = shareSheet_, e, to, own = v["own"].str()] {
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); Edge is = Edge::of(own); std::string bad, file; Canvas c; try {
        if (own.empty()) { const std::wstring part = to + L".new"; bad = picture::ground(e, part, is); if (bad.empty() && !MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING)) bad = "Cannot write into the game's folder. Is the disk full?"; DeleteFileW(part.c_str()); }
        if (bad.empty()) bad = picture::read(to, c); if (bad.empty() && !is.fits(c.width(), c.height())) bad = "Your sheet has another size than before. Keep its size, or make it new"; if (bad.empty()) { auto side = [](int n) { int s = 64; while (s < n && s < 2048) s *= 2; return s; }; const Bytes b = c.sized(side(c.width()), side(c.height())).cook(true); file.assign(b.begin() + 0x34, b.end()); }
      } catch (const std::bad_alloc&) { bad = "There is not enough memory for these pictures. Make them smaller"; }
      std::lock_guard<std::mutex> hold(job->lock); job->bad = bad; job->file = std::move(file); job->edge = is; job->w = float(std::max(1, c.width())); job->h = float(std::max(1, c.height())); job->busy = false; }).detach();
  }
  std::lock_guard<std::mutex> hold(shareSheet_->lock); if (shareSheet_->busy) return false; bad = shareSheet_->bad; if (!bad.empty()) return false; edge = shareSheet_->edge; edge.tall = std::clamp(float(v["tall"].f()), .2f, 8.f); edge.feet = std::clamp(v["feet"].i(), 0, 100); return true;
}
/** A picture was chosen for one of the edges: a copy of it stays with the assets. */
void Editor::pickEdge(const std::wstring& file) {
  const int part = std::clamp(pickEdge_, 0, 2); const std::wstring in = edgeFolder(market_.folder()); CreateDirectoryW((folder_ + L"\\LevelEditor").c_str(), nullptr); CreateDirectoryW(market_.folder().c_str(), nullptr); CreateDirectoryW(in.c_str(), nullptr); Value v = edgesSaid(); if (!v.isObject()) v = Value::object({{"tall", 1.5}, {"feet", 50}}); const std::string was = v[PARTS[part]].str(); std::string name;
  for (int k = 1; k < 1000; k++) { name = Market::ownId(shareFrom_) + "-" + PARTS[part] + std::to_string(k) + ".png"; if (GetFileAttributesW((in + L"\\" + std::wstring(name.begin(), name.end())).c_str()) == INVALID_FILE_ATTRIBUTES) break; }
  const std::wstring to = in + L"\\" + std::wstring(name.begin(), name.end()); std::string bad; if (!picture::known(file)) bad = "Choose a picture"; else if (!picture::image(file)) bad = picture::save(file, to); else if (!CopyFileW(file.c_str(), to.c_str(), TRUE)) bad = "This file cannot be copied"; else SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL); if (!bad.empty()) { say(bad, true); return; }
  if (!was.empty()) DeleteFileW((in + L"\\" + std::wstring(was.begin(), was.end())).c_str()); v.at(PARTS[part]) = name; v.at("own") = ""; keepEdges(v); leaveEdgePick();
}
void Editor::leaveEdgePick() { pickEdge_ = -1; page_ = Page::Share; shareEdges_ = true; ui_.unfocus(); }

void Editor::edgesArea(Rect area, bool stopped) {
  const float s = ui_.s, left = 300; float x = area.x, y = area.y; Value v = edgesSaid(); if (!v.isObject()) v = Value::object({{"tall", 1.5}, {"feet", 50}}); bool kept = true; Edge edge; std::string bad; const bool ready = readEdges(edge, bad), own = !v["own"].str().empty(); auto write = [&] { keepEdges(v); kept = true; };
  static constexpr const char *NAMES[] = {"Top", "Sides", "Bottom"}, *NONE[] = {"Choose a picture to begin", "Like the top", "Like the sides"}; const std::wstring in = edgeFolder(market_.folder());
  for (int k = 0; k < 3; k++) {
    const std::string n = v[PARTS[k]].str(), id = "edge" + std::to_string(k); const Rect shot{x, y, 91, 52}; gfx_.fill({shot.x * s, shot.y * s, shot.w * s, shot.h * s}, 0xff5d8fa8); if (!n.empty()) packPicture(Market::thumb(in + L"\\" + std::wstring(n.begin(), n.end())), shot, area, 'S'); ui_.label(NAMES[k], x + 100, y + 8, 15, INK); const Rect b{x + 100, y + 22, n.empty() ? 200.f : 130.f, 28};
    if (ui_.button(id, b, n.empty() ? NONE[k] : "Change", k == 0 && n.empty(), !stopped && !own && (k == 0 || !v["top"].str().empty()))) { pickEdge_ = k; openPick(); return; } if (ui_.hover(b)) ui_.tip(k == 2 ? "Draw it lying, with the outside up. It is turned over for the bottom" : k == 1 ? "Draw it lying, with the outside up. It is turned for both walls" : "A strip whose left and right end fit together. See-through places stay see-through");
    if (!n.empty() && ui_.button(id + "x", {x + 236, y + 22, 64, 28}, "None", false, !stopped && !own)) { DeleteFileW((in + L"\\" + std::wstring(n.begin(), n.end())).c_str()); v.at(PARTS[k]) = ""; if (k == 0) for (int q = 1; q < 3; q++) { const std::string o = v[PARTS[q]].str(); if (!o.empty()) DeleteFileW((in + L"\\" + std::wstring(o.begin(), o.end())).c_str()); v.at(PARTS[q]) = ""; } write(); } y += 62;
  }
  const bool has = !v["top"].str().empty(); y += 4; if (has) {
    float tall = float(v["tall"].f()), feet = float(v["feet"].i()); if (ui_.number("edget", {x, y, left, 26}, tall, .05f, .2f, 8, "%.1f m high")) { v.at("tall") = std::round(tall * 10) / 10.; kept = false; } if (ui_.hover({x, y, left, 26})) ui_.tip("How thick the edge is. Half of it lies outside of the ground's line"); y += 32;
    if (ui_.number("edgef", {x, y, left, 26}, feet, .5f, 0, 100, "players stand at %.0f%%")) { v.at("feet") = int(std::lround(feet)); kept = false; } if (ui_.hover({x, y, left, 26})) ui_.tip("Where in the edge the feet are: 100 is its outer side. The yellow line shows it"); y += 38;
    const Rect b{x, y, left, 30}; if (!own) { if (ui_.button("edgeown", b, "Paint the corners yourself", false, ready && !stopped)) { Edge e = edge; v.at("own") = e.text(); write(); openPath(edgeSheet()); } if (ui_.hover(b)) ui_.tip("Opens the sheet with all strips and corners. Save it at the same size, and it shows here"); }
    else { if (ui_.button("edgeopen", {x, y, 146, 30}, "Open my sheet", false, !stopped)) openPath(edgeSheet()); if (ui_.button("edgenew", {x + 154, y, 146, 30}, "Make it new", false, !stopped)) { v.at("own") = ""; write(); } if (ui_.hover({x + 154, y, 146, 30})) ui_.tip("Your changes to the sheet are lost"); } y += 38; if (own) { ui_.labelFit("Your own sheet is used", x, y + 6, left, 12, BROWN); y += 20; }
  } else { for (const char* t : {"Ground can have a grass strip on top,", "other walls and another bottom.", "The corners are made for you."}) { ui_.labelFit(t, x, y + 7, left, 13, BROWN); y += 20; } }
  if (!kept) { settings_.at("pictureEdges").at(Market::ownId(shareFrom_).c_str()) = v; edgeWait_ = true; } if (edgeWait_ && !ui_.in.down) { edgeWait_ = false; store_.saveSettings(settings_); }

  const Rect box{area.x + left + 16, area.y, area.w - left - 16, area.h}; gfx_.fill({box.x * s, box.y * s, box.w * s, box.h * s}, 0xff5d8fa8); auto note = [&](const std::string& t) { ui_.labelFit(t, box.x + box.w / 2, box.y + box.h / 2, box.w - 20, 16, WHITE, .5f); }; if (!has) return note("It shows here once the top has a picture"); if (!shareSheet_) return; std::lock_guard<std::mutex> hold(shareSheet_->lock); auto& j = *shareSheet_; if (j.busy || !j.bad.empty()) return note(j.busy ? "Making the edges..." : j.bad);
  if (!j.shown) { j.shown = true; photos_.put(j.key, j.file); j.file.clear(); } const Texture* t = photos_.get(gfx_, j.key, [] {}); if (!t) return; Edge e = j.edge; e.tall = std::clamp(float(v["tall"].f()), .2f, 8.f); e.feet = v["feet"].i();
  const float across = std::max(9.f, 7 * e.tall), cell = (box.w - 16) / across * e.tall, tw = float(t->w) / j.w, th = float(t->h) / j.h; const int nc = std::max(6, int((box.w - 16) / cell)), nr = std::clamp(int((box.h - 16) / cell), 4, 40); const float cw = std::min(cell, (box.h - 16) / float(nr)), x0 = box.x + (box.w - cw * float(nc)) / 2, y0 = box.y + (box.h - cw * float(nr)) / 2; const int mid = nc / 2;
  auto draw = [&](Rect d, Rect from, float turn) { gfx_.image(*t, {d.x * s, d.y * s, d.w * s, d.h * s}, {from.x * tw, from.y * th, from.w * tw, from.h * th}, WHITE, turn); };
  const float fw = j.w - float(e.left()), fh = float(e.fill), most = std::max(fw, fh) / 100, unit = std::clamp(most, 1.f, 8.f) / most / 100 * cw / e.tall; auto fill = [&](Rect d) { for (float v0 = d.y; v0 < d.y + d.h - .01f;) { const float py = std::fmod(v0 - y0, fh * unit), dh = std::min(fh * unit - py, d.y + d.h - v0); for (float u0 = d.x; u0 < d.x + d.w - .01f;) { const float px = std::fmod(u0 - x0, fw * unit), dw = std::min(fw * unit - px, d.x + d.w - u0); draw({u0, v0, dw + .4f, dh + .4f}, {float(e.left()) + std::max(px / unit, 1.f), std::max(py / unit, 1.f), dw / unit - 2, dh / unit - 2}, 0); u0 += std::max(dw, .5f); } v0 += std::max(dh, .5f); } };
  fill({x0 + cw, y0 + 2 * cw, cw * float(nc - 2), cw * float(nr - 3)}); fill({x0 + cw * float(mid), y0 + cw, cw * float(nc - 1 - mid), cw});
  struct Node { int x, y, row, col; }; const Node way[] = {{1, 2, 4, 0}, {mid, 2, 5, 0}, {mid, 1, 4, 0}, {nc - 1, 1, 4, 1}, {nc - 1, nr - 1, 7, 1}, {1, nr - 1, 7, 0}}; static constexpr float RIGHT = 1.57079633f; const float long_ = float(e.w) / float(e.h);
  for (size_t k = 0; k < std::size(way); k++) {
    const Node &a = way[k], &b = way[(k + 1) % std::size(way)]; const int dx = (b.x > a.x) - (b.x < a.x), dy = (b.y > a.y) - (b.y < a.y), zone = dx > 0 ? 0 : dy > 0 ? 1 : dy < 0 ? 2 : 3; const float all = float(std::abs(b.x - a.x) + std::abs(b.y - a.y)) - 1;
    for (float at = 0; at < all - .001f;) { const float n = std::min(long_, all - at), m = .5f + at + n / 2, cx = x0 + (float(a.x) + m * float(dx)) * cw, cy = y0 + (float(a.y) + m * float(dy)) * cw; const float px = n * float(e.h); draw({cx - n * cw / 2, cy - cw / 2, n * cw, cw}, {zone == 3 ? float(e.w) - px : 0, float(zone * e.h), px, float(e.h)}, zone == 1 ? RIGHT : zone == 2 ? -RIGHT : 0); at += n; }
    draw({x0 + (float(a.x) - .5f) * cw, y0 + (float(a.y) - .5f) * cw, cw, cw}, {float(a.col * e.h), float(a.row * e.h), float(e.h), float(e.h)}, 0);
  }
  const float up = (float(e.feet) / 100 - .5f) * cw; for (auto& [l, r, h] : {std::tuple<int, int, int>{1, mid, 2}, {mid, nc - 1, 1}}) gfx_.line(Vec2{x0 + float(l) * cw, y0 + float(h) * cw - up} * s, Vec2{x0 + float(r) * cw, y0 + float(h) * cw - up} * s, 1.5f * s, 0xffffe070);
}
