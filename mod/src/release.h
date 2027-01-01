// The newest version of the mod on GitHub: finding it, getting it and putting it into the game's folder. The installer uses this too.
#pragma once
#include <functional>
#include <string>
#include "archive.h"

namespace release {
struct Found { std::string version, url, sha256; size_t size = 0; };
/** These return what went wrong, or nothing. They wait for the internet: not for the thread that draws. */
std::string newest(Found& out);
/** Downloads it, compares it with the fingerprint GitHub gives, and unpacks dinput8.dll. */
std::string get(const Found& f, Bytes& dll, const std::function<void(float)>& progress = {});
/** The status, or 0 without an answer or with more than `most` bytes. */
int fetch(const std::string& url, size_t most, Bytes& out, const std::function<void(size_t)>& came = {});
std::string sha256(const Bytes& b);
/** Whether `a` is a later version than `b`, like 1.10 and 1.9.8. */
bool newer(const std::string& a, const std::string& b);
/** Whether this is a dinput8.dll of ours, not that of another mod. */
bool ours(const Bytes& dll);
/** The version of the one in the game's folder: "" if there is none, "?" if it belongs to another mod. */
std::string installed(const std::wstring& gameFolder);
/** Swaps it in, also while the game runs: that goes on with the old one until it is started again. Nothing is lost if it fails. */
std::string put(const std::wstring& gameFolder, const Bytes& dll);
/** Deletes what put() had to leave, once the game no longer uses it. */
void tidy(const std::wstring& gameFolder);
}
