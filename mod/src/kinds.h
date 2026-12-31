// Objects that come in several kinds. The palette has one of each family, and the panel turns it from one kind into another.
#pragma once
struct Kind { const char *family, *file, *name; }; // file: how its template ends; the first of a family is the one that gets placed
constexpr Kind KINDS[] = {
  {"Trigger", "/trigger_box_once.tpl", "Trigger, once"}, {"Trigger", "/trigger/components/trigger_box.tpl", "Trigger, every time"}, {"Trigger", "/trigger_box_openclose.tpl", "Trigger, on and off"},
  {"Trigger", "/trigger_box_openonce.tpl", "Trigger, turns on"}, {"Trigger", "/trigger_box_closeonce.tpl", "Trigger, turns off"}, {"Trigger", "/trigger_box_hit_once.tpl", "Trigger on hit"},
  {"Trigger", "/shooter/trigger/cameradetector.tpl", "Camera trigger"}, {"Trigger", "/lastplayertrigger_box.tpl", "Trigger for all players"}, {"Trigger", "/multipleevent_trigger.tpl", "Defeat trigger, enemies"},
  {"Relay", "/trigger_relay.tpl", "Relay"}, {"Relay", "/relay_pause.tpl", "Pausing relay"}, {"Relay", "/relay_unpause.tpl", "Resuming relay"}, {"Relay", "/relay/relay_open.tpl", "Relay, turns on"}, {"Relay", "/relay/relay_close.tpl", "Relay, turns off"},
  {"Camera zone", "/cameramodifier.tpl", "Camera zone"}, {"Camera zone", "/cameramodifier_slowzoom.tpl", "Camera zone, slow"}, {"Camera zone", "/cameramodifier_nodelay.tpl", "Camera zone, instant"},
  {"Camera shake", "/shakecamera_rumble.tpl", "Camera shake"}, {"Camera shake", "/shakecamera_quake1.tpl", "Camera shake, small jolt"}, {"Camera shake", "/shakecamera_quake2.tpl", "Camera shake, big jolt"},
  {"Music trigger", "/music_trees/common/music_stop.tpl", "Music trigger"},
  {"Murphy trigger", "/trigger_box_automurphyactivation.tpl", "Murphy trigger"}, {"Murphy trigger", "/raymantomurphy_trigger_box_leavezone.tpl", "Murphy trigger, he leaves"},
  {"Duck trigger", "/raymantomurphy_trigger_box_once.tpl", "Duck trigger"},
  {"Mosquito", "/shootercheckpoint_in.tpl", "Mosquito"}, {"Mosquito", "/shootercheckpoint_exit_box.tpl", "Mosquito, get off"},
  {"Mosquito speed", "/shooter/trigger/shootercameramodifier.tpl", "Mosquito speed"},
  {"Hide when close", "/trigger_fade_in_out.tpl", "Hide when close"}, {"Hide when close", "/trigger_fade_out.tpl", "Hide for good"},
};
/** The background noises a sound zone can play: how their template ends, what they are called. */
struct Noise { const char *file, *name; };
constexpr Noise NOISES[] = {
  {"triggerinterpolator_jun_forest.tpl", "Forest"}, {"triggerinterpolator_jun_forest_light.tpl", "Quiet forest"}, {"triggerinterpolator_jun_forest_night.tpl", "Forest at night"}, {"triggerinterpolator_jun_marais.tpl", "Swamp"}, {"triggerinterpolator_jun_rain_light.tpl", "Light rain"}, {"triggerinterpolator_jun_rain_medium.tpl", "Rain"},
  {"triggerinterpolator_jun_cavern_.tpl", "Cave"}, {"triggerinterpolator_jun_cavern_river.tpl", "Cave with a river"}, {"triggerinterpolator_ma_castle_interior.tpl", "Inside a castle"}, {"triggerinterpolator_foo_ice_cave.tpl", "Ice cave"}, {"triggerinterpolator_foo_fournaux.tpl", "Kitchen ovens"}, {"triggerinterpolator_fo_cakezone.tpl", "Cakes"},
  {"triggerinterpolator_oce_beach.tpl", "Beach"}, {"01_jungle/triggerinterpolator_jun_underwater.tpl", "Underwater"}, {"04_ocean_legends/triggerinterpolator_oce_underwater_deep.tpl", "Deep underwater"}, {"triggerinterpolator_oce_base.tpl", "Undersea base"}, {"triggerinterpolator_oce_labo.tpl", "Laboratory"},
  {"triggerinterpolator_mo_cold.tpl", "Cold mountain"}, {"triggerinterpolator_lava_rumble.tpl", "Lava"}, {"triggerinterpolator_amb_wind_sky.tpl", "Wind in the sky"}, {"triggerinterpolator_mus_clouds.tpl", "Clouds"}, {"triggerinterpolator_mus_desert.tpl", "Desert"}, {"triggerinterpolator_mus_desert_night.tpl", "Desert at night"},
};
