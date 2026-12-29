// render_common.h: the parts of the GPU half that do not name a GPU API.
#include "render/render_common.h"

#include <atomic>
#include <cinttypes>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <string>
#include <vector>

#include "common/sha256.h"
#include "hook/log.h"
#include "os/clock.h"
#include "os/env.h"

namespace render {
namespace {

unsigned char* g_scratch;   // a texture's pixels converted to B8G8R8A8
U g_scratch_bytes;
unsigned char* g_scratch_stp;   // DIV-0160: the same texture's bit-15 plane, one byte a texel
U g_scratch_stp_bytes;

// FpuGuard: whether each register's change has been logged (kX87, kMxcsr,
// kFpcr).
std::atomic<bool> g_fpu_logged[3];

const char* FpuRegisterName(FpuGuard::Register reg) {
    switch (reg) {
    case FpuGuard::kX87: return "the x87 control word";
    case FpuGuard::kMxcsr: return "MXCSR";
    case FpuGuard::kFpcr: return "FPCR";
    }
    return "an unknown register";
}

}  // namespace

void FpuGuard::Changed(Register reg, std::uint64_t found, std::uint64_t restored) const {
    if (g_fpu_logged[reg].exchange(true)) return;
    bof3::Log("render: FpuGuard at %s found %s changed on the way out: 0x%04" PRIX64 ", put back to 0x%04" PRIX64 " (this register's first "
              "change, logged once; every exit puts the state back; docs/x87-control-word.md 4.4)",
              site_, FpuRegisterName(reg), found, restored);
}

void FpuGuard_SelfTest() {
    bool was[3];
    for (int i = 0; i < 3; ++i) was[i] = g_fpu_logged[i].exchange(false);
    {
        FpuGuard quiet;   // nothing changed inside: nothing logged
    }
    for (int i = 0; i < 3; ++i)
        if (g_fpu_logged[i].load()) bof3::Fatal("render: FpuGuard self-test: a guard with no change inside logged register %d", i);
#if defined(__i386__) || defined(__x86_64__)
    std::uint16_t cw0 = 0, cw = 0;
    std::uint32_t mxcsr0 = 0, mxcsr = 0;
    bof3::os::fp::StoreX87(&cw0);
    bof3::os::fp::StoreMxcsr(&mxcsr0);
    {
        FpuGuard guard;
        const std::uint16_t chop_cw = cw0 | 0x0C00;                    // the x87 rounding control, toward zero
        const std::uint32_t chop_mxcsr = mxcsr0 | (std::uint32_t{3} << 13);   // MXCSR's, toward zero
        bof3::os::fp::LoadX87(&chop_cw);
        bof3::os::fp::LoadMxcsr(&chop_mxcsr);
    }
    bof3::os::fp::StoreX87(&cw);
    bof3::os::fp::StoreMxcsr(&mxcsr);
    const bool back = cw == cw0 && ((mxcsr ^ mxcsr0) & bof3::os::fp::kMxcsrControl) == 0;
    const bool logged = g_fpu_logged[FpuGuard::kX87].load() && g_fpu_logged[FpuGuard::kMxcsr].load();
    if (!back || !logged)
        bof3::Fatal("render: FpuGuard self-test: x87 word 0x%04X -> 0x%04X, MXCSR 0x%08X -> 0x%08X after the guard, "
                    "logged x87 %d MXCSR %d (both must be back and both logged)",
                    cw0, cw, mxcsr0, mxcsr, (int)g_fpu_logged[FpuGuard::kX87].load(), (int)g_fpu_logged[FpuGuard::kMxcsr].load());
    bof3::Log("render: FpuGuard self-test: a guard with no change logged nothing; the x87 word 0x%04X and MXCSR 0x%08X "
              "set to round toward zero inside a guard were each put back and each logged",
              cw0, mxcsr0);
#else
    const std::uint64_t fpcr0 = bof3::os::fp::Fpcr();
    {
        FpuGuard guard;
        bof3::os::fp::SetFpcr(fpcr0 | (std::uint64_t{3} << 22));   // RMode, toward zero
    }
    const std::uint64_t fpcr = bof3::os::fp::Fpcr();
    if (fpcr != fpcr0 || !g_fpu_logged[FpuGuard::kFpcr].load())
        bof3::Fatal("render: FpuGuard self-test: FPCR 0x%" PRIX64 " -> 0x%" PRIX64 " after the guard, logged %d (it must be back and "
                    "logged)",
                    fpcr0, fpcr,
                    (int)g_fpu_logged[FpuGuard::kFpcr].load());
    bof3::Log("render: FpuGuard self-test: a guard with no change logged nothing; FPCR 0x%" PRIX64 " set to round toward zero "
              "inside a guard was put back and logged",
              fpcr0);
#endif
    for (int i = 0; i < 3; ++i) g_fpu_logged[i].store(was[i]);
}

Look LookWanted() {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_PRESENT", text, sizeof text);
    if (n == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "clean") == 0) return Look::kClean;
    if (n < sizeof text && std::strcmp(text, "satpixie") == 0) return Look::kSatpixie;
    bof3::Fatal("BOF3X_PRESENT=%s: clean or satpixie", n < sizeof text ? text : "...");
}

PresentCost& Cost() {
    static PresentCost cost;
    return cost;
}

bool CostOn() {
    static const bool on = [] {
        char v[8] = "";
        return bof3::os::GetEnv("BOF3X_FPS_LOG", v, sizeof v) > 0 && v[0] == '2';
    }();
    return on;
}

CostTimer::CostTimer(double& sum) : sum_(sum), t0_(CostOn() ? bof3::os::Counter() : 0) {}
CostTimer::~CostTimer() {
    if (t0_) sum_ += static_cast<double>(bof3::os::Counter() - t0_) * 1000.0 / static_cast<double>(bof3::os::CounterFrequency());
}

void MaskBits(U mask, U* shift, U* bits) {
    *shift = 0;
    *bits = 0;
    if (mask == 0) return;
    while (!((mask >> *shift) & 1)) ++*shift;
    while (*shift + *bits < 32 && ((mask >> (*shift + *bits)) & 1)) ++*bits;
}

void VerifyShaderSource(const char* name, const char* src, const char* expected_sha256, const char* tool) {
    std::string hex;
    if (!bof3x::Sha256HexBytes(src, std::strlen(src), hex)) bof3::Fatal("render: sha256 of the %s shader failed", name);
    if (hex != expected_sha256)
        bof3::Fatal("render: the %s shader's source (sha256 %s) is not the one its bytecode was made from (%s): "
                    "run %s and build again",
                    name, hex.c_str(), expected_sha256, tool);
}

Converted Convert(const Surface* s, const unsigned char* pixels, bool keyed, U key) {
    CostTimer timer(Cost().convert);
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

namespace {
OverlayFn g_overlay;
}

void SetOverlay(OverlayFn fn) { g_overlay = fn; }

U OverlayItems(U client_w, U client_h, const PictureRect& picture, OverlayItem* items) {
    if (!g_overlay) return 0;
    const U n = g_overlay(client_w, client_h, picture, items);
    if (n > kOverlaySlots) bof3::Fatal("render: the overlay gave %u items, the slots are %u", n, kOverlaySlots);
    return n;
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
    const U data_size = row * h;
    const U size = 54 + data_size;
    unsigned char header[54] = {};
    unsigned char* p = header;
    auto put16 = [&](U v) { *p++ = static_cast<unsigned char>(v); *p++ = static_cast<unsigned char>(v >> 8); };
    auto put32 = [&](U v) { put16(v & 0xFFFF); put16(v >> 16); };
    *p++ = 'B'; *p++ = 'M';
    put32(size); put32(0); put32(54);
    put32(40);
    put32(w);
    put32(h);
    put16(1);
    put16(24);
    put32(0);
    put32(data_size);
    put32(2835);
    put32(2835);
    put32(0);
    put32(0);
    static thread_local std::vector<unsigned char> row_buf;
    try {
      if (row_buf.size() < row) row_buf.resize(row);
    } catch (const std::bad_alloc&) {
      return false;
    }
    // Zero only the 0..3 trailing pad bytes; BGR writes overwrite 0 .. w*3-1.
    for (U i = w * 3; i < row; ++i) row_buf[i] = 0;
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
      bof3::Log("render: SaveFrame: cannot write the file");
      return false;
    }
    f.write(reinterpret_cast<const char*>(header), 54);
    unsigned char* dst = row_buf.data();
    for (U y = 0; y < h; ++y) {
        const unsigned char* src = bgra + (h - 1 - y) * pitch;
        for (U x = 0; x < w; ++x) {   // B8G8R8A8 -> B G R
            dst[x * 3] = src[x * 4];
            dst[x * 3 + 1] = src[x * 4 + 1];
            dst[x * 3 + 2] = src[x * 4 + 2];
        }
        f.write(reinterpret_cast<const char*>(dst), static_cast<std::streamsize>(row));
    }
    f.close();   // the flush is part of the write: a close that fails is a frame not saved
    const bool ok = !f.fail();
    if (!ok) bof3::Log("render: SaveFrame: cannot write the file");
    return ok;
}

}  // namespace render
