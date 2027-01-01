// A player's own .png as a piece of scenery. assets/tool/pictures.mjs does the same for the marketplace.
#pragma once
#include <string>
#include "pack.h"

class Canvas;
namespace picture {
/** Whether a file is called like one. */
bool image(const std::wstring& file);
/** The files of the asset `id` that shows it. Says what went wrong, or nothing. Takes a few seconds: not for the thread that draws. */
std::string convert(const std::wstring& file, const std::string& id, std::vector<pack::Blob>& out);
/** The same from a picture that is read already. */
void make(const Canvas& shot, const std::string& id, std::vector<pack::Blob>& out);
}
