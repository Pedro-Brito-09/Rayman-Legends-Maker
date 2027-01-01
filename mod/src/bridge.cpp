#include <d3d9.h>
#include "bridge.h"
#include "scene.h"
#include <atomic>
#include <windows.h>
#include <algorithm>
#include <functional>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <set>
#include "known.h"
#include "songs.h"

namespace {
constexpr uint32_t BASE = 0x400000;
// Addresses as in the exe file (base 0x400000).
constexpr uint32_t FRIEZE_LOADED = 0x4668e0, FRIEZE_LOADED_SLOT = 0xd38f0c, FRIEZE_DELETE = 0x469180, FRIEZE_DELETE_SLOT = 0xd38ee0, FRIEZE_REBUILD = 0x460840;
constexpr uint32_t SET_CAMERA = 0xd08800, SET_CAMERA_SLOT = 0xe408e8, VIEW_LIST = 0xee1700, VIEW_COUNT = 0xee16fc;
constexpr uint32_t LOAD_LEVEL = 0x412710, LOAD_LEVEL_SLOT = 0xd98b84, SET_PATH = 0x40adc0, GAME = 0xee483c, CLOCK = 0xe46188;
constexpr uint32_t MOVE = 0x520060, SET_SCALE = 0x5214d0, SET_FLIP = 0x51e540, REMOVE = 0x51e680;
constexpr uint32_t WORLDS = 0xee1678, SYSTEM = 0xe4616c, SPAWN = 0x430b00, SPAWN_INFO = 0x414ce0, COPY_PATH = 0x409fe0, SUB_SCENE_TABLE = 0xd99230;
constexpr uint32_t OPEN_FILE = 0x5b9a70, OPEN_FILE_SLOT = 0xd974b4, READ_FILE = 0x5b9d70, READ_FILE_SLOT = 0xd974b8, STEAM_FILES = 0xe13b38 - 0xd97490; // the Steam version has a table of its own, this far on, and uses that one
constexpr uint32_t JUMP_IN_SLOT = 0xdb4838, JUMP_IN = 0x7a77a0, GO_INSIDE_SLOT = 0xdb483c, GO_INSIDE = 0x7aa7b0; // of the part that makes a painting something to jump into
constexpr uint32_t MURPHY_OFF = 0x5cd900, PAINTING_TABLE = 0xdb47a8, SET_CHILD = 0x7a9080, PART_COUNT = 0x21c, PART_LIST = 0x220; // child 0 is the picture
constexpr uint32_t PAUSE_STEP = 0x4e1620, PAUSE_STEP_CALL = 0x4e4860, UNPAUSE = 0x416040; // the call sits in the code itself
// Offsets inside what runs the pause menu, a menu and a menu's part.
constexpr uint32_t PAUSE_MENU = 0x2c, PART_OWNER = 8, PART_FLAGS = 0x2c, OBJ_ID = 0x28, MENU_CHOSEN = 0xe8;
// Offsets inside any live object, a scene and a world.
constexpr uint32_t OBJ_KIND = 8, OBJ_STATE = 0xc, OBJ_NAME = 0x14, OBJ_LO = 0x2c, OBJ_HI = 0x34, OBJ_POS = 0x54, OBJ_ANGLE = 0x70, OBJ_FLIP = 0x80, OBJ_SCALE = 0x84;
constexpr uint32_t STATE_REMOVED = 0x800, SUB_SCENE = 0x340, SCENE_COUNT = 0x4c, SCENE_LIST = 0x50, WORLD_FLAGS = 0xb0, WORLD_SCENES = 0xb4, WORLD_SCENE_COUNT = 0xb8, WORLD_POS = 0xc4;
// The game's ghosts: what runs them, and offsets inside it, a track, a frame, a player and the part that animates a character.
constexpr uint32_t GHOSTS = 0xee7ae4, GHOST_LOAD = 0x508470, GHOST_START = 0x5068a0, GHOST_STOP = 0x508890, GHOST_FREE = 0x508c90, ANIMATED = 0x51deb0, ENGINE_VERSION = 0xe47bf4, HANDLES = 0xee4a48;
constexpr uint32_t G_TRACKS = 0x44, G_TRACK_LIST = 0x48, G_LOADING = 0xd9c, G_READY = 0xde8, G_SHOWN = 0xe5c, G_SHOWN_LIST = 0xe60, T_COUNT = 4, T_FRAMES = 8, T_NOW = 0x14;
constexpr uint32_t G_PLAYERS = 0x70, G_PLAYER_LIST = 0x74, G_CONFIG = 0x1bc, C_PEOPLE = 0x29c, P_COSTUME = 0x10, P_JOINED = 0x14, P_BODIES = 0x38, P_BODY_LIST = 0x3c, P_BODY = 0x4c, P_OTHER_BODY = 0x50, P_KIND = 0x58, BODY_SIZE = 0x2c, BODY_HANDLE = 0x14;
constexpr uint32_t A_LOOK = 0x3bc, A_LOOKS_RIGHT = 0x11c, A_ACTION = 0x544, A_KNOBS = 0x590, A_KNOB_LIST = 0x594;
// Offsets inside a live frieze.
constexpr uint32_t POINT_COUNT = 0x21c, POINT_LIST = 0x220, LOOP = 0x22c, POSITION = 0x2c;
constexpr uint32_t POINT_SIZE = 0x30, POINT_POS = 0x20;
// Offsets inside a view, and inside the game clock.
constexpr uint32_t VIEW_POS = 0xac, VIEW_LOOK = 0xc8, VIEW_FOV = 0xbc, VIEW_ASPECT = 0xc0, CLOCK_SPEED = 0xc;

uint8_t* exe() { static auto b = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr)); return b; }
/** Where the places are in an exe that is not Steam's; empty in that one. Sorted. */
std::vector<std::pair<uint32_t, uint32_t>> elsewhere;
bool has(uint32_t address) { auto p = std::lower_bound(elsewhere.begin(), elsewhere.end(), std::pair{address, 0u}); return elsewhere.empty() || (p != elsewhere.end() && p->first == address); }
// The player's save: what writes it, the title screen, and what Continue there does.
constexpr uint32_t SAVE = 0x5d1ce0, SAVE_LOADED = 0x10f4, MAY_SAVE = 0xf0;
constexpr uint32_t PLATFORM = 0xee16c8, READ_SAVE = 0x94, SCREEN = 0xc, TITLE_TABLE = 0xdfc3a0, CONTINUE = 0xb230f0, T_STARTING = 0x58, T_HAS_SAVE = 0x5c, T_STEP = 0x68, T_BOX = 0x6c, T_MENU = 0x70;
constexpr bool saveful(uint32_t a) { return a == SAVE || a == PLATFORM || a == TITLE_TABLE || a == CONTINUE; }
constexpr bool ghostly(uint32_t a) { return a == GHOST_LOAD || a == GHOST_START || a == GHOST_STOP || a == GHOST_FREE; }
bool ghosts() { return has(GHOST_LOAD) && has(GHOST_START) && has(GHOST_STOP) && has(GHOST_FREE); }
uint32_t place(uint32_t address) { if (elsewhere.empty()) return address; auto p = std::lower_bound(elsewhere.begin(), elsewhere.end(), std::pair{address, 0u}); if (p != elsewhere.end() && p->first == address) return p->second; logf("no place for %x", address); return address; }
template <class T> T at(uint32_t address) { return reinterpret_cast<T>(exe() + (place(address) - BASE)); }
template <class T> T& field(void* object, uint32_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset); }

/** Whether this is code. Other mods may have put their own in place of the game's; ours then goes before it. */
bool code(const void* p) { MEMORY_BASIC_INFORMATION m; return VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && (m.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)); }
/** Replaces one entry of a function table. */
template <class F> bool swapEntry(void** s, F& before, F ours) { DWORD old; if (!code(*s) || !VirtualProtect(s, 4, PAGE_READWRITE, &old)) return false; before = reinterpret_cast<F>(*s); *s = reinterpret_cast<void*>(ours); return VirtualProtect(s, 4, old, &old); }
template <class F> bool hook(uint32_t slot, uint32_t expected, F& before, F ours) {
  auto s = at<void**>(slot);
  if (*s != at<void*>(expected)) { bool fine = elsewhere.empty() && code(*s); logf("table entry %x was changed by another mod%s", slot, fine ? "" : " and is no code"); if (!fine) return false; }
  return swapEntry(s, before, ours);
}

std::set<void*> live;
int(__fastcall* friezeLoaded)(void*, int, int);
int __fastcall onFriezeLoaded(void* f, int edx, int a) { live.insert(f); return friezeLoaded(f, edx, a); }
void*(__fastcall* friezeDelete)(void*, int, unsigned);
void* __fastcall onFriezeDelete(void* f, int edx, unsigned a) { live.erase(f); return friezeDelete(f, edx, a); }

bool readable(const void* p, size_t n) { MEMORY_BASIC_INFORMATION m; auto a = reinterpret_cast<uintptr_t>(p); return a > 0xffff && !(a & 3) && VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) && a + n <= reinterpret_cast<uintptr_t>(m.BaseAddress) + m.RegionSize; }
constexpr uint32_t HOLDER = 0xdbc740, HELD[3][2] = {{0x5c, 0x18}, {0x70, 0x1c}, {0x98, 0xc}}; // each: where the count is (the list follows it), and the size of an entry
std::set<std::pair<void*, void*>> stale; // a holder and what we took away from it: the game soon uses that memory for something else
/** Part of an object of the level itself. Nothing that a holder brought along has such a name. */
bool oursByName(void* o) { auto q = field<const char*>(o, OBJ_NAME); return q && readable(reinterpret_cast<void*>(uintptr_t(q) & ~3u), 8) && !strncmp(q, "le_", 3) && !strstr(q, "_spawned"); }
/** One kind of part (the exit door has it) keeps the objects it brought along by address and lets go of them when it sleeps. Some are destroyed by then, their memory perhaps used for something else, and calling those crashes the game at random. */
void forgetLost(void* a) {
  constexpr uint32_t DEAD = 0xd35c94;
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(exe() + reinterpret_cast<IMAGE_DOS_HEADER*>(exe())->e_lfanew); auto part = IMAGE_FIRST_SECTION(nt); // the second holds the tables. Other mods may add some of theirs behind the last of the game's five
  const uint32_t more = BASE + nt->OptionalHeader.SizeOfImage, DATA = BASE + part[1].VirtualAddress, DATA_END = DATA + part[1].SizeOfRawData, END = BASE + ((part[4].VirtualAddress + part[4].Misc.VirtualSize + 0xfff) & ~0xfffu);
  for (uint32_t k = 0; k < field<uint32_t>(a, PART_COUNT); k++) {
    void* c = field<void**>(a, PART_LIST)[k]; if (!c || field<void*>(c, 0) != at<void*>(HOLDER)) continue;
    for (auto& [count, size] : HELD) for (uint32_t i = 0, n = field<uint32_t>(c, count); n <= 1000 && i < n; i++) {
      auto* list = field<uint8_t*>(c, count + 4); if (!list) break; void*& h = field<void*>(list, i * size); if (!h) continue;
      if (stale.count({c, h})) { h = nullptr; continue; }
      uint32_t t = readable(h, 0x100) ? field<uint32_t>(h, 0) - uint32_t(uintptr_t(exe())) + BASE : 0; bool object = t == place(0xd3e130) || t == place(0xd99230) || t == place(FRIEZE_DELETE_SLOT);
#ifdef EDITOR_TEST
      static std::map<uint32_t, int> seen; if (++seen[t ^ count] == 1) logf("HELD %x list %x by %s", t, count, field<const char*>(a, OBJ_NAME));
#endif
      if (count == 0x70 ? !object : t < DATA || (t >= DATA_END && (t < END || t >= more)) || t == place(DEAD) || (t & 3)) h = nullptr; else if (count != 0x5c && object && oursByName(h)) h = nullptr; // the memory of a lost one went to an object of the next level, which would go with this one
    }
    std::erase_if(stale, [&](auto& s) { return s.first == c; });
  }
}
template <uint32_t Slot, uint32_t Was> struct Sleeping { // as a level closes
  static inline void(__fastcall* was)(void*, int);
  static void __fastcall on(void* a, int edx) { forgetLost(a); was(a, edx); }
  static bool set() { return hook(Slot, Was, was, on); }
};

void* mainView() {
  uint32_t n = *at<uint32_t*>(VIEW_COUNT); void** list = *at<void***>(VIEW_LIST);
  for (uint32_t i = 0; i < n; i++) if (field<int>(list[i], 0xc) && field<void*>(list[i], 4)) return field<void*>(list[i], 4);
  return nullptr;
}
std::optional<bridge::Camera> held;
void(__fastcall* setCamera)(void*, int, void*);
void __fastcall onSetCamera(void* g, int edx, void* view) {
  if (view == mainView()) {
    static void* bent = nullptr; static float straight[6]; float* look = &field<float>(view, VIEW_LOOK); // which way it looks and which way is up
    if (bent && (bent != view || !held || (!held->turn && !held->tilt))) { if (bent == view) memcpy(look, straight, sizeof straight); bent = nullptr; }
    if (held) {
      memcpy(&field<float>(view, VIEW_POS), &*held, 12);
      if (held->turn || held->tilt) {
        if (!bent) { memcpy(straight, look, sizeof straight); bent = view; }
        float st = std::sin(held->turn), ct = std::cos(held->turn), sp = std::sin(held->tilt), cp = std::cos(held->tilt); const float to[] = {-st * cp, -sp, -ct * cp, -st * sp, cp, -ct * sp}; memcpy(look, to, sizeof to);
      }
    }
  }
  setCamera(g, edx, view);
}

struct GameString { const char* text; uint32_t room, length, flags, external; };
struct GamePath { char file[0x84]; const char** folder; uint32_t id, flags; };
static_assert(sizeof(GamePath) == 0x90);
std::string (*swapFile)(const std::string&);
/** Another path to open in place of this one, or this one. */
GamePath* instead(GamePath* p, GamePath& room);
void*(__fastcall* openFile)(void*, int, GamePath*, int);
void* __fastcall onOpenFile(void* m, int edx, GamePath* p, int mode) { GamePath room; return openFile(m, edx, instead(p, room), mode); }
int(__fastcall* readFile)(void*, int, GamePath*, void*);
int __fastcall onReadFile(void* m, int edx, GamePath* p, void* out) { GamePath room; return readFile(m, edx, instead(p, room), out); }

std::vector<void (*)(const char* name, bool inside)> wentIn;
void tellIn(void* me, bool inside) { void* o = field<void*>(me, PART_OWNER); const char* name = o ? field<const char*>(o, OBJ_NAME) : nullptr; if (name) for (auto f : wentIn) f(name, inside); }
void(__fastcall* jumpIn)(void*); // takes nothing else, unlike the next one
void __fastcall onJumpIn(void* me) { tellIn(me, false); jumpIn(me); }
void(__fastcall* goInside)(void*, int, void*);
void __fastcall onGoInside(void* me, int edx, void* who) { goInside(me, edx, who); tellIn(me, true); }

void(__fastcall* pauseStep)(void*, int, float); bool (*pauseChoice)(uint32_t); void* pauseMenu; DWORD pauseSeen; unsigned pauseCount; bool quit;
// The question the pause menu asks before it does something, inside what runs that menu: which question, and the answer. And the button that leads to it.
constexpr uint32_t PAUSE_BOX = 0x30, BOX_QUESTION = 0x9c, BOX_ANSWER = 0xa0, LEAVE_LEVEL = 0x406, BOX_YES = 3, QUIT_BUTTON = 0x2a192c91;
/** Runs in place of the game's own step of the pause menu, and calls that. */
void __fastcall onPauseStep(void* me, int edx, float seconds) {
  void* menu = pauseMenu = field<void*>(me, PAUSE_MENU); pauseSeen = GetTickCount(); if (menu) pauseCount++; bool asked = false;
  if (void* box = field<void*>(me, PAUSE_BOX)) { if (field<uint32_t>(box, BOX_ANSWER) == BOX_YES && field<uint32_t>(box, BOX_QUESTION) == LEAVE_LEVEL) { quit = true; logf("the player gave up"); } }
  if (menu && pauseChoice && (field<uint32_t>(field<void*>(menu, PART_OWNER), OBJ_STATE) & 0x100) && !(field<uint32_t>(menu, PART_FLAGS) & 0x800)) {
    void* item = (*reinterpret_cast<void*(__thiscall***)(void*, int)>(menu))[MENU_CHOSEN / 4](menu, 0);
    asked = item && field<uint32_t>(field<void*>(item, PART_OWNER), OBJ_ID) == QUIT_BUTTON;
    if (item && pauseChoice(field<uint32_t>(field<void*>(item, PART_OWNER), OBJ_ID))) { at<int(__thiscall*)(void*, int, int, int)>(UNPAUSE)(*at<void**>(GAME), 2, 1, -1); return; } // what "Resume Game" does
  }
  pauseStep(me, edx, seconds);
  if (asked && !field<void*>(me, PAUSE_BOX)) { quit = true; logf("the player gave up at once"); } // some levels do not ask
}
/** Points a call inside the game's code at ours. */
bool divert(uint32_t call, uint32_t expected, void*& before, void* ours) {
  uint8_t* c = at<uint8_t*>(call); DWORD old; int32_t to; memcpy(&to, c + 1, 4);
  before = c + 5 + to; if (*c != 0xe8 || !code(before) || (!elsewhere.empty() && before != at<void*>(expected))) { logf("the call at %x is gone", call); return false; } if (before != at<void*>(expected)) logf("the call at %x was changed by another mod", call);
  if (!VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
  to = int32_t(static_cast<uint8_t*>(ours) - (c + 5)); memcpy(c + 1, &to, 4); FlushInstructionCache(GetCurrentProcess(), c, 5); return VirtualProtect(c, 5, old, &old);
}
/** Every call of one of the game's functions goes to ours instead. The calls are looked for, so that other builds of the game need no more than the function. */
int divertAll(uint32_t expected, void*& before, void* ours) {
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(exe() + reinterpret_cast<IMAGE_DOS_HEADER*>(exe())->e_lfanew); auto part = IMAGE_FIRST_SECTION(nt); uint8_t *from = exe() + part->VirtualAddress, *to = at<uint8_t*>(expected); const uint32_t size = part->Misc.VirtualSize; int n = 0; DWORD old;
  before = to; if (size < 5 || !VirtualProtect(from, size, PAGE_EXECUTE_READWRITE, &old)) return 0;
  for (uint8_t *c = from, *end = from + size - 5; c <= end; c++) if (*c == 0xe8) { int32_t by; memcpy(&by, c + 1, 4); if (c + 5 + by != to) continue; by = int32_t(static_cast<uint8_t*>(ours) - (c + 5)); memcpy(c + 1, &by, 4); n++; }
  FlushInstructionCache(GetCurrentProcess(), from, size); VirtualProtect(from, size, old, &old); return n;
}
unsigned loadCount; std::string current, stay; bool left, ours;

// The score screen has four marks at a quarter, a half, three quarters and all of one number: bronze, silver, lucky ticket, gold.
constexpr uint32_t SET_MARKS = 0x940dd0, SET_MARKS_CALLS[] = {0x93531f, 0x935350}, MARK_COUNT = 0xf4, MARK_PARTS = 0xf8;
constexpr uint32_t TEENSY_ROOM = 0x5c1f90, TEENSY_ROOM_CALLS[] = {0x77dcda, 0x77f07d, 0x77f5da};
constexpr uint32_t TICKET = 0x684930, TICKET_CALLS[] = {0x93552b, 0x93567a, 0x935c3c, 0x941727}; // asked by the score screen: 0 leaves the ticket out
struct { int cups[3], teensies = -1; } goal; bool pausedCount; DWORD countFrom, countTo;
bool ownCount() { return !stay.empty() && goal.teensies >= 0 && goal.teensies != 3 && goal.teensies != 10; }
int(__fastcall* save)(void*, int, int, int); bool saves = true, diverted = false, worth = false; // worth: there was progress to go back to when saving went off
int __fastcall onSave(void* game, int edx, int slot, int quiet) { return saves ? save(game, edx, slot, quiet) : 1; }
int(__fastcall* ticket)(void*, int, const uint32_t*);
int __fastcall onTicket(void* saved, int edx, const uint32_t* level) { return stay.empty() ? ticket(saved, edx, level) : 0; }
void(__fastcall* setMarks)(void*, int, uint32_t);
// Pausing hands the controls to the menu, makes everything stand still, and tells everyone so. In our levels the game only believes that it stands still, which the menu needs, so that nobody gains anything by pausing.
constexpr uint32_t FREEZE = 0x5be2c0, FREEZE_SLOT = 0xd98c1c, OPEN_MENU_CALL = 0xc, /* in the game's own way to pause */ WORLD_STEP = 0x402730, WORLD_STEP_CALL = 0x402a97, MENU_STEP = 0x473910, MENU_STEP_CALL = 0x430a06, STILL_PICTURE = 0x476080, STILL_PICTURE_CALL = 0x472895;
constexpr uint32_t KINDS = 0x160 + 0x2bc, KIND_SIZE = 0x28, KIND_COUNT = 5; // in what runs the worlds: which kinds of objects are updated, by who has the controls
constexpr uint32_t STANDS_STILL = 0x10, CONTROL_COUNT = 0x1c, CONTROLS = 0x20, FOR_PAUSE = 2; // who has the controls, the last one counts
void(__fastcall *freeze)(void*), (__fastcall *thaw)(void*), (__fastcall *pauseGame)(void*, int, int); void(__thiscall* openMenu)(void*, int); bool onlyMenu;
void __fastcall onFreeze(void* game) {
  const uint32_t n = field<uint32_t>(game, CONTROL_COUNT); int& still = field<int>(game, STANDS_STILL);
  if (!stay.empty() && n && field<uint32_t*>(game, CONTROLS)[n - 1] == FOR_PAUSE) { if (!still) { still = 1; onlyMenu = true; freeze(game); /* with the mark set this only gives the menu its keys */ for (uint32_t k = 0; k < KIND_COUNT; k++) field<int>(*at<char**>(WORLDS), KINDS + k * KIND_SIZE) = 1; } return; }
  if (onlyMenu) { still = 0; onlyMenu = false; } freeze(game);
}
void(__fastcall *worldStep)(void*, int, float, float), (__fastcall *menuStep)(void*, int, float);
void markStill(int on) { char* game = *at<char**>(GAME); if (onlyMenu && game) field<int>(game, STANDS_STILL) = on; }
/** Everything in the world looks at the mark, so it is off while the world moves on, except when the menus have their turn. */
void __fastcall onWorldStep(void* me, int edx, float a, float b) { markStill(0); worldStep(me, edx, a, b); markStill(1); }
void __fastcall onMenuStep(void* me, int edx, float dt) { markStill(1); menuStep(me, edx, dt); markStill(0); }
void(__fastcall* stillPicture)(void*, int, void*, int);
/** The menu shows one picture of the level behind itself. */
void __fastcall onStillPicture(void* me, int edx, void* view, int on) { stillPicture(me, edx, view, on && !onlyMenu); }
void __fastcall onThaw(void* game) { if (onlyMenu) { field<int>(game, STANDS_STILL) = 0; onlyMenu = false; } thaw(game); }
bool neverPause;
void __fastcall onPauseGame(void* game, int edx, int on) { if (on && neverPause) return; if (on && !stay.empty()) openMenu(game, on); else pauseGame(game, edx, on); }
void letLevelsRun() { // all of it or nothing
  void** table = at<void**>(FREEZE_SLOT); if (!code(table[1]) || !code(table[2])) return; // freeze, thaw, pause
  uint8_t* c = static_cast<uint8_t*>(table[2]) + OPEN_MENU_CALL; int32_t to; memcpy(&to, c + 1, 4); if (*c != 0xe8 || !code(c + 5 + to)) { logf("the game pauses in another way, so levels still stop behind the menu"); return; } openMenu = reinterpret_cast<void(__thiscall*)(void*, int)>(c + 5 + to);
  if (!divert(STILL_PICTURE_CALL, STILL_PICTURE, reinterpret_cast<void*&>(stillPicture), reinterpret_cast<void*>(onStillPicture)) || !divert(MENU_STEP_CALL, MENU_STEP, reinterpret_cast<void*&>(menuStep), reinterpret_cast<void*>(onMenuStep)) || !divert(WORLD_STEP_CALL, WORLD_STEP, reinterpret_cast<void*&>(worldStep), reinterpret_cast<void*>(onWorldStep))) return;
  if (swapEntry(table + 1, thaw, onThaw) && hook(FREEZE_SLOT, FREEZE, freeze, onFreeze)) swapEntry(table + 2, pauseGame, onPauseGame);
}
/** Only the last two places in the counter, those of the Queen and the King, belong to a rescue in the game. In a custom level any Teensy with a ritual does: only that one is ever told. */
constexpr uint32_t ANY_RESCUED = 0x764a12;
void rescueAnyone() {
  uint8_t* c = has(ANY_RESCUED) ? at<uint8_t*>(ANY_RESCUED) : nullptr; DWORD old; if (!c || !code(c) || c[0] != 0x75 || c[1] != 0x1b || !VirtualProtect(c, 2, PAGE_EXECUTE_READWRITE, &old)) { logf("only the King and the Queen can be rescued in a room"); return; }
  c[0] = c[1] = 0x90; FlushInstructionCache(GetCurrentProcess(), c, 2); VirtualProtect(c, 2, old, &old);
}
void __fastcall onSetMarks(void* gauge, int edx, uint32_t most) {
  if (float* part = field<uint32_t>(gauge, MARK_COUNT) == 4 ? field<float*>(gauge, MARK_PARTS) : nullptr) {
    bool own = !stay.empty() && goal.cups[2] > 0; if (own) most = uint32_t(goal.cups[2]);
    const float marks[] = {float(goal.cups[0]), float(goal.cups[1]), float((goal.cups[1] + goal.cups[2] + 1) / 2), float(goal.cups[2])};
    for (int k = 0; k < 4; k++) part[k] = own && k < 3 ? (marks[k] + .25f) / float(most) : float(k + 1) / 4; // the game cuts off what is behind the point
  }
  setMarks(gauge, edx, most);
}
int(__fastcall* teensyRoom)(void*, int, const uint32_t*);
int __fastcall onTeensyRoom(void* game, int edx, const uint32_t* level) { int n = teensyRoom(game, edx, level); return !stay.empty() && goal.teensies >= 0 ? ownCount() ? 10 : goal.teensies : n; }
// The counter of the game has ten places and is told what to show. In levels with another number of Teensies we keep that to ourselves; a place above the tenth would also make it write past its end.
constexpr uint32_t TEENSY_NEWS = 0x77fba0, TEENSY_NEWS_SLOT = 0xdb1614, NEWS_SHOW = 0x5c817adc, NEWS_DELAY = 0x10, NEWS_ON = 0x14, NEWS_PAUSE = 0x18;
constexpr uint32_t SESSION = 0xeeb750, SESSION_LEVEL = 0x10, FREED_COUNT = 0x5c, FREED_LIST = 0x60, FREED_SIZE = 0xa4, FREED_IS = 0x90, FREED_PLACE = 0x9c;
void(__fastcall* teensyNews)(void*, int, void*);
void __fastcall onTeensyNews(void* me, int edx, void* news) {
  if (!ownCount() || !news || !(*reinterpret_cast<bool(__thiscall***)(void*, uint32_t)>(news))[1](news, NEWS_SHOW)) return teensyNews(me, edx, news);
  const bool on = field<int>(news, NEWS_ON) != 0; if (field<int>(news, NEWS_PAUSE)) { pausedCount = on; return; } if (!on) return;
  const DWORD now = GetTickCount(), from = now + DWORD(std::clamp(field<float>(news, NEWS_DELAY), 0.f, 5.f) * 1000); if (now > countTo) countFrom = from; countTo = std::max(countTo, from + 3000);
}
// Another counter copies the list of a level and has ten places too.
constexpr uint32_t COPY_FREED = 0x685010, COPY_FREED_CALL = 0x77dc88;
void(__fastcall* copyFreed)(void*, int, void*, void*);
void __fastcall onCopyFreed(void* me, int edx, void* level, void* list) {
  copyFreed(me, edx, level, list); uint8_t* all = field<uint8_t*>(list, 8); uint32_t& n = field<uint32_t>(list, 4);
  for (uint32_t k = 0; all && k < n; k++) if (field<uint32_t>(all + k * FREED_SIZE, FREED_PLACE) > 9) { n = 0; break; }
}
// When a level begins, also when it is restarted, the game copies what it remembers of that file: once for now, once for going back to a checkpoint. Our levels share a few file names, so Teensies freed in one of them would be free already in the next.
constexpr uint32_t ENTER_LEVEL = 0x6861f0, ENTER_LEVEL_CALL = 0x9369df, SESSION_CHECKPOINT = 0x14;
void(__fastcall* enterLevel)(void*, int, void*, int);
void __fastcall onEnterLevel(void* session, int edx, void* path, int how) {
  enterLevel(session, edx, path, how); if (stay.empty()) return;
  for (uint32_t which : {SESSION_LEVEL, SESSION_CHECKPOINT}) if (void* s = field<void*>(session, which)) field<uint32_t>(s, FREED_COUNT) = 0;
}
void(__fastcall* levelLoad)(void*, int, GamePath*);
void __fastcall onLevelLoad(void* game, int edx, GamePath* p) {
  std::string wants = (p->folder && *p->folder ? *p->folder : "") + std::string(p->file);
  if (!stay.empty() && !ours && wants != stay) { logf("the game wants %s", wants.c_str()); left = true; return; }
  current = wants; loadCount++;
  logf("level: %s", current.c_str());
  levelLoad(game, edx, p);
}
}

bool bridge::supported() {
  static const bool same = [] {
    const known::Look l = known::at(exe()); std::string which; for (size_t k = 0; k < l.lost.size() && k < 8; k++) { char a[12]; snprintf(a, 12, " %x", l.lost[k]); which += a; }
    if (!l.same()) { auto nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(exe() + reinterpret_cast<const IMAGE_DOS_HEADER*>(exe())->e_lfanew); auto s = IMAGE_FIRST_SECTION(nt); std::string parts; for (int k = 0; k < nt->FileHeader.NumberOfSections && k < 12; k++) { char a[48]; snprintf(a, sizeof a, " %.8s %lx+%lx", reinterpret_cast<const char*>(s[k].Name), s[k].VirtualAddress, s[k].Misc.VirtualSize); parts += a; } logf("this exe was built at %lx, size %lx,%s", nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage, parts.c_str()); }
    if (!l.same()) logf("%u of the %u places in the game are not where they should be:%s", unsigned(l.lost.size()), unsigned(l.places), which.c_str()); else if (l.touched) logf("other mods changed the game near %u of the %u places we use", unsigned(l.touched), unsigned(l.places));
#ifdef EDITOR_TEST
    const bool pretend = GetFileAttributesW(L"LevelEditor\\elsewhere") != INVALID_FILE_ATTRIBUTES; // finds everything anew, as in another build
#else
    constexpr bool pretend = false;
#endif
    if (l.same() && !pretend) return true;
    known::Found f = known::find(exe()); std::string gone; bool all = true; for (uint32_t a : f.lost) { char b[12]; snprintf(b, 12, " %x", a); gone += b; all = all && (a == OPEN_FILE_SLOT + STEAM_FILES || a == READ_FILE_SLOT + STEAM_FILES || ghostly(a) || saveful(a)); } // only Steam has those two, and without the ghosts the rest still works
    logf("another build of the game: found %u places, not these:%s", unsigned(f.places.size()), gone.empty() ? " none" : gone.c_str()); for (auto& [a, b] : f.places) if (a == GAME) logf("the game is at %x here, %x in the Steam version", b, a);
    if (!f.votes.empty()) logf("clues:%s", f.votes.c_str()); for (auto& l : f.look) logf("%s", l.c_str()); std::string where; for (auto& [a, b] : f.places) { char w[24]; snprintf(w, sizeof w, " %x>%x", a, b); where += w; } logf("places:%s", where.c_str()); if (all) elsewhere = std::move(f.places); if (all && !ghosts()) logf("replay ghosts stay off");
    return all;
  }();
  return same;
}
bool bridge::started() { void* g = *at<void**>(GAME); return g && field<void*>(g, 0xc); }
// The game has three beats, each a count and the part of the next one. What moves in step reads one of them anew with every step. The first is everybody's, and music can lead it. Most songs lead the third, which our own movers use: it stays off during a run, as a song only writes to a beat that is on.
constexpr uint32_t BEAT_STEP = 0x428b80, BEAT_STEP_CALLS[] = {0x401947, 0x40191d}, BEAT_SIZE = 0x60;
struct Beat { void* table; float part, into; uint32_t inBar, count, bar, notes, unit, tempo; uint32_t unused; float whole, note; int on; float length; };
static_assert(offsetof(Beat, count) == 0x10 && offsetof(Beat, on) == 0x30 && offsetof(Beat, length) == 0x34);
constexpr float BEAT = 2; // it counts whole bars of four, at 120 a minute, and works out how long things take with that
void(__thiscall* beatStep)(void*, float, int);
struct { double at = 0, shown = 0; bool on = false, runs = false, first = false, common = false; uint32_t count = 0; float part = 0; void* game = nullptr; } run;
void setBeat(Beat& b, bool all) {
  const double n = std::floor(run.at / BEAT); b.count = uint32_t(n); b.part = float(run.at / BEAT - n); b.into = b.part * BEAT; b.inBar = b.count % 4;
  if (all) { b.bar = b.notes = b.unit = 4; b.tempo = 120; b.whole = .5f; b.note = .25f; b.length = BEAT; b.on = 0; }
}
void __fastcall onBeatStep(void* game, int, float dt, int which) {
  Beat& all = *static_cast<Beat*>(game); const bool led = all.count != run.count || all.part != run.part || all.length != BEAT; // music took it over
  beatStep(game, dt, which); if (which || !run.on) return; run.game = game; if (run.runs) run.at += double(dt); // also behind the pause menu, see onFreeze
  setBeat(field<Beat>(game, 2 * BEAT_SIZE), true); if (!run.first && led) run.common = false; run.first = false; if (run.common && all.length == BEAT) setBeat(all, false); run.count = all.count; run.part = all.part; run.shown = run.at;
}
// What moves by itself, like a saw that goes there and back, keeps which of its moves it is in and where that began, and only notices the end of one while it is updated. Whatever it missed, off screen or because the clock was set, it goes through first.
constexpr uint32_t TWEEN = 0x9c45d0, TWEEN_SLOT = 0xde7594, TWEEN_AUTO = 0x18, TWEEN_KEEPS = 0x28, TWEEN_KIND = 0x30, TWEEN_COUNT = 0x38, TWEEN_FLAGS = 0x50, TWEEN_SET = 0x58, TWEEN_NEXT = 0x5c, TWEEN_LAPS = 0x60, TWEEN_PART = 0x68, TWEEN_IN = 0x6c, TWEEN_TURN = 0x70, TWEEN_TIME = 0x74, TWEEN_WAS = 0x78, TWEEN_BASE = 0x98;
constexpr uint32_t KIND_SETS = 0x18, KIND_SYNC = 0x28, KIND_BEAT = 0x2c, SET_BYTES = 0x78, SET_LAPS = 0x18, SET_LED = 0x34, SET_SECONDS = 0x54;
struct Base { float v[8]; };
struct Moved { double at = 0; int set = -1, laps = 0, part = 0, first = -1; Base start; }; // first: the move it starts with, from that place
std::map<void*, Moved> moved; int caughtUp, caughtSteps;
void(__thiscall* tween)(void*, float);
void showBeat(double s) { const double was = run.at; run.at = s; setBeat(field<Beat>(run.game, 0), false); setBeat(field<Beat>(run.game, 2 * BEAT_SIZE), false); run.at = was; }
char* tweenSet(void* c) { const uint32_t k = field<uint32_t>(c, TWEEN_SET); return k < field<uint32_t>(c, TWEEN_COUNT) ? field<char*>(field<char*>(c, TWEEN_KIND), KIND_SETS) + k * SET_BYTES : nullptr; }
bool sameBase(void* c, const Base& b) { for (uint32_t k = 0; k < 8; k++) { float d = field<Base>(c, TWEEN_BASE).v[k] - b.v[k]; if (k == 3) d = std::remainder(d, 6.2831853f); if (std::fabs(d) > .006f) return false; } return true; } // the fourth is the angle, which counts whole turns too
void catchUp(void* c, double from, double now, const Moved& m) {
  if (now < from) { // from its start
    if (m.first < 0) return; field<int>(c, TWEEN_SET) = m.first; field<int>(c, TWEEN_NEXT) = -1; for (uint32_t k : {TWEEN_LAPS, TWEEN_PART, TWEEN_IN, TWEEN_TURN, TWEEN_TIME}) field<int>(c, k) = 0;
    field<Base>(c, TWEEN_BASE) = field<Base>(c, TWEEN_WAS) = m.start; field<uint32_t>(c, TWEEN_FLAGS) |= 0x80; from = 0;
  }
  int set = -1, laps = 0; Base base; double round = 0; bool skipped = false; caughtUp++; // since the first end of a move
  for (int n = 0; from < now && n < 20000; n++) {
    char* s = tweenSet(c); const double t = s ? double(field<float>(s, SET_SECONDS)) : 0; if (t < .02 || field<int>(s, SET_LED) != -1) break;
    const int wasSet = field<int>(c, TWEEN_SET), wasLaps = field<int>(c, TWEEN_LAPS); const double step = std::min(field<int>(c, TWEEN_KEEPS) || !field<int>(s, SET_LAPS) ? t / 4 : std::min(t / 4, 1. / 60), now - from); from += step; showBeat(from); tween(c, float(step)); caughtSteps++;
    if (field<int>(c, TWEEN_SET) == wasSet && field<int>(c, TWEEN_LAPS) == wasLaps) continue;
    s = tweenSet(c); if (set < 0) { set = field<int>(c, TWEEN_SET); laps = field<int>(c, TWEEN_LAPS); base = field<Base>(c, TWEEN_BASE); continue; } round += t; if (skipped || !s || field<int>(c, TWEEN_SET) != set || (field<int>(s, SET_LAPS) && field<int>(c, TWEEN_LAPS) != laps) || !sameBase(c, base)) continue;
    const double more = std::floor((now - from) / round) * round; from += more; skipped = true; if (float& turn = field<float>(c, TWEEN_TURN); turn != 0) turn = float(std::fmod(double(turn) - more / double(field<float>(s, SET_SECONDS)), 1.)); // it is back where it was: whole rounds change nothing
  }
  showBeat(now);
}
void __fastcall onTween(void* c, int, float dt) {
  char* kind = field<char*>(c, TWEEN_KIND);
  if (run.on && run.game && kind && field<int>(kind, KIND_BEAT) == 2) { const double at = run.at; run.at = run.shown; setBeat(field<Beat>(run.game, 2 * BEAT_SIZE), true); run.at = at; } // a song that starts turns the beat on again
  if (!run.on || !run.common || !run.game || !kind || !field<int>(kind, KIND_SYNC) || !tweenSet(c) || (field<uint32_t>(c, TWEEN_FLAGS) & 0x140) != 0x40) return tween(c, dt);
  Moved& m = moved[c]; const int set = field<int>(c, TWEEN_SET), laps = field<int>(c, TWEEN_LAPS), part = field<int>(c, TWEEN_PART); const double now = run.shown; double from = now; // the clock may have been set since the last step
  if (m.set == set && m.laps == laps && m.part == part) from = m.at;
  else if (field<int>(c, TWEEN_AUTO) && !laps && !part && field<float>(c, TWEEN_IN) == 0 && field<float>(c, TWEEN_TIME) == 0) { from = 0; m.first = set; m.start = field<Base>(c, TWEEN_BASE); } // new, or put back to its start
  else m.first = -1;
  if (now < from || now - from > .2) catchUp(c, from, now, m);
  tween(c, dt); m.at = now; m.set = field<int>(c, TWEEN_SET); m.laps = field<int>(c, TWEEN_LAPS); m.part = field<int>(c, TWEEN_PART);
}
void bridge::runClock(double s, bool runs) { run.at = std::max(0., s); run.runs = runs; if (!run.on || !runs) run.first = run.common = true; run.on = true; }
void bridge::endRunClock() { if (run.on && run.game) field<Beat>(run.game, 2 * BEAT_SIZE).on = 0; run.on = run.runs = false; if (caughtUp) logf("%d moves caught up with the clock in %d steps", caughtUp, caughtSteps); caughtUp = caughtSteps = 0; moved.clear(); }
double bridge::runClock() { return run.at; }

// A level's own header lists the forms (mosquito, duck) whose bodies it needs. The game's paintings hand that list over; a level that is loaded by its path gets none, so it is taken from the loaded scene.
constexpr uint32_t SCENE_READY = 0x41a8f0, SCENE_READY_SLOT = 0xd98bac, LEVEL_CONFIG_TABLE = 0xdfbc84, CONFIG_FORMS = 0x9c, SCENE_CONFIGS = 0x160;
static bool playLoads = false; static void(__thiscall* sceneReady)(void*, void*, int*) = nullptr;
static void* configWithForms() {
  void* m = *at<void**>(WORLDS); void** list = m ? field<void**>(m, 4) : nullptr;
  for (uint32_t i = list ? field<uint32_t>(m, 8) : 0; i-- > 0;) if (void* w = list[i]) for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k])
    for (uint32_t n = field<uint32_t>(s, SCENE_CONFIGS), j = 0; n <= 16 && j < n; j++) if (void* c = field<void**>(s, SCENE_CONFIGS + 4)[j]; c && *static_cast<void**>(c) == at<void*>(LEVEL_CONFIG_TABLE) && field<uint32_t>(c, CONFIG_FORMS) - 1 < 8) return c;
  return nullptr;
}
static void __fastcall onSceneReady(void* g, int, void* c, int* p) { if (!c && playLoads) if (c = configWithForms(); c) logf("the level needs %u other forms", field<uint32_t>(c, CONFIG_FORMS)); sceneReady(g, c, p); }

// After every restart the game turns all players into ducks if a level has ducks at all, as its own duck levels are for ducks only. Here they get back what they were at the checkpoint.
constexpr uint32_t DUCKS_AGAIN = 0x927440, DUCKS_AGAIN_SLOT = 0xddd170, TURN_INTO = 0x4176e0, CHECKPOINT = 0xf8, FORM_NOW = 0x48; constexpr int DUCK = 2;
static uint32_t lastCheckpoint = 0; static bool ducksThere = false, flewThere = false; static void(__thiscall* ducksAgain)(void*, uint32_t) = nullptr; static void* playerAt(uint32_t n);
static void __fastcall onDucksAgain(void* m, int, uint32_t checkpoint) {
  char* g = *at<char**>(GAME); if (!playLoads || !g || ducksThere) return ducksAgain(m, checkpoint);
  for (uint32_t k = 0; k < 8; k++) if (void* p = playerAt(k); p && field<int>(p, FORM_NOW) == DUCK) at<void(__thiscall*)(void*, void*, int, int)>(TURN_INTO)(g, p, 0, 1);
}
// A chest opens at a mark in its animation. The game can also give lums, at a mark that none of its animations has any more and from a number that is always 0. Here that mark follows the first, with the number that was meant for it.
constexpr uint32_t CHEST_HEARS = 0xac7ec0, CHEST_HEARS_SLOT = 0xdf43d8, A_MARK = 0xa2242335, OPENS_MARK = 0xbc597fcf, LUMS_MARK = 0xd916144e, THE_MARK = 0x10, CHEST_DOES = 0x12c, CHEST_LUMS = 0x34, CHEST_GIVES = 0xdc; constexpr int OPENING = 14; static void(__thiscall* chestHears)(void*, void*) = nullptr;
static void __fastcall onChestHears(void* chest, int, void* event) {
  chestHears(chest, event); if (!playLoads || !event || !(*static_cast<bool(__thiscall***)(void*, uint32_t)>(event))[1](event, A_MARK)) return;
  uint32_t& mark = field<uint32_t>(event, THE_MARK); if (mark == OPENS_MARK && field<int>(chest, CHEST_DOES) == OPENING) { char* t = field<char*>(chest, 4); int &given = field<int>(t, CHEST_GIVES), was = given; given = std::clamp(field<int>(t, CHEST_LUMS), 0, 1000); mark = LUMS_MARK; chestHears(chest, event); mark = OPENS_MARK; given = was; }
}
// The cutscene after a chest frees a Teensy, for which the game always gives 25 lums. The number a level asks for comes along with that Teensy, and is put where the game has its own just before it reads that.
constexpr uint32_t CHEER = 0x683a90, CHEER_CALL = 0x5d27f1, CHEER_GIVES = 0x5d2870; static void(__fastcall* freeOne)(void*, int, uint32_t*) = nullptr; static uint8_t* cheerLums = nullptr; constexpr uint32_t NOBODYS = 9999;
static void __fastcall onCheer(void* session, int edx, uint32_t* which) {
  uint32_t lums = 25; if (which && *which >> 28 == 1) { lums = *which >> 8 & 0xffff; *which = NOBODYS; } DWORD old;
  if (VirtualProtect(cheerLums, 4, PAGE_EXECUTE_READWRITE, &old)) { memcpy(cheerLums, &lums, 4); FlushInstructionCache(GetCurrentProcess(), cheerLums, 4); VirtualProtect(cheerLums, 4, old, &old); } if (!which || *which != NOBODYS) freeOne(session, edx, which); // in our levels nobody is freed by it: the game's eighth Teensy would count as rescued
}
static void cheerAsAsked() {
  uint8_t* c = has(CHEER_GIVES) && has(CHEER_CALL) ? at<uint8_t*>(CHEER_GIVES) : nullptr; static const uint8_t IS[] = {0xc7, 0x85, 0x58, 0xff, 0xff, 0xff, 25, 0, 0, 0}; if (!c || !code(c) || memcmp(c, IS, sizeof IS)) { logf("the chest cutscene always gives 25 lums"); return; }
  cheerLums = c + 6; if (!divert(CHEER_CALL, CHEER, reinterpret_cast<void*&>(freeOne), reinterpret_cast<void*>(onCheer))) cheerLums = nullptr;
}
// Dark Rayman never leaves by himself as long as the player he copies lives. A call for him with a time below zero sends him away. If he is not there yet, he comes at once and leaves, as the game only tidies up after one who is there.
constexpr uint32_t DARK_HEARS = 0xa7db50, DARK_HEARS_SLOT = 0xdeee18, DARK_STEP = 0xa7dab0, DARK_STEP_SLOT = 0xdeee4c, DARK_TURNS = 0xa7d110, CALLS_DARK = 0x6f598f25, GHOST_TOUCHES = 0x824dc666, D_TRACK = 0x24, D_STATE = 0x58, D_SINCE = 0x5c, D_AFTER = 0x1c; enum { GONE, DUE, CHASES = 4, GOES = 5, MOVES_ON = 6 }; static void(__thiscall* darkHears)(void*, void*) = nullptr; static void(__thiscall* darkStep)(void*, float) = nullptr; static void* sentAway = nullptr;
static void __fastcall onDarkHears(void* ear, int, void* event) {
  if (event && (*static_cast<bool(__thiscall***)(void*, uint32_t)>(event))[1](event, CALLS_DARK) && field<float>(event, 0x10) < 0) { void* dark = static_cast<char*>(ear) - 4; if (const int s = field<int>(dark, D_STATE); s != GONE && s != GOES) sentAway = dark; return; }
  // Any ghost that touches a player is told to him, also one of a race. He takes it for himself and looks himself up, which crashes the game while he is not there.
  if (event && (*static_cast<bool(__thiscall***)(void*, uint32_t)>(event))[1](event, GHOST_TOUCHES)) { char* g = *at<char**>(GHOSTS); if (!g || !field<int>(g, 0x138) || field<int>(static_cast<char*>(ear) - 4, D_TRACK) < 0) return; }
  darkHears(ear, event);
}
static void __fastcall onDarkStep(void* dark, int, float dt) {
  if (dark == sentAway) { const int s = field<int>(dark, D_STATE); if (s == DUE) field<float>(dark, D_SINCE) = field<float>(dark, D_AFTER); if (s == CHASES || s == MOVES_ON) at<void(__thiscall*)(void*, int)>(DARK_TURNS)(dark, GOES); if (s == GONE || s == GOES || s == CHASES || s == MOVES_ON) sentAway = nullptr; }
  darkStep(dark, dt);
}
// The game has several looks for its ghosts, and picks the solid one only in its own kind of level for Dark Rayman. Elsewhere he would be as see-through as a racing ghost.
constexpr uint32_t DARK_LEVEL = 0x4c9b70, LOOK_ASKS = 0x698bbb; static int(__cdecl* darkLevel)() = nullptr;
static int __cdecl onLookAsks() { if (darkLevel()) return 1; char* g = playLoads ? *at<char**>(GHOSTS) : nullptr; return g && field<int>(g, 0x138); }
// A chest is as fast as the players are close, and how far ahead of them it is counts in the direction of the level: to the right, unless a camera zone there says otherwise. One that runs left would be behind them all the time, and always in a hurry. So for a chest that faces left, left counts.
constexpr uint32_t ONWARD = 0x50bad0, ONWARD_CALL = 0x513525, CLOSEST = 0x5133b0, CHEST_ASKS = 0xac8ede; static Vec2*(__cdecl* onward)(Vec2*, void*) = nullptr; static void*(__cdecl* closest)(void*, float*, int, int) = nullptr; static bool leftCounts = false;
static Vec2* __cdecl onOnward(Vec2* out, void* who) { if (!leftCounts) return onward(out, who); *out = {-1, 0}; return out; }
static void* __cdecl onChestAsks(void* chest, float* away, int all, int from) { leftCounts = playLoads && chest && field<int>(chest, OBJ_FLIP); void* who = closest(chest, away, all, from); leftCounts = false; return who; }
// A step of a movement can send the call with which the game gives lums, but that does not say where they come from or who gets them. Here it does: from the thing that moves, to the nearest player.
constexpr uint32_t SIGNAL = 0x95d920, SIGNAL_SLOT = 0xd9ac9c, LUM_BANK = 0xeeb768, GIVES = 0x3179ccfc; static void(__thiscall* signalStep)(void*, void*) = nullptr; static void *playerAt(uint32_t n), *bodyOf(void* player);
static std::set<std::string> paid; // those that gave their lums in this run: after a death the game sets off again what was collected
static void __fastcall onSignal(void* step, int, void* with) {
  char *e = field<char*>(step, 0x14), *from = field<char*>(step, 8); if (!playLoads || !e || !from || !(*reinterpret_cast<bool(__thiscall***)(void*, uint32_t)>(e))[1](e, GIVES)) return signalStep(step, with);
  char* bank = *at<char**>(LUM_BANK); if (!bank) return; if (const char* name = field<const char*>(from, OBJ_NAME); name && !paid.insert(name).second) return; struct Spot { float x, y, z; }; const Spot here = field<Spot>(from, OBJ_POS); float least = 0; uint32_t who = 0;
  for (uint32_t k = 0; k < 8; k++) if (void* p = playerAt(k); p && field<int>(p, P_JOINED) && field<int>(p, P_KIND) != 2) if (void* body = bodyOf(p)) { const Spot there = field<Spot>(body, OBJ_POS); const float d = (there.x - here.x) * (there.x - here.x) + (there.y - here.y) * (there.y - here.y); if (!who || d < least) { least = d; who = field<uint32_t>(body, 4); } }
  field<uint32_t>(e, 4) = field<uint32_t>(from, 4); field<void*>(e, 0x14) = field<void*>(from, 0x1b0); field<Spot>(e, 0x18) = here; field<uint32_t>(e, 0x24) = who; logf("%u lums from %.1f %.1f", field<uint32_t>(e, 12), double(here.x), double(here.y)); (**reinterpret_cast<void(__thiscall***)(void*, void*)>(bank + 12))(bank + 12, e);
}
bool bridge::gifts() { return signalStep != nullptr; }
bool bridge::cheers() { return cheerLums != nullptr; }
// Whoever dies in flight goes on flying only from the checkpoints made for flights. A plain one counts as such when it was reached in flight.
constexpr uint32_t FLY_AGAIN = 0x926f50, FLY_AGAIN_SLOT = 0xddd118, F_SPOTS = 0x30, F_SPOT_COUNT = 0x34; constexpr int FLYING = 1; static void(__thiscall* flyAgain)(void*, uint32_t) = nullptr;
static void __fastcall onFlyAgain(void* m, int, uint32_t checkpoint) {
  if (!playLoads || !flewThere || !m) return flyAgain(m, checkpoint); uint32_t*& spots = field<uint32_t*>(m, F_SPOTS); uint32_t& n = field<uint32_t>(m, F_SPOT_COUNT); for (uint32_t k = 0; k < n; k++) if (spots[k] == checkpoint) return flyAgain(m, checkpoint);
  uint32_t* const was = spots; const uint32_t many = n; uint32_t one = checkpoint; spots = &one; n = 1; flyAgain(m, checkpoint); spots = was; n = many;
}
// The camera of a flight starts over from the last checkpoint made for flights, so at a plain one its place, speed and distance are kept for later.
constexpr uint32_t FLIGHT_CAM = 0xf03eb4, CAM_BACK = 0xa14d10, CAM_BACK_SLOT = 0xdeaee8, CAM_TURN = 0xa14010, CAM_TURN_SLOT = 0xdeae94, CAM_OBJECT = 8, CAM_FROM = 0x1c, CAM_TO = 0xd0, CAM_PACE = 0xd4, HELPED = 0xe44; static void(__thiscall* camBack)(void*) = nullptr; static void(__thiscall* camTurn)(void*, void*) = nullptr;
static struct { float place[3]; char state[CAM_TO - CAM_FROM]; float pace[4]; } keptCam;
static bool flightSpot(uint32_t checkpoint) { char* g = *at<char**>(GAME); char** all = g ? field<char**>(g, 0x16c) : nullptr; char* m = all ? all[1] : nullptr; if (!m) return false; for (uint32_t k = 0; k < field<uint32_t>(m, F_SPOT_COUNT); k++) if (field<uint32_t*>(m, F_SPOTS)[k] == checkpoint) return true; return false; }
static void __fastcall onCamBack(void* cam, int) {
  camBack(cam); char* g = *at<char**>(GAME); if (!playLoads || !flewThere || !g || field<uint32_t>(g, CHECKPOINT) != lastCheckpoint || flightSpot(lastCheckpoint)) return;
  void* o = field<void*>(cam, CAM_OBJECT); if (!o) return; memcpy(static_cast<char*>(cam) + CAM_FROM, keptCam.state, sizeof keptCam.state); memcpy(static_cast<char*>(cam) + CAM_PACE, keptCam.pace, sizeof keptCam.pace); at<void(__thiscall*)(void*, float, float*)>(MOVE)(o, field<float>(o, OBJ_ANGLE), keptCam.place);
}
// With one player and Murphy the game leaves the camera of flights off, as there Murphy would be the one who is played.
static void __fastcall onCamTurn(void* cam, int, void* event) { char* g = *at<char**>(GAME); if (!playLoads || !g) return camTurn(cam, event); const int was = field<int>(g, HELPED); field<int>(g, HELPED) = -1; camTurn(cam, event); field<int>(g, HELPED) = was; }
void bridge::minds() {
  char* g = *at<char**>(GAME); if (!g) return; const uint32_t c = field<uint32_t>(g, CHECKPOINT); if (c == lastCheckpoint) return; lastCheckpoint = c; ducksThere = flewThere = false;
  for (uint32_t k = 0; k < 8; k++) if (void* p = playerAt(k); p && field<int>(p, P_JOINED) && field<int>(p, FORM_NOW)) (field<int>(p, FORM_NOW) == DUCK ? ducksThere : flewThere) = true;
  if (char* cam = *at<char**>(FLIGHT_CAM); flewThere && cam) if (void* o = field<void*>(cam, CAM_OBJECT)) { memcpy(keptCam.place, static_cast<char*>(o) + OBJ_POS, sizeof keptCam.place); memcpy(keptCam.state, cam + CAM_FROM, sizeof keptCam.state); memcpy(keptCam.pace, cam + CAM_PACE, sizeof keptCam.pace); } else flewThere = false; else flewThere = false;
}

// Going back to a checkpoint while there is only the start is a new run, so the level restarts as from the pause menu.
constexpr uint32_t GO_BACK_CALL = 0x5c6bf8, DO_NEXT = 0x5c3390, RESTART_LEVEL = 0x5c36b0; static uint32_t startPoint = 0; static void(__thiscall* doNext)(void*, void*) = nullptr;
static bool backHere = false, isLost = false; void bridge::mayBeLost(bool may) { backHere = may; if (!may) isLost = false; } bool bridge::lost() { const bool l = isLost; isLost = false; return l; }
static void __fastcall onGoBack(char* g, int, void* what) { if (playLoads && (!startPoint || field<uint32_t>(g, CHECKPOINT) == startPoint) && backHere) { isLost = true; return; } if (playLoads && startPoint && field<uint32_t>(g, CHECKPOINT) == startPoint) { logf("no checkpoint yet: the level restarts"); at<void(__thiscall*)(void*)>(RESTART_LEVEL)(g); } else doNext(g, what); }
void bridge::startsHere() { paid.clear(); char* g = *at<char**>(GAME); startPoint = g ? field<uint32_t>(g, CHECKPOINT) : 0; }

bool bridge::install() {
  letLevelsRun(); rescueAnyone(); divert(GO_BACK_CALL, DO_NEXT, reinterpret_cast<void*&>(doNext), reinterpret_cast<void*>(onGoBack));
  hook(TWEEN_SLOT, TWEEN, tween, reinterpret_cast<decltype(tween)>(onTween));
  for (uint32_t c : BEAT_STEP_CALLS) divert(c, BEAT_STEP, reinterpret_cast<void*&>(beatStep), reinterpret_cast<void*>(onBeatStep));
  for (uint32_t c : SET_MARKS_CALLS) divert(c, SET_MARKS, reinterpret_cast<void*&>(setMarks), reinterpret_cast<void*>(onSetMarks));
  if (has(SAVE)) { const int n = divertAll(SAVE, reinterpret_cast<void*&>(save), reinterpret_cast<void*>(onSave)); logf("%d places save", n); diverted = n >= 8; } if (!diverted) logf("saving is switched off the other way");
  for (uint32_t c : TICKET_CALLS) divert(c, TICKET, reinterpret_cast<void*&>(ticket), reinterpret_cast<void*>(onTicket));
  if (has(DARK_TURNS) && has(DARK_STEP_SLOT) && has(DARK_HEARS_SLOT) && hook(DARK_STEP_SLOT, DARK_STEP, darkStep, reinterpret_cast<decltype(darkStep)>(onDarkStep))) hook(DARK_HEARS_SLOT, DARK_HEARS, darkHears, reinterpret_cast<decltype(darkHears)>(onDarkHears));
  if (has(DARK_LEVEL) && has(LOOK_ASKS)) divert(LOOK_ASKS, DARK_LEVEL, reinterpret_cast<void*&>(darkLevel), reinterpret_cast<void*>(onLookAsks));
  cheerAsAsked(); if (has(ONWARD_CALL) && has(ONWARD) && has(CLOSEST) && has(CHEST_ASKS) && divert(ONWARD_CALL, ONWARD, reinterpret_cast<void*&>(onward), reinterpret_cast<void*>(onOnward))) divert(CHEST_ASKS, CLOSEST, reinterpret_cast<void*&>(closest), reinterpret_cast<void*>(onChestAsks)); if (has(LUM_BANK)) hook(SIGNAL_SLOT, SIGNAL, signalStep, reinterpret_cast<decltype(signalStep)>(onSignal)); hook(CHEST_HEARS_SLOT, CHEST_HEARS, chestHears, reinterpret_cast<decltype(chestHears)>(onChestHears)); hook(SCENE_READY_SLOT, SCENE_READY, sceneReady, reinterpret_cast<decltype(sceneReady)>(onSceneReady)); hook(DUCKS_AGAIN_SLOT, DUCKS_AGAIN, ducksAgain, reinterpret_cast<decltype(ducksAgain)>(onDucksAgain)); hook(FLY_AGAIN_SLOT, FLY_AGAIN, flyAgain, reinterpret_cast<decltype(flyAgain)>(onFlyAgain)); hook(CAM_BACK_SLOT, CAM_BACK, camBack, reinterpret_cast<decltype(camBack)>(onCamBack)); hook(CAM_TURN_SLOT, CAM_TURN, camTurn, reinterpret_cast<decltype(camTurn)>(onCamTurn));
  hook(TEENSY_NEWS_SLOT, TEENSY_NEWS, teensyNews, onTeensyNews); divert(COPY_FREED_CALL, COPY_FREED, reinterpret_cast<void*&>(copyFreed), reinterpret_cast<void*>(onCopyFreed));
  divert(ENTER_LEVEL_CALL, ENTER_LEVEL, reinterpret_cast<void*&>(enterLevel), reinterpret_cast<void*>(onEnterLevel));
  for (uint32_t c : TEENSY_ROOM_CALLS) divert(c, TEENSY_ROOM, reinterpret_cast<void*&>(teensyRoom), reinterpret_cast<void*>(onTeensyRoom));
  return hook(FRIEZE_LOADED_SLOT, FRIEZE_LOADED, friezeLoaded, onFriezeLoaded) && hook(FRIEZE_DELETE_SLOT, FRIEZE_DELETE, friezeDelete, onFriezeDelete) &&
    hook(SET_CAMERA_SLOT, SET_CAMERA, setCamera, onSetCamera) && hook(LOAD_LEVEL_SLOT, LOAD_LEVEL, levelLoad, onLevelLoad) && Sleeping<0xd3e198, 0x500cf0>::set() && Sleeping<0xd99298, 0x5df620>::set() && Sleeping<0xd9929c, 0x5df640>::set();
}

void bridge::swapFiles(std::string (*other)(const std::string&)) { swapFile = other; for (uint32_t more : {0u, STEAM_FILES}) if (!more || has(OPEN_FILE_SLOT + more)) if (!hook(OPEN_FILE_SLOT + more, OPEN_FILE, openFile, onOpenFile) || !hook(READ_FILE_SLOT + more, READ_FILE, readFile, onReadFile)) logf("files stay as they are"); }
void bridge::onPause(bool (*ours)(uint32_t)) { if (divert(PAUSE_STEP_CALL, PAUSE_STEP, reinterpret_cast<void*&>(pauseStep), reinterpret_cast<void*>(onPauseStep))) pauseChoice = ours; }
void bridge::onPainting(void (*f)(const char*, bool)) { wentIn.push_back(f); if (wentIn.size() > 1) return; hook(JUMP_IN_SLOT, JUMP_IN, jumpIn, onJumpIn); hook(GO_INSIDE_SLOT, GO_INSIDE, goInside, onGoInside); }
bool bridge::givePicture(const char* trigger, const char* picture) {
  void *node = nullptr, *shown = nullptr; for (auto& o : objects()) { if (o.name == trigger) node = o.at; if (o.name == picture) shown = o.at; } if (!node || !shown) return false;
  uint32_t n = field<uint32_t>(node, PART_COUNT); void** parts = field<void**>(node, PART_LIST); if (!parts || n > 64) return false;
  for (uint32_t i = 0; i < n; i++) if (parts[i] && field<void*>(parts[i], 0) == at<void*>(PAINTING_TABLE)) { at<void(__thiscall*)(void*, int, uint32_t)>(SET_CHILD)(parts[i], 0, field<uint32_t>(shown, 4)); return true; }
  return false;
}
bool bridge::restarting() { // the game keeps a list of what it is in the middle of; one of those is this
  constexpr uint32_t DOING = 0xda0, DOING_COUNT = 0xdc8, DOING_MOST = 10, RESTART = 0x410, DONE = 4; char* g = *at<char**>(GAME); if (!g) return false;
  for (uint32_t k = 0, n = field<uint32_t>(g, DOING_COUNT); k < n && k < DOING_MOST; k++) if (field<char**>(g, DOING + k * 4) == reinterpret_cast<char**>(g + RESTART)) return !field<int>(g + RESTART, DONE);
  return false;
}
#ifdef EDITOR_TEST
void bridge::doings() { static std::string was; char* g = *at<char**>(GAME); if (!g) return; char b[24]; std::string s; for (uint32_t k = 0; k < field<uint32_t>(g, 0xdc8) && k < 10; k++) { snprintf(b, sizeof b, " %x", unsigned(field<char*>(g, 0xda0 + k * 4) - g)); s += b; } snprintf(b, sizeof b, " cp %x", field<uint32_t>(g, CHECKPOINT)); s += b; if (s != was) logf("doing%s", s.c_str()); was = s; }
#endif
bool bridge::paused() { return pauseMenu && GetTickCount() - pauseSeen < 500; }
unsigned bridge::pauseSteps() { return pauseCount; }

bridge::Camera bridge::camera() { Camera c; if (void* v = mainView()) memcpy(&c, &field<float>(v, VIEW_POS), 12); return c; }
float bridge::viewSlope() { void* v = mainView(); return v ? tanf(field<float>(v, VIEW_FOV) / 2) : .41421356f; }
float bridge::viewAspect() { void* v = mainView(); return v ? field<float>(v, VIEW_ASPECT) : 16.f / 9; }
int bridge::activeViews() { int c = 0; uint32_t n = *at<uint32_t*>(VIEW_COUNT); void** list = *at<void***>(VIEW_LIST); for (uint32_t i = 0; i < n; i++) c += field<int>(list[i], 0xc) != 0; return c; }
void bridge::holdCamera(const Camera& c) { held = c; }
void bridge::freeCamera() { held.reset(); }
void bridge::noPauseMenu(bool on) { neverPause = on; }
void bridge::still(bool on) { if (void* c = *at<void**>(CLOCK)) field<float>(c, CLOCK_SPEED) = on ? slowest : 1.f; }
void bridge::pace(float speed) { if (void* c = *at<void**>(CLOCK)) field<float>(c, CLOCK_SPEED) = std::clamp(speed, slowest, 4.f); }
float bridge::slowest = 1e-4f; // with none at all, moved characters keep being drawn at their old place
unsigned bridge::loads() { return loadCount; }
const std::string& bridge::level() { return current; }

static void setPath(GamePath& p, const std::string& path) {
  GameString s{path.c_str(), uint32_t(path.size() + 1), uint32_t(path.size()), 0xffffff, 0};
  at<void(__thiscall*)(GamePath*, GameString*, int)>(SET_PATH)(&p, &s, 1);
}
static GamePath* gamePath(const std::string& path) {
  static GamePath p; static bool made = false;
  if (!made) { memset(&p, 0, sizeof p); p.id = 0xffffffff; made = true; }
  setPath(p, path); return &p;
}
// The game's archives are opened by name, and it puts _PC.ipk behind that. Opened like a patch, ours is known to all of its threads. Each time it gets another name, as what the game remembers of an archive goes by that; main.cpp leads all of them to the same file.
constexpr uint32_t FILES = 0xee1690, FILES_MOUNT = 8, FILES_UNMOUNT = 0xc, OUTLINES = 0xee16b0, OUTLINES_READY = 0x34, ADD_OUTLINES = 0x4c4620;
bool bridge::openPacks(const std::vector<std::string>& outlines) {
  static int turn = 0; void *files = *at<void**>(FILES), *cuts = *at<void**>(OUTLINES); if (!started() || !files || !cuts || !field<int>(cuts, OUTLINES_READY)) return false; char** calls = *reinterpret_cast<char***>(files); auto name = [] { return "rl_maker" + std::to_string(turn); };
  if (turn) reinterpret_cast<int(__thiscall*)(void*, GamePath*)>(calls[FILES_UNMOUNT / 4])(files, gamePath(name()));
  // A mod's patch_PC.ipk has the same rank, 3, and the game knows no higher one. Of two such it asks the one first whose name comes later in the alphabet: ours, as long as it is called rl_maker.
  turn++; if (outlines.empty()) return true; reinterpret_cast<void(__thiscall*)(void*, GamePath*, int, int, const char*, int)>(calls[FILES_MOUNT / 4])(files, gamePath(name()), 0, 3, nullptr, 0);
  for (auto& o : outlines) at<void(__thiscall*)(void*, GamePath*, int)>(ADD_OUTLINES)(cuts, gamePath(o), 1); logf("%u asset packs opened", unsigned(outlines.size())); return true;
}
// The game keeps files that nothing uses any more for another 10 seconds, one clock for each of four kinds.
constexpr uint32_t STOCK = 0xee168c, STOCK_KEEPS = 0x3d4;
void bridge::keepFiles(bool on) { uint8_t* stock = *at<uint8_t**>(STOCK); if (!stock || !readable(stock + STOCK_KEEPS, 16)) return; for (uint32_t k = 0; k < 4; k++) if (float& s = field<float>(stock, STOCK_KEEPS + 4 * k); s > 0 && s < 60) s = on ? 10.f : .1f; }
bool bridge::wantsPacks(const char* file) { if (!file) return false; const char* n = file; for (const char* p = file; *p; p++) if (*p == '/' || *p == '\\') n = p + 1; const size_t l = strlen(n); return l > 15 && l < 24 && !_strnicmp(n, "rl_maker", 8) && !_stricmp(n + l - 7, "_pc.ipk"); }
static std::atomic<const char*> recapScene{nullptr}; // files are also opened from other threads
void bridge::recap(const char* scene) { recapScene = scene; }
namespace { GamePath* instead(GamePath* p, GamePath& room) {
  if (!swapFile || !p) return p;
  static const std::string RECAP = "cache/itf_cooked/pc/world/scorerecap/level/"; std::string asked = (p->folder && *p->folder ? *p->folder : "") + std::string(p->file), other; const char* scene = recapScene; // the game gives all levels it does not know the same dark one
  if (scene && asked == RECAP + "base/scorerecap.isc.ckd") { other = RECAP + scene + ".isc.ckd"; logf("score screen: %s", scene); } else other = swapFile(asked); if (other.empty()) return p;
  memset(&room, 0, sizeof room); room.id = 0xffffffff; setPath(room, other); return &room;
} }
void bridge::loadLevel(const std::string& path) {
  ours = true; playLoads = path.find("/le_play") != std::string::npos; lastCheckpoint = startPoint = 0; backHere = isLost = false; ducksThere = flewThere = false;
  if (void* game = *at<void**>(GAME)) (*reinterpret_cast<void(__thiscall***)(void*, GamePath*)>(game))[0x3c / 4](game, gamePath(path));
  ours = false;
}
void bridge::stayIn(const std::string& path) { if (path.empty()) recapScene = nullptr; stay = path; left = quit = false; }
void bridge::goals(int bronze, int silver, int gold, int teensies) { goal = {{bronze, silver, gold}, teensies}; pausedCount = false; countFrom = countTo = 0; }
static int freedTeensies() {
  void* s = *at<void**>(SESSION); s = s ? field<void*>(s, SESSION_LEVEL) : nullptr; uint8_t* all = s ? field<uint8_t*>(s, FREED_LIST) : nullptr; int freed = 0;
  for (uint32_t k = 0, n = all ? field<uint32_t>(s, FREED_COUNT) : 0; n <= 1000 && k < n; k++) freed += field<int>(all + k * FREED_SIZE, FREED_IS) != 0;
  return freed;
}
bridge::Haul bridge::haul() { // the game scrambles these numbers: each is kept as two lists that give it when combined
  constexpr uint32_t PLAYERS = 0x1c, LUMS = 0x20, LUMS_SIZE = 0x2c, MIXED = 8, KEY = 0xc; Haul h; h.freed = freedTeensies();
  void* s = *at<void**>(SESSION); uint8_t* all = s ? field<uint8_t*>(s, LUMS) : nullptr; const uint32_t n = all ? field<uint32_t>(s, PLAYERS) : 0; if (n > 16) return h;
  for (uint32_t k = 0; k < n; k++) { const uint32_t *mixed = field<uint32_t*>(all + k * LUMS_SIZE, MIXED), *key = field<uint32_t*>(all + k * LUMS_SIZE, KEY); if (!mixed || !key) continue; const int v = int(*mixed ^ *key); if (v > 0 && v < 1000000) h.lums += v; }
  return h;
}
bridge::Teensies bridge::teensies() {
  if (!ownCount() || !goal.teensies) return {};
  Teensies t; const DWORD now = GetTickCount(); t.show = pausedCount || (now >= countFrom && now < countTo);
  t.freed = freedTeensies(); return t;
}
bool bridge::gaveUp() { return quit; }
bridge::Exit bridge::exits() { // every exit has a part that runs the ending: it notes when a player set it off, and which step of the ending it is at
  constexpr uint32_t RITUAL = 0xdbc740, SET_OFF = 0x30, STEP = 0xc0; Exit e = Exit::None;
  for (auto& o : objects()) {
    if (o.kind != Kind::Actor) continue; uint32_t n = field<uint32_t>(o.at, PART_COUNT); void** parts = field<void**>(o.at, PART_LIST); if (!parts || n > 60) continue;
    for (uint32_t k = 0; k < n; k++) if (parts[k] && field<void*>(parts[k], 0) == at<void*>(RITUAL)) { if (field<uint32_t>(parts[k], SET_OFF) || field<uint32_t>(parts[k], STEP)) return Exit::Entered; e = Exit::Waiting; }
  }
  return e;
}
bool bridge::leftLevel() { bool l = left; left = false; return l; }
bool bridge::musicMuted() { char* sound = *at<char**>(0xee16a0); return sound && field<float>(sound, 0xe4) <= 0; }
float bridge::effectsVolume() { char* sound = *at<char**>(0xee16a0); float v = sound ? field<float>(sound, 0xe8) : 1.f; return v >= 0 && v <= 1 ? v : 1.f; }
void bridge::allowSaving(bool on) {
  if (saves && !on) worth = saveLoaded(); if (saves != on) logf("saving %s", on ? "on" : "off"); saves = on; if (diverted) return;
  static int before = -1; void* s = *at<void**>(SYSTEM); if (!s) return; int& flag = field<int>(s, MAY_SAVE); if (before < 0) before = flag; flag = on ? before : 0; // the game's own switch, which also keeps it from reading
}
bool bridge::saveLoaded() { void* g = *at<void**>(GAME); return g && field<int>(g, SAVE_LOADED); }
bool bridge::reloadSave() {
  if (saves || !diverted || !worth || !has(PLATFORM)) return false; void* p = *at<void**>(PLATFORM); if (!p) return false;
  const int ok = field<int(__fastcall*)(void*, int, int)>(field<void*>(p, 0), READ_SAVE)(p, 0, 0); logf("the save was read again: %d", ok); return ok & 0xff; // the game takes it over by itself, at the end of this frame
}
bridge::Title bridge::title() {
  void* g = *at<void**>(GAME); if (!g || !has(TITLE_TABLE) || !has(CONTINUE)) return Title::No; void* t = field<void*>(g, SCREEN); if (!t || field<void*>(t, 0) != at<void*>(TITLE_TABLE)) return Title::No;
  static int step = -1; if (field<int>(t, T_STEP) != step) logf("title screen: step %d", step = field<int>(t, T_STEP));
  if (saveLoaded()) return Title::Busy; if (!step) return Title::Press; if (field<int>(t, T_STARTING) || field<void*>(t, T_BOX) || field<int>(t, T_STEP) != 3 || !field<void*>(t, T_MENU)) return Title::Busy; return field<int>(t, T_HAS_SAVE) ? Title::Choice : Title::NoSave;
}
void bridge::pressContinue() { if (title() != Title::Choice) return; logf("continuing from the save"); at<void(__fastcall*)(void*, int)>(CONTINUE)(field<void*>(*at<void**>(GAME), SCREEN), 0); }

/** The live thing behind one of the game's handles, or null. */
static void* behind(uint32_t handle) {
  char* all = *at<char**>(HANDLES); if (!all || !handle) return nullptr; char* list = field<char*>(all, 0x2c + (handle & 15) * 0x50); if (!list) return nullptr;
  auto e = reinterpret_cast<uint32_t*>(list + (handle >> 4 & 0xfffff) * 8); return handle >> 24 == e[0] ? reinterpret_cast<void*>(e[1]) : nullptr;
}
static void* bodyOf(void* player) {
  uint32_t n = field<uint32_t>(player, P_BODY); if (n >= field<uint32_t>(player, P_BODIES)) return nullptr; uint32_t h = field<uint32_t>(player, P_OTHER_BODY);
  void* o = behind(h ? h : field<uint32_t>(field<char*>(player, P_BODY_LIST), n * BODY_SIZE + BODY_HANDLE)); return o && !(field<uint32_t>(o, OBJ_STATE) & 1) ? o : nullptr;
}
static void* playerAt(uint32_t n) { char* g = *at<char**>(GAME); return g && n < field<uint32_t>(g, G_PLAYERS) ? field<void**>(g, G_PLAYER_LIST)[n] : nullptr; }
/** The bodies of ghosts, which are nobody. */
static std::set<void*> phantoms() {
  std::set<void*> out; char* g = *at<char**>(GHOSTS); if (!g) return out;
  for (uint32_t k = 0, n = field<uint32_t>(g, G_SHOWN); k < n && n < 16; k++) if (void* p = playerAt(field<uint32_t>(field<char*>(g, G_SHOWN_LIST), k * 0x20 + 0x18))) if (void* o = bodyOf(p)) out.insert(o);
  return out;
}
/** The bodies of the people playing. */
static std::vector<void*> people() {
  std::vector<void*> out; char* g = *at<char**>(GAME); char* conf = g ? field<char*>(g, G_CONFIG) : nullptr; if (!conf) return out;
  for (uint32_t k = 0; k < field<uint32_t>(conf, C_PEOPLE) && k < 8; k++) if (void* p = playerAt(k); p && field<int>(p, P_JOINED) && field<uint32_t>(p, P_BODIES) && field<int>(p, P_KIND) != 2) if (void* o = bodyOf(p)) out.push_back(o);
  return out;
}
/** Every sound a character makes is started by one part of it, which first looks whether it may. Also steps and hits, which come with an effect. */
static void hushBody(void* o, bool on) {
  constexpr uint32_t SPEAKER = 0xd9e2a8, MAY = 0x158; static std::set<void*> hushed; // those we silenced: a part that is not ready yet looks the same
  const uint32_t n = field<uint32_t>(o, PART_COUNT); void** parts = field<void**>(o, PART_LIST); if (!parts || n > 64) return;
  for (uint32_t k = 0; k < n; k++) if (void* c = parts[k]; c && field<void*>(c, 0) == at<void*>(SPEAKER)) { int& may = field<int>(c, MAY); if (on && may) { may = 0; hushed.insert(c); } else if (!on && hushed.erase(c) && !may) may = 1; }
}
void bridge::hush(bool ghosts, bool players) { for (void* o : phantoms()) hushBody(o, ghosts); for (void* o : people()) hushBody(o, players); }
void bridge::park(Vec2 p) { for (void* o : people()) move(o, p, field<float>(o, OBJ_POS + 8), 0); }
std::vector<bridge::Runner> bridge::runners() {
  std::vector<Runner> out; char* g = *at<char**>(GAME); if (!g) return out; char* conf = field<char*>(g, G_CONFIG); if (!conf) return out;
  for (uint32_t k = 0; k < field<uint32_t>(conf, C_PEOPLE) && k < 8; k++) {
    void* p = playerAt(k); if (!p || !field<int>(p, P_JOINED) || !field<uint32_t>(p, P_BODIES) || field<int>(p, P_KIND) == 2) continue; void* o = bodyOf(p); if (!o || !(field<uint32_t>(o, OBJ_STATE) & 0x80)) continue; // 2: a ghost. 0x80: takes part
    void* a = at<void*(__thiscall*)(void*)>(ANIMATED)(o); if (!a) continue; uint32_t n = field<uint32_t>(a, A_KNOBS); auto list = field<uint32_t*>(a, A_KNOB_LIST); if (n > 127 || (n && !list)) continue;
    Runner r; r.who = int(k); r.costume = field<uint32_t>(p, P_COSTUME); Vec2 at = field<Vec2>(o, OBJ_POS), s = field<Vec2>(o, OBJ_SCALE); void* look = field<void*>(a, A_LOOK);
    r.pose = {at.x, at.y, field<float>(o, OBJ_POS + 8), field<float>(o, OBJ_ANGLE), s.x, s.y, !(look && field<int>(look, A_LOOKS_RIGHT)), field<uint32_t>(a, A_ACTION), {}};
    for (uint32_t i = 0; i < n; i++, list += 3) { r.knobs.push_back({list[1], list[0] != 0}); r.pose.knobs.push_back(list[2]); } out.push_back(std::move(r));
  }
  return out;
}
namespace {
/** Writes numbers the way the game keeps them in files. */
struct Big { std::string b; void u32(uint32_t v) { for (int k = 24; k >= 0; k -= 8) b += char(v >> k); } void f(float v) { uint32_t u; memcpy(&u, &v, 4); u32(u); } };
/** A track as one of the game's own ghost files. */
std::string ghostFile(const Track& t) {
  Big o; o.b += char(12); o.u32(*at<uint32_t*>(ENGINE_VERSION)); o.u32(0); o.u32(0); o.u32(0xffffffff); o.u32(0); // an empty path: folder, file, id, flags
  for (int k = 0; k < 5; k++) o.u32(0); for (int k = 0; k < 4; k++) o.u32(k ? 0xffffffff : t.costume); for (int k = 0; k < 3; k++) o.u32(0); o.b.resize(0x400);
  o.u32(1); o.u32(1); o.u32(uint32_t(t.poses.size())); o.u32(uint32_t(t.knobs.size())); for (auto& k : t.knobs) { o.u32(k.whole); o.u32(k.id); }
  const Pose60* was = nullptr; for (auto& p : t.poses) {
    bool all = !was; auto put = [&](bool changed, uint32_t bit, uint32_t& mask) { if (all || changed) mask |= bit; }; uint32_t mask = all ? 0x10 : 0, moved[4] = {};
    put(!all && p.flip != was->flip, 0x40, mask); put(!all && p.action != was->action, 0x200, mask); put(!all && p.x != was->x, 2, mask); put(!all && p.y != was->y, 4, mask); put(!all && p.z != was->z, 8, mask); put(!all && p.sx != was->sx, 0x80, mask); put(!all && p.sy != was->sy, 0x100, mask); put(!all && p.angle != was->angle, 0x20, mask);
    o.u32(mask); if (mask & 0x40) o.u32(!p.flip); if (mask & 0x200) o.u32(p.action); if (mask & 2) o.f(p.x); if (mask & 4) o.f(p.y); if (mask & 8) o.f(p.z); if (mask & 0x80) o.f(p.sx); if (mask & 0x100) o.f(p.sy); if (mask & 0x10) o.u32(0); if (mask & 0x20) o.f(p.angle);
    for (size_t k = 0; k < p.knobs.size(); k++) if (all || p.knobs[k] != was->knobs[k]) moved[k / 32] |= 1u << (k % 32);
    o.u32(moved[1]); o.u32(moved[0]); o.u32(moved[3]); o.u32(moved[2]); for (size_t k = 0; k < p.knobs.size(); k++) if (moved[k / 32] >> (k % 32) & 1) { float f; memcpy(&f, &p.knobs[k], 4); o.u32(t.knobs[k].whole || std::isfinite(f) ? p.knobs[k] : 0); } was = &p;
  }
  return std::move(o.b);
}
}
#ifdef EDITOR_TEST
void bridge::logHushed() { // who may be heard
  auto tell = [](void* o, const char* who) { uint32_t n = field<uint32_t>(o, PART_COUNT); void** parts = field<void**>(o, PART_LIST); int seen = 0; for (uint32_t k = 0; parts && k < n && n < 65; k++) if (parts[k] && field<void*>(parts[k], 0) == at<void*>(0xd9e2a8)) { seen++; logf("  %s at %.1f %.1f may be heard: %d", who, double(field<Vec2>(o, OBJ_POS).x), double(field<Vec2>(o, OBJ_POS).y), field<int>(parts[k], 0x158)); } if (!seen) logf("  %s has no sound part among %u", who, n); };
  for (void* o : phantoms()) tell(o, "ghost"); for (void* o : people()) tell(o, "player");
}
void bridge::logPhantoms() {
  char* g = *at<char**>(GHOSTS); if (!g) return logf("no ghosts"); uint32_t n = field<uint32_t>(g, G_TRACKS); logf("ghosts: recording %d, ready %p, loading %d, playing %d, frame %d, %u tracks, %u shown", field<int>(g, 0x138), field<void*>(g, G_READY), field<int>(g, G_LOADING), field<int>(g, 0x14c), field<int>(g, 0x330), n, field<uint32_t>(g, G_SHOWN));
  logf("  failed %d done %d version %d compressed %x size %x engine %x waiting %d", field<int>(g, 0x31c), field<int>(g, 0x318), field<uint8_t>(g, 0xd60), field<int>(g, 0xd8c), field<int>(g, 0xd90), *at<uint32_t*>(ENGINE_VERSION), field<int>(g, 0xda8));
  for (uint32_t k = 0; k < 8; k++) if (void* p = playerAt(k)) { void* o = bodyOf(p); std::string t; for (int i = 0; i < 0x90; i += 4) { char b[12]; snprintf(b, 12, " %x", field<uint32_t>(p, i)); t += b; } logf("  player %u body %p at %.2f %.2f z %.2f state %x:%s", k, o, o ? field<Vec2>(o, OBJ_POS).x : 0, o ? field<Vec2>(o, OBJ_POS).y : 0, o ? field<float>(o, OBJ_POS + 8) : 0, o ? field<uint32_t>(o, OBJ_STATE) : 0, t.c_str()); }
  for (uint32_t k = 0; k < n && k < 8; k++) { void* t = field<void**>(g, G_TRACK_LIST)[k]; logf("  track %u: %u frames, at %d, active %d, finished %d, started %d", k, field<uint32_t>(t, T_COUNT), field<int>(t, T_NOW), field<int>(t, 0x18), field<int>(t, 0x1c), field<int>(t, 0x20)); }
  for (void* o : phantoms()) { void* a = at<void*(__thiscall*)(void*)>(ANIMATED)(o); logf("  body at %.3f %.3f z %.2f state %x action %08x", field<Vec2>(o, OBJ_POS).x, field<Vec2>(o, OBJ_POS).y, field<float>(o, OBJ_POS + 8), field<uint32_t>(o, OBJ_STATE), a ? field<uint32_t>(a, A_ACTION) : 0); }
}
#endif
bool bridge::Phantoms::begin() { if (!ghosts()) return false; void* g = *at<void**>(GHOSTS); if (!g || !field<void*>(g, G_READY) || !end()) return false; at<void(__thiscall*)(void*, int)>(GHOST_START)(g, 0); return true; }
bool bridge::Phantoms::add(const Track& t) {
  if (!ghosts()) return false; void* g = *at<void**>(GHOSTS); if (!g || t.poses.empty()) return false; std::string f = ghostFile(t); GameString name{"", 1, 0, 0xffffff, 0};
  return at<int(__thiscall*)(void*, const void*, uint32_t, GameString*, int, int, int)>(GHOST_LOAD)(g, f.data(), uint32_t(f.size()), &name, 0, 1, 1) != 0; // it takes a copy
}
void bridge::Phantoms::show(int number, const Track& t, double when) {
  void* g = *at<void**>(GHOSTS); if (!g || number < 0 || uint32_t(number) >= field<uint32_t>(g, G_TRACKS)) return; void* track = field<void**>(g, G_TRACK_LIST)[number]; if (!track) return;
  uint32_t n = field<uint32_t>(track, T_COUNT); if (n != t.poses.size()) return; double whole = std::floor(std::max(0., when)); uint32_t k = whole >= n ? n : uint32_t(whole); field<uint32_t>(track, T_NOW) = std::min(k, n - 1); if (k >= n) return; // after the last one the game takes the character away
  auto* f = field<float**>(track, T_FRAMES)[k]; if (!f) return; const Pose60 &a = t.poses[k], &b = t.poses[std::min(k + 1, n - 1)]; float part = float(std::max(0., when) - whole); if (Vec2{b.x - a.x, b.y - a.y}.length() > 1.5f) part = 0; // it was put somewhere else
  f[0] = a.x + (b.x - a.x) * part; f[1] = a.y + (b.y - a.y) * part;
}
bool bridge::Phantoms::playing() { char* g = *at<char**>(GHOSTS); return g && field<int>(g, 0x14c); }
/** Dark Rayman is a ghost of a player too, taken down while it is shown. Nothing else in a level takes one down. Between two players he is gone for a moment. */
bool bridge::Phantoms::shadowed() { static DWORD last = 0; char* g = *at<char**>(GHOSTS); if (g && field<int>(g, 0x138)) last = std::max<DWORD>(1, GetTickCount()); else if (last && GetTickCount() - last > 2000) last = 0; return last; }
bool bridge::Phantoms::end() { void* g = *at<void**>(GHOSTS); if (!g || !ghosts()) return true; if (field<int>(g, G_LOADING)) return false; at<void(__thiscall*)(void*)>(GHOST_STOP)(g); at<void(__thiscall*)(void*)>(GHOST_FREE)(g); return true; }
/** The level's main scene. Loading screens live in a world of their own, far from the origin. */
static void* mainScene() {
  void* m = *at<void**>(WORLDS); if (!m) return nullptr;
  void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) {
    void* w = list[i];
    if ((field<uint32_t>(w, WORLD_FLAGS) & 1) && field<uint32_t>(w, WORLD_SCENE_COUNT) && fabsf(field<float>(w, WORLD_POS)) < 5000) return *field<void**>(w, WORLD_SCENES);
  }
  return nullptr;
}
static void collect(void* scene, void* piece, std::vector<bridge::Object>& out) {
  void** list = field<void**>(scene, SCENE_LIST);
  for (uint32_t i = 0, n = field<uint32_t>(scene, SCENE_COUNT); i < n; i++) {
    void* o = list[i]; int kind = field<int>(o, OBJ_KIND);
    if ((field<uint32_t>(o, OBJ_STATE) & STATE_REMOVED) || (kind != 2 && kind != 4)) continue;
    const char* name = field<const char*>(o, OBJ_NAME);
    out.push_back({o, bridge::Kind(kind), name ? name : "", field<Vec2>(o, OBJ_POS), field<float>(o, OBJ_POS + 8), field<float>(o, OBJ_ANGLE), field<Vec2>(o, OBJ_SCALE), field<int>(o, OBJ_FLIP) != 0, field<Vec2>(o, OBJ_LO), field<Vec2>(o, OBJ_HI), piece, (field<uint32_t>(o, OBJ_STATE) & 0x100) != 0});
  }
}
static std::vector<bridge::Object> gather(bool menus) {
  using namespace bridge;
  std::vector<Object> out; void* m = *at<void**>(WORLDS); if (!m) return out;
  void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) {
    void* w = list[i]; uint32_t flags = field<uint32_t>(w, WORLD_FLAGS); if (!(flags & 1)) continue;
    size_t before = out.size();
    for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) collect(s, s, out);
    // Menus and the HUD live in worlds of their own. Players sit in one marked with the second bit, levels in one that holds things of ours.
    bool level = flags & 2; for (size_t k = before; k < out.size() && !level; k++) level = out[k].name.rfind("le_", 0) == 0 || out[k].name.rfind("level_", 0) == 0;
    if (!level && !menus) out.resize(before);
  }
  if (auto not_here = phantoms(); !not_here.empty()) std::erase_if(out, [&](const Object& o) { return not_here.count(o.at) != 0; });
  // A sub-level's contents sit in a scene of its own: name the thing that holds that scene.
  std::map<void*, void*> holder;
  for (auto& o : out) if (field<void*>(o.at, 0) == at<void*>(SUB_SCENE_TABLE)) holder[field<void*>(o.at, SUB_SCENE)] = o.at;
  for (auto& o : out) { auto h = holder.find(o.piece); o.piece = h == holder.end() ? nullptr : h->second; }
  return out;
}
std::vector<bridge::Object> bridge::objects() { return gather(false); }
std::vector<bridge::Object> bridge::everything() { return gather(true); }
std::vector<void*> bridge::spawned(const std::string& begin) {
  std::vector<void*> all; void* m = *at<void**>(WORLDS); if (!m) return all; void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) if (void* w = list[i]) for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) for (uint32_t j = 0; j < field<uint32_t>(s, SCENE_COUNT); j++) { void* o = field<void**>(s, SCENE_LIST)[j]; const char* q = o ? field<const char*>(o, OBJ_NAME) : nullptr; if (q && !(field<uint32_t>(o, OBJ_STATE) & STATE_REMOVED) && !strncmp(q, begin.c_str(), begin.size())) all.push_back(o); }
  return all;
}
std::vector<std::pair<std::string, Vec2>> bridge::cast() {
  const auto ghosts = phantoms();
  static const std::set<std::string> OTHERS{"camera", "drcplayer", "scorelum", "prisonermedal", "trail_tiny", "dialogballoon_character"};
  std::vector<std::pair<std::string, Vec2>> out; void* m = *at<void**>(WORLDS); if (!m) return out; void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) {
    void* w = list[i]; if ((field<uint32_t>(w, WORLD_FLAGS) & 3) != 3) continue; std::vector<Object> in;
    for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) collect(s, s, in);
    for (auto& o : in) if (o.kind == Kind::Actor && !ghosts.count(o.at) && !OTHERS.count(o.name) && o.name.rfind("le_", 0) && o.name.rfind("scorehud_", 0) && field<void*>(o.at, 0) != at<void*>(SUB_SCENE_TABLE)) out.push_back({o.name, o.pos});
  }
  return out;
}
bool bridge::setPicture(void* object, unsigned which) { // the game's own way to change it, which also looks whether there is one
  constexpr uint32_t PICTURE = 0x7b48a9ae, SHOW = 0x5dd850; void** parts = field<void**>(object, PART_LIST); const uint32_t n = field<uint32_t>(object, PART_COUNT); if (!parts || n > 64) return false;
  for (uint32_t k = 0; k < n; k++) if (parts[k] && (*reinterpret_cast<bool(__thiscall***)(void*, uint32_t)>(parts[k]))[1](parts[k], PICTURE)) return at<int(__thiscall*)(void*, uint32_t)>(SHOW)(parts[k], which) != 0;
  return false;
}
int bridge::rankZone(void* object, unsigned rank) {
  constexpr uint32_t MURPHY_ZONE = 0xa38389f8, ZONE_RANK = 0x50, ZONE_DONE = 0x190; void** parts = field<void**>(object, PART_LIST); const uint32_t n = field<uint32_t>(object, PART_COUNT); if (!parts || n > 64) return -1;
  for (uint32_t k = 0; k < n; k++) if (parts[k] && (*reinterpret_cast<bool(__thiscall***)(void*, uint32_t)>(parts[k]))[1](parts[k], MURPHY_ZONE)) { field<uint32_t>(parts[k], ZONE_RANK) = rank; return field<int>(parts[k], ZONE_DONE); }
  return -1;
}
#ifdef EDITOR_TEST
static void(__thiscall* gameEvent)(void*, void*) = nullptr; static void __fastcall onGameEvent(void* g, int, void* e) { for (uint32_t c : {0xac63a7a3u, 0xf9ad72c0u}) if ((*reinterpret_cast<bool(__thiscall***)(void*, uint32_t)>(e))[1](e, c)) logf("the game hears %x: %d", c, field<int>(e, 12)); gameEvent(g, e); }
void bridge::tryForm(int n) { static bool set = false; if (!set) { set = true; hook(0xd98b48, 0x5d26b0, gameEvent, reinterpret_cast<decltype(gameEvent)>(onGameEvent)); } if (n >= 0) at<void(__thiscall*)(void*, int)>(0x5c4940)(*at<void**>(GAME), n); }
void bridge::tellForms() {
  char* g = *at<char**>(GAME); if (!g) return; const uint32_t n = field<uint32_t>(g, 0x170); void** list = field<void**>(g, 0x16c); logf("%u forms", n);
  for (uint32_t k = 0; k < n && k < 8; k++) if (list[k]) logf("  form %d: on %d, waiting %d, vt %x", field<int>(list[k], 4), field<int>(list[k], 8), field<int>(list[k], 0x18), field<uint32_t>(list[k], 0));
  { void* m = *at<void**>(WORLDS); void** wl = field<void**>(m, 4); for (uint32_t i = 0; i < field<uint32_t>(m, 8); i++) if (void* w = wl[i]) for (uint32_t j = 0; j < field<uint32_t>(w, WORLD_SCENE_COUNT); j++) if (void* s = field<void**>(w, WORLD_SCENES)[j]) { uint32_t* q = &field<uint32_t>(s, 0x150); logf("  world %u scene %u: %x %x | %x %x %x %x %x %x", i, j, q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7]); if (q[4] && q[4] < 9 && q[5] > 0x10000) if (uint32_t* c = reinterpret_cast<uint32_t**>(q[5])[0]) logf("    config %x, forms %u", uint32_t(c[0] - uint32_t(uintptr_t(at<void*>(0xdfbc84))) + 0xdfbc84), c[0x9c / 4]); } }
  if (void* p = playerAt(0)) { logf("  player 1 is in %d", field<int>(p, 0x48)); char* b = field<char*>(p, P_BODY_LIST); for (uint32_t k = 0; k < field<uint32_t>(p, P_BODIES) && k < 40; k++) { char* e = b + k * BODY_SIZE; const uint32_t m = field<uint32_t>(e, 4); logf("  body %u: %u modes, first %d, handle %x, playable %d, 24 %x, 28 %d, 0c %x 10 %x 18 %x 20 %x", k, m, m ? field<int*>(e, 8)[0] : -9, field<uint32_t>(e, 0x14), field<int>(e, 0x1c), field<uint32_t>(e, 0x24), field<int>(e, 0x28), field<uint32_t>(e, 0xc), field<uint32_t>(e, 0x10), field<uint32_t>(e, 0x18), field<uint32_t>(e, 0x20)); } }
}
#endif
void bridge::murphyLeaves() {
  constexpr uint32_t HELPER = 0xe44, NEEDED = 0xe50, DROPS_OUT = 0xe68; static int needed = 0; char* game = *at<char**>(GAME); if (!game) return;
  const int now = field<int>(game, NEEDED); const bool go = needed && !now && field<int>(game, HELPER) != -1; needed = now; if (go && has(MURPHY_OFF)) { field<int>(game, DROPS_OUT) = 1; at<void(__thiscall*)(void*)>(MURPHY_OFF)(game); logf("Murphy leaves"); } // as when the player who is Murphy stops: he says goodbye
}
std::vector<Vec2> bridge::joined() {
  std::vector<Vec2> out; for (uint32_t k = 0; k < 8; k++) if (void* p = playerAt(k); p && field<int>(p, P_JOINED) && field<uint32_t>(p, P_BODIES) && field<int>(p, P_KIND) != 2) if (void* o = bodyOf(p); o && (field<uint32_t>(o, OBJ_STATE) & 0x80)) { const char* name = field<const char*>(o, OBJ_NAME); if (!name || strcmp(name, "drcplayer")) out.push_back(field<Vec2>(o, OBJ_POS)); } return out; // drcplayer: Murphy
}
std::vector<Vec2> bridge::players() { std::vector<Vec2> out; for (auto& [name, at] : cast()) if (name.rfind("death_fx", 0)) out.push_back(at); return out; }
// The game's music player knows one set of tunes per slot, the one that came last.
constexpr uint32_t MUSIC_NEWS_SLOT = 0xd960fc, MUSIC_NEWS = 0x5a0810, TAKE_SET = 0x5a0a60, HAS_TUNE = 0x91c350, MUSIC_SETS = 0x5c, MUSIC_RANK = 0x1c4, SET_SLOT = 0x58, SET_OF_PART = 0x14, SET_PART_TABLE = 0xde8d80, SET_TUNES = 0x4c, TUNES_ROOT = 0x24, TUNE_KIND = 4;
constexpr unsigned PLAY_TUNE = 0x8964ecd0, STOP_TUNE = 0x88670d2a;
static std::vector<SongSpot> spots; static void(__fastcall* musicNews)(void*, int, int*);
#ifdef EDITOR_TEST
static char* musicMan;
#endif
static void* setOf(void* actor) {
  void** parts = field<void**>(actor, PART_LIST); uint32_t n = field<uint32_t>(actor, PART_COUNT);
  for (uint32_t k = 0; parts && k < n && k < 60; k++) if (parts[k] && field<void*>(parts[k], 0) == at<void*>(SET_PART_TABLE)) return field<void*>(parts[k], SET_OF_PART);
  return nullptr;
}
// A tune that plays once is told to go on.
static void goOn(void* set, unsigned tune, unsigned at) {
  char* all = field<char*>(set, SET_TUNES); if (!all || !at) return; char *n = field<char*>(all, TUNES_ROOT), *hit = nullptr; for (int k = 0; n && k < 64; k++) if (field<unsigned>(n, 16) < tune) n = field<char*>(n, 4); else hit = n, n = field<char*>(n, 0);
  char* own = hit && field<unsigned>(hit, 16) == tune ? field<char*>(hit, 20) : nullptr; if (char* t = own ? field<char*>(own, TUNE_KIND) : nullptr; t && field<unsigned>(t, at) == 0) field<unsigned>(t, at) = 1;
}
static void __fastcall onMusicNews(void* man, int e, int* v) {
#ifdef EDITOR_TEST
  musicMan = static_cast<char*>(man);
#endif
  using Is = bool(__fastcall*)(int*, int, unsigned); auto is = [&](unsigned id) { return (*reinterpret_cast<Is**>(v))[1](v, 0, id); };
  const bool play = !spots.empty() && is(PLAY_TUNE), stop = !play && !spots.empty() && is(STOP_TUNE); if (!play && !stop) { musicNews(man, e, v); return; }
  auto all = bridge::objects(); auto named = [&](const std::string& n) -> const bridge::Object* { if (!n.empty()) for (auto& o : all) if (o.name == n) return &o; return nullptr; };
  bool here = false; for (auto& s : spots) here = here || named(s.set); if (!here) { musicNews(man, e, v); return; } // some other level by now
  if (int slot = v[4]; play && slot >= 0 && slot < 3) if (void* now = field<void*>(man, MUSIC_SETS + uint32_t(slot) * 4)) {
    auto who = bridge::joined(); float best = 1e30f; void* to = nullptr; const SongSpot* by = nullptr; // several sets can have a tune of this name: the smallest place with a player in it counts
    for (auto& s : spots) {
      auto *o = named(s.name), *t = named(s.set); void* set = o && t ? setOf(t->at) : nullptr; if (!set || field<int>(set, SET_SLOT) != slot || (s.tune && unsigned(v[5]) != SONG_CARRIER) || !reinterpret_cast<int(__fastcall*)(void*, int, int)>(at<void*>(HAS_TUNE))(set, 0, s.tune ? int(s.tune) : v[5])) continue;
      float away = 1e9f; for (Vec2 p : who) away = std::min(away, std::max(std::fabs(p.x - o->pos.x) / std::max(.1f, s.half.x), std::fabs(p.y - o->pos.y) / std::max(.1f, s.half.y)));
      if (float score = (away < 1.8f ? 0 : 1e6f * away) + s.half.x * s.half.y; score < best) best = score, to = set, by = &s;
    }
    if (to && to != now) reinterpret_cast<void(__fastcall*)(void*, int, void*)>(at<void*>(TAKE_SET))(man, 0, to);
    if (by && by->tune) { goOn(to, by->tune, by->once); const int was = v[5], loud = v[8];
#ifdef EDITOR_TEST
      logf("song %08x at %.0f in place of %08x, set %s", by->tune, double(by->loud), unsigned(was), to == now ? "is there" : "changed");
#endif
      v[5] = int(by->tune); reinterpret_cast<float&>(v[8]) = by->loud; int a = v[15], b = v[16]; v[15] = v[16] = 0; field<int>(man, MUSIC_RANK) = 0; musicNews(man, e, v); v[5] = was; v[8] = loud; v[15] = a; v[16] = b; return; }
  }
  // Tunes have ranks, made for the level they are from. Here the last one that is asked for always wins.
  if (play) { int a = v[15], b = v[16]; v[15] = v[16] = 0; field<int>(man, MUSIC_RANK) = 0; musicNews(man, e, v); v[15] = a; v[16] = b; } else { int a = v[7]; v[7] = 0; musicNews(man, e, v); v[7] = a; }
}
void bridge::songs(std::vector<SongSpot> all) { static bool once, fine; if (!all.empty() && !once) { once = true; fine = hook(MUSIC_NEWS_SLOT, MUSIC_NEWS, musicNews, onMusicNews); if (!fine) logf("only one set of songs a level"); } spots = std::move(all); }
#ifdef EDITOR_TEST
/** Which archive the game takes a file from, asked of its own search, and the order it goes through those of the highest rank. */
void bridge::whose(const std::string& file) {
  char* all = *at<char**>(0xe461a8); char *end = all + 4 + 0x18, *n = field<char*>(all, 4 + 0x1c); GamePath* p = gamePath(file); void* got = reinterpret_cast<void*(__thiscall*)(void*, GamePath*)>(exe() + 0x4f3570 - BASE)(all, p); void* from = got ? field<void*>(got, 0xb8) : nullptr;
  logf("WHOSE %s: %p rank %d", file.c_str(), got, got ? field<int>(got, 0xd8) : -1); for (int k = 0; n != end && k < 30; k++) { char* a = field<char*>(n, 0xa0); logf("  %d %s id %08x rank %d%s%s", k, n + 0x10, field<uint32_t>(n, 0x94), field<int>(a, 0x40), reinterpret_cast<int(__thiscall*)(void*, GamePath*)>(exe() + 0x8b0c40 - BASE)(a, p) ? " HAS IT" : "", a == from ? " <- TAKEN" : ""); n = reinterpret_cast<char*(__cdecl*)(char*)>(exe() + 0x4e8da0 - BASE)(n); }
}
void bridge::nodes() { void* m = *at<void**>(WORLDS); void** list = field<void**>(m, 4); for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) { void* w = list[i]; if ((field<uint32_t>(w, WORLD_FLAGS) & 3) != 3) continue; std::vector<Object> in; for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) collect(s, s, in);
  for (auto& o : in) if (o.name == "le_door_node" || o.name == "le_door_painting") { std::string t; uint32_t c = field<uint32_t>(o.at, 0x21c); void** parts = field<void**>(o.at, 0x220); for (uint32_t k = 0; k < c && k < 40 && parts; k++) { char b[32]; snprintf(b, sizeof b, " %x", parts[k] ? unsigned(field<uint8_t*>(parts[k], 0) - exe() + BASE) : 0); t += b; } logf("parts of %s kind %d count %u:%s", o.name.c_str(), int(o.kind), c, t.c_str()); }
  for (auto& o : in) { if (o.kind != Kind::Actor) continue; uint32_t c = field<uint32_t>(o.at, 0x21c); void** parts = field<void**>(o.at, 0x220); if (c > 60 || !parts) continue; for (uint32_t k = 0; k < c; k++) if (parts[k] && field<void*>(parts[k], 0) == at<void*>(0xdb47a8)) { char* p = (char*)parts[k]; auto u = [&](int j) { return field<uint32_t>(p, j * 4); }; logf("node %s at %.1f %.1f world %d flags %x/%x focus %x skip %x id %08x zone %p enter %x", o.name.c_str(), o.pos.x, o.pos.y, i, u(8), u(9), u(11), u(0x9a), u(0x3e), (void*)u(5), u(0x4c)); if (u(5)) logf("   detector count %u, 40 %x handle0 %x state0 %x", field<uint32_t>((void*)u(5), 0x14), u(0x10), u(0x87), u(0x77)); } } } }
void bridge::logCast() { void* m = *at<void**>(WORLDS); void** list = field<void**>(m, 4); for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) { void* w = list[i]; if ((field<uint32_t>(w, WORLD_FLAGS) & 3) != 3) continue; std::vector<Object> in; for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) collect(s, s, in); for (auto& o : in) logf("cast kind %d '%s' at %.2f %.2f", int(o.kind), o.name.c_str(), double(o.pos.x), double(o.pos.y)); } }
// Logs every music event that reaches the game's music player.
using MusicEvent = void(__fastcall*)(char*, int, int*); static MusicEvent musicWas; static int musicLast[17];
static void __fastcall musicSeen(char* m, int e, int* v) {
  using Is = bool(__fastcall*)(int*, int, unsigned); auto is = [&](unsigned id) { return (*reinterpret_cast<Is**>(v))[1](v, 0, id); };
  char* conf = *at<char**>(0xee16a0); int k = v[4]; bool play = is(0x8964ecd0), stop = is(0x88670d2a);
  musicMan = m; if (play || stop) logf("music %s: slot %d (none is %d) tune %08x volume %.1f priority %d now %d, sound on %d, player %d", play ? "play" : "stop", k, *at<int*>(0xe460c8), unsigned(v[5]), double(*reinterpret_cast<float*>(v + 8)), v[play ? 15 : 7], *reinterpret_cast<int*>(m + 0x1c4), *reinterpret_cast<int*>(conf + 0x144), k >= 0 && k < 16 ? *reinterpret_cast<int*>(m + 0x5c + k * 4) : -1);
  if (play) { logf("  delay %.2f", double(*reinterpret_cast<float*>(v + 14))); std::copy(v, v + 17, musicLast); }
  musicWas(m, e, v);
}
static void musicPlayers(char** node, int deep) {
  if (!node || deep > 12 || IsBadReadPtr(node, 24)) return; musicPlayers(reinterpret_cast<char**>(node[0]), deep + 1);
  if (char* p = node[5]; p && !IsBadReadPtr(p, 0x890)) { auto i = [&](int o) { return *reinterpret_cast<int*>(p + o); }; auto f = [&](int o) { return double(*reinterpret_cast<float*>(p + o)); };
    logf("  player: slot %d state %d tune %08x next %08x volume %.1f out %.1f fade %.2f %.2f %.2f stopped %d parts %d", i(0x870), i(0x14), unsigned(i(0x410)), unsigned(i(0x420)), f(4), f(0xc), f(0x20), f(0x28), f(0x2c), i(0x444), i(8)); }
  musicPlayers(reinterpret_cast<char**>(node[1]), deep + 1);
}
void bridge::musicState() { if (musicMan) { logf("music players, sound paused flags %x %x", *reinterpret_cast<int*>(*at<char**>(0xee16a0) + 0x148), *reinterpret_cast<int*>(*at<char**>(0xee16a0) + 0x150)); musicPlayers(*reinterpret_cast<char***>(musicMan + 0x20), 0); } }
/** Volume of music for this run of the game, 0 to 1. */
void bridge::musicVolume(float v) { *reinterpret_cast<float*>(*at<char**>(0xee16a0) + 0xe4) = v; }
void bridge::musicAgain() { if (musicMan) musicSeen(musicMan, 0, musicLast); }
void bridge::watchMusic() { if (!musicWas) logf("music watched %d", hook(0xd960fc, 0x5a0810, musicWas, &musicSeen)); }
void bridge::speed(float s) { slowest = s; }
std::string bridge::views() {
  std::string t; char b[120]; uint32_t n = *at<uint32_t*>(VIEW_COUNT); void** list = *at<void***>(VIEW_LIST);
  for (uint32_t i = 0; i < n; i++) { void* v = field<void*>(list[i], 4); snprintf(b, sizeof b, " [%d %x %.0f,%.0f]", field<int>(list[i], 0xc), v ? field<uint32_t>(v, 8) : 0, v ? field<float>(v, VIEW_POS) : 0, v ? field<float>(v, VIEW_POS + 4) : 0); t += b; }
  return t;
}
void* bridge::anything(const char* name) {
  void* m = *at<void**>(WORLDS); if (!m) return nullptr; void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) { void* w = list[i]; for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) if (void* s = field<void**>(w, WORLD_SCENES)[k]) for (uint32_t j = 0; j < field<uint32_t>(s, SCENE_COUNT); j++) { void* o = field<void**>(s, SCENE_LIST)[j]; const char* q = field<const char*>(o, OBJ_NAME); if (q && !strcmp(q, name)) return o; } }
  return nullptr;
}
std::string bridge::worlds() {
  std::string t; char b[200]; void* m = *at<void**>(WORLDS); if (!m) return "none";
  void** list = field<void**>(m, 4);
  for (uint32_t i = 0, n = field<uint32_t>(m, 8); i < n; i++) {
    void* w = list[i]; snprintf(b, sizeof b, " [%p flags %x pos %g,%g:", w, field<uint32_t>(w, WORLD_FLAGS), field<float>(w, WORLD_POS), field<float>(w, WORLD_POS + 4)); t += b;
    for (uint32_t k = 0; k < field<uint32_t>(w, WORLD_SCENE_COUNT); k++) { void* s = field<void**>(w, WORLD_SCENES)[k]; if (!s) continue; snprintf(b, sizeof b, " %x=%u", field<uint32_t>(s, 4), field<uint32_t>(s, SCENE_COUNT)); t += b; }
    t += "]";
  }
  return t;
}
#endif
void bridge::move(void* o, Vec2 p, float z, float angle) { float v[3] = {p.x, p.y, z}; at<void(__thiscall*)(void*, float, float*)>(MOVE)(o, angle, v); }
void bridge::banish(void* o, bool away) {
  constexpr uint32_t BIND = 0x29c, FROM_FILE = 84, NOW = 96; constexpr float FAR_OFF = 20000; const bool actor = Kind(field<int>(o, OBJ_KIND)) == Kind::Actor;
  void* b = actor ? field<void*>(o, BIND) : nullptr; if (actor && !b) return; const Vec2 at = field<Vec2>(o, OBJ_POS);
  // While its parent stands still the game does not look at that place again, so it is moved by hand too. A restart puts back some of it: the place, or only the ground within the small scene that carries it.
  if (const float by = ((away ? -1.f : 0.f) - std::round(at.y / FAR_OFF)) * FAR_OFF; by != 0) move(o, {at.x, at.y + by}, field<float>(o, OBJ_POS + 8), field<float>(o, OBJ_ANGLE));
  if (b) { const float y = field<Vec2>(b, FROM_FILE).y - (away ? FAR_OFF : 0); if (float& now = field<Vec2>(b, NOW).y; now != y) now = y; }
}
void bridge::setScale(void* o, Vec2 s) { at<void(__thiscall*)(void*, Vec2*)>(SET_SCALE)(o, &s); }
void bridge::setFlip(void* o, bool f) { at<void(__thiscall*)(void*, int)>(SET_FLIP)(o, f); }
void bridge::remove(void* o) {
  if (field<void*>(o, 0) != at<void*>(SUB_SCENE_TABLE)) for (auto& e : objects()) for (uint32_t k = 0; e.kind == Kind::Actor && k < field<uint32_t>(e.at, PART_COUNT); k++) {
    void* c = field<void**>(e.at, PART_LIST)[k]; if (!c || field<void*>(c, 0) != at<void*>(HOLDER)) continue;
    for (auto& [count, size] : HELD) for (uint32_t i = 0, n = field<uint32_t>(c, count); n <= 1000 && i < n; i++) if (auto* list = field<uint8_t*>(c, count + 4); list && field<void*>(list, i * size) == o) stale.insert({c, o});
  }
  at<void(__thiscall*)(void*)>(REMOVE)(o); }
void* bridge::spawn(const std::string& path) {
  void *worlds = *at<void**>(WORLDS), *scene = mainScene(); if (!worlds || !scene) return nullptr;
  alignas(16) uint8_t info[0x200] = {};
  at<void(__thiscall*)(void*)>(SPAWN_INFO)(info);
  at<void(__thiscall*)(void*, GamePath*)>(COPY_PATH)(info + 0xb8, gamePath(path));
  field<uint32_t>(info, 0x14c) = field<uint32_t>(scene, 4); field<uint32_t>(info, 0x16c) |= 2;
  return at<void*(__thiscall*)(void*, void*, int)>(SPAWN)(worlds, info, 0);
}

std::vector<bridge::Ground> bridge::grounds() {
  std::vector<Ground> out;
  for (void* f : live) {
    uint32_t n = field<uint32_t>(f, POINT_COUNT); auto* list = field<uint8_t*>(f, POINT_LIST);
    if (!list || n < 2 || n > 4096) continue;
    Ground g{f, field<int>(f, LOOP) != 0, field<Vec2>(f, POSITION), std::vector<Vec2>(n)};
    for (uint32_t i = 0; i < n; i++) g.points[i] = *reinterpret_cast<Vec2*>(list + i * POINT_SIZE + POINT_POS);
    out.push_back(std::move(g));
  }
  return out;
}
bool bridge::reshape(void* f, std::vector<Vec2> p, bool closed) {
  if (!live.count(f) || p.size() < 2) return false;
  if (closed) { float area = 0; for (size_t i = 0; i < p.size(); i++) { Vec2 a = p[i], b = p[(i + 1) % p.size()]; area += a.x * b.y - b.x * a.y; } if (area > 0) std::reverse(p.begin(), p.end()); offLine(p.size(), [&](size_t k) -> Vec2& { return p[k]; }); p.push_back(p[0]); }
  Vec2 o = p[0]; for (size_t i = 0; i + 1 < p.size(); i++) if ((p[i + 1] - p[i]).length() < .01f) return false;
  if (field<uint32_t>(f, POINT_COUNT) != p.size()) return false;
  const float turn = std::fabs(field<float>(f, OBJ_ANGLE)) > 3 ? 3.14159265f : 0; move(f, o, field<float>(f, OBJ_POS + 8), turn); // pennants are turned around
  for (Vec2& q : p) q = turn ? o - q : q - o;
  return setPoints(f, p);
}
/** The shape the game draws for a piece, in the piece's own metres. It gives the shape to the graphics card and forgets it, so it is read back from there, once for each shape. */
struct Skin { struct Corner { Vec2 at, uv; }; struct Part { std::string texture; std::vector<Corner> all; }; std::vector<Part> parts; uint64_t of = 0; };
static std::map<void*, Skin> skins;
static uint8_t* cardBuffer(uint8_t* p, uint32_t at_) { auto* b = field<uint8_t*>(p, at_); return readable(b, 4) && readable(field<void*>(b, 0), 64) && code(field<void**>(b, 0)[0]) ? b : nullptr; }
static void readSkin(uint8_t* mesh, Skin& out) {
  constexpr uint32_t PARTS = 0x68, PART_N = 0x74, PART_SIZE = 0x20, STUFF = 0x7c, STUFF_SIZE = 0x13c, CORNERS = 0x8c; // a part: its list of corner numbers, then which stuff it is made of
  auto* v = field<uint8_t*>(mesh, CORNERS); auto* part = field<uint8_t*>(mesh, PARTS); auto* stuff = field<uint8_t*>(mesh, STUFF); const uint32_t n = field<uint32_t>(mesh, PART_N); if (!n || n > 64 || !readable(v, 16) || !readable(part, n * PART_SIZE)) return;
  const uint32_t many = field<uint32_t>(v, 4), wide = field<uint32_t>(v, 8); auto* vb = reinterpret_cast<IDirect3DVertexBuffer9*>(cardBuffer(v, 12)); D3DVERTEXBUFFER_DESC d{}; void* got = nullptr;
  if (!vb || !many || many > 65536 || wide < 24 || wide > 128 || FAILED(vb->GetDesc(&d)) || d.Type != D3DRTYPE_VERTEXBUFFER || d.Size < many * wide || FAILED(vb->Lock(0, 0, &got, D3DLOCK_READONLY))) return;
  std::vector<Skin::Corner> c(many); for (uint32_t k = 0; k < many; k++) { auto* p = static_cast<uint8_t*>(got) + k * wide; c[k] = {*reinterpret_cast<Vec2*>(p), *reinterpret_cast<Vec2*>(p + 16)}; } vb->Unlock();
  for (uint32_t k = 0; k < n; k++) {
    auto* one = part + k * PART_SIZE; auto* i = field<uint8_t*>(one, 0); if (!readable(i, 8)) continue; auto* ib = reinterpret_cast<IDirect3DIndexBuffer9*>(cardBuffer(i, 4)); D3DINDEXBUFFER_DESC e{}; if (!ib || FAILED(ib->GetDesc(&e)) || e.Type != D3DRTYPE_INDEXBUFFER || FAILED(ib->Lock(0, 0, &got, D3DLOCK_READONLY))) continue;
    Skin::Part p; auto* id = static_cast<uint16_t*>(got); for (uint32_t j = 0; j + 2 < std::min(field<uint32_t>(i, 0), e.Size / 2); j += 3) if (id[j] < many && id[j + 1] < many && id[j + 2] < many) for (int q : {0, 1, 2}) p.all.push_back(c[id[j + uint32_t(q)]]); ib->Unlock();
    if (const uint32_t which = field<uint32_t>(one, 4); which < 64 && readable(stuff + which * STUFF_SIZE, 4)) if (auto* t = field<uint8_t*>(stuff, which * STUFF_SIZE); readable(t, 4 + sizeof(GamePath))) { auto* path = reinterpret_cast<GamePath*>(t + 4); const size_t l = strnlen(path->file, sizeof path->file); if (l > 4 && l < 0x80 && !strcmp(path->file + l - 4, ".tga") && readable(path->folder, 4) && *path->folder && readable(reinterpret_cast<void*>(uintptr_t(*path->folder) & ~3u), 4)) p.texture = std::string(*path->folder, strnlen(*path->folder, 200)) + path->file; }
    out.parts.push_back(std::move(p));
  }
}
int bridge::covers(void* f, Vec2 w, float reach, bool (*solid)(const std::string&, Vec2)) {
  constexpr uint32_t MESHES[] = {0x40c, 0x410}, BOX = 0x50; // the one that sways, the one that does not
  if (!live.count(f)) return -1; uint64_t of = 1469598103934665603ull; auto mix = [&](uint32_t v) { of = (of ^ v) * 1099511628211ull; }; bool any = false, in = false;
  for (uint32_t k : MESHES) { auto* m = field<uint8_t*>(f, k); mix(uint32_t(uintptr_t(m))); if (!readable(m, 0x120)) continue; any = true; const Vec2 lo = field<Vec2>(m, BOX), hi = field<Vec2>(m, BOX + 8); in |= w.x > lo.x - reach && w.y > lo.y - reach && w.x < hi.x + reach && w.y < hi.y + reach; mix(uint32_t(int((hi.x - lo.x) * 50))); mix(uint32_t(int((hi.y - lo.y) * 50))); if (auto* v = field<uint8_t*>(m, 0x8c); readable(v, 16)) { mix(field<uint32_t>(v, 4)); mix(field<uint32_t>(v, 12)); } }
  if (!any) return -1; if (!in) return 0;
  for (uint32_t k = 0, n = field<uint32_t>(f, POINT_COUNT); k < n && n < 4096; k++) { const uint32_t* q = reinterpret_cast<uint32_t*>(field<uint8_t*>(f, POINT_LIST) + k * POINT_SIZE + POINT_POS); mix(q[0]); mix(q[1]); }
  if (skins.size() > 400) skins.clear(); Skin& s = skins[f]; if (s.of != of) { s = {}; s.of = of; for (uint32_t k : MESHES) if (auto* m = field<uint8_t*>(f, k); readable(m, 0x120)) readSkin(m, s); }
  if (s.parts.empty()) return -1; const Vec2 k = field<Vec2>(f, OBJ_SCALE); if (std::fabs(k.x) < 1e-4f || std::fabs(k.y) < 1e-4f) return -1; const float r = reach * .7f;
  for (Vec2 o : {Vec2{}, Vec2{r, r}, Vec2{-r, r}, Vec2{r, -r}, Vec2{-r, -r}}) {
    Vec2 q = (w + o - field<Vec2>(f, OBJ_POS)).turned(-field<float>(f, OBJ_ANGLE)); q = {q.x / k.x, q.y / k.y};
    for (auto& p : s.parts) for (size_t j = 0; j + 2 < p.all.size(); j += 3) {
      const auto &a = p.all[j], &b = p.all[j + 1], &c = p.all[j + 2]; auto side = [](Vec2 g, Vec2 h, Vec2 t) { return (h.x - g.x) * (t.y - g.y) - (h.y - g.y) * (t.x - g.x); }; const float all = side(a.at, b.at, c.at); if (std::fabs(all) < 1e-7f) continue;
      const float x = side(b.at, c.at, q) / all, y = side(c.at, a.at, q) / all, z = 1 - x - y; if (x < 0 || y < 0 || z < 0) continue;
      if (p.texture.empty() || solid(p.texture, a.uv * x + b.uv * y + c.uv * z)) return 1;
    }
  }
  return 0;
}
void bridge::moveDepth(void* o, float z) { move(o, field<Vec2>(o, OBJ_POS), z, field<float>(o, OBJ_ANGLE)); }
bool bridge::setPoints(void* f, const std::vector<Vec2>& p) {
  if (!live.count(f) || field<uint32_t>(f, POINT_COUNT) != p.size()) return false;
  auto* list = field<uint8_t*>(f, POINT_LIST);
  for (size_t i = 0; i < p.size(); i++) *reinterpret_cast<Vec2*>(list + i * POINT_SIZE + POINT_POS) = p[i];
  at<void(__thiscall*)(void*, int)>(FRIEZE_REBUILD)(f, 0);
  return true;
}
