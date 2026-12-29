// Ways into the editor from the game itself: a button in its pause menus and a painting in the gallery.
#pragma once
#include <string>
#include <utility>
#include "geom.h"
#include "value.h"

// The painting is switched off: its look is to be redone. Build with -DEDITOR_PAINTING to hang it, as mod/test/doors.mjs does.
#ifdef EDITOR_PAINTING
constexpr bool PAINTING = true;
#else
constexpr bool PAINTING = false;
#endif

class Doors {
public:
  /** Call before the game loads its menus. */
  static void install(const std::wstring& gameFolder);
  /** Once per frame while the editor is closed. Hangs the painting when the gallery has loaded. */
  void frame();
  /** True once after the button in a pause menu was pressed. */
  bool pressed();
  /** True once after a player jumped into the painting. */
  bool entered();
  /** Adds the button above the last one of a stock pause menu. False if it does not look as expected. */
  static bool addButton(Value& menu);
  static constexpr const char* BUTTON = "itemLevelEditor";

private:
  unsigned seen_ = 0; int wait_ = 0; bool hung_ = false, moves_ = false;
};
