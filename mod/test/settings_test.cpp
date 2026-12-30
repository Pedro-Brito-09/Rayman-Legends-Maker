// Changed settings can ask for fields the game's own examples do not have. Needs no game: c++ -std=c++20 -DLAYOUT='"src/scene/schema.json"' mod/test/settings_test.cpp mod/src/scene.cpp mod/src/value.cpp
#include <cstdio>
#include <fstream>
#include <sstream>
#define private public
#include "../src/scene.h"
#undef private
int main() {
  std::ifstream f(LAYOUT, std::ios::binary); std::stringstream t; t << f.rdbuf(); SceneCodec c(t.str()); int bad = 0; auto check = [&](const std::string& what, bool ok) { printf("%s %s\n", ok ? "ok " : "BAD", what.c_str()); bad += !ok; };
  auto vec = [](int n) { return Value::array(std::vector<Value>(size_t(n), Value(1))); };
  // the zone of the missile shield, as the game has it for action 0, then with every other action
  auto travel = [] { return Value::object({{"duration", .5f}, {"accelType", 1}, {"speedType", 0}}); };
  auto zone = [&](int action) { return Value::object({{"$class", "a38389f8"}, {"forcedAction", action}, {"autoAction", 0}, {"useToTargetTravel", 1}, {"toTargetTravel", travel()}, {"canBackward", 0}, {"actionTravel", travel()},
    {"activationData", Value::object({{"activationMode", 2}, {"stopOnZoneExit", 1}, {"canRestartAction", 1}, {"cutPreviousAction", 0}, {"priority", 0}, {"saveBackward", 1}, {"saveBackwardOnActionExit", 1}})}}); };
  auto actor = [&](const Value& part) { return Value::object({{"RELATIVEZ", 0}, {"SCALE", vec(2)}, {"xFLIPPED", 0}, {"USERFRIENDLY", "x"}, {"UPDATEDEPENDENCYLIST", Value::array()}, {"parentBind", Value()}, {"POS2D", vec(2)}, {"ANGLE", 0}, {"INSTANCEDATAFILE", Value::object({{"dir", ""}, {"file", ""}})}, {"LUA", Value::object({{"dir", ""}, {"file", ""}})}, {"COMPONENTS", Value::array({part})}}); };
  for (int a = 0; a <= 5; a++) { Bytes b, again; Value v; bool ok = c.write(actor(zone(a)), "actor", b) && c.read(b, "actor", v) && c.write(v, "actor", again) && again == b; if (!ok) printf("    %s\n", c.error_.c_str()); check("action " + std::to_string(a), ok && v["COMPONENTS"][0]["forcedAction"].i() == a); if (a == 3) check("it has the field that was missing", v["COMPONENTS"][0].find("holdToggleMode") != nullptr); }
  Value less = actor(zone(0)); less = Value::object({{"COMPONENTS", less["COMPONENTS"]}}); Bytes b; check("what is always there must still be given", !c.write(less, "actor", b)); printf("%d bad\n", bad); return bad != 0;
}
