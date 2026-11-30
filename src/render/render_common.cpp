// render_common.h: the parts of the GPU half that do not name a GPU API.
#include "render/render_common.h"

#include <cstdlib>
#include <cstring>
#include <fstream>

#include "hook/log.h"
#include "os/os.h"

namespace render {
namespace {

unsigned char* g_scratch;   // a texture's pixels converted to B8G8R8A8
U g_scratch_bytes;
unsigned char* g_scratch_stp;   // DIV-0160: the same texture's bit-15 plane, one byte a texel
U g_scratch_stp_bytes;

// The shift and width of a channel mask.
void MaskBits(U mask, U* shift, U* bits) {
    *shift = 0;
    *bits = 0;
    if (mask == 0) return;
    while (!((mask >> *shift) & 1)) ++*shift;
    while (*shift + *bits < 32 && ((mask >> (*shift + *bits)) & 1)) ++*bits;
}
// A channel of `raw` under a mask of `bits` at `shift`, widened to 8 bits with
// the high bits repeated below, as DirectDraw expanded them.
U Channel(U raw, U mask, U shift, U bits) {
    if (bits == 0) return 0;
    const U v = (raw & mask) >> shift;
    if (bits >= 8) return v >> (bits - 8);
    return (v << (8 - bits)) | (v >> (2 * bits > 8 ? 2 * bits - 8 : 0));
}

}  // namespace

Look LookWanted() {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_PRESENT", text, sizeof text);
    if (n == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "clean") == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "satpixie") == 0) return Look::kSatpixie;
    bof3::Fatal("BOF3X_PRESENT=%s: clean or satpixie", n < sizeof text ? text : "...");
}

Converted Convert(const Surface* s, const unsigned char* pixels, bool keyed, U key) {
    const U bytes = s->width * s->height * 4;
    if (bytes > g_scratch_bytes) {
        if (g_scratch) std::free(g_scratch);
        g_scratch = static_cast<unsigned char*>(std::malloc(bytes));
        if (!g_scratch) bof3::Fatal("render: out of memory converting a %u x %u texture", s->width, s->height);
        g_scratch_bytes = bytes;
    }
    const bool has_stp = s->pf_amask != 0 && StpTexels();
    if (has_stp && bytes / 4 > g_scratch_stp_bytes) {
        if (g_scratch_stp) std::free(g_scratch_stp);
        g_scratch_stp = static_cast<unsigned char*>(std::malloc(bytes / 4));
        if (!g_scratch_stp) bof3::Fatal("render: out of memory converting a %u x %u texture", s->width, s->height);
        g_scratch_stp_bytes = bytes / 4;
    }
    const U colour_mask = s->pf_rmask | s->pf_gmask | s->pf_bmask;
    U rs, rb, gs, gb, bs, bb;
    MaskBits(s->pf_rmask, &rs, &rb);
    MaskBits(s->pf_gmask, &gs, &gb);
    MaskBits(s->pf_bmask, &bs, &bb);
    const U raw_mask = (s->bpp == 32 ? 0xFFFFFFFFu : 0xFFFFu) & ~s->pf_amask;
    for (U y = 0; y < s->height; ++y) {
        const unsigned char* row = pixels + y * s->pitch;
        unsigned char* out = g_scratch + y * s->width * 4;
        for (U x = 0; x < s->width; ++x) {
            U raw;
            if (s->bpp == 32) {
                std::memcpy(&raw, row + x * 4, 4);
            } else {
                std::uint16_t p;
                std::memcpy(&p, row + x * 2, 2);
                raw = p;
            }
            U a = 0xFF;
            unsigned char stp = 0;
            if (s->pf_amask && !(raw & s->pf_amask)) {
                if (has_stp && (raw & colour_mask) != 0) stp = 0xFF;   // DIV-0160: bit 15 set
                else a = 0;
            }
            if (has_stp) g_scratch_stp[y * s->width + x] = stp;
            if (keyed && ((raw ^ key) & raw_mask) == 0) a = 0;
            const U v = (a << 24) | (Channel(raw, s->pf_rmask, rs, rb) << 16) | (Channel(raw, s->pf_gmask, gs, gb) << 8) |
                        Channel(raw, s->pf_bmask, bs, bb);
            std::memcpy(out + x * 4, &v, 4);
        }
    }
    return {g_scratch, has_stp ? g_scratch_stp : nullptr};
}

bool SameState(const PipeState& a, const PipeState& b) {
    return a.texture == b.texture && a.src_blend == b.src_blend && a.dst_blend == b.dst_blend &&
           a.blend_enable == b.blend_enable && a.alpha_test == b.alpha_test && a.alpha_ref == b.alpha_ref &&
           a.alpha_func == b.alpha_func && a.color_key == b.color_key && a.specular == b.specular &&
           a.alpha_modulate == b.alpha_modulate && a.point_filter == b.point_filter && a.topology == b.topology &&
           a.grab_slot == b.grab_slot &&
           (a.grab_slot == 0 || (a.grab_off[0] == b.grab_off[0] && a.grab_off[1] == b.grab_off[1] &&
                                 a.grab_tile[0] == b.grab_tile[0] && a.grab_tile[1] == b.grab_tile[1] &&
                                 a.grab_size[0] == b.grab_size[0] && a.grab_size[1] == b.grab_size[1])) &&
           a.grab_slot2 == b.grab_slot2 &&
           (a.grab_slot2 == 0 || (a.grab_off2[0] == b.grab_off2[0] && a.grab_off2[1] == b.grab_off2[1] &&
                                  a.grab_size2[0] == b.grab_size2[0] && a.grab_size2[1] == b.grab_size2[1]));
}

bool StpFactors(U src, U dst) {
    const bool src_ok = src == 1 || src == 2 || src == 5 || src == 6;
    const bool dst_ok = dst >= 1 && dst <= 6;
    return src_ok && dst_ok;
}

PictureRect PresentRect(U cw, U ch, U target_w, U target_h, bool snap) {
    const U kx = cw / target_w, ky = ch / target_h;
    const U k = snap ? (kx < ky ? kx : ky) : 0;
    U w = target_w * k, h = target_h * k;
    if (k == 0) {
        if (static_cast<std::uint64_t>(cw) * target_h >= static_cast<std::uint64_t>(ch) * target_w) {
            h = ch;
            w = static_cast<U>(static_cast<std::uint64_t>(ch) * target_w / target_h);
        } else {
            w = cw;
            h = static_cast<U>(static_cast<std::uint64_t>(cw) * target_h / target_w);
        }
    }
    return {(cw > w ? cw - w : 0) / 2, (ch > h ? ch - h : 0) / 2, w, h};
}

bool WriteBmp(const std::filesystem::path& path, const unsigned char* bgra, U w, U h, U pitch) {
    // 54 = the 14-byte file header and the 40-byte BITMAPINFOHEADER; rows pad
    // to 4 bytes; 2835 pixels a metre is 72 DPI.
    const U row = (w * 3 + 3) & ~3u;
    const U size = 54 + row * h;
    auto* out = static_cast<unsigned char*>(std::calloc(1, size));
    if (!out) return false;
    unsigned char* p = out;
    auto put16 = [&](U v) { *p++ = static_cast<unsigned char>(v); *p++ = static_cast<unsigned char>(v >> 8); };
    auto put32 = [&](U v) { put16(v & 0xFFFF); put16(v >> 16); };
    *p++ = 'B'; *p++ = 'M';
    put32(size); put32(0); put32(54);
    put32(40); put32(w); put32(h); put16(1); put16(24); put32(0); put32(row * h); put32(2835); put32(2835); put32(0); put32(0);
    for (U y = 0; y < h; ++y) {
        const unsigned char* src = bgra + (h - 1 - y) * pitch;
        unsigned char* dst = out + 54 + y * row;
        for (U x = 0; x < w; ++x) {   // B8G8R8A8 -> B G R
            dst[x * 3] = src[x * 4];
            dst[x * 3 + 1] = src[x * 4 + 1];
            dst[x * 3 + 2] = src[x * 4 + 2];
        }
    }
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(out), static_cast<std::streamsize>(size));
    f.close();   // the flush is part of the write: a close that fails is a frame not saved
    const bool ok = !f.fail();
    if (!ok) bof3::Log("render: SaveFrame: cannot write the file");
    std::free(out);
    return ok;
}

}  // namespace render
