// What the player's Discord friends see: in the editor, in the gallery, or the level that is being played.
#include "editor.h"
#include <algorithm>
#include <ctime>
#include "titles.h"

namespace {
#ifdef EDITOR_TEST
const wchar_t* const PIPE = GetFileAttributesW(L"LevelEditor\\realdiscord") != INVALID_FILE_ATTRIBUTES ? L"\\\\.\\pipe\\discord-ipc-" : L"\\\\.\\pipe\\leveleditor-test-"; // tests must not show on the profile of who runs them, unless they ask for it with that file
#else
constexpr const wchar_t* PIPE = L"\\\\.\\pipe\\discord-ipc-";
#endif
/** The title of a level of the game, empty for one we do not know. */
std::string titleOf(const std::string& path) {
  std::string file = path.substr(path.rfind('/') + 1); file = file.substr(0, file.find('.'));
  auto t = std::lower_bound(std::begin(TITLES), std::end(TITLES), file, [](const Title& a, const std::string& b) { return a.file < b; }); return t != std::end(TITLES) && file == t->file ? t->title : "";
}
}

void Editor::tellDiscord() {
  if (!presence_) { presence_ = std::make_unique<Presence>("1586768799200313477", PIPE); presenceSince_ = std::time(nullptr); /* the time counts from the start of the game */ const Value s = store_.settings(false); presenceOn_ = !s.find("presence") || s["presence"].truthy(); }
  if (!presenceOn_) { presence_->hide(); return; }
  std::string what, more; const int now = stage_ ? int(stage_->state()) : int(Stage::Off); const bool playing = now == Stage::Playing || now == Stage::Starting;
  if (watching_) { what = "Watching a replay"; more = "of " + level_.name; }
  else if (playing && visiting_) { what = "Playing " + level_.name; if (!level_.author.empty()) more = "by " + level_.author; }
  else if (now != Stage::Off && !guest_) { what = "In the level editor"; more = playing ? "Testing a level" : "Building a level"; } // never its name: it is not shared yet
  else if (open_ || now != Stage::Off) what = "Looking through online levels";
  else { const std::string& at = bridge::level(), title = titleOf(at); if (at.empty()) what = "In the menus"; else if (at.rfind("world/home/", 0) == 0) what = "In the gallery"; else { what = title.empty() ? "Playing a level" : "Playing " + title; more = "Rayman Legends"; } }
  presence_->show(what, more, presenceSince_);
}
