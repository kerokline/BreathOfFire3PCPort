// The Jukebox (launcher.rc IDD_MUSIC; docs/music-player.md): the game's songs
// and recorded streams from each source the install has, one at a time.
// music_player.cpp's lists, names and dialog procedure, less the windows; the
// sound is jukebox_play.cpp's. The texts are the Win32 window's, word for word.
//
// Three sources, each a radio button greyed when the install lacks it (the
// Config screen's rule): the PlayStation disc's songs in the cache's
// base\bgm\, played by the engine's sequencer; the PSP disc's, from a cache
// built from a PSP disc alone (base\bgm\ again, the manifest's bgm rows name
// the build) or from the psp-music layer's opt\psp-music\bgm\ beside a
// PlayStation disc's (DIV-0109); and the PC port's MP3s in BGM\, looped at
// DIV-0081's measured points where the table has a row, else rewound to the
// file's start. A song number is the game's, so a list holds each song once.
// After the songs, each source lists the game's 11 recorded streams, each the
// file the game's lookup lands on with that source's version in play
// (DIV-0089, DIV-0110, DIV-0129, DIV-0150, DIV-0106, DIV-0215); a stream a
// source lacks is listed grey with its reason, and can still be chosen: Play
// then says why it does not play. Songs loop until stopped (the owner's call,
// 2026-10-11); a song that plays once in the game plays once here.
//
// Shown in place of the title page, from its Jukebox button, as the Sources
// page is (the Win32 launcher shows a window of its own); Close, Escape and
// the pad's circle (the Win32 window's IDCANCEL) stop the sound and go back.
// The window fits the page area as launcher.rc lays it out (320 x 186 dialog
// units against about 350 x 214): every place is launcher.rc's less the
// window's margin of 7 units. The source note and the status are areas of
// launcher.rc's size that scroll where the Win32 labels cut a long text.
//
// Four lists, by the buttons under the sources (the owner's layout,
// 2026-12-15, issue 381; docs/music-player.md section 7): the songs; the
// misc. effects, by place - an area, or a family of containers; the voice
// lines, by character; the spells' effects. The effects are the kind-2 banks
// of the DAT containers, the voice lines the numbered SND files. A list is
// read when it is chosen, never before.
//
// DIV-0113: the battle-chord box, over the settings' opt= as read. The
// player's choice goes into Pages::chord (-1 untouched, 0 off, 1 on), which
// the Game Options page's Apply writes with the suites on Play and on Back
// (SuitesOptEdit), as the Win32 window's DialogState::chord: a box ticked and
// unticked again writes the line back byte for byte.
#include "launcher/ui/pages.h"

#include "audio/song.h"
#include "launcher/start.h"
#include "launcher/ui/jukebox_play.h"
#include "launcher/ui/ui.h"

#include "os/wide_file.h"
#if defined(__APPLE__)
#include "launcher/ui/tool_run.h"   // LauncherDataDir: the names files in bof3x.app's Contents/Resources
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <utility>

namespace bof3x::ui {

namespace {

enum Source { kPsx, kPsp, kPc, kSources };
const char* const kSourceLabel[kSources] = {"PlayStation disc", "PSP disc", "PC port"};

enum Group { kSongs, kMisc, kVoices, kSpells, kGroups };
const char* const kGroupLabel[kGroups] = {"Songs", "Misc. Effects", "Voices", "Spells"};
const char* const kItemLabel[kGroups] = {"Song:", "Effect:", "Voice:", "Spell:"};
const char* const kFilterLabel[kGroups] = {"", "Place:", "Character:", ""};

enum class What { kSong, kStream, kCue, kVoice };

struct Entry {
    What what = What::kSong;
    unsigned number = 0;    // the song number, or the stream's id (Sound_LoadStream kind 0)
    bool stream = false;
    std::wstring why;       // a stream the source lacks: why (it is listed grey); empty when it plays
    std::wstring path;      // the song file
    std::wstring bank_dir;  // its bank\ (the cache's songs): the directory's own, base\bgm or a layer's
    std::wstring where;     // the disc's own name for it
    bool loops = false;
    std::string label;      // an effect's or a voice line's entry in the list
    std::vector<cue_bank::Voice> voices;   // an effect's samples
};

// The second list: a place (its containers) or a character (its number).
struct Filter {
    std::string label;
    std::vector<std::wstring> files;   // a place's containers, whole paths
    int character = -1;                // a voice line's KK; kOtherVoices: the lines with none
};
constexpr int kOtherVoices = 100;

struct State {
    std::vector<Entry> songs[kSources];
    std::wstring why[kSources];        // why a source has no songs
    std::wstring group_why[kSources];  // why a source is grey for `group`
    std::vector<std::string> names;    // music-names.tsv: index = song number
    std::vector<bool> hidden;          // music-names.tsv rows marked same-notes
    std::vector<std::string> stream_names;   // music-names.tsv rows keyed by a stream's name: index = its id
    std::map<std::string, std::string> other_names;   // music-names.tsv rows "spell NNN", "character K", "effect FILE BCC"
    std::map<unsigned, std::string> area_names;       // save-names.tsv's area rows
    ChordState chord;
    std::wstring root, game_dir;       // the cache and the game folder
    int group = kSongs;
    std::wstring dat[kSources], snd[kSources];   // where a source's containers and voice lines are; "" when it has none
    std::wstring dat_why[kSources], snd_why[kSources];
    bool psp_same = false;             // a PSP disc is a source, and base\\dat is another's: the same banks but one
    std::vector<Entry> view;           // the first list: `group`'s entries from `source`, under `filter`
    std::vector<Filter> filters;       // the second list: empty for the songs and the spells
    std::vector<std::string> filter_items;
    int filter = 0;
    bool audition = false;             // an effect list: Play was pressed, so a new choice sounds at once, until Stop
    bool have[kSources] = {};          // a source `group` has something to play from: its radio button usable
    int first = -1;                    // the first such source
    int source = -1;
    std::vector<std::string> items;    // the song box's entries for `source`
    std::vector<bool> grey;
    int chosen = 0;
    std::string note, status;
    bool open = false;                 // the sound device opened
    bool playing = false;
    bool focus = false;                // the frame the page opened: Close takes the focus
};
State g_s;
bool g_shown = false;   // between JukeboxBegin and its Close (JukeboxText says it)

// ---- the sources and their song lists ------------------------------------------

// NNN.DAT, NNNN.DAT (the PC's once-only files): the song number, or -1.
int SongNumber(const wchar_t* name, bool* once) {
    if (!(name[0] >= L'0' && name[0] <= L'9' && name[1] >= L'0' && name[1] <= L'9' && name[2] >= L'0' &&
          name[2] <= L'9'))
        return -1;
    const wchar_t* rest = name + 3;
    *once = *rest == L'N' || *rest == L'n';
    if (*once) ++rest;
    // lstrcmpiW(rest, L".DAT"): ASCII case not counted
    const wchar_t* dat = L".DAT";
    for (; *rest && *dat; ++rest, ++dat)
        if ((*rest >= L'a' && *rest <= L'z' ? *rest - L'a' + L'A' : *rest) != *dat) return -1;
    if (*rest || *dat) return -1;
    return (name[0] - L'0') * 100 + (name[1] - L'0') * 10 + (name[2] - L'0');
}

// Each file (not a folder) of `dir`, in the system's order (FindFirstFileW's on Windows).
template <typename F>
void EachFile(const std::wstring& dir, F f) {
    for (const bof3::os::MatchW& m : bof3::os::MatchesW(dir + L"*"))
        if (!m.directory) f(m.name.c_str());
}

void Sort(std::vector<Entry>& v) {
    for (std::size_t i = 1; i < v.size(); ++i)
        for (std::size_t j = i; j > 0 && v[j].number < v[j - 1].number; --j) std::swap(v[j], v[j - 1]);
}

// The build the cache's base\bgm came from: the build id that opens the source
// of the manifest's first `bgm` row, or "" when the manifest has no such row
// (common/cache_manifest.h). A PSP build's songs are tools/ppms.py's
// (docs/psp-music.md); any other's are a PlayStation disc's (tools/seq.py).
std::string CacheBgmBuild(const std::wstring& root) { return ManifestRead(root).bgm_build; }

bool IsPspBuild(const std::string& build) { return build.compare(0, 4, "psp-") == 0; }

// The songs of one bgm directory (the cache's base\bgm\, or a layer's
// opt\<layer>\bgm\) into `source`'s list, each with that directory's bank\.
void ListCacheSongs(State& s, const std::wstring& dir, int source) {
    EachFile(dir, [&](const wchar_t* name) {
        bool once = false;
        const int n = SongNumber(name, &once);
        if (n < 0 || once) return;
        Entry e;
        e.number = static_cast<unsigned>(n);
        e.path = dir + name;
        e.bank_dir = dir + L"bank\\";
        const std::vector<std::uint8_t> bytes = JukeReadWhole(e.path);
        JukeReading(e.path);
        psx::Song song;
        psx::LoadSong(bytes.data(), bytes.size(), &song);
        JukeReading(std::wstring());
        if (song.number != e.number) JukeFatal(e.path + L" holds another song's number");
        e.loops = (song.flags & 1) != 0;
        wchar_t where[64];
        std::swprintf(where, 64, L"%hs.EMI sub %u", song.bank.c_str(), song.sub);
        e.where = where;
        s.songs[source].push_back(e);
    });
}

void ListPsx(State& s, const std::wstring& root) {
    if (root.empty()) {
        s.why[kPsx] = L"No cache folder is set. The importer puts the disc songs into a cache folder.";
        return;
    }
    if (IsPspBuild(CacheBgmBuild(root))) {
        s.why[kPsx] = L"The cache has the PSP songs. For these songs, build the cache with a PlayStation disc.";
        return;
    }
    ListCacheSongs(s, root + L"\\base\\bgm\\", kPsx);
    if (s.songs[kPsx].empty())
        s.why[kPsx] = L"The cache folder has no songs (base\\bgm\\). Add a PlayStation disc on Data, Sources.";
}

void ListPsp(State& s, const std::wstring& root) {
    // docs/psp-music.md: a cache built from a PSP disc and no PlayStation disc
    // holds the PSP's songs and banks in base\bgm, in the PlayStation's form,
    // so the same sequencer plays them. A cache holds one base\bgm: with a
    // PlayStation disc among the sources it is the disc's.
    if (root.empty()) {
        s.why[kPsp] = L"No cache folder is set. The importer puts the PSP disc songs into a cache folder.";
        return;
    }
    if (!IsPspBuild(CacheBgmBuild(root))) {
        // DIV-0109: beside a PlayStation disc's songs, the PSP's are the music
        // layer's tree (recipes/psp-layers.toml's bgm layer), the same form,
        // played from its own bank\. The layer only when the manifest lists it
        // (or there is none), as the game takes it (common/cache_manifest.h).
        const char* name = nullptr;
        for (const suites_gen::LayerPart& l : suites_gen::kLayerParts)
            if (!name && std::strcmp(l.part, "bgm") == 0) name = l.layer;
        std::wstring layer;
        for (const char* c = name ? name : ""; *c; ++c) layer += static_cast<wchar_t>(*c);
        if (name && ManifestOffersLayer(ManifestRead(root), name))
            ListCacheSongs(s, root + L"\\opt\\" + layer + L"\\bgm\\", kPsp);
        if (s.songs[kPsp].empty())
            s.why[kPsp] = L"The cache does not have the PSP songs. Build it from a PSP disc only, "
                          L"or with --opt " + layer + L" and a PlayStation disc.";
        return;
    }
    ListCacheSongs(s, root + L"\\base\\bgm\\", kPsp);
    if (s.songs[kPsp].empty()) s.why[kPsp] = L"The cache manifest lists the PSP songs, but base\\bgm\\ has no songs.";
}

void ListPc(State& s, const std::wstring& game_dir) {
    const std::wstring dir = game_dir + L"\\BGM\\";
    EachFile(dir, [&](const wchar_t* name) {
        bool once = false;
        const int n = SongNumber(name, &once);
        if (n < 0) return;
        Entry e;
        e.number = static_cast<unsigned>(n);
        e.path = dir + name;
        e.where = std::wstring(L"BGM\\") + name;
        e.loops = !once;
        s.songs[kPc].push_back(e);
    });
    if (s.songs[kPc].empty()) s.why[kPc] = L"The game folder has no BGM\\ songs.";
}

// ---- the recorded streams --------------------------------------------------------

// Sound_LoadStream's kind-0 names, by id: kind 0's list in the name tables at
// 0x6653B0, each opened as "SND\%s.DAT" (music_player.cpp's kStreams, the same
// 11). Names only (CLAUDE.md rule 1). Each plays once (Music_Start's 0).
constexpr const char* kStreams[] = {
    "OYASUMI", "AKURYOU", "ITEM01", "NAKAMA02", "MIMI01", "WIN", "SIPPAI01", "GAAN01", "PURE", "DRAGON", "KARA",
};
constexpr unsigned kStreamCount = sizeof kStreams / sizeof kStreams[0];

// The psp-snd layer's name: the audio suite's snd member (recipes/suites.toml).
std::wstring PspSndLayer() {
    for (const suites_gen::MemberInfo& m : suites_gen::kMembers)
        if (m.kind == suites_gen::Kind::kSnd && m.layer) return std::wstring(m.layer, m.layer + std::strlen(m.layer));
    return std::wstring();
}

// The 11 streams into each source's list, after its songs. Where the game
// would open each (save_menu.cpp Sound_LoadStream, dat_cache.cpp SoundPath):
// with the cache armed, the opt= layers' snd\ (the last first), then
// base\snd\, then the game folder's SND\. A source here is one of those
// places, as the game reaches it with that source's version in play.
void ListStreams(State& s, const std::wstring& root, const std::wstring& game_dir) {
    const CacheManifest m = ManifestRead(root);
    const std::wstring layer = PspSndLayer();
    const bool psp_base = IsPspBuild(m.snd_build);
    const bool psx_jingles = !m.snd_jingles_build.empty() && !IsPspBuild(m.snd_jingles_build);
    std::wstring jingle_dir = L"base\\snd";   // DIV-0150: the manifest's [snd_jingles] dir
    if (!m.snd_jingles_dir.empty()) {
        jingle_dir.clear();
        for (char c : m.snd_jingles_dir) jingle_dir += c == '/' ? L'\\' : static_cast<wchar_t>(c);
    }
    const bool layer_offered =
        !root.empty() && !layer.empty() && ManifestOffersLayer(m, std::string(layer.begin(), layer.end()));
    for (unsigned id = 0; id < kStreamCount; ++id) {
        const std::wstring file = ConfigFromUtf8(kStreams[id]) + L".DAT";
        for (int source = 0; source < kSources; ++source) {
            Entry e;
            e.number = id;
            e.stream = true;
            e.what = What::kStream;
            e.loops = false;
            if (source == kPc) {
                e.path = game_dir + L"\\SND\\" + file;
                e.where = L"SND\\" + file;
                if (!bof3::os::IsFileW(e.path)) e.why = L"The game folder has no SND\\" + file + L".";
            } else if (root.empty()) {
                e.where = file;
                e.why = L"No cache folder is set. The importer puts the disc streams into a cache folder.";
            } else if (source == kPsx) {
                // DIV-0129, DIV-0150: the disc's S_XA00.STR clips, in base\snd on a
                // PSX-only cache and base\psx-jingles beside a PC install
                e.path = root + L"\\" + jingle_dir + L"\\" + file;
                e.where = jingle_dir + L"\\" + file + L", from S_XA00.STR";
                if (!psx_jingles)
                    e.why = L"The cache has no disc streams. It is from an older release. Build the install again.";
                else if (!bof3::os::IsFileW(e.path))
                    e.why = L"The cache's " + jingle_dir + L"\\ has no " + file + L".";
            } else if (psp_base) {
                // DIV-0106: a PSP-only cache's base\snd is the PSP's
                e.path = root + L"\\base\\snd\\" + file;
                e.where = L"base\\snd\\" + file + L", the PSP's";
                if (!bof3::os::IsFileW(e.path)) e.why = L"The cache's base\\snd\\ (the PSP's) has no " + file + L".";
            } else {
                // DIV-0110: beside another base, the psp-snd layer's
                e.path = root + L"\\opt\\" + layer + L"\\snd\\" + file;
                e.where = L"opt\\" + layer + L"\\snd\\" + file;
                if (!layer_offered || !bof3::os::IsFileW(e.path))
                    e.why = L"The cache has no " + layer + L" layer holding " + file +
                            L". Build the cache from a PSP disc only, or with --opt " + layer + L".";
            }
            s.songs[source].push_back(e);
        }
    }
}

// <launcher folder>/music-names.tsv, copied there from data/music-names.tsv
// by the build: the catalogue of names (docs/music-player.md section 4).
// UTF-8, tab-separated, # comments; the columns are
//   song  name  box_disc  box_track  box_title  source  note
// and a song shows its box title where it has one, else its name; a song
// whose source is same-notes is not listed (the owner's mark, 2026-10-12, for
// one too like another). A line whose first field is not a three-digit song
// number or a stream's name (kStreams) is skipped. A stream's `name` is its
// file's, so it shows its box title where it has one, else the stream's name.
void LoadNames(State& s) {
#if defined(__APPLE__)
    const std::wstring path = LauncherDataDir() + L"/music-names.tsv";
#else
    const std::wstring path = StartOwnDirectory() + StartSep(L"\\music-names.tsv");
#endif
    if (!bof3::os::IsFileW(path)) return;
    const std::vector<std::uint8_t> bytes = JukeReadWhole(path);
    std::string text(bytes.begin(), bytes.end());
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) text.erase(0, 3);   // a BOM
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> field;
        for (std::size_t from = 0;;) {
            const std::size_t tab = line.find('\t', from);
            field.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
            if (tab == std::string::npos) break;
            from = tab + 1;
        }
        const std::string& song = field[0];
        if (song.compare(0, 6, "spell ") == 0 || song.compare(0, 10, "character ") == 0 ||
            song.compare(0, 7, "effect ") == 0) {
            const std::string& title = field.size() > 4 && !field[4].empty() ? field[4] : field.size() > 1 ? field[1] : field[0];
            if (!title.empty() && field.size() > 1) s.other_names[song] = title;
            continue;
        }
        int stream = -1;
        for (unsigned id = 0; id < kStreamCount; ++id)
            if (song == kStreams[id]) stream = static_cast<int>(id);
        if (stream < 0 && (song.size() != 3 || song.find_first_not_of("0123456789") != std::string::npos)) continue;
        const unsigned number = stream >= 0 ? 0u : static_cast<unsigned>(std::strtoul(song.c_str(), nullptr, 10));
        // the owner's mark for a song too like another to list (2026-10-12)
        if (stream < 0 && field.size() > 5 && field[5] == "same-notes") {
            if (number >= s.hidden.size()) s.hidden.resize(number + 1);
            s.hidden[number] = true;
        }
        std::string name;
        if (field.size() > 4 && !field[4].empty()) name = field[4];   // the box's title
        else if (field.size() > 1 && stream < 0) name = field[1];     // a stream's name is its file's
        const std::size_t b = name.find_first_not_of(' '), e = name.find_last_not_of(' ');
        if (b == std::string::npos) continue;
        name = name.substr(b, e - b + 1);
        if (stream >= 0) {
            s.stream_names.resize(kStreamCount);
            s.stream_names[static_cast<unsigned>(stream)] = name;
            continue;
        }
        if (number >= s.names.size()) s.names.resize(number + 1);
        s.names[number] = name;
    }
}

// save-names.tsv's `area` rows (kind, id, name): the save editor's file,
// beside the launcher too (docs/save-editor.md section 4).
void LoadAreaNames(State& s) {
#if defined(__APPLE__)
    const std::wstring path = LauncherDataDir() + L"/save-names.tsv";
#else
    const std::wstring path = StartOwnDirectory() + StartSep(L"\\save-names.tsv");
#endif
    if (!bof3::os::IsFileW(path)) return;
    const std::vector<std::uint8_t> bytes = JukeReadWhole(path);
    const std::string text(bytes.begin(), bytes.end());
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        if (line.compare(0, 5, "area\t") != 0) continue;
        const std::size_t id_end = line.find('\t', 5);
        if (id_end == std::string::npos) continue;
        const std::string name = line.substr(id_end + 1, line.find_first_of("\t\r", id_end + 1) - id_end - 1);
        if (!name.empty()) s.area_names[static_cast<unsigned>(std::strtoul(line.c_str() + 5, nullptr, 0))] = name;
    }
}

// ---- the effects and the voice lines ---------------------------------------------

std::string NameOf(const State& s, const std::string& key) {
    const auto it = s.other_names.find(key);
    return it == s.other_names.end() ? std::string() : it->second;
}

// "AREA016.DAT" -> "AREA016" in capitals; "" for a name that is not a .DAT.
std::string Stem(const wchar_t* file) {
    std::string name;
    for (const wchar_t* c = file; *c; ++c) {
        if (*c > 0x7E) return std::string();
        name += static_cast<char>(*c >= L'a' && *c <= L'z' ? *c - L'a' + L'A' : *c);
    }
    if (name.size() < 5 || name.compare(name.size() - 4, 4, ".DAT") != 0) return std::string();
    return name.substr(0, name.size() - 4);
}

// `prefix` and then exactly three digits: the number, or -1.
int Numbered(const std::string& stem, const char* prefix) {
    const std::size_t n = std::strlen(prefix);
    if (stem.size() != n + 3 || stem.compare(0, n, prefix) != 0) return -1;
    if (stem.find_first_not_of("0123456789", n) != std::string::npos) return -1;
    return std::atoi(stem.c_str() + n);
}

// NNN_KK: a voice line's ability and character (Battle_LoadSoundByKey 0x446E40).
bool VoiceFile(const std::string& stem, unsigned* spell, int* character) {
    if (stem.size() != 6 || stem[3] != '_') return false;
    for (const int i : {0, 1, 2, 4, 5})
        if (stem[static_cast<std::size_t>(i)] < '0' || stem[static_cast<std::size_t>(i)] > '9') return false;
    *spell = static_cast<unsigned>(std::atoi(stem.substr(0, 3).c_str()));
    *character = std::atoi(stem.c_str() + 4);
    return true;
}

// The files of `dir` by capital name, in name order whatever the system's.
std::map<std::string, std::wstring> DatFiles(const std::wstring& dir) {
    std::map<std::string, std::wstring> out;
    if (!dir.empty())
        EachFile(dir, [&](const wchar_t* name) {
            const std::string stem = Stem(name);
            if (!stem.empty()) out[stem] = dir + name;
        });
    return out;
}

// Where each source's containers and voice lines are. The cache's base\dat
// and base\snd are one source's, which the manifest names; the game folder's
// are the PC port's only when setup laid it from a PC game (a disc install's
// are copies of the cache's, importer.py install --base).
void FindEffects(State& s) {
    const CacheManifest m = ManifestRead(s.root);
    const bool disc_install = ManifestInstallKind(m) == InstallKind::kDisc;
    bool psx = false, psp = false;
    for (const std::string& b : m.sources) {
        psx = psx || b.compare(0, 4, "psx-") == 0;
        psp = psp || IsPspBuild(b);
    }
    const std::wstring no_cache = L"No cache folder is set. The importer puts the disc sounds into a cache folder.";
    if (s.root.empty()) {
        s.dat_why[kPsx] = s.dat_why[kPsp] = s.snd_why[kPsx] = s.snd_why[kPsp] = no_cache;
    } else {
        // the containers' banks: a PlayStation disc's where one is a source, else a PSP disc's
        if (psx) s.dat[kPsx] = s.root + L"\\base\\dat\\";
        else s.dat_why[kPsx] = L"The cache was not built from a PlayStation disc. Add one on Data, Sources.";
        if (psp && !psx && disc_install) s.dat[kPsp] = s.root + L"\\base\\dat\\";
        else if (psp) s.dat_why[kPsp] = L"PSP bank identical to PSX.";   // docs/psp-only-build.md 2.1; SetGroupSources
        else s.dat_why[kPsp] = L"The cache was not built from a PSP disc.";
        // [snd] is written for a PSP disc's alone (importer.py); without it a
        // PlayStation disc among the sources is what base\\snd was cut from
        if (psx && !IsPspBuild(m.snd_build)) s.snd[kPsx] = s.root + L"\\base\\snd\\";
        else s.snd_why[kPsx] = L"The cache has no voice lines from a PlayStation disc. Add one on Data, Sources.";
        const std::wstring layer = PspSndLayer();
        if (IsPspBuild(m.snd_build)) s.snd[kPsp] = s.root + L"\\base\\snd\\";
        else if (!layer.empty() && ManifestOffersLayer(m, std::string(layer.begin(), layer.end())))
            s.snd[kPsp] = s.root + L"\\opt\\" + layer + L"\\snd\\";
        else s.snd_why[kPsp] = L"The cache has no " + layer + L" layer. Build it with a PSP disc.";
    }
    s.psp_same = !s.root.empty() && psp && s.dat[kPsp].empty();
    if (disc_install) {
        s.dat_why[kPc] = s.snd_why[kPc] = L"The game folder was made from a disc, not from the PC port.";
    } else {
        s.dat[kPc] = s.game_dir + L"\\DAT\\";
        s.snd[kPc] = s.game_dir + L"\\SND\\";
    }
    // a folder with no file of its kind is no source
    for (int i = 0; i < kSources; ++i) {
        bool any = false;
        for (const auto& f : DatFiles(s.dat[i])) any = any || Numbered(f.first, "AREA") >= 0;
        if (!any && !s.dat[i].empty()) {
            s.dat_why[i] = L"There are no sound effects in " + s.dat[i] + L".";
            s.dat[i].clear();
        }
        any = false;
        unsigned spell = 0;
        int character = 0;
        for (const auto& f : DatFiles(s.snd[i])) any = any || VoiceFile(f.first, &spell, &character);
        if (!any && !s.snd[i].empty()) {
            s.snd_why[i] = L"There are no voice lines in " + s.snd[i] + L".";
            s.snd[i].clear();
        }
    }
}

// The families of the containers that are no area's and no spell's, by the
// start of the file's name; the last takes what no other does.
struct Family {
    const char* label;
    std::vector<const char*> starts;
};
const std::vector<Family>& Families() {
    static const std::vector<Family> kFamilies = {
        {"Menus and shops", {"FIRST", "START", "STATUS", "SHOP", "COMN", "COMMU", "SISYOU", "SHISU", "DEMO"}},
        {"Battle", {"BATL", "BATTLE", "BATE"}},
        {"Battle: party", {"BPL", "BRT", "CRYU", "PAPY", "REI", "RT", "RYU"}},
        {"Battle: dragon forms", {"DRG", "KAIZAR"}},
        {"Battle: enemies", {"ENEMY"}},
        {"Battle: bosses", {"BOSS"}},
        {"Field: party", {"PL"}},
        {"Other files", {""}},
    };
    return kFamilies;
}

// The second list for the group and the source chosen.
void FillFilters(State& s) {
    s.filters.clear();
    if (s.group == kVoices) {
        std::map<int, bool> seen;
        bool other = false;
        for (const auto& f : DatFiles(s.snd[s.source])) {
            unsigned spell = 0;
            int character = 0;
            if (VoiceFile(f.first, &spell, &character)) seen[character] = true;
            else if (f.first.compare(0, 5, "VOICE") == 0) other = true;
        }
        for (const auto& c : seen) {
            Filter f;
            f.character = c.first;
            f.label = NameOf(s, "character " + std::to_string(c.first));
            if (f.label.empty()) f.label = "Character " + std::to_string(c.first);
            s.filters.push_back(f);
        }
        if (other) {
            Filter f;
            f.character = kOtherVoices;
            f.label = "Other lines";
            s.filters.push_back(f);
        }
    } else if (s.group == kMisc) {
        std::vector<Filter> families(Families().size());
        std::map<unsigned, Filter> areas;
        for (const auto& f : DatFiles(s.dat[s.source])) {
            if (f.first.compare(0, 5, "MAGIC") == 0) continue;   // the Spells list's
            int area = Numbered(f.first, "AREA");
            // A085SE2, A108SE2: an area's second container
            if (area < 0 && f.first.size() >= 6 && f.first[0] == 'A' && f.first.compare(4, 2, "SE") == 0)
                area = Numbered(f.first.substr(0, 4), "A");
            if (area >= 0) {
                areas[static_cast<unsigned>(area)].files.push_back(f.second);
                continue;
            }
            for (std::size_t i = 0; i < families.size(); ++i) {
                bool mine = false;
                for (const char* start : Families()[i].starts) mine = mine || f.first.compare(0, std::strlen(start), start) == 0;
                if (!mine) continue;
                families[i].files.push_back(f.second);
                break;
            }
        }
        for (std::size_t i = 0; i < families.size(); ++i) {
            families[i].label = Families()[i].label;
            // a family with no sound at all is not a place to look
            bool sounds = false;
            for (const std::wstring& path : families[i].files) sounds = sounds || !JukeCues(path).empty();
            if (sounds) s.filters.push_back(families[i]);
        }
        for (auto& a : areas) {
            char number[32];
            std::snprintf(number, sizeof number, "Area %03u", a.first);
            const auto name = s.area_names.find(a.first);
            a.second.label = number + (name == s.area_names.end() ? std::string() : "   " + name->second);
            s.filters.push_back(a.second);
        }
    }
    s.filter_items.clear();
    for (const Filter& f : s.filters) s.filter_items.push_back(f.label);
}

std::string FileStem(const std::wstring& path) {
    const std::size_t slash = path.find_last_of(L"\\/");
    return Stem(path.c_str() + (slash == std::wstring::npos ? 0 : slash + 1));
}

// The containers' effects into the first list, each different sound once.
void AddCues(State& s, const std::vector<std::wstring>& files) {
    const std::size_t from = s.view.size();
    for (const std::wstring& path : files) {
        const std::string stem = FileStem(path);
        const int spell = Numbered(stem, "MAGIC");
        const std::size_t own = spell >= 0 ? s.view.size() : from;   // a spell keeps its own, shared or not
        for (cue_bank::Cue& cue : JukeCues(path)) {
            bool known = false;
            for (std::size_t i = own; i < s.view.size() && !known; ++i) known = s.view[i].voices == cue.voices;
            if (known) continue;
            Entry e;
            e.what = What::kCue;
            e.number = cue.id;
            e.path = path;
            e.loops = cue.Loops();
            e.voices = std::move(cue.voices);
            char id[16], text[512];
            std::snprintf(id, sizeof id, "%03X", e.number);
            std::string name = NameOf(s, "effect " + stem + " " + id);
            if (spell >= 0) {
                char key[32];
                std::snprintf(key, sizeof key, "spell %03d", spell);
                const std::string title = NameOf(s, key);
                if (!title.empty()) name = title + (name.empty() ? "" : ": " + name);
                std::snprintf(text, sizeof text, "%03d   %s   (sound %s%s)", spell, name.empty() ? stem.c_str() : name.c_str(),
                              id, e.loops ? ", loops" : "");
            } else {
                std::snprintf(text, sizeof text, "%s   %s%ssound %s%s", stem.c_str(), name.c_str(), name.empty() ? "" : "   (",
                              id, e.loops ? ", loops" : "");
                if (!name.empty()) std::strncat(text, ")", sizeof text - std::strlen(text) - 1);
            }
            e.label = text;
            s.view.push_back(std::move(e));
        }
    }
}

// The voice lines of a character, or those of no character.
void AddVoices(State& s, int character) {
    for (const auto& f : DatFiles(s.snd[s.source])) {
        unsigned spell = 0;
        int who = 0;
        const bool line = VoiceFile(f.first, &spell, &who);
        if (line ? who != character : character != kOtherVoices || f.first.compare(0, 5, "VOICE") != 0) continue;
        Entry e;
        e.what = What::kVoice;
        e.number = spell;
        e.path = f.second;
        char key[32], text[512];
        std::snprintf(key, sizeof key, "spell %03u", spell);
        const std::string name = line ? NameOf(s, key) : std::string();
        if (name.empty()) std::snprintf(text, sizeof text, "%s.DAT", f.first.c_str());
        else std::snprintf(text, sizeof text, "%03u   %s   (%s.DAT)", spell, name.c_str(), f.first.c_str());
        e.label = text;
        s.view.push_back(std::move(e));
    }
}

// ---- the window ----------------------------------------------------------------

// An entry's key across the sources' lists: the song number, or 4096 + a
// stream's id, so a choice survives a change of source.
// An effect's is its label (the file and its number), a voice line's too.
std::string KeyOf(const Entry& e) {
    return !e.label.empty() ? e.label : std::to_string(e.stream ? 4096u + e.number : e.number);
}

// The song box's entries for the source chosen; a stream the source lacks is
// grey (the Win32 box is owner-drawn for that) and can still be chosen.
void FillList(State& s, const std::string& keep) {
    s.items.clear();
    s.grey.clear();
    s.view.clear();
    if (s.source >= 0) {
        const Filter* filter =
            static_cast<std::size_t>(s.filter) < s.filters.size() ? &s.filters[static_cast<std::size_t>(s.filter)] : nullptr;
        if (s.group == kSongs) {
            s.view = s.songs[s.source];
        } else if (s.group == kSpells) {
            std::vector<std::wstring> files;
            for (const auto& f : DatFiles(s.dat[s.source]))
                if (Numbered(f.first, "MAGIC") >= 0) files.push_back(f.second);
            AddCues(s, files);
        } else if (filter && s.group == kMisc) {
            AddCues(s, filter->files);
        } else if (filter) {
            AddVoices(s, filter->character);
        }
    }
    int select = 0;
    const std::vector<Entry>& list = s.view;
    for (std::size_t i = 0; i < list.size(); ++i) {
        const Entry& e = list[i];
        const std::string where = ConfigToUtf8(e.where);
        char label[512];
        if (!e.label.empty()) {
            std::snprintf(label, sizeof label, "%s", e.label.c_str());
        } else if (e.stream) {
            const bool named = e.number < s.stream_names.size() && !s.stream_names[e.number].empty();
            std::snprintf(label, sizeof label, "stream %u   %s   (%s%s)", e.number,
                          named ? s.stream_names[e.number].c_str() : kStreams[e.number], where.c_str(),
                          e.why.empty() ? ", plays once" : ", not here");
        } else {
            const bool named = e.number < s.names.size() && !s.names[e.number].empty();
            std::snprintf(label, sizeof label, "%03u%s%s   (%s%s)", e.number, named ? "   " : "",
                          named ? s.names[e.number].c_str() : "", where.c_str(), e.loops ? "" : ", plays once");
        }
        s.items.push_back(label);
        s.grey.push_back(!e.why.empty());
        if (KeyOf(e) == keep) select = static_cast<int>(i);
    }
    s.chosen = select;
}

const Entry* Chosen(const State& s) {
    if (s.source < 0 || s.chosen < 0 || static_cast<std::size_t>(s.chosen) >= s.view.size()) return nullptr;
    return &s.view[static_cast<std::size_t>(s.chosen)];
}

void Play(State& s) {
    const Entry* e = Chosen(s);
    if (!e || !s.open) return;
    char text[1024];
    if (!e->why.empty()) {
        // grey: nothing to play; a song that was playing stops
        JukeOutSet(nullptr);
        s.playing = false;
        std::snprintf(text, sizeof text, "%s is not in the %s source: %s", kStreams[e->number], kSourceLabel[s.source],
                      ConfigToUtf8(e->why).c_str());
        s.status = text;
        return;
    }
    std::unique_ptr<JukeStream> stream;
    const char* how = "";
    if (e->what == What::kCue || e->what == What::kVoice) {
        JukeOutSet(e->what == What::kCue ? JukeCue(e->voices) : JukeVoice(e->path));
        s.playing = s.audition = true;
        std::snprintf(text, sizeof text, "Playing %s from the %s: %s.", s.items[static_cast<std::size_t>(s.chosen)].c_str(),
                      kSourceLabel[s.source], e->loops ? "it loops until you click Stop" : "once, as in the game");
        s.status = text;
        return;
    }
    if (e->stream) {
        // every source's stream is an MP3 in the PC's form (DIV-0106, DIV-0129)
        // or a disc jingle's XA clip (DIV-0215); kind 0 plays once
        // (Sound_LoadStream's Music_Start(..., 0))
        stream = JukeMp3(e->path, 0, false, nullptr);
        how = "once, as in the game";
    } else if (s.source == kPsx || s.source == kPsp) {
        // both are the cache's songs in the PlayStation's form (docs/psp-music.md)
        stream = JukeSeq(e->path, e->bank_dir);   // the song's own directory's bank (DIV-0109)
        how = e->loops ? "looping as on the disc" : "once, as in the game";
    } else {
        bool measured = false;
        stream = JukeMp3(e->path, e->number, e->loops, &measured);
        how = !e->loops ? "once, as in the game"
              : measured ? "looping at its measured points (DIV-0081)"
                         : "looping from the start, as in the PC port";
    }
    JukeOutSet(std::move(stream));
    s.playing = true;
    if (e->stream)
        std::snprintf(text, sizeof text, "Playing stream %u (%s) from the %s: %s.", e->number, kStreams[e->number],
                      kSourceLabel[s.source], how);
    else
        std::snprintf(text, sizeof text, "Playing %03u from the %s: %s.", e->number, kSourceLabel[s.source], how);
    s.status = text;
}

void Stop(State& s) {
    JukeOutSet(nullptr);
    s.playing = s.audition = false;
    s.status = "Stopped.";
}

// The sources the group can play from, and the note that says why another cannot.
void SetGroupSources(State& s) {
    s.first = -1;
    s.note.clear();
    for (int i = 0; i < kSources; ++i) {
        bool have = false, songs = true;
        std::wstring why = s.why[i];
        if (s.group == kSongs) {
            // a source with a song or a stream it plays
            songs = false;
            for (const Entry& e : s.songs[i]) {
                have = have || e.why.empty();
                songs = songs || !e.stream;
            }
        } else {
            have = !(s.group == kVoices ? s.snd : s.dat)[i].empty();
            why = (s.group == kVoices ? s.snd_why : s.dat_why)[i];
            // 16 battle containers share the one bank that is not the same
            if (s.group == kMisc && i == kPsp && s.psp_same) why = L"PSP banks identical to PSX, but for one battle chord.";
        }
        s.have[i] = have;
        s.group_why[i] = have && songs ? std::wstring() : why;
        if (have && s.first < 0) s.first = i;
        // a source listed for its streams alone says why it has no songs
        if (!have) s.note += std::string(kSourceLabel[i]) + ": " + ConfigToUtf8(why) + "\n";
        else if (!songs) s.note += std::string(kSourceLabel[i]) + ", songs: " + ConfigToUtf8(why) + "\n";
    }
}

void ChooseSource(State& s, int source) {
    const Entry* was = Chosen(s);
    const std::string keep = was ? KeyOf(*was) : std::string();
    const std::string place =
        static_cast<std::size_t>(s.filter) < s.filters.size() ? s.filters[static_cast<std::size_t>(s.filter)].label : "";
    s.source = source;
    FillFilters(s);
    s.filter = 0;
    for (std::size_t i = 0; i < s.filters.size(); ++i)
        if (s.filters[i].label == place) s.filter = static_cast<int>(i);
    FillList(s, keep);
    if (s.playing) Play(s);
}

std::string NothingToPlay(const State& s) {
    return s.group == kSongs ? "No source has songs." : s.group == kVoices ? "No source has voice lines." : "No source has sound effects.";
}

// One of the four lists: what plays stops, and the source stays where the list has it.
void ChooseGroup(State& s, int group) {
    if (s.playing) JukeOutSet(nullptr);
    s.playing = s.audition = false;
    const int was = s.source;
    s.group = group;
    SetGroupSources(s);
    s.filters.clear();
    s.filter_items.clear();
    s.filter = 0;
    s.view.clear();
    s.source = -1;
    if (s.first >= 0) ChooseSource(s, was >= 0 && s.have[was] ? was : s.first);
    else FillList(s, std::string());
    s.status = s.first < 0 ? NothingToPlay(s) : s.open ? "Stopped." : "No sound device could be opened.";
}

void Close(Pages& p) {
    JukeOutClose();
    g_s.playing = false;
    g_s.open = false;
    g_shown = false;
    p.jukebox_open = false;
}

// launcher.rc's dialog units, less the window's margin of 7.
constexpr float X(float units) { return Dx(units - 7); }
constexpr float Y(float units) { return Dy(units - 7); }

}  // namespace

void JukeboxBegin(Pages& p) {
    JukeArmAbort();
    g_s = State{};
    State& s = g_s;
    const std::wstring root = PagesCacheRoot(p), data = PagesDataRoot(p);
    // The settings' opt= as read (MusicPlayerRun's `opt`), and the choice made
    // the last time the Jukebox was open.
    s.chord = ChordEvaluate(ManifestRead(root), ConfigOptInstalled(p.game_dir, kChordLayer, data), p.cfg->opt,
                            ConfigOptDefaultInstalled(p.game_dir, data));
    s.root = root;
    s.game_dir = p.game_dir;
    if (p.chord >= 0 && s.chord.enabled) s.chord.checked = p.chord == 1;
    ListPsx(s, root);
    ListPsp(s, root);
    ListPc(s, p.game_dir);
    for (std::vector<Entry>& v : s.songs) Sort(v);
    LoadNames(s);
    for (std::vector<Entry>& v : s.songs) {
        std::size_t kept = 0;
        for (const Entry& e : v)
            if (!(e.number < s.hidden.size() && s.hidden[e.number])) v[kept++] = e;
        v.resize(kept);
    }
    ListStreams(s, root, p.game_dir);   // after the songs, and never hidden

    LoadAreaNames(s);
    FindEffects(s);

    // WM_INITDIALOG
    s.open = JukeOutOpen();
    ChooseGroup(s, kSongs);
    s.focus = true;
    g_shown = true;
    p.jukebox_open = true;
}

void JukeboxPage(Pages& p) {
    State& s = g_s;
    // the Win32 window's timer: a song that plays once has ended
    if (s.playing && JukeOutEnded()) {
        s.playing = false;
        s.status = s.group == kSongs ? "Ended (a song that plays once)." : "Ended.";
    }

    GroupBegin("Source", X(7), Y(7), Dx(306), Dy(74));
    const float radio_x[kSources] = {14, 110, 206};
    for (int i = 0; i < kSources; ++i) {
        int source = s.source;
        Place(Dx(radio_x[i] - 7), Dy(20 - 7));
        Size(Dx(90));
        if (!s.have[i]) Grey(ConfigToUtf8(s.group_why[i]).c_str());
        if (Radio(kSourceLabel[i], &source, i) && source != s.source) ChooseSource(s, source);
    }
    for (int i = 0; i < kGroups; ++i) {
        Place(Dx(7 + 74 * static_cast<float>(i)), Dy(44 - 7));
        Size(Dx(70), Dy(14));
        if (Tab(kGroupLabel[i], i == s.group) && i != s.group) ChooseGroup(s, i);
    }
    AreaBegin("##note", Dx(14 - 7), Dy(61 - 7), Dx(296), Dy(17));
    Place(0, 0);
    Size(Dx(296));
    Label(s.note.c_str());
    AreaEnd();
    GroupEnd();

    Place(X(7), Y(90));
    Label(kItemLabel[s.group]);
    Place(X(46), Y(88));
    Size(Dx(267));
    if (ComboGreyText("##song", &s.chosen, s.items, s.grey) && (s.playing || s.audition)) Play(s);
    // the second list: the place of an effect, the character of a voice line
    if (!s.filters.empty()) {
        Place(X(7), Y(108));
        Label(kFilterLabel[s.group]);
        Place(X(46), Y(106));
        Size(Dx(267));
        if (Combo("##filter", &s.filter, s.filter_items)) {
            if (s.playing) JukeOutSet(nullptr);
            s.playing = false;
            FillList(s, std::string());
            s.status = "Stopped.";
        }
    }
    AreaBegin("##status", X(7), Y(126), Dx(306), Dy(18));
    Place(0, 0);
    Size(Dx(306));
    Label(s.status.c_str());
    AreaEnd();

    GroupBegin("In the game (a sound effect, not a song)", X(7), Y(146), Dx(306), Dy(42));
    Place(Dx(14 - 7), Dy(12));
    Size(Dx(290));
    if (!s.chord.enabled) Grey(ConfigToUtf8(s.chord.why).c_str());
    bool on = s.chord.checked;
    if (Check("Battle chord: PSP version (one tone)##chord", &on) && s.chord.enabled) {
        // a choice, not an edit: opt= is made once on Play from the line as
        // read (SuitesOptEdit), so ticking and unticking writes it back byte
        // for byte
        p.chord = on ? 1 : 0;
        s.chord.checked = on;
    }
    Place(Dx(14 - 7), Dy(24));
    Size(Dx(296));
    Label(s.chord.enabled ? "Off: two tones, as on the PlayStation. The launcher saves this when you click Play."
                          : ConfigToUtf8(s.chord.why).c_str());
    GroupEnd();

    const bool can_play = s.first >= 0 && s.open;
    Place(X(7), Y(193));
    Size(Dx(52), Dy(14));
    if (!can_play) Grey(s.first < 0 ? NothingToPlay(s).c_str() : "No sound device could be opened.");
    if (Button("Play")) Play(s);
    Place(X(63), Y(193));
    Size(Dx(52), Dy(14));
    if (!can_play) Grey(s.first < 0 ? NothingToPlay(s).c_str() : "No sound device could be opened.");
    if (Button("Stop")) Stop(s);
    Place(X(261), Y(193));
    Size(Dx(52), Dy(14));
    const bool close = Button("Close");
    if (s.focus) DefaultFocus();   // the Win32 window's default button: Enter closes it
    s.focus = false;
    if (close || Pressed(Press::kBack)) Close(p);
}

std::string JukeboxText() {
    const State& s = g_s;
    std::string out = g_shown ? "the Jukebox is shown\n" : "the Jukebox is not shown (as it was last)\n";
    for (int i = 0; i < kSources; ++i)
        out += std::string("source ") + kSourceLabel[i] + ": " + (s.have[i] ? "usable" : "grey") +
               (i == s.source ? ", chosen" : "") + (s.group_why[i].empty() ? "" : " (" + ConfigToUtf8(s.group_why[i]) + ")") + "\n";
    out += std::string("list: ") + kGroupLabel[s.group] + "\n";
    for (std::size_t i = 0; i < s.filter_items.size(); ++i)
        out += "filter " + std::to_string(i) + ": " + s.filter_items[i] + (static_cast<int>(i) == s.filter ? "   [chosen]" : "") + "\n";
    std::size_t from = 0;
    while (from < s.note.size()) {
        std::size_t end = s.note.find('\n', from);
        if (end == std::string::npos) end = s.note.size();
        out += "note: " + s.note.substr(from, end - from) + "\n";
        from = end + 1;
    }
    for (std::size_t i = 0; i < s.items.size(); ++i) {
        out += "song " + std::to_string(i) + ": " + s.items[i] + (s.grey[i] ? "   [gray]" : "") +
               (static_cast<int>(i) == s.chosen ? "   [chosen]" : "") + "\n";
        if (s.grey[i]) out += "  why: " + ConfigToUtf8(s.view[i].why) + "\n";
    }
    out += "status: " + s.status + "\n";
    out += std::string("battle chord: ") + (s.chord.checked ? "on" : "off") +
           (s.chord.enabled ? "" : ", gray (" + ConfigToUtf8(s.chord.why) + ")") + "\n";
    out += std::string("play and stop: ") + (s.first >= 0 && s.open ? "usable" : "grey") +
           "; sound device: " + (s.open ? "open (SDL's " + JukeOutDriver() + " driver)" : "not open") +
           "; playing: " + (s.playing ? "yes" : "no") + "\n";
    out += "samples written: " + std::to_string(JukeOutSamples()) + " frames\n";
    return out;
}

void JukeboxCheck(const std::string& samples) { JukeOutCheck(samples); }

}  // namespace bof3x::ui
