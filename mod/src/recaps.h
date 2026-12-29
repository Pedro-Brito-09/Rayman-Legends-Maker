// What stands behind the score screen after a level: the game's own scenes, one for most of its worlds. The id is what a level keeps, so never change one.
#pragma once
struct Recap { const char *id, *name, *scene; float x, y; bool origins = false; }; // x, y: where its backdrop, the second thing in the scene, stands there
constexpr Recap RECAPS[] = {
  {"jungle", "Enchanted forest", "scorerecap_jungle_outside", 8.11f, 14.2f},
  {"castle", "Castle", "scorerecap_castle", 3.17f, 9.55f},
  {"babel", "Desert", "scorerecap_babeltower", 8.86f, 14.52f},
  {"music", "Beanstalk", "scorerecap_music", 8.7f, 14.36f},
  {"spiky", "Thorny road", "scorerecap_spikyroad", -11.45f, 13.47f},
  {"food", "Fiesta", "scorerecap_food", 8.11f, 13.62f},
  {"dead", "Land of the Dead", "scorerecap_deadland", 6.53f, 25.22f},
  {"ocean", "Undersea reef", "scorerecap_ocean", 6.17f, 13.83f},
  {"base", "Submarine base", "scorerecap_ocean_interior", .63f, 15.78f},
  {"dojo", "Dojo", "scorerecap_shaolin", 10, 16.08f},
  {"mountain", "Mountain", "scorerecap_mountain", 4.19f, 14.2f},
  {"jungle_o", "Jungle", "score_recap_jungle_retro", 8.51f, 14.16f, true},
  {"music_o", "Music", "score_recap_music_retro", 9.58f, 13.78f, true},
  {"food_o", "Kitchen", "scorerecap_foodretro", 8.11f, 13.62f, true},
  {"ice_o", "Ice", "scorerecap_foodiceretro", 8.11f, 13.62f, true},
  {"ocean_o", "Sea", "scorerecap_oceanretro", 6.13f, 13.66f, true},
  {"mountain_o", "Mountain", "scorerecap_mountain_retro", 4.42f, 13.23f, true},
  {"meca_o", "Machines", "scorerecap_mountain_meca_retro", 4.42f, 13.23f, true},
};
constexpr float RECAP_EYE[] = {.62f, 12.53f, 12.64f}; // the view of the game when the score screen begins
inline const Recap* recapOf(const char* id) { for (auto& r : RECAPS) { const char *a = r.id, *b = id; while (*a && *a == *b) a++, b++; if (*a == *b) return &r; } return nullptr; }
