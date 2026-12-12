// A PNG picture file read to pixels, for the notices' badges
// (docs/achievements-round.md stage D, step D-3). SDL's own PNG reader
// (SDL_LoadPNG, SDL 3.4): nothing new is vendored.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace render {

struct PictureFile {
    unsigned w = 0, h = 0;
    std::vector<unsigned char> bgrx;   // w * h * 4, mixed over `back` where the file is not opaque
};

// Reads `path` (UTF-8). False when the file is not there, is not a PNG, or is
// larger than 1024 pixels a side: the caller draws its stand-in. `back` is
// 0xRRGGBB, as Canvas's colours are.
bool PictureRead(const std::string& path, std::uint32_t back, PictureFile* out);

}  // namespace render
