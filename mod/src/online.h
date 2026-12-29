// Talks to the level server without ever making the game wait.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include "value.h"

class Online {
public:
  /** `status` is 0 when the server cannot be reached; then and on refusals `answer["error"]` says why. */
  using Done = std::function<void(int status, const Value& answer, const std::string& text)>;
  Online();
  /** `server` like "https://levels.example.com", `me` is this player's secret id. */
  void setup(const std::string& server, const std::string& me) { server_ = server; me_ = me; }
  /** From now on requests are made as the owner of `token`; empty for nobody. */
  void signIn(const std::string& token) { token_ = token; }
  std::string ticket;            // a sign-in under way
  std::function<void()> refused; // the server no longer accepts our token
  /** For keeping a token in a file: only this Windows user can unlock it again. Empty if that fails. */
  static std::string lock(const std::string& s);
  static std::string unlock(const std::string& s);
  /** `picture`: what is sent or fetched is a JPEG or a recorded run, not JSON. */
  void ask(const std::string& method, const std::string& path, const std::string& body, Done done, bool picture = false);
  /** Hands finished answers to their `done`. Call once a frame. */
  void poll();
  bool busy() const { return waiting_ > 0; }
  static std::string newId();
  static std::string escape(const std::string& s);

private:
  struct Box;
  std::shared_ptr<Box> box_; // outlives us while a request is on its way
  std::string server_, me_, token_;
  int waiting_ = 0;
};
