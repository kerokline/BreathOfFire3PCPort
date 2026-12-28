// The DAT container loader (docs/asset-loading-path.md section 2,
// docs/DAT_CONTAINER.md).
//
// Runs on a 16 KB coroutine stack (docs/SCAFFOLDING.md section 3): no large
// locals here.
#include "game/dat_load.h"

#include "common/cache_manifest.h"   // the install's kind (docs/exe-retire-round.md X1)
#include "game/battle_text.h"
#include "game/char_names.h"
#include "game/dat_cache.h"
#include "game/config_text.h"
#include "game/field/field_idle.h"   // DIV-0225: TownWarpTake
#include "game/fishing_text.h"
#include "game/labels.h"
#include "common/language_tags.h"
#include "game/map_layers.h"
#include "game/scena_sc15.h"
#include "game/menu_verbs.h"
#include "game/menu/name_grid.h"   // the New Game round: the grid chunk, kind 22
#include "hook/exe_host.h"

#include <filesystem>
#include <system_error>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bof3/symbols.gen.h"
#include "game/msg_pool.h"
#include "game/name_tables.h"
#include "game/pause_text.h"
#include "game/quick_menu.h"
#include "game/title_menu.h"
#include "game/text_advance.h"
#include "game/text_draw.h"
#include "game/text_pairs.h"
#include "hook/detour.h"
#include "hook/exe_image.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"
#include "os/file.h"

namespace {

// One chunk header, 16 bytes; the payload follows. The dword at +0x0C is never
// read, by the original or by us. (dat_cache.h's, which the cache's walk hands
// to the same switch.)
using ChunkHeader = dat_cache::Chunk;

constexpr int kTileBytes = 0x800;  // 32 x 32 px at 16 bpp
constexpr int kTile = 0x20;

// Kind-0 payloads land at this base plus the chunk tag: the port's image of
// PSX RAM from 0x80010000 (symbols.toml, MessagePools).
std::uint8_t* Arena() { return Wide(std::uint8_t*, ::bof3::Img(bof3::addr::MessagePools)); }

// Kind 1. The tag packs a tile grid: byte 3 = x, byte 2 = y, byte 1 = columns,
// all in 32-px tiles. The payload is size >> 11 tiles, uploaded left to right
// and wrapped to a new row when x reaches x0 + columns*32.
//
// All arithmetic is on 16-bit values compared after sign extension, as in the
// original: rect.x is stored as s16, and the wrap test compares the
// sign-extended s16 with the sign-extended x0 plus the (unsigned) row width.
void LoadImageChunk(std::uint32_t tag, const std::uint8_t* payload, std::int32_t size) {
    std::int16_t rect[4];
    rect[0] = static_cast<std::int16_t>((tag >> 19) & 0x1FE0);
    rect[1] = static_cast<std::int16_t>((tag >> 11) & 0x1FE0);
    rect[2] = kTile;
    rect[3] = kTile;
    const int x0 = rect[0];
    const int wrap_at = x0 + static_cast<int>((tag >> 3) & 0x1FE0);

    for (int tiles = size >> 11; tiles > 0; --tiles) {
        Gfx_LoadImage(rect, payload);
        rect[0] = static_cast<std::int16_t>(rect[0] + kTile);
        if (rect[0] == wrap_at) {
            rect[1] = static_cast<std::int16_t>(rect[1] + kTile);
            rect[0] = static_cast<std::int16_t>(x0);
        }
        payload += kTileBytes;
    }
}
}  // namespace
// DIV-0005. The language whose overlays are wanted: BOF3X_LANG, a BCP 47 tag
// (en-US, en-150, fr-FR, de-DE, ja-JP - fixtures.toml's `tag` per build; the
// longest is six characters, so 8 holds it), read once at
// injection because LoadDatFile runs on a coroutine stack. Empty = none, and
// then LoadDatFile does exactly what the original does. "original" is also
// none: the launcher only fills in an EMPTY variable from its settings file,
// so a harness that must not inherit the owner's language sets this
// (docs/launcher-settings.md section 4).
namespace dat_load { char g_lang[8]; }
namespace {
// DIV-0086. The optional layers wanted: BOF3X_OPT, a comma-separated list of
// layer names (docs/opt-layers.md: psp-art, psp-tiles, psp-maps,
// psp-names-en-150, psp-names-ja-JP, area4-walls), in the order they land, read and
// checked once at injection. Each is a letter-or-digit-or-hyphen name of at
// most kOptName - 1 characters; the longest today is 16. Empty = none, and
// "original" and "none" are also none (as BOF3X_LANG's; "none" as the ini's opt=).
// The default of DIV-0080's layer is the launcher's (config.h kOptDefault): it
// names area4-walls here when that layer is installed and opt= is empty.
// kOptMax was 8 until the suites' engine half (TG, 2026-10-12): the launcher's
// three suites name up to ten layers with the walls (recipes/suites.toml), so
// 16, the launcher's ConfigOptValid alike.
constexpr int kOptMax = 16;
constexpr int kOptName = 24;
static_assert(kOptName == 24, "dat_cache::SetOptLayers takes names of 24 bytes");
// "DAT\" + a layer + "." + a file name + NUL: 4 + 23 + 1 + 35 + 1. The
// longest shipped name is 12 characters (Dat_FileNames, 742 entries, read
// 2026-10-08); a longer one is refused in LoadDatFile, not skipped.
constexpr int kOptPath = 0x40;
}  namespace dat_load { char g_opt[kOptMax][kOptName]; }
namespace dat_load { int g_opt_count; }
namespace {
void WalkDatFile(const char* path);
}  // namespace
// DIV-0089: whether the cache has the language's layer and each optional
// layer (dat_cache::HasLayer, asked once at injection). Read only once the
// cache is armed; until then, and without a cache, the walk is DIV-0005's and
// DIV-0086's.
namespace dat_load { bool g_lang_cached; }
namespace dat_load { bool g_opt_cached[kOptMax]; }

// The file layer the walk reads through and the install's overlay test: the
// game's - File_Open .. Crt_free and GetFileAttributesA, the calls the
// original makes - unless the DIV-0089 self-test stands them in, as it does
// the chunks' handler.
namespace dat_load { dat_cache::Io g_io = dat_cache::GameIo(); }  namespace {
bool InstallHas(const char* path) {
    std::error_code ec;
    return std::filesystem::exists(bof3::os::Path(path), ec);
}
}  namespace dat_load { bool (*g_install_has)(const char*) = InstallHas; }  namespace {
void TakeChunk(void* ctx, const ChunkHeader& h, std::uint8_t* payload);
}  namespace dat_load { dat_cache::ChunkFn g_take = TakeChunk; }

// One overlay of DAT\<name>, `kind` "loc" (DIV-0005) or "opt" (DIV-0086), by
// DIV-0089's precedence (dat_cache::PickOverlay): when armed and the cache has
// the layer, the cache's file or none; otherwise `install`, the install's
// DAT\<layer>.<name>, when it exists - the original's test.
namespace dat_load { void WalkOverlay(const char* kind, const char* layer, bool cached, const char* name, const char* install) {
    static char cache[bof3::os::kMaxPath];  // static: the 16 KB coroutine stack
    const bool armed = dat_cache::Armed();
    bool has = false;
    if (armed && cached) {
        dat_cache::LayerPath(cache, sizeof cache, kind, layer, name);
        has = dat_load::g_io.exists(cache);
    }
    switch (dat_cache::PickOverlay(armed, cached, has)) {
    case dat_cache::From::kCache:
        WalkDatFile(cache);
        break;
    case dat_cache::From::kNone:
        break;
    case dat_cache::From::kInstall:
        if (dat_load::g_install_has(install)) WalkDatFile(install);
        break;
    }
} }

// Set by the walk when a kind-0 chunk lands on the area block (tag 0xC8000,
// AreaMap_Header); LoadDatFile then snapshots its side faces (DIV-0085).
namespace dat_load { bool g_area_block_loaded; }

// LoadDatFile is walking a BOF3X_OPT layer (DIV-0086): the only walk a
// reading row's kind-18 chunk may arrive by (ReadingRowTake).
namespace dat_load { bool g_walking_opt_layer; }

// BOF3X_DATLOG=1: one log line per file LoadDatFile walks - the shipped file
// (the install's DAT\NAME or the cache's), each overlay found - with the file
// index, Frame_Counter, Game_AreaNumber, Game_Mode and the caller's return
// address (docs/asset-loading-path.md section 8). Instrumentation, read once
// at injection; off, nothing is logged and nothing else changes.
namespace dat_load { bool g_datlog; }
namespace dat_load { const void* g_datlog_caller; }
namespace dat_load { int g_datlog_index = -1; }

namespace dat_load { void DatLog(const char* from, const char* path) {
    static std::string module;  // static: the 16 KB coroutine stack
    const char* base = "?";
    auto at = reinterpret_cast<std::uintptr_t>(dat_load::g_datlog_caller);
    std::uintptr_t off = at;
    std::uintptr_t m = 0;
    if (bof3::os::ModulePath(dat_load::g_datlog_caller, &module, &m)) {
        const std::size_t slash = module.find_last_of("\\/");
        base = slash == std::string::npos ? module.c_str() : module.c_str() + slash + 1;
        off = at - m;
    }
    bof3::Log("datlog      f%u area %u mode %u file 0x%03X %s %s caller 0x%08X (%s+0x%X)",
              static_cast<unsigned>(Frame_Counter), static_cast<unsigned>(Game_AreaNumber),
              static_cast<unsigned>(Game_Mode), static_cast<unsigned>(dat_load::g_datlog_index), from, path,
              static_cast<unsigned>(at), base, static_cast<unsigned>(off));
} }

namespace {
// DIV-0113: whether a named layer carries a bank (a kind-2 chunk) at all, read
// once at injection from its files' headers; Snd_LoadBankFile walks the layers
// only then, so with no such layer it does exactly what it did (and its
// shadow comparison against the original stays a like-for-like one).
bool g_opt_banks;

bool LayerFilesHaveBank(const char* pattern, const char* dir) {
    bool bank = false;
    const dat_cache::Io io = dat_cache::GameIo();
    bof3::os::WalkDirectory(pattern, [&](const bof3::os::DirEntry& fd) {
        char path[bof3::os::kMaxPath];
        if (std::snprintf(path, sizeof path, "%s%s", dir, fd.name.c_str()) >= static_cast<int>(sizeof path)) return true;
        std::int8_t kinds[256];
        const int n = io.count(path, kinds, 256);
        for (int k = 0; k < n && !bank; ++k) bank = kinds[k] == 2;
        return !bank;
    });
    return bank;
}

bool OptLayersHaveBanks() {
    for (int i = 0; i < dat_load::g_opt_count; ++i) {
        char pattern[bof3::os::kMaxPath], dir[bof3::os::kMaxPath];
        if (dat_load::g_opt_cached[i] && dat_cache::Root()) {
            std::snprintf(dir, sizeof dir, "%s\\opt\\%s\\dat\\", dat_cache::Root(), dat_load::g_opt[i]);
            std::snprintf(pattern, sizeof pattern, "%s*.DAT", dir);
        } else {
            std::snprintf(dir, sizeof dir, "DAT\\");
            std::snprintf(pattern, sizeof pattern, "DAT\\%s.*.DAT", dat_load::g_opt[i]);
        }
        if (LayerFilesHaveBank(pattern, dir)) return true;
    }
    return false;
}
}  // namespace

void DatLoad_OptLayerChunks(const char* name, dat_cache::ChunkFn fn) {
    if (!name || !g_opt_banks) return;
    if (dat_load::g_datlog) {
        dat_load::g_datlog_caller = __builtin_return_address(0);
        dat_load::g_datlog_index = -1;  // Snd_LoadBankFile's layers, not a Dat_FileNames index
    }
    const dat_cache::ChunkFn was = dat_load::g_take;
    dat_load::g_take = fn;
    for (int i = 0; i < dat_load::g_opt_count; ++i) {  // as LoadDatFile's DIV-0086 loop
        char layer[kOptPath];
        if (4 + std::strlen(dat_load::g_opt[i]) + 1 + std::strlen(name) + 1 > sizeof layer)
            bof3::Fatal("DIV-0086: DAT\\%s.%s does not fit the 0x%X-byte path buffer", dat_load::g_opt[i], name,
                        static_cast<unsigned>(sizeof layer));
        Crt_sprintf(layer, "DAT\\%s.%s", dat_load::g_opt[i], name);
        dat_load::WalkOverlay("opt", dat_load::g_opt[i], dat_load::g_opt_cached[i], name, layer);
    }
    dat_load::g_take = was;
}

namespace {

void WalkDatFile(const char* path) {
    const int handle = dat_load::g_io.open(path, 0, 0);
    if (handle == -1) return;
    if (dat_load::g_datlog) dat_load::DatLog("file", path);

    const int file_size = dat_load::g_io.size(handle);
    auto* file = static_cast<std::uint8_t*>(dat_load::g_io.malloc(file_size));
    dat_load::g_io.read(handle, file, file_size);
    dat_load::g_io.close(handle);

    for (int off = 0; off < file_size;) {
        ChunkHeader h;
        std::memcpy(&h, file + off, sizeof h);
        dat_load::g_take(nullptr, h, file + off + sizeof h);
        off += h.size + static_cast<int>(sizeof h);
    }
    dat_load::g_io.free(file);
}

// --- The reading row's side chunks (kind 18; docs/reading-row.md 1.1 and 3) ---
//
// Three keys: (0, 0) the area's script block at MessagePools + 0, and
// (0x4000, 0) / (0x4000, 1) the system pool's two halves (MsgPool_TakeChunk's
// pool, DIV-0007, wherever it lives). Each holds a copy of the chunk's payload
// (`u32 n, u32 off[n]`, then the composed messages) in memory of ours with no
// arena limit, sixteen zero bytes after it, and the FNV-1a hash of the slot
// table of the block it was loaded over. A kind-0 chunk of the same tag
// retires it (the area's when a new area file's text block lands, the pool's
// with the pool); the retired copy is freed at the next retirement, so a box
// that was open on it never walks freed memory.
struct ReadingRowSide {
    std::uint32_t tag, half;
    unsigned char* data;   // the payload, or null
    std::uint32_t size, n, table_hash;
    unsigned char* retired;
    std::uint32_t retired_size, retired_n;
};
ReadingRowSide g_reading_row[3] = {{0, 0, nullptr, 0, 0, 0, nullptr, 0, 0},
                                   {0x4000, 0, nullptr, 0, 0, 0, nullptr, 0, 0},
                                   {0x4000, 1, nullptr, 0, 0, 0, nullptr, 0, 0}};
bool g_reading_row_any;     // a side chunk was ever taken: nothing below runs until then
constexpr std::uint32_t kReadingRowPad = 16;
// The composed messages are named by the game's words (Msgbox_Base,
// MenuWindows_ListText, the stepper's SetPtr): in the based build they come
// from the game's heap, the arena inside the window (docs/based-image-census.md
// 10.3); elsewhere from the C runtime's heap, as before. Macros, so the other
// builds keep their tokens.
#if defined(BOF3X_BASED)
#define READING_ROW_MALLOC(n) Crt_malloc(n)
#define READING_ROW_FREE(p) Crt_free(p)
#else
#define READING_ROW_MALLOC(n) std::malloc(n)
#define READING_ROW_FREE(p) std::free(p)
#endif

ReadingRowSide* ReadingRowKey(std::uint32_t tag, std::uint32_t half) {
    for (auto& s : g_reading_row)
        if (s.tag == tag && s.half == half) return &s;
    return nullptr;
}

// The slot table of the block a side chunk annotates: n u16 offsets, n the
// first offset over two (tools/ruby_build.py block_slots).
const unsigned char* ReadingRowBlock(std::uint32_t tag, std::uint32_t half) {
    if (tag == 0) return Arena();
    std::uint32_t bytes = 0;
    const std::uint8_t* pool = MsgPool_Moved(&bytes);
    if (!pool) pool = Arena() + 0x4000;
    std::uint32_t table;
    std::memcpy(&table, pool + 4 * half, sizeof table);
    return pool + table;
}

std::uint32_t ReadingRowSlots(const unsigned char* block) {
    std::uint16_t first;
    std::memcpy(&first, block, sizeof first);
    return first / 2u;
}

std::uint32_t ReadingRowHash(const unsigned char* block, std::uint32_t n) {
    std::uint32_t h = 0x811C9DC5u;
    for (std::uint32_t i = 0; i < 2 * n; ++i) h = (h ^ block[i]) * 0x01000193u;
    return h;
}

void ReadingRowRetire(ReadingRowSide& s) {
    if (!s.data) return;
    READING_ROW_FREE(s.retired);
    s.retired = s.data;
    s.retired_size = s.size;
    s.retired_n = s.n;
    s.data = nullptr;
    s.size = s.n = s.table_hash = 0;
}

// A kind-0 chunk of `tag` has landed: its side chunks go with the block.
void ReadingRowDrop(std::uint32_t tag) {
    if (!g_reading_row_any) return;
    for (auto& s : g_reading_row)
        if (s.tag == tag) ReadingRowRetire(s);
}

// Kind 18. Refused loudly: a chunk outside an optional layer, a tag or half
// with no key, a payload too short for its table, an offset outside the
// payload, a payload not ending on a NUL (every composed message ends on one,
// reading-row.md 1.1), and a slot count that is not the block's.
void ReadingRowTake(const ChunkHeader& h, const std::uint8_t* payload) {
    const auto tag = static_cast<unsigned>(h.tag), half = static_cast<unsigned>(h.unread);
    if (!dat_load::g_walking_opt_layer)
        bof3::Fatal("reading row: a kind-18 chunk (tag 0x%X) outside an optional layer (BOF3X_OPT, DIV-0086)", tag);
    ReadingRowSide* const s = ReadingRowKey(h.tag, h.unread);
    if (!s)
        bof3::Fatal("reading row: kind 18 with tag 0x%X half %u - the reader keys only (0, 0), (0x4000, 0) and "
                    "(0x4000, 1)", tag, half);
    const auto size = static_cast<std::uint32_t>(h.size);
    std::uint32_t n = 0;
    if (h.size >= 4) std::memcpy(&n, payload, sizeof n);
    if (h.size < 4 || n > (size - 4) / 4)
        bof3::Fatal("reading row: tag 0x%X half %u: %u bytes cannot hold its slot table", tag, half, size);
    for (std::uint32_t i = 0; i < n; ++i) {
        std::uint32_t off;
        std::memcpy(&off, payload + 4 + 4 * i, sizeof off);
        if (off != 0 && (off < 4 + 4 * n || off >= size))
            bof3::Fatal("reading row: tag 0x%X half %u slot %u: offset 0x%X outside the payload's 0x%X bytes", tag,
                        half, i, off, size);
    }
    if (size > 4 + 4 * n && payload[size - 1] != 0)
        bof3::Fatal("reading row: tag 0x%X half %u: the composed messages do not end on a NUL", tag, half);
    const unsigned char* const block = ReadingRowBlock(h.tag, h.unread);
    const std::uint32_t slots = ReadingRowSlots(block);
    if (slots != n)
        bof3::Fatal("reading row: tag 0x%X half %u has %u slots, the block it lands over %u (a layer built on "
                    "another text layer)", tag, half, n, slots);
    ReadingRowRetire(*s);
    s->data = static_cast<unsigned char*>(READING_ROW_MALLOC(size + kReadingRowPad));
    if (!s->data) bof3::Fatal("reading row: no memory for %u bytes", size);
    std::memcpy(s->data, payload, size);
    std::memset(s->data + size, 0, kReadingRowPad);
    s->size = size;
    s->n = n;
    s->table_hash = ReadingRowHash(block, n);
    if (!g_reading_row_any) bof3::Log("reading row: side chunks of kind 18 taken (docs/reading-row.md 3)");
    g_reading_row_any = true;
}

// A kind-0 chunk: its payload over the arena at its tag (the original's
// case 0), or the system pool's (DIV-0007).
void TakeData(const ChunkHeader& h, std::uint8_t* payload) {
    ReadingRowDrop(h.tag);  // the reading row: a side chunk goes with its block
    if (Gfx_UploadQueueCount && h.tag == 0x10000) Gfx_UploadQueueCount = 0;
    if (MsgPool_TakeChunk(h.tag, payload, static_cast<std::uint32_t>(h.size))) return;  // DIV-0007
    std::memcpy(Arena() + h.tag, payload, static_cast<std::uint32_t>(h.size));
    if (h.tag == 0xC8000) dat_load::g_area_block_loaded = true;
}

// DIVERGENCE DIV-0203: 1 through PatchBytes("DesertDirections") in
// DatLoad_Inject. A language layer's corrected text block - kind 19, group 1
// in the header's fourth word (tools/loc_build.py TEXT_CORRECTIONS: the
// words its translators got wrong against Capcom's Japanese, issue #184) -
// follows the disc's own block of the same tag, kind 0, in the same file.
// On, it lands over that block as a kind-0 chunk would; off, it is skipped
// and the disc's block stays, byte for byte. A group this build has no
// switch for is refused: a layer newer than the engine.
std::uint8_t g_desert_directions = 0;

void TakeCorrected(const ChunkHeader& h, std::uint8_t* payload) {
    if (h.unread != 1)
        bof3::Fatal("DIV-0203: a corrected text block (kind 19, tag 0x%X) of group %u; this build knows group 1 "
                    "(DesertDirections) alone - rebuild the language layer with this build's tools/loc_build.py",
                    static_cast<unsigned>(h.tag), static_cast<unsigned>(h.unread));
    bof3::Log("DIV-0203    corrected text block, tag 0x%X, area %u: %s", static_cast<unsigned>(h.tag),
              static_cast<unsigned>(Game_AreaNumber),
              g_desert_directions ? "taken" : "skipped (DesertDirections off: the disc's text)");
    if (g_desert_directions) TakeData(h, payload);
}

// One chunk, by its kind: the original's switch and our kinds, for the
// install's file and the cache's walk alike.
void TakeChunk(void*, const ChunkHeader& h, std::uint8_t* payload) {
    switch (h.kind) {
    case 0:
        TakeData(h, payload);
        break;
    case 1:
        LoadImageChunk(h.tag, payload, h.size);
        break;
    case 2:
        Snd_LoadBank(h.tag, payload, h.size);
        break;
    case 3: {
        void* copy = Crt_malloc(h.size);
        std::memcpy(copy, payload, static_cast<std::uint32_t>(h.size));
        // DIV-0016: the string draw's glyph-index guard follows the table
        // loaded, set here as well as in our Font_SetGlyphData, so that it
        // holds when that one is Capcom's (an A/B side that keeps this
        // loader ours and the font setter original trapped on DIV-0052's
        // suffix glyph 0xA6B, 2026-09-25).
        TextDraw_SetGlyphCount(static_cast<unsigned>(h.size) / 0x120);
        Font_SetGlyphData(copy, h.size);
        break;
    }
    case 4:  // DIV-0006: ours. No shipped file has one (census of 742).
        TextAdvance_Set(payload, static_cast<std::uint32_t>(h.size), h.tag);
        break;
    case 5:  // DIV-0008: ours.
        NameTables_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 6:  // DIV-0014: ours.
        TitleMenu_SetWidths(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 7:  // DIV-0015: ours.
        ConfigText_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 8:  // DIV-0018: ours.
        MenuVerbs_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 9:  // DIV-0019: ours.
        BattleCommands_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 10:  // DIV-0020: ours.
        CharNames_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 11:  // DIV-0020: ours.
        CharNames_ApplyMerchant(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 12:  // DIV-0052: ours.
        BattleMessages_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 13:  // DIV-0057: ours.
        TextPairs_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 14:  // DIV-0038: ours.
        PauseText_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 15:  // DIV-0064: ours.
        Labels_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 16:  // DIV-0069: ours.
        FishingText_Apply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 17:  // DIV-0148: ours.
        ScenaSc15_RollApply(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 18:  // the reading row (docs/reading-row.md 1.1 and 3): ours.
        ReadingRowTake(h, payload);
        break;
    case 19:  // DIV-0203: ours.
        TakeCorrected(h, payload);
        break;
    case 20:  // the disc's save names (tools/loc_build.py save_names_chunk): the launcher's save editor
              // reads them, the game does not. Ours (DIV-0211).
        break;
    case 21:  // the town warp's table (tag 0) and text (tag 1) from a disc-patch mod
              // (tools/disc_patch_build.py; docs/town-warp.md 4): taken only with TownWarp on. Ours (DIV-0225).
        field_idle::TownWarpTake(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    case 22:  // the name entry's grid (docs/new-game-round.md 5a; tools/loc_build.py): ours, read by
              // src/game/menu/name_grid.cpp. Nothing calls the routine yet (the round's stage B).
        name_grid::NameGrid_Take(h.tag, payload, static_cast<std::uint32_t>(h.size));
        break;
    default:
        break;
    }
}

}  // namespace

const unsigned char* DatLoad_ReadingRow(std::uint32_t tag, std::uint32_t half, std::uint32_t slot) {
    if (!g_reading_row_any) return nullptr;
    ReadingRowSide* const s = ReadingRowKey(tag, half);
    if (!s || !s->data || slot >= s->n) return nullptr;
    std::uint32_t off;
    std::memcpy(&off, s->data + 4 + 4 * slot, sizeof off);
    if (off == 0) return nullptr;
    const unsigned char* const block = ReadingRowBlock(tag, half);
    if (ReadingRowSlots(block) != s->n || ReadingRowHash(block, s->n) != s->table_hash) {
        // The block under the box is not the one the side chunk was loaded
        // over - a path that rewrote it without LoadDatFile (a quickload into
        // another area). Its own message is played from now on; said once.
        bof3::Log("reading row: tag 0x%X half %u no longer matches its block; its own text plays",
                  static_cast<unsigned>(tag), static_cast<unsigned>(half));
        ReadingRowRetire(*s);
        return nullptr;
    }
    return s->data + off;
}

bool DatLoad_ReadingRowHolds(const unsigned char* p) {
    if (!g_reading_row_any) return false;
    for (const auto& s : g_reading_row) {
        if (s.data && p >= s.data + 4 + 4 * s.n && p < s.data + s.size) return true;
        if (s.retired && p >= s.retired + 4 + 4 * s.retired_n && p < s.retired + s.retired_size) return true;
    }
    return false;
}

// --- DIV-0223 CampMasters: another area's text block (dat_load.h) -------------

namespace {

// The chunks of a text block: tag 0, kind 0 (the block), 19 (DIV-0203's
// corrected block) and 18 (the reading row's side chunk).
bool TextBlockChunk(const ChunkHeader& h) { return h.tag == 0 && (h.kind == 0 || h.kind == 19 || h.kind == 18); }

std::uint32_t g_text_block_bytes;

void MeasureTextBlock(void*, const ChunkHeader& h, std::uint8_t*) {
    if (!TextBlockChunk(h) || h.kind == 18 || h.size <= 0) return;
    if (static_cast<std::uint32_t>(h.size) > g_text_block_bytes) g_text_block_bytes = static_cast<std::uint32_t>(h.size);
}

void LandTextBlock(void* ctx, const ChunkHeader& h, std::uint8_t* payload) {
    if (TextBlockChunk(h)) TakeChunk(ctx, h, payload);
}

// The standing area's tag-0 side chunk while another area's text is in place.
ReadingRowSide g_text_side_aside = {0, 0, nullptr, 0, 0, 0, nullptr, 0, 0};
bool g_text_side_held;

// LoadDatFile(file_index) with its chunks handed to `fn`; the handler put back
// after (the walk is synchronous: File_LoadDone is a constant 1 on the PC).
void WalkTextBlock(int file_index, dat_cache::ChunkFn fn) {
    const dat_cache::ChunkFn was = dat_load::g_take;
    dat_load::g_take = fn;
    LoadDatFile(file_index);
    dat_load::g_take = was;
}

}  // namespace

std::uint32_t DatLoad_TextBlockBytes(int file_index) {
    g_text_block_bytes = 0;
    WalkTextBlock(file_index, MeasureTextBlock);
    return g_text_block_bytes;
}

void DatLoad_TextBlockLand(int file_index) {
    if (g_text_side_held) bof3::Fatal("DIV-0223: a second text block over the arena before the first was put back");
    // The standing area's side chunk out of the key's reach, so that the
    // landing kind 0 retires nothing of it (ReadingRowDrop).
    ReadingRowSide& s = g_reading_row[0];
    g_text_side_aside = s;
    g_text_side_held = true;
    s.data = nullptr;
    s.size = s.n = s.table_hash = 0;
    s.retired = nullptr;
    s.retired_size = s.retired_n = 0;
    WalkTextBlock(file_index, LandTextBlock);
}

void DatLoad_TextBlockPutSideBack() {
    if (!g_text_side_held) return;
    ReadingRowSide& s = g_reading_row[0];
    // The landed file's side chunk (if any) becomes the retired copy, freed
    // at the next retirement as any retired one; the set-aside chunk's own
    // retired copy, unread since the swap, is freed now.
    unsigned char* const landed = s.data;
    const std::uint32_t landed_size = s.size, landed_n = s.n;
    READING_ROW_FREE(s.retired);
    READING_ROW_FREE(g_text_side_aside.retired);
    s = g_text_side_aside;
    s.retired = landed;
    s.retired_size = landed_size;
    s.retired_n = landed_n;
    g_text_side_aside = {0, 0, nullptr, 0, 0, 0, nullptr, 0, 0};
    g_text_side_held = false;
}

namespace {

// BOF3X_OPT into g_opt, refusing - loudly, at start-up - what the walk could
// only skip: a name too long or with a character a file name must not carry,
// one named twice, more than kOptMax, a layer with no file installed, and a
// text layer under another language than BOF3X_LANG's (its names are glyph
// codes of that language's font, DIV-0008). Which layer is text, and of which
// language, is common/language_tags.h's rule, the launcher's too: it drops such
// a layer with a warning before the game starts, so this only fires for a
// BOF3X_OPT set by hand.
void ReadOptLayers() {
    char list[kOptMax * kOptName];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_OPT", list, sizeof list);
    if (n >= sizeof list) bof3::Fatal("DIV-0086: BOF3X_OPT is %u characters; at most %u", static_cast<std::uint32_t>(n), (unsigned)sizeof list - 1);
    if (n == 0 || std::strcmp(list, "original") == 0 || std::strcmp(list, "none") == 0) return;
    for (char* p = list;;) {
        char* end = std::strchr(p, ',');
        const std::size_t len = end ? static_cast<std::size_t>(end - p) : std::strlen(p);
        if (dat_load::g_opt_count == kOptMax) bof3::Fatal("DIV-0086: BOF3X_OPT names more than %d layers", kOptMax);
        if (len == 0 || len >= kOptName) bof3::Fatal("DIV-0086: BOF3X_OPT: a layer name of %u characters (1..%d)",
                                                     (unsigned)len, kOptName - 1);
        char* name = dat_load::g_opt[dat_load::g_opt_count];
        std::memcpy(name, p, len);
        name[len] = 0;
        for (const char* c = name; *c; ++c)
            if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-'))
                bof3::Fatal("DIV-0086: BOF3X_OPT: layer \"%s\" has a character other than a letter, digit or -", name);
        for (int i = 0; i < dat_load::g_opt_count; ++i)
            if (std::strcmp(dat_load::g_opt[i], name) == 0) bof3::Fatal("DIV-0086: BOF3X_OPT names %s twice", name);
        char pattern[kOptPath];
        Crt_sprintf(pattern, "DAT\\%s.*.DAT", name);
        const bool found = bof3::os::WalkDirectory(pattern, [](const bof3::os::DirEntry&) { return false; }) != 0;
        // DIV-0109..0111 (docs/launcher-suites.md 9): a layer may be only songs, sound
        // files or .data ranges, which the cache alone holds (importer.py
        // install refuses them)
        const bool parts = dat_cache::HasLayerPart(name, "bgm") || dat_cache::HasLayerPart(name, "snd") ||
                           dat_cache::HasLayerPart(name, "exe");
        if (!found && !dat_cache::HasLayer("opt", name) && !parts)  // DIV-0089: or the cache's opt\<layer>\dat
            bof3::Fatal("DIV-0086: BOF3X_OPT names %s, but there is no %s (tools/importer.py install --opt %s)%s%s%s",
                        name, pattern, name, dat_cache::Root() ? " and no " : "",
                        dat_cache::Root() ? dat_cache::Root() : "",
                        dat_cache::Root() ? "\\opt\\<layer>\\ with dat, bgm, snd or exe that its manifest lists" : "");
        // DIV-0111: .data ranges are laid by the exe host at map time
        // (exe_image.cpp); the hosted build keeps the loader's .data, Capcom's,
        // as the reference its A/B switch and shadow tests compare against.
        if (dat_cache::HasLayerPart(name, "exe") && !bof3::IsExeHost())
            bof3::Fatal("DIV-0111: BOF3X_OPT names %s, whose .data ranges only bof3x.exe lays (the exe host); the hosted "
                        "build (--host bof3) runs Capcom's .data as loaded - leave %s out of BOF3X_OPT for it",
                        name, name);
        if (const char* tag = bof3x::LayerLanguage(name)) {
            if (!bof3x::SamePrimaryLanguage(dat_load::g_lang, tag))
                bof3::Fatal("DIV-0086: layer %s is %s text; BOF3X_LANG is \"%s\"", name, tag, dat_load::g_lang);
        }
        ++dat_load::g_opt_count;
        if (!end) break;
        p = end + 1;
    }
}

// DIV-0080's old switch. Area 4's walls were written by coordinate from a table
// in our code, on unless BOF3X_AREA4_WALLS=0; they are now the area4-walls
// layer, built from the player's Western PSX disc and named in BOF3X_OPT
// (docs/opt-layers.md section 1), which the launcher names by default when it
// is installed. A script still asking for the shipped map (0) gets it when
// the layer is not named, with a line, and is refused when it is (the
// launcher's default, or BOF3X_OPT): it would get walls it asked to be
// without. Anything else asked for walls this switch no longer gives, and is
// refused rather than ignored.
void RetiredAreaWallsSwitch() {
    char text[16];
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_AREA4_WALLS", text, sizeof text);
    if (n == 0) return;
    if (n == 1 && text[0] == '0') {
        for (int i = 0; i < dat_load::g_opt_count; ++i)
            if (std::strcmp(dat_load::g_opt[i], "area4-walls") == 0)
                bof3::Fatal("DIV-0080: BOF3X_AREA4_WALLS=0 is retired, and BOF3X_OPT names area4-walls (the "
                            "launcher's default when it is installed); BOF3X_OPT=none, or an ini opt=none, "
                            "plays the shipped map");
        bof3::Log("DIV-0080: BOF3X_AREA4_WALLS is retired; area 4's map is the one loaded, BOF3X_OPT not naming "
                  "area4-walls");
        return;
    }
    bof3::Fatal("DIV-0080: BOF3X_AREA4_WALLS is retired - area 4's walls are the area4-walls layer from a Western "
                "PSX disc (tools/importer.py build and install, on by default with such a disc; BOF3X_OPT=area4-walls)");
}

// --- BOF3X_SHADOW=dat_cache: DIV-0089 through LoadDatFile ---------------------
//
// LoadDatFile itself on a synthetic cache and install (dat_cache's in-memory
// files), the chunks' handler stood in by a recorder: what is walked, in what
// order, from where. Two names the game's table holds (their strings only; no
// file of the game's is read). The install has DAT\<name> and three overlays;
// the cache holds <name> whole (base, zh, base by the manifest's slots), the
// language layer with a file for <name>, and the layer lay-a with a file for
// <name2> only - so its stale DAT\lay-a.<name> must not be walked, as
// importer.py install would have removed it - and not the layer lay-b.
struct Walked {
    std::uint32_t tag;
    std::uint8_t first;
};
std::vector<Walked>* g_walked;
void RecordChunk(void*, const ChunkHeader& h, std::uint8_t* payload) {
    g_walked->push_back({h.tag, h.size > 0 ? payload[0] : std::uint8_t{0}});
}
bool SameWalk(const std::vector<Walked>& a, const std::vector<Walked>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (a[i].tag != b[i].tag || a[i].first != b[i].first) return false;
    return true;
}

void CacheSelfTest() {
    int index = -1, index2 = -1;
    for (unsigned i = 0; i < Dat_FileNames_count && index2 < 0; ++i) {
        const char* n = Dat_FileNames[i];
        if (!n || std::strlen(n) > 12) continue;
        if (index < 0) index = static_cast<int>(i);
        else if (!bof3::os::SameName(n, Dat_FileNames[index])) index2 = static_cast<int>(i);
    }
    if (index2 < 0) bof3::Fatal("DIV-0089 self-test: Dat_FileNames has no two names");
    const std::string name = Dat_FileNames[index].Native(), name2 = Dat_FileNames[index2].Native();
    const std::string root = "T:\\bof3x-dat-selftest";
    using dat_cache::TestContainer;
    std::vector<dat_cache::TestFile> files = {
        {root + "\\base\\dat\\" + name, TestContainer({{0, 0x10, 4, 1}, {0, 0x20, 4, 2}})},
        {root + "\\loc\\zh-CN\\dat\\" + name, TestContainer({{0, 0x30, 4, 3}})},
        {root + "\\loc\\xx-TEST\\dat\\" + name, TestContainer({{0, 0x40, 4, 4}})},
        {root + "\\opt\\lay-a\\dat\\" + name2, TestContainer({{0, 0xA0, 4, 10}})},
        {"DAT\\" + name, TestContainer({{0, 0x50, 4, 5}})},
        {"DAT\\xx-TEST." + name, TestContainer({{0, 0x60, 4, 6}})},
        {"DAT\\lay-a." + name, TestContainer({{0, 0x70, 4, 7}})},
        {"DAT\\lay-b." + name, TestContainer({{0, 0x80, 4, 8}})},
        {"DAT\\" + name2, TestContainer({{0, 0x90, 4, 9}})}};
    const std::string hash(64, 'a');
    const std::string manifest = "[meta]\ntarget = \"pc-zh\"\n\n[cache]\nassets = [\n"
                                 "  [\"" + name + "\", 0, \"base\", \"pc-zh:chunk\", \"" + hash + "\"],\n"
                                 "  [\"" + name + "\", 1, \"loc/zh-CN\", \"pc-zh:chunk\", \"" + hash + "\"],\n"
                                 "  [\"" + name + "\", 2, \"base\", \"pc-zh:chunk\", \"" + hash + "\"],\n]\n";
    std::vector<std::string> opened;
    const dat_cache::Io io = dat_cache::TestIo(&files, &opened);
    char error[512];
    if (!dat_cache::TestBegin(root.c_str(), manifest.c_str(), io, error, sizeof error))
        bof3::Fatal("DIV-0089 self-test: the LoadDatFile cache refused: %s", error);

    char lang[sizeof dat_load::g_lang];
    std::memcpy(lang, dat_load::g_lang, sizeof lang);
    char opt[kOptMax][kOptName];
    std::memcpy(opt, dat_load::g_opt, sizeof opt);
    const int opt_count = dat_load::g_opt_count;
    const bool lang_cached = dat_load::g_lang_cached;
    bool opt_cached[kOptMax];
    std::memcpy(opt_cached, dat_load::g_opt_cached, sizeof opt_cached);
    const dat_cache::Io saved_io = dat_load::g_io;
    const auto saved_has = dat_load::g_install_has;
    const dat_cache::ChunkFn saved_take = dat_load::g_take;

    std::strcpy(dat_load::g_lang, "xx-TEST");
    std::strcpy(dat_load::g_opt[0], "lay-a");
    std::strcpy(dat_load::g_opt[1], "lay-b");
    dat_load::g_opt_count = 2;
    dat_load::g_lang_cached = dat_cache::HasLayer("loc", dat_load::g_lang);
    dat_load::g_opt_cached[0] = dat_cache::HasLayer("opt", "lay-a");
    dat_load::g_opt_cached[1] = dat_cache::HasLayer("opt", "lay-b");
    dat_load::g_io = io;
    dat_load::g_install_has = io.exists;
    dat_load::g_take = RecordChunk;
    std::vector<Walked> walked;
    g_walked = &walked;
    const auto opened_any = [&](const std::string& p) {
        for (const std::string& o : opened)
            if (bof3::os::SameName(o.c_str(), p.c_str())) return true;
        return false;
    };

    // Armed: the cache's container in slot order, its language file, nothing
    // for lay-a (the cache's layer lacks <name>), the install's lay-b; none of
    // the install's files the cache stands for opened.
    const std::vector<Walked> want_cache = {{0x10, 1}, {0x30, 3}, {0x20, 2}, {0x40, 4}, {0x80, 8}};
    LoadDatFile(index);
    const bool cache = dat_load::g_lang_cached && dat_load::g_opt_cached[0] && !dat_load::g_opt_cached[1] && SameWalk(walked, want_cache) &&
                       !opened_any("DAT\\" + name) && !opened_any("DAT\\xx-TEST." + name) &&
                       !opened_any("DAT\\lay-a." + name);
    // Armed, a name the manifest lacks: the install's container, the cache's
    // lay-a file; the cache's language layer has no <name2>, so none.
    walked.clear();
    opened.clear();
    LoadDatFile(index2);
    const bool other = SameWalk(walked, {{0x90, 9}, {0xA0, 10}}) && !opened_any("DAT\\xx-TEST." + name2);
    // Not armed: exactly the install's walk, DIV-0005's and DIV-0086's.
    walked.clear();
    opened.clear();
    dat_cache::TestSetArmed(false);
    const std::vector<Walked> want_install = {{0x50, 5}, {0x60, 6}, {0x70, 7}, {0x80, 8}};
    LoadDatFile(index);
    const bool install = SameWalk(walked, want_install) && opened.size() == 4;
    // The controls: the armed walk as each wrong precedence would give it -
    // the install's container, the install's stale lay-a file, the install's
    // language file over the cache's, the cache's base and zh files one after
    // the other - each refused by the comparison.
    unsigned refused = 0;
    refused += !SameWalk({{0x50, 5}, {0x40, 4}, {0x80, 8}}, want_cache);
    refused += !SameWalk({{0x10, 1}, {0x30, 3}, {0x20, 2}, {0x40, 4}, {0x70, 7}, {0x80, 8}}, want_cache);
    refused += !SameWalk({{0x10, 1}, {0x30, 3}, {0x20, 2}, {0x60, 6}, {0x80, 8}}, want_cache);
    refused += !SameWalk({{0x10, 1}, {0x20, 2}, {0x30, 3}, {0x40, 4}, {0x80, 8}}, want_cache);

    std::memcpy(dat_load::g_lang, lang, sizeof lang);
    std::memcpy(dat_load::g_opt, opt, sizeof opt);
    dat_load::g_opt_count = opt_count;
    dat_load::g_lang_cached = lang_cached;
    std::memcpy(dat_load::g_opt_cached, opt_cached, sizeof opt_cached);
    dat_load::g_io = saved_io;
    dat_load::g_install_has = saved_has;
    dat_load::g_take = saved_take;
    g_walked = nullptr;
    dat_cache::TestEnd();

    if (!cache || !other || !install || refused != 4)
        bof3::Fatal("DIV-0089 self-test: LoadDatFile from the cache %s, a name it lacks %s, unarmed %s; controls "
                    "refused %u of 4",
                    cache ? "ok" : "WRONG", other ? "ok" : "WRONG", install ? "ok" : "WRONG", refused);
    bof3::Log("shadow      DIV-0089 self-test: LoadDatFile(%d) %s from the cache in slot order with the cache's "
              "language file, no stale lay-a, the install's lay-b; %s from the install with the cache's lay-a; "
              "unarmed the install's four; 4 controls refused",
              index, name.c_str(), name2.c_str());
}

// DIV-0102 (docs/disc-only-install.md): the port's own Chinese text
// is in the PC's DAT\ alone. With BOF3X_LANG unset or "original" it plays
// from the cache's loc\zh-CN layer (built from the PC's DAT\) or from a PC
// install (the cache's [build] install_kind, common/cache_manifest.h
// InstallChineseText - not BOF3.exe beside the game, docs/exe-retire-round.md
// X1; the hosted build and BOF3X_EXEFILE=1 still ask the file); otherwise - a
// disc-only install - every Chinese chunk is missing and the game would play
// without text, so it is refused here, naming the languages the install and
// the cache hold. The launcher's rule is the same (ConfigOriginalAvailable).
void RefuseOriginalWithoutChinese() {
    if (dat_load::g_lang[0] || dat_cache::HasLayer("loc", "zh-CN")) return;
    std::string where;
    const bof3x::CacheManifest m = bof3x::ManifestReadEnvironment(&where);
    if (!m.error.empty()) bof3::Fatal("DIV-0102: %s", bof3x::ManifestRefusal(m, where).c_str());
    if (const std::string note = bof3x::ManifestKindNoteOnce(m); !note.empty()) bof3::Log("DIV-0102    %s", note.c_str());
    if (bof3x::InstallChineseText(m, false, bof3x::InstallAskEngine(!bof3::IsExeHost(), bof3::ExeFile_Present()))) return;
    std::string held;
    for (const char* tag : bof3x::kLanguageTags) {
        char pattern[32];
        std::snprintf(pattern, sizeof pattern, "DAT\\%s.*.DAT", tag);
        const bool installed = bof3::os::WalkDirectory(pattern, [](const bof3::os::DirEntry&) { return false; }) != 0;
        if (!installed && !dat_cache::HasLayer("loc", tag)) continue;
        if (!held.empty()) held += ", ";
        held += tag;
    }
    bof3::Fatal("DIV-0102: BOF3X_LANG is unset or \"original\" (the port's Chinese text), but this is a "
                "disc-only install: its cache is not built from the PC game and has no loc\\zh-CN layer%s, so "
                "there is no Chinese text to play. Set BOF3X_LANG (bof3x.ini's language=) to a language it holds: %s",
                dat_cache::Root() ? "" : " (no BOF3X_CACHE)",
                held.empty() ? "none - build one: importer.py build --lang <tag>, install --lang <tag>" : held.c_str());
}

}  // namespace

void DatLoad_Inject() {
    if (bof3::WantsShadow("dat_cache")) {
        dat_cache::SelfTest();
        CacheSelfTest();
        bof3::ExeImage_OptSelfTest();  // DIV-0111's reader (the exe host lays it; this tests it on synthetic files)
    }
    dat_cache::Configure();  // DIV-0089: before the layers are read, whose test it answers too
    const std::uint32_t n = bof3::os::GetEnv("BOF3X_LANG", dat_load::g_lang, sizeof dat_load::g_lang);
    if (n == 0 || n >= sizeof dat_load::g_lang || std::strcmp(dat_load::g_lang, "original") == 0) dat_load::g_lang[0] = 0;
    // The bare codes of before 2026-10-08 are retired, not read (DIV-0005):
    // DAT\en.* is no overlay this project builds any more.
    if (const char* use = bof3x::RetiredLanguageReplacement(dat_load::g_lang))
        bof3::Fatal("DIV-0005: BOF3X_LANG=%s is retired; use %s", dat_load::g_lang, use);
    {
        // The launcher's preset (src/launcher/config.h, docs/launcher-settings.md
        // "preset="), logged once beside the language. Read only to be logged:
        // the launcher has already applied it, through BOF3X_OFF and the others.
        char preset[32];
        const std::uint32_t pn = bof3::os::GetEnv("BOF3X_PRESET", preset, sizeof preset);
        bof3::Log("preset      %s (BOF3X_PRESET), language %s",
                  pn == 0 ? "none named (not started by the launcher)" : pn >= sizeof preset ? "(too long)" : preset,
                  dat_load::g_lang[0] ? dat_load::g_lang : "original");
    }
    RefuseOriginalWithoutChinese();  // DIV-0102
    if (dat_load::g_lang[0]) MsgPool_Relocate();  // DIV-0007: English text runs past the pool's place
    if (dat_load::g_lang[0]) bof3::Log("DIV-0005: language overlays DAT\\%s.*.DAT", dat_load::g_lang);
    ReadOptLayers();
    dat_cache::SetOptLayers(dat_load::g_opt, dat_load::g_opt_count);  // DIV-0109, DIV-0110: the music seam and Sound_LoadStream ask these
    for (int i = 0; i < dat_load::g_opt_count; ++i) bof3::Log("DIV-0086: optional layer %d, DAT\\%s.*.DAT", i + 1, dat_load::g_opt[i]);
    for (int i = 0; i < dat_load::g_opt_count; ++i)
        for (const char* part : {"bgm", "snd", "exe"})
            if (dat_cache::HasLayerPart(dat_load::g_opt[i], part))
                bof3::Log("DIV-0086    layer %s: the cache's opt\\%s\\%s (%s)", dat_load::g_opt[i], dat_load::g_opt[i], part,
                          part[0] == 'b' ? "songs and banks, before base\\bgm"
                          : part[0] == 's' ? "Sound_LoadStream's files, before base\\snd"
                                           : ".data ranges, laid by the exe host");
    if (dat_load::g_lang[0]) dat_load::g_lang_cached = dat_cache::HasLayer("loc", dat_load::g_lang);  // DIV-0089
    for (int i = 0; i < dat_load::g_opt_count; ++i) dat_load::g_opt_cached[i] = dat_cache::HasLayer("opt", dat_load::g_opt[i]);
    g_opt_banks = OptLayersHaveBanks();  // DIV-0113
    if (g_opt_banks) bof3::Log("DIV-0113    a named layer carries a sound bank: Snd_LoadBankFile walks the layers too");
    if (dat_cache::Root()) {
        if (dat_load::g_lang[0])
            bof3::Log("DIV-0089    language %s: %s", dat_load::g_lang, dat_load::g_lang_cached ? "the cache's loc layer" : "the install's");
        for (int i = 0; i < dat_load::g_opt_count; ++i)
            bof3::Log("DIV-0089    layer %s: %s", dat_load::g_opt[i], dat_load::g_opt_cached[i] ? "the cache's opt layer" : "the install's");
    }
    RetiredAreaWallsSwitch();
    char datlog[4];
    const std::uint32_t dn = bof3::os::GetEnv("BOF3X_DATLOG", datlog, sizeof datlog);
    dat_load::g_datlog = dn > 0 && dn < sizeof datlog && std::strcmp(datlog, "0") != 0;
    if (dat_load::g_datlog) bof3::Log("datlog      BOF3X_DATLOG: a line per file LoadDatFile walks");
    {
        const std::uint8_t was = 0, is = 1;  // DIV-0203: a language layer's corrected text blocks (TakeCorrected)
        bof3::PatchBytes("DesertDirections", &g_desert_directions, &was, &is, 1);
    }
}
