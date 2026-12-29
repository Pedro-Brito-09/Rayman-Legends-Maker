// Ready-made looks for a new level. Names refer to the main palette, music to songs.h.
#pragma once
#include <cstdint>
struct Theme { const char *name, *ground, *wall, *scenery, *second, *music; uint32_t sky, light; };
constexpr Theme THEMES[] = {
  {"Enchanted forest", "Enchanted forest", "Forest cave", "Bushes", "Ferns", "ju_rl_2_explo", 0xff2f6d5b, 0xff808080},
  {"Swamp at night", "Deep forest", "Moss rock", "Swamp plants", "Moss plants", "mo_rl_1b_explo", 0xff10283a, 0xff5a6a88},
  {"Castle", "Castle siege", "Stone wall", "Scaffolding", "Banners", "ju_rl_3_jail_explo", 0xff5b6f96, 0xff808080},
  {"Snowy mountain", "Snowy mountain", "Snow rock", "Trunks", "Bones", "mo_rl_1_explo", 0xff9cc3e0, 0xff8c94a0},
  {"Lava forge", "Forge", "Stone wall", "Scaffolding", "Bones", "mo_rl_3_hellgate_action", 0xff4a1408, 0xff9a7060},
  {"Land of the Dead", "Land of the Dead", "Coffins", "Crypts", "Skulls", "fo_rl_1_explo", 0xffb5522a, 0xff8c7a70},
  {"Cake land", "Cake", "Biscuit", "Sweets factory", "Cake patches", "fo_rl_2_explo", 0xffe8a0b8, 0xff8c8484},
  {"Undersea reef", "Reef", "Coral", "Corals", "Reef rocks", "oc_rl_1_glouglou", 0xff0d5c86, 0xff789098},
  {"Submarine base", "Submarine base", "Metal wall", "Submarine props", "Machines", "oc_rl_4_explo_01", 0xff14303a, 0xff788088},
  {"Ancient ruins", "Ruins", "Ruin wall", "Column", "Curly ferns", "mo_rl_2_stealth", 0xffc9a25e, 0xff8c8478},
  {"Dojo", "Dragon ground", "Dojo wall", "Drums", "Banners", "mu_rl_1_explo_bis", 0xff7a2f28, 0xff808080},
  {"Empty", "Enchanted forest", "", "", "", "", 0xff1b3565, 0xff808080},
};
constexpr int LOOKS = int(sizeof THEMES / sizeof *THEMES) - 1; // the last has nothing to photograph
