// game/notice/picture_file.h.
#include "game/notice/picture_file.h"

#include <cstddef>

#include <SDL3/SDL.h>

namespace render {

bool PictureRead(const std::string& path, std::uint32_t back, PictureFile* out) {
    SDL_Surface* file = SDL_LoadPNG(path.c_str());
    if (!file) return false;
    SDL_Surface* s = SDL_ConvertSurface(file, SDL_PIXELFORMAT_ARGB8888);   // bytes B, G, R, A on a little-endian machine
    SDL_DestroySurface(file);
    if (!s) return false;
    const bool ok = s->w > 0 && s->h > 0 && s->w <= 1024 && s->h <= 1024 && SDL_LockSurface(s);
    if (ok) {
        out->w = static_cast<unsigned>(s->w);
        out->h = static_cast<unsigned>(s->h);
        out->bgrx.resize(static_cast<std::size_t>(out->w) * out->h * 4);
        const unsigned b[3] = {back & 0xFF, (back >> 8) & 0xFF, (back >> 16) & 0xFF};
        for (unsigned y = 0; y < out->h; ++y) {
            const unsigned char* p = static_cast<const unsigned char*>(s->pixels) + static_cast<std::size_t>(y) * static_cast<std::size_t>(s->pitch);
            unsigned char* d = out->bgrx.data() + static_cast<std::size_t>(y) * out->w * 4;
            for (unsigned x = 0; x < out->w; ++x, p += 4, d += 4) {
                const unsigned a = p[3];
                for (int i = 0; i < 3; ++i) d[i] = static_cast<unsigned char>((p[i] * a + b[i] * (255 - a) + 127) / 255);
                d[3] = 0xFF;
            }
        }
        SDL_UnlockSurface(s);
    }
    SDL_DestroySurface(s);
    return ok;
}

}  // namespace render
