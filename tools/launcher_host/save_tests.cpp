// Host tests of the save editor's format core (src/launcher/save/block.cpp;
// docs/save-editor-spec.md "Tests"). The fixtures are the player's own save
// files and are never in the repository: give one or more folders, and every
// BISLPS*.DAT and *.DAT of 0x12B0 bytes in them is a fixture, and so is every
// save of this game on a memory card file of 0x20000 bytes.
//   save_tests.exe [--dump <folder>] [--layers <a DAT folder>] <folder> [<folder> ...]
// --layers reads each release's default names from the language layers the
// player built from their discs (<tag>.FIRST.DAT in the folder), and each
// card save's names are then changed to another release's and back.
// --dump writes each card save as a PC file into a folder outside the
// repository, for the comparison with tools/save_convert.py.
// With no folder the tests that need no save still run.
// The developer's oracle (docs/exe-retire-round.md X4): BOF3X_ORACLE_EXE=<a
// BOF3.exe> and/or BOF3X_ORACLE_CACHE=<a cache> run the save editor's image
// readers (launcher/exe_image.h) on the file and on the cache's image and,
// with both, compare their answers; BOF3X_ORACLE_TRACE=1 adds what each reader
// touched. Counts and addresses only are printed.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "common/sha256.h"
#include "launcher/exe_image.h"
#include "launcher/save/block.h"
#include "launcher/save/card.h"
#include "launcher/save/finds.h"
#include "launcher/save/namemap.h"

namespace fs = std::filesystem;
using namespace bof3x::save;

namespace {

int g_checks = 0, g_failures = 0;

void Expect(bool ok, const std::string& what) {
    ++g_checks;
    if (ok) return;
    ++g_failures;
    std::printf("FAIL: %s\n", what.c_str());
}

// The offsets where two blocks differ.
std::vector<std::size_t> Differ(const Block& a, const Block& b) {
    std::vector<std::size_t> at;
    for (std::size_t i = 0; i < kBlockSize; ++i)
        if (a[i] != b[i]) at.push_back(i);
    return at;
}

bool Within(const std::vector<std::size_t>& at, std::initializer_list<std::pair<std::size_t, std::size_t>> ranges) {
    for (const std::size_t i : at) {
        bool in = false;
        for (const auto& r : ranges) in = in || (i >= r.first && i < r.first + r.second);
        if (!in) return false;
    }
    return true;
}

const Field* Find(const std::vector<Field>& fields, const char* label) {
    for (const Field& f : fields)
        if (f.label == label) return &f;
    return nullptr;
}

int SectionNamed(const char* name) {
    const std::vector<Section>& all = Sections();
    for (std::size_t i = 0; i < all.size(); ++i)
        if (std::strcmp(all[i].name, name) == 0) return static_cast<int>(i);
    return -1;
}

// The table itself: no two editable fields share a bit, and every field is inside the block.
void TestTable() {
    std::vector<int> owner(kBlockSize * 8, -1);
    int overlaps = 0, outside = 0, fields = 0;
    const std::vector<Section>& all = Sections();
    for (std::size_t s = 0; s < all.size(); ++s)
        for (int r = 0; r < all[s].records; ++r)
            for (const Field& f : SectionFields(static_cast<int>(s), r, Names())) {
                ++fields;
                const std::size_t bytes = f.type == Type::kBit ? 1 : f.size;
                if (f.at + bytes > kBlockSize || (f.type == Type::kStack && f.at2 >= kBlockSize)) {
                    ++outside;
                    continue;
                }
                if (FieldReadOnly(f)) continue;
                const auto claim = [&](std::size_t bit) {
                    if (owner[bit] >= 0) ++overlaps;
                    owner[bit] = static_cast<int>(s);
                };
                if (f.type == Type::kBit) {
                    claim(f.at * 8 + f.size);
                } else {
                    for (std::size_t i = 0; i < f.size * 8; ++i) claim(f.at * 8 + i);
                    if (f.type == Type::kStack)
                        for (std::size_t i = 0; i < 8; ++i) claim(f.at2 * 8 + i);
                    if (f.type == Type::kPosition)
                        for (std::size_t i = 0; i < 32; ++i) claim(f.at2 * 8 + i);
                }
            }
    Expect(fields > 2000, "the table has its fields");
    Expect(outside == 0, "every field is inside the block");
    Expect(overlaps == 0, "no two editable fields share a bit (" + std::to_string(overlaps) + " shared)");
    // The checksum word is no editable field.
    Expect(owner[0x70 * 8] < 0 && owner[0x71 * 8] < 0, "the checksum is not an editable field");
}

void TestText() {
    Block b{};
    Names latin;
    latin.latin = true;
    latin.item[1] = {"", "Dagger", "BallockKnife"};
    std::string why;
    const int chars = SectionNamed("Characters"), game = SectionNamed("Game"), items = SectionNamed("Inventory");
    const std::vector<Field> c0 = SectionFields(chars, 0, latin);
    const Field* name = Find(c0, "Name");
    Expect(name && FieldSet(b, *name, "Ryu", latin, why) && FieldText(b, *name, latin) == "Ryu", "a Latin name");
    Expect(name && !FieldSet(b, *name, "NineChars", latin, why), "a name of nine letters is refused");
    Expect(name && !FieldSet(b, *name, "R*u", latin, why), "a letter the font lacks is refused");
    Expect(name && FieldSet(b, *name, "hex: 8A 88 8A 89", latin, why) && FieldText(b, *name, latin) == "hex:8A 88 8A 89",
           "a name as codes");
    Names other;
    Expect(name && !FieldSet(b, *name, "Ryu", other, why), "letters are refused on an install that is not Latin");

    const Field* weapon = Find(c0, "Weapon");
    Expect(weapon && FieldSet(b, *weapon, "ballockknife", latin, why) && FieldText(b, *weapon, latin) == "2 - BallockKnife",
           "an item by its name");
    Expect(weapon && FieldSet(b, *weapon, "1 - Dagger", latin, why) && b[weapon->at] == 1, "an item as the list writes it");
    const Field* level = Find(c0, "Level");
    Expect(level && !FieldSet(b, *level, "100", latin, why) && !FieldSet(b, *level, "-1", latin, why), "a level outside 0 to 99");
    const Field* growth = Find(c0, "Growth: power");
    Expect(growth && FieldSet(b, *growth, "-3", latin, why) && b[growth->at] == 0xFD && FieldText(b, *growth, latin) == "-3",
           "a signed byte");

    // The reference names: an area's name, its entrances, a master.
    latin.area[10] = "A place";
    latin.master[3] = "A master";
    latin.entrances.push_back({10, "from the west", 47.0, 15.5, 3});
    latin.entrances.push_back({11, "another area's", 1.0, 2.0, 1});
    const std::vector<Field> g = SectionFields(game, 0, latin);
    const Field* x = Find(g, "Position");
    Expect(x && FieldSet(b, *x, "-12.5, 3", latin, why) && FieldText(b, *x, latin) == "-12.5, 3", "a position");
    Expect(x && !FieldSet(b, *x, "12", latin, why) && !FieldSet(b, *x, "from the west", latin, why),
           "one number, and an entrance of a different area, are refused");
    const Field* area = Find(g, "Area");
    Expect(area && FieldSet(b, *area, "a place", latin, why) && FieldText(b, *area, latin) == "10 - A place", "an area by its name");
    Expect(x && FieldChoices(b, *x, latin) == std::vector<std::string>{"47, 15.5 - from the west"}, "the area's entrances");
    Expect(x && FieldSet(b, *x, "47, 15.5 - from the west", latin, why) && b[0x27] == 3 &&
               FieldText(b, *x, latin) == "47, 15.5 - from the west",
           "an entrance sets the position and the entry flags");
    Expect(x && FieldSet(b, *x, "from the west", latin, why), "an entrance by its name");
    const Field* master = Find(c0, "Master");
    Expect(master && FieldSet(b, *master, "A master", latin, why) && FieldText(b, *master, latin) == "3 - A master" &&
               FieldSet(b, *master, "None", latin, why) && b[master->at] == 0xFF,
           "a master by its name, and none");
    const Field* clock = Find(g, "Play time");
    Expect(clock && FieldSet(b, *clock, "12:34:56", latin, why) && b[clock->at] == 12 && b[clock->at + 2] == 56, "a clock");
    const Field* zenny = Find(g, "Zenny");
    Expect(zenny && !FieldSet(b, *zenny, "10000000", latin, why), "zenny above the most");

    const std::vector<Field> w = SectionFields(items, 1, latin);
    Expect(FieldSet(b, w[0], "Dagger x 3", latin, why) && b[w[0].at] == 1 && b[w[0].at2] == 3, "a stack by name");
    Expect(FieldText(b, w[0], latin) == "1 - Dagger x 3", "a stack's text");
    Expect(FieldSet(b, w[0], "2", latin, why) && b[w[0].at] == 2 && b[w[0].at2] == 3, "a stack keeps its count");
    Expect(!FieldSet(b, w[0], "2 x 100", latin, why), "a count above 99");
    Expect(FieldSet(b, w[0], "0", latin, why) && b[w[0].at] == 0 && b[w[0].at2] == 0, "an empty place");

    // The solo-character mark (DIV-0228): None and the six champions by name,
    // the mark's own numbers; 4 and 8 are refused; a save that already holds
    // another value shows it as it is.
    const Field* solo = nullptr;
    std::vector<Field> holder;
    const std::vector<Section>& all = Sections();
    for (std::size_t sct = 0; sct < all.size() && !solo; ++sct) {
        holder = SectionFields(static_cast<int>(sct), 0, latin);
        solo = Find(holder, "Solo champion");
    }
    Expect(solo != nullptr, "the Solo champion field");
    if (solo) {
        Expect(FieldChoices(b, *solo, latin) ==
                   std::vector<std::string>{"0 - None", "1 - Ryu", "2 - Nina", "3 - Garr", "5 - Rei", "6 - Momo", "7 - Peco"},
               "the Solo champion choices");
        Expect(FieldSet(b, *solo, "Rei", latin, why) && b[0x1041] == 5 && FieldText(b, *solo, latin) == "5 - Rei",
               "a champion by name");
        Expect(FieldSet(b, *solo, "7 - Peco", latin, why) && b[0x1041] == 7, "a champion as the list writes it");
        Expect(FieldSet(b, *solo, "None", latin, why) && b[0x1041] == 0, "no champion");
        Expect(!FieldSet(b, *solo, "4", latin, why) && b[0x1041] == 0, "4 is refused, the byte kept");
        Expect(!FieldSet(b, *solo, "8", latin, why) && !FieldSet(b, *solo, "Teepo", latin, why), "other values are refused");
        b[0x1041] = 4;
        Expect(FieldText(b, *solo, latin) == "4", "a save that holds 4 shows it as it is");
        b[0x1041] = 0;
    }
}

void TestFixture(const fs::path& path, const Block& b) {
    const std::string who = path.filename().string() + ": ";
    const Names names;   // codes, not letters: every name must still round-trip
    const PartyTable none;
    const bool sealed = Checksum(b) == StoredChecksum(b);

    // Round trip: nothing edited, nothing changes.
    Block out = b;
    Finish(b, out, none);
    if (sealed) Expect(out == b, who + "an unedited block is written byte for byte");
    else Expect(Within(Differ(b, out), {{0x70, 2}}), who + "an unedited damaged block changes in its checksum only");
    Expect(Check(b, b, none).empty(), who + "an unedited block has no new issue");

    // Every editable field: its own text set back changes nothing.
    int changed = 0, refused = 0;
    std::string first;
    const std::vector<Section>& all = Sections();
    for (std::size_t s = 0; s < all.size(); ++s)
        for (int r = 0; r < all[s].records; ++r)
            for (const Field& f : SectionFields(static_cast<int>(s), r, names)) {
                if (FieldReadOnly(f)) continue;
                Block copy = b;
                std::string why;
                const std::string text = FieldText(b, f, names);
                // A value the field's own limits refuse is a save the game made that way: counted, not a failure
                // of the round trip (the text is still exact).
                if (!FieldSet(copy, f, text, names, why)) {
                    ++refused;
                    if (first.empty()) first = std::string(all[s].name) + " / " + f.label + " = " + text + " (" + why + ")";
                } else if (copy != b) {
                    ++changed;
                    if (first.empty()) first = std::string(all[s].name) + " / " + f.label + " = " + text;
                }
            }
    Expect(changed == 0, who + "a field's own text set back changes nothing (" + std::to_string(changed) + "; " + first + ")");
    if (refused) std::printf("note: %s%d field value(s) outside the field's limits; first: %s\n", who.c_str(), refused, first.c_str());

    // One edit: zenny changes itself and the checksum.
    const std::vector<Field> g = SectionFields(SectionNamed("Game"), 0, names);
    std::string why;
    Block edit = b;
    FieldSet(edit, *Find(g, "Zenny"), b[0x678] == 0x39 ? "12346" : "12345", names, why);
    out = edit;
    Finish(b, out, none);
    Expect(Within(Differ(b, out), {{0x678, 4}, {0x70, 2}}), who + "zenny changes itself and the checksum only");
    Expect(Checksum(out) == StoredChecksum(out), who + "the checksum is correct after an edit");

    // Record 0's level and EXP go to the summary.
    const std::vector<Field> c0 = SectionFields(SectionNamed("Characters"), 0, names);
    edit = b;
    FieldSet(edit, *Find(c0, "Level"), b[0x9A] == 42 ? "43" : "42", names, why);
    FieldSet(edit, *Find(c0, "EXP"), "123456", names, why);
    out = edit;
    Finish(b, out, none);
    Expect(out[0xCA8] == out[0x9A] && std::memcmp(out.data() + 0xCB0, out.data() + 0x9C, 4) == 0,
           who + "the summary takes record 1's level and EXP");
    Expect(Within(Differ(b, out), {{0x9A, 1}, {0x9C, 4}, {0xCA8, 1}, {0xCB0, 4}, {0x70, 2}}),
           who + "a level and EXP edit changes those, the summary and the checksum only");

    // The battle count moves the stamps and never puts one above it.
    edit = b;
    FieldSet(edit, *Find(g, "Battle count"), std::to_string(std::uint32_t(b[0x754]) + 1000), names, why);
    out = edit;
    Finish(b, out, none);
    bool error = false;
    for (const Issue& i : Check(b, out, none)) error = error || i.error;
    Expect(!error, who + "a battle count edit leaves no error");
}

void TestFile(const fs::path& temp) {
    Block b{};
    b[0x6E8] = 1;
    b[0x678] = 7;
    b[0x70] = static_cast<std::uint8_t>(Checksum(b));
    b[0x71] = static_cast<std::uint8_t>(Checksum(b) >> 8);
    std::error_code ec;
    fs::remove_all(temp, ec);
    fs::create_directories(temp, ec);
    const std::wstring file = (temp / "BISLPS03.DAT").wstring(), keep = (temp / "save-backups").wstring();
    std::wstring backup;
    std::string why;
    Expect(WritePcFile(file, b, keep, backup, why) && backup.empty(), "a new file is written with no backup");
    Expect(fs::file_size(file, ec) == kPcFileSize, "the file is 0x12B0 bytes");
    Block back{};
    Expect(ReadPcFile(file, back, why) && back == b, "the file reads back");
    b[0x678] = 9;
    Expect(WritePcFile(file, b, keep, backup, why) && !backup.empty() && fs::exists(backup, ec), "a second write keeps the first");
    Block old{};
    Expect(ReadPcFile(backup, old, why) && old[0x678] == 7, "the backup holds the file from before");
    Expect(!fs::exists(file + L".tmp", ec), "no temporary file is left");
    // The tail after the block (the came-from place, src/game/save_tail.h): read, and written back as given.
    Tail tail{};
    for (std::size_t i = 0; i < 0x20; ++i) tail[i] = static_cast<std::uint8_t>(0xA0 + i);
    Expect(WritePcFile(file, b, tail, keep, backup, why), "a file with a tail is written");
    Tail tail_back{};
    Block b_back{};
    Expect(ReadPcFile(file, b_back, tail_back, why) && b_back == b && tail_back == tail, "the block and the tail read back");
    Expect(KeptTail(b, b, tail) == tail, "an edit in the same area keeps the tail");
    Block moved = b;
    moved[0x24] = static_cast<std::uint8_t>(moved[0x24] + 1);
    Expect(KeptTail(b, moved, tail) == Tail{}, "an edit to another area writes the tail zero");
    Expect(WritePcFile(file, b, keep, backup, why) && ReadPcFile(file, b_back, tail_back, why) && tail_back == Tail{},
           "the form without a tail writes it zero");
    fs::remove_all(temp, ec);
}


std::uint8_t XorOf(const std::uint8_t* p, std::size_t n) {
    std::uint8_t v = 0;
    for (std::size_t i = 0; i < n; ++i) v ^= p[i];
    return v;
}

// The card with no fixture: an empty card, a save added, replaced, read back.
void TestCard(const fs::path& temp) {
    Card card = EmptyCard();
    Expect(card.size() == kCardSize && CardEntries(card).empty() && CardFreeSlot(card) == 1, "an empty card has no saves");
    Expect(CardFreeNumber(card, kCardPrefixUs) == 0, "an empty card's first number is 00");

    Block b{};
    b[0x6E8] = 3;      // 3:07
    b[0x6E9] = 7;
    b[0xCA8] = 12;     // the summary's level
    b[0x90] = 'R';     // record 1's name and, after it, its id and level in the PC layout
    b[0x91] = 'y';
    b[0x92] = 'u';
    b[0x90 + 9] = 9;
    b[0x90 + 10] = 12;
    Seal(b);
    std::string why;
    std::uint8_t psx[kBlockSize];
    Expect(PcToPsx(b, psx, why) && psx[0x90 + 5] == 9 && psx[0x90 + 6] == 12, "the record moves four bytes for the card");
    Block back{};
    Expect(PsxToPc(psx, back, why) && back == b, "the two layouts go there and back");
    {
        // DIV-0255: the ranked run's 13 bytes leave a block, and its checksum stays as right or as wrong as it was.
        Block ranked = b;
        ranked[0x1042] = 1;
        ranked[0x1043] = 0x10;
        ranked[0x1046] = 0x20;
        for (unsigned at = 0x1047; at < 0x104F; ++at) ranked[at] = static_cast<std::uint8_t>(0xA0 + at);
        Seal(ranked);
        Block cleared = ranked;
        ClearRanked(cleared);
        bool zero = true;
        for (unsigned at = 0x1042; at < 0x104F; ++at) zero = zero && cleared[at] == 0;
        Expect(zero && cleared[0x1041] == ranked[0x1041] && cleared[0x104F] == ranked[0x104F],
               "ClearRanked zeroes +0x1042..+0x104E and nothing beside them");
        Expect(Checksum(cleared) == StoredChecksum(cleared) && cleared == b, "a cleared block's checksum is right, and it is the block without the fields");
        Block wrong = ranked;
        wrong[0x70] ^= 5;
        const int off = static_cast<int>(StoredChecksum(wrong)) - static_cast<int>(Checksum(wrong));
        ClearRanked(wrong);
        Expect(static_cast<int>(StoredChecksum(wrong)) - static_cast<int>(Checksum(wrong)) == off, "a wrong checksum stays as wrong after ClearRanked");
    }
    Expect(Checksum(back) == StoredChecksum(back), "the checksum holds in both layouts");
    Block longer = b;
    longer[0x90 + 5] = 'x';
    Expect(!PcToPsx(longer, psx, why) && !why.empty(), "a name of six bytes is refused for a card");

    const int slot = CardAdd(card, kCardPrefixUs, 0, b, nullptr, why);
    Expect(slot == 1, "a new save takes the first directory frame");
    const std::vector<CardEntry> entries = CardEntries(card);
    Expect(entries.size() == 1 && entries[0].bof3 && entries[0].name == "BASLUS-00422BOF300" && entries[0].number == 0,
           "the new save is a save of this game");
    const std::uint8_t* frame = card.data() + 0x80;
    Expect(frame[0x7F] == XorOf(frame, 0x7F) && frame[4] == 0 && frame[5] == 0x20, "the directory frame has its size and check byte");
    Expect(CardGet(card, slot, back, why) && back == b, "the new save reads back");
    Expect(CardFreeNumber(card, kCardPrefixUs) == 1 && CardFreeNumber(card, kCardPrefixJp) == 0 && CardFreeSlot(card) == 2,
           "the next save is 01 in frame 2");
    // The title: full-width "3(1) 03h07m Lv.12" ends the 64 bytes.
    const std::uint8_t* title = card.data() + 0x2000 + 4;
    const std::uint8_t want_tail[] = {0x82, 0x4F, 0x82, 0x52, 0x82, 0x88, 0x82, 0x4F, 0x82, 0x56, 0x82, 0x8D,
                                      0x81, 0x40, 0x82, 0x6B, 0x82, 0x96, 0x81, 0x44, 0x82, 0x50, 0x82, 0x51};
    Expect(std::memcmp(title + 64 - sizeof want_tail, want_tail, sizeof want_tail) == 0, "the title shows the time and the level");

    const Card before = card;
    Expect(CardPut(card, slot, b, why) && card == before, "the same block put back changes nothing");
    Block richer = b;
    richer[0x678] = 50;
    Seal(richer);
    Expect(CardPut(card, slot, richer, why), "a block is replaced");
    std::size_t outside = 0;
    for (std::size_t i = 0; i < kCardSize; ++i)
        if (card[i] != before[i] && (i < 0x2000 + 0x200 || i >= 0x2000 + 0x200 + kBlockSize)) ++outside;
    Expect(outside == 0, "a replace with the same time and level changes the block only");
    Expect(CardAdd(card, kCardPrefixUs, 0, b, nullptr, why) == 0, "a second save of one name is refused");
    Expect(CardAdd(card, kCardPrefixJp, 0, b, CardHeader(card, slot), why) == 2, "a save of the other release is added");
    Expect(std::memcmp(card.data() + 0x4000 + 0x60, card.data() + 0x2000 + 0x60, 0x1A0) == 0, "the icon comes with the header given");

    std::error_code ec;
    fs::remove_all(temp, ec);
    fs::create_directories(temp, ec);
    const std::wstring file = (temp / "card.mcr").wstring(), keep = (temp / "save-backups").wstring();
    std::wstring backup;
    Expect(WriteCardFile(file, card, keep, backup, why) && backup.empty(), "a new card file is written");
    Card read;
    Expect(ReadCardFile(file, read, why) && read == card, "the card file reads back");
    Expect(WriteCardFile(file, before, keep, backup, why) && !backup.empty(), "a second write keeps the first card");
    Block pc{};
    Expect(!ReadPcFile(file, pc, why), "a card file is not a PC save file");
    Expect(WritePcFile((temp / "BISLPS00.DAT").wstring(), b, keep, backup, why) &&
               !ReadCardFile((temp / "BISLPS00.DAT").wstring(), read, why),
           "a PC save file is not a card file");
    fs::remove_all(temp, ec);
}


NameBytes Bytes(const char* text) { return NameBytes(text, text + std::strlen(text)); }

// The name map with sets of the test's own.
void TestNames(const fs::path& temp) {
    NameSet a, b;
    a.id = "a";
    b.id = "b";
    a.faerie_pad = 0xFF;
    b.faerie_pad = 0;
    a.chars.assign(kNameChars, Bytes("Aaa"));
    b.chars.assign(kNameChars, Bytes("\x84\x46\x84\xD6\x84\xC7"));   // six bytes: too long for a card, fine on the PC
    a.chars[1] = Bytes("Nina");
    b.chars[1] = Bytes("\x84\xD6");
    a.faeries.assign(kNameFaeries, Bytes("Fae"));
    b.faeries.assign(kNameFaeries, Bytes("\x80\x95\x84\x07\x81"));   // two glyphs and half of a third
    Expect(a.Known() && b.Known(), "a set with eight names is known");
    const std::vector<NameSet> known = {a, b};

    Block x{};
    const auto name = [&x](int record) { return x.data() + 0x90 + record * 0xA4; };
    std::memcpy(name(0), "Aaa", 3);
    std::memcpy(name(1), "Nina", 4);
    std::memcpy(name(2), "Bob", 3);        // the player's
    x[0xCF0 + 8 * 3] = 1;                  // faerie 4 is there, with the set's name and the card's padding
    std::memcpy(x.data() + 0xF10 + 5 * 3, "Fae\xFF\xFF", 5);
    x[0xCF0 + 8 * 4] = 1;                  // faerie 5 is there, renamed
    std::memcpy(x.data() + 0xF10 + 5 * 4, "Zed  ", 5);
    std::memcpy(x.data() + 0xF10 + 5 * 5, "Fae\xFF\xFF", 5);   // faerie 6 is not there: her bytes stay
    const Block before = x;
    NameReport r = TranslateNames(x, known, b);
    Expect(r.chars == 2 && r.faeries == 1 && r.changed == 3, "two characters and one faerie take the other set's names");
    Expect(r.kept.size() == 2 && r.kept[0] == "Character 3" && r.kept[1] == "Faerie 5", "the player's names are reported and kept");
    Expect(std::memcmp(name(0), "\x84\x46\x84\xD6\x84\xC7\0\0\0", 9) == 0 && std::memcmp(name(1), "\x84\xD6\0\0\0\0\0\0\0", 9) == 0,
           "a character's name is written with zeros after it");
    Expect(std::memcmp(name(2), "Bob", 4) == 0, "the player's name is as it was");
    Expect(std::memcmp(x.data() + 0xF10 + 5 * 3, "\x80\x95\x84\x07\x81", 5) == 0, "a faerie's name is the other set's");
    Expect(std::memcmp(x.data() + 0xF10 + 5 * 5, "Fae\xFF\xFF", 5) == 0, "a faerie record nobody is in is not touched");
    // The half glyph our build does not store (DIV-0200) is still that name.
    x[0xF10 + 5 * 3 + 4] = 0;
    r = TranslateNames(x, known, a);
    Expect(r.chars == 2 && r.faeries == 1 && x == before, "the names go back, with the card's padding");
    r = TranslateNames(x, known, a);
    Expect(r.chars == 2 && r.faeries == 1 && r.changed == 0 && x == before, "names that are the set's already do not change");

    std::error_code ec;
    fs::create_directories(temp, ec);
    // A layer's FIRST.DAT: the default names chunk, and the faerie names where an empty one is the exe's.
    const fs::path dat = temp / "FIRST.DAT";
    {
        std::string names(1, '\x08');
        for (const char* n : {"Ryu", "Nina", "Garr", "Teepo", "Rei", "Momo", "Peco", "Whelp"}) names += std::string(n) + '\0';
        std::string fae(1, '\x03');
        fae += std::string("Palce") + '\0' + '\0' + std::string("Candy") + '\0';   // the second is empty
        std::string file;
        const auto chunk = [&file](std::uint32_t kind, std::uint32_t tag, const std::string& payload) {
            const std::uint32_t head[4] = {kind, tag, static_cast<std::uint32_t>(payload.size()), 0};
            file.append(reinterpret_cast<const char*>(head), 16);
            file += payload;
        };
        chunk(5, 0x1234, std::string(32, 'x'));
        chunk(10, 0, names);
        chunk(15, 16, fae);
        // The disc's own: version 1, the card file name in 20 bytes, eight names and sixty of five bytes.
        std::string disc(1, '\x01');
        disc += std::string("BASLUS-00422BOF3") + std::string(4, '\0');
        for (const char* n : {"Ryu\0\0", "Nina\0", "Garr\0", "Teepo", "Rei\0\0", "Momo\0", "Peco\0", "Whelp"}) disc.append(n, 5);
        for (int r = 0; r < kNameFaeries; ++r) disc.append(r == 54 ? "Dr>K\xFF" : "Pao\xFF\xFF", 5);
        chunk(20, 0, disc);
        std::FILE* f = std::fopen(dat.string().c_str(), "wb");
        std::fwrite(file.data(), 1, file.size(), f);
        std::fclose(f);
    }
    NameSet layer;
    Expect(NameSetFromLayer(dat.wstring(), "pc", b, layer) && layer.Known() && layer.id == "pc" && layer.chars[3] == Bytes("Teepo") &&
               layer.prefix.empty(),
           "a layer gives the install's eight names");
    NameSet disc;
    Expect(NameSetFromDisc(dat.wstring(), "en-US", disc) && disc.Known() && disc.id == "en-US" && disc.prefix == "BASLUS-00422BOF3" &&
               disc.faerie_pad == 0xFF,
           "a layer gives its disc's set and card file name");
    Expect(disc.chars[0] == Bytes("Ryu") && disc.chars[3] == Bytes("Teepo") && disc.faeries[0] == Bytes("Pao") &&
               disc.faeries[54] == Bytes("Dr>K"),
           "the disc's names are without their filler");
    Expect(layer.faeries[0] == Bytes("Palce") && layer.faeries[1] == b.faeries[1] && layer.faeries[2] == Bytes("Candy"),
           "an empty faerie name of a layer is the exe's");
    Expect(!NameSetFromLayer((temp / "none.DAT").wstring(), "pc", b, layer) && !NameSetFromDisc((temp / "none.DAT").wstring(), "x", disc),
           "no file, no set");
    fs::remove_all(temp, ec);

    std::uint8_t chars[8 * 9] = {}, faeries[60 * 5] = {};
    std::memcpy(chars, "\x84\x46", 2);
    std::memcpy(faeries, "\x80\x67\x83\xE1\0", 5);
    const NameSet exe = NameSetFromTables("pc-original", chars, faeries);
    Expect(exe.chars[0] == Bytes("\x84\x46") && exe.faeries[0] == Bytes("\x80\x67\x83\xE1") && !exe.Known(),
           "the exe's tables give names without their zeros");
}

// One card save's names to another release and back: its own is the set of
// its card file name, the other the next release the layers give.
void TestNamesFixture(const std::string& what, const std::string& prefix, const Block& b, const std::vector<NameSet>& sets,
                      int& all_default) {
    const NameSet* own = nullptr;
    const NameSet* other = nullptr;
    // By its letters, not its file name alone: the sibling's imports are one release's block under another's name.
    for (const NameSet& s : sets)
        if (!s.prefix.empty() && s.Known() && std::memcmp(b.data() + 0x90, s.chars[0].data(), s.chars[0].size()) == 0 &&
            (!own || s.prefix == prefix)) {
            bool all = true;
            for (int i = 0; i < kNameChars; ++i) {
                const NameBytes& n = s.chars[static_cast<std::size_t>(i)];
                all = all && std::memcmp(b.data() + 0x90 + i * 0xA4, n.data(), n.size()) == 0 && b[0x90 + i * 0xA4 + n.size()] == 0;
            }
            if (all) own = &s;
        }
    if (!own) return;
    for (const NameSet& s : sets)
        if (!s.prefix.empty() && s.Known() && s.chars != own->chars && !other) other = &s;
    if (!other) return;
    const bool is_us = true;
    const NameSet* us = own;
    const NameSet* jp = other;
    Block x = b;
    NameReport there = TranslateNames(x, sets, is_us ? *jp : *us);
    bool right = true;
    for (int i = 0; i < kNameChars; ++i) {
        const NameBytes& want = (is_us ? *jp : *us).chars[static_cast<std::size_t>(i)];
        const std::uint8_t* f = x.data() + 0x90 + i * 0xA4;
        right = right && std::memcmp(f, want.data(), want.size()) == 0 && f[want.size()] == 0;
    }
    Expect(there.chars == kNameChars && right, what + ": the eight names become the other release's");
    std::uint8_t psx[kBlockSize];
    std::string why;
    Expect(PcToPsx(x, psx, why), what + ": the names of the other release fit a card");
    NameReport back = TranslateNames(x, sets, is_us ? *us : *jp);
    if (there.kept.empty() && back.kept.empty()) {
        ++all_default;
        // A save of mixed names (the sibling's import: Japan's characters, the US faeries) comes back in one release.
        Block again = x;
        TranslateNames(again, sets, is_us ? *jp : *us);
        TranslateNames(again, sets, is_us ? *us : *jp);
        Expect(again == x, what + ": there and back again is the same block");
        bool same_chars = true;
        for (int i = 0; i < kNameChars; ++i)
            same_chars = same_chars && std::memcmp(x.data() + 0x90 + i * 0xA4, b.data() + 0x90 + i * 0xA4, 9) == 0;
        Expect(same_chars, what + ": the eight names come back");
    }
}

// One memory card of the player's: every save of this game on it.
int TestCardFixture(const fs::path& path, const fs::path& dump, const std::vector<NameSet>& sets, int& all_default) {
    Card card;
    std::string why;
    if (!ReadCardFile(path.wstring(), card, why)) return 0;
    const std::string name = path.filename().string();
    int saves = 0;
    for (const CardEntry& e : CardEntries(card)) {
        if (!e.bof3) continue;
        ++saves;
        const std::string what = name + " frame " + std::to_string(e.slot);
        Block b;
        Expect(CardGet(card, e.slot, b, why), what + ": opens");
        if (Checksum(b) != StoredChecksum(b)) continue;   // a save the card holds damaged
        const std::uint8_t* raw = card.data() + static_cast<std::size_t>(e.slot) * 0x2000 + 0x200;
        std::uint8_t psx[kBlockSize];
        Expect(PcToPsx(b, psx, why) && std::memcmp(psx, raw, kBlockSize) == 0, what + ": the layouts go there and back");
        Block out = b;
        Finish(b, out, PartyTable());
        Expect(out == b, what + ": an unedited save is byte for byte");
        Expect(Check(b, out, PartyTable()).empty(), what + ": an unedited save has no new issue");
        Card copy = card;
        Expect(CardPut(copy, e.slot, out, why) && copy == card, what + ": the card is byte for byte after a put");
        // One edit: zenny. The block's zenny and checksum change on the card, nothing else.
        Block rich = b;
        rich[0x678] = static_cast<std::uint8_t>(rich[0x678] + 1);
        Finish(b, rich, PartyTable());
        Expect(CardPut(copy, e.slot, rich, why), what + ": an edited save is put");
        const std::size_t base = static_cast<std::size_t>(e.slot) * 0x2000 + 0x200;
        bool only = true;
        for (std::size_t i = 0; i < kCardSize; ++i)
            if (copy[i] != card[i] && !(i == base + 0x678 || i == base + 0x70 || i == base + 0x71)) only = false;
        Expect(only, what + ": a zenny edit changes zenny and the checksum only");
        // To a new card and back: the block is the same.
        Card fresh = EmptyCard();
        Block again;
        const int slot = CardAdd(fresh, e.prefix, 0, b, CardHeader(card, e.slot), why);
        Expect(slot == 1 && CardGet(fresh, slot, again, why) && again == b, what + ": the save moves to a new card");
        if (!sets.empty()) TestNamesFixture(what, e.prefix, b, sets, all_default);
        if (!dump.empty()) {
            std::wstring backup;
            WritePcFile((dump / (path.stem().string() + "-" + std::to_string(e.slot) + ".DAT")).wstring(), b,
                        (dump / "kept").wstring(), backup, why);
        }
    }
    return saves;
}


// The records-and-finds readers (save/finds.h), on bytes of the test's own:
// the script walk, the two find layouts, the row text, the enemy names, and
// the bank rows that show them.
void TestFinds(const fs::path& temp) {
    using bof3x::save::Find;
    // A script at 0x1000: an if with an op 9x in each arm, a switch with one in a case, an op 1x between.
    std::vector<unsigned char> image = {
        0xF0, 0x02, 0x10,                                                              // IF cond 2 x 10
        0x90, 0, 0, 0, 0, 10, 0, 20, 3, 5, 0xFF, 0, 0,                                  //   9x bit 3, 200 zenny
        0xFD,                                                                          // ELSE
        0x90, 0, 0, 0, 0, 10, 0, 20, 3, 2, 1, 0, 0,                                     //   9x bit 3, weapon 2
        0xFE,                                                                          // ENDIF
        0x10, 1, 2, 3,                                                                 // 1x (4 bytes here)
        0xF4, 0x02, 0xF6, 0x01, 0x90, 0, 0, 0, 0, 7, 0, 8, 9, 4, 0, 0, 0, 0xF8, 0xF5,   // SWITCH { CASE 1: 9x bit 9 }
        0x90, 0, 0, 0, 0, 1, 0, 1, 0xFF, 0, 0, 0, 0,                                    // 9x with no bit
        0xFF};
    const std::uint32_t base = 0x1000;
    const ImageAt at = [&image](std::uint32_t va, std::uint32_t size) -> const unsigned char* {
        return va >= base && va + size <= base + image.size() ? image.data() + (va - base) : nullptr;
    };
    unsigned char lengths[16];
    for (unsigned char& n : lengths) n = 4;
    lengths[9] = 13;
    std::vector<Find> finds;
    Expect(ScriptContentFinds(at, base, lengths, 5, finds), "the walk decodes the test script to its FF");
    Expect(finds.size() == 3, "the walk finds the three 9x ops with a bit, on both arms and in the case (" +
                                  std::to_string(finds.size()) + ")");
    if (finds.size() == 3) {
        Expect(finds[0].bit == 3 && finds[0].x == 10 && finds[0].z == 20 && finds[0].category == 0xFF && finds[0].value == 5,
               "op 9x: op[8] the bit, op[5] / op[7] the cell, op[0xA] the category, op[9] the id");
        Expect(finds[2].bit == 9 && finds[2].x == 7 && finds[2].z == 8 && finds[2].category == 0 && finds[2].value == 4,
               "op 9x in a switch case");
    }
    std::vector<unsigned char> bad = {0x90, 0, 0, 0, 0, 1, 0, 2, 6, 1, 0, 0, 0, 0xF2};
    const ImageAt bad_at = [&bad](std::uint32_t va, std::uint32_t size) -> const unsigned char* {
        return va >= base && va + size <= base + bad.size() ? bad.data() + (va - base) : nullptr;
    };
    std::vector<Find> some;
    Expect(!ScriptContentFinds(bad_at, base, lengths, 5, some) && some.size() == 1,
           "a script that does not decode stops the walk, the finds before it kept");

    Find f;
    const unsigned char none[8] = {4, 5, 0, 1, 0xFF, 3, 0, 0}, message[8] = {4, 5, 0, 1, 0x12, 0x80, 1, 0},
                        zenny[8] = {4, 5, 0x80, 2, 17, 0x85, 0xFF, 0}, item[8] = {6, 7, 0, 1, 18, 2, 1, 0};
    Expect(!PassageFind(none, 1, f), "a passage entry with bit 0xFF is no find");
    Expect(!PassageFind(message, 1, f), "a passage entry that opens a message is no find");
    Expect(PassageFind(zenny, 1, f) && f.bit == 17 && f.x == 4 && f.z == 5 && f.category == 0xFF && f.value == 0x85,
           "a zenny passage: +4 the bit, +0 / +1 the cell, +5 the zenny / 40 with bit 7");
    Expect(PassageFind(item, 1, f) && f.bit == 18 && f.category == 1 && f.value == 2, "an item passage: +6 the category, +5 the id");

    Names names;
    names.item[1] = {"", "", "Broad Sword"};
    const std::vector<Find> two = {{5, 3, 10, 20, 0xFF, 5}, {10, 3, 10, 20, 0xFF, 5}, {5, 3, 10, 20, 1, 2}, {5, 4, 1, 2, 2, 9}};
    const std::map<unsigned, std::string> text = FindTexts(two, names);
    Expect(text.count(3) && text.at(3) == "area005, area010 (10, 20): 200 zenny; area005 (10, 20): Broad Sword",
           "one place in several areas is one entry, other places follow after \"; \" (" +
               (text.count(3) ? text.at(3) : std::string("none")) + ")");
    Expect(text.count(4) && text.at(4) == "area005 (1, 2): armor 9", "an item with no name shows its category and number");

    // An area file: an image chunk, then the enemy table; a layer with names over records 1 and 2.
    std::vector<unsigned char> table(0x4A8, 0);
    const auto record = [&table](unsigned k, const char* name, unsigned kind) {
        unsigned char* r = table.data() + 0x48 + 0x8C * k;
        std::memcpy(r, name, std::strlen(name));
        r[0xC] = static_cast<unsigned char>(kind);
        r[0x18] = 1;
    };
    record(0, "Goblin", 11);
    record(1, "\x82\x92\x80\x88", 4);   // another script's glyph codes: no letter
    record(2, "Gonghead", 10);
    record(3, "Goblin", 11);
    const auto chunk = [](std::vector<unsigned char>& out, std::uint32_t kind, std::uint32_t tag,
                          const std::vector<unsigned char>& payload) {
        const std::uint32_t head[4] = {kind, tag, static_cast<std::uint32_t>(payload.size()), 0};
        const unsigned char* h = reinterpret_cast<const unsigned char*>(head);
        out.insert(out.end(), h, h + 16);
        out.insert(out.end(), payload.begin(), payload.end());
    };
    std::vector<unsigned char> file, layer;
    chunk(file, 1, 0x1A080200, std::vector<unsigned char>(64, 7));
    chunk(file, 0, 0xC2000, table);
    chunk(layer, 0, 0xC2000 + 0x48 + 0x8C * 1, {'C', 'u', 'r', 'r', 0, 0, 0, 0, 0, 0, 0, 0});
    chunk(layer, 0, 0xC2000 + 0x48 + 0x8C * 2, {'G', 'o', 'n', 'g', 'h', 'e', 'a', 'd', '2', 0, 0, 0});
    std::error_code ec;
    fs::create_directories(temp, ec);
    const auto write = [&temp](const char* name, const std::vector<unsigned char>& bytes) {
        std::ofstream(temp / name, std::ios::binary)
            .write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        return temp / name;
    };
    std::vector<EnemyChunk> chunks;
    Expect(ReadEnemyChunks(write("AREA001.DAT", file), chunks) && chunks.size() == 1,
           "the area file's one enemy-table chunk is read, its image chunk skipped");
    Expect(!ReadEnemyChunks(temp / "AREA002.DAT", chunks), "a file that is not there reads as false");
    ReadEnemyChunks(write("en-US.AREA001.DAT", layer), chunks);
    std::map<unsigned, std::string> kinds;
    AddEnemyNames(chunks, kinds);
    Expect(kinds.size() == 3 && kinds[11] == "Goblin" && kinds[4] == "Curr" && kinds[10] == "Gonghead2",
           "enemy names by kind: the layer's names over the table, one name once");
    std::vector<EnemyChunk> shipped_only;
    ReadEnemyChunks(temp / "AREA001.DAT", shipped_only);
    std::map<unsigned, std::string> kinds2;
    AddEnemyNames(shipped_only, kinds2);
    Expect(kinds2.count(4) == 0 && kinds2[10] == "Gonghead", "a name with no letter is not shown");
    AddEnemyNames(chunks, kinds2);
    Expect(kinds2[10] == "Gonghead; Gonghead2", "a kind with two names shows both (" + kinds2[10] + ")");
    fs::remove_all(temp, ec);

    // The rows of the five banks.
    Names rows;
    rows.enemy[12] = "Goblin";
    rows.ability = {"", "Flame"};
    rows.chest[40] = "area004 (34, 56): Vitamin";
    const int banks = SectionNamed("Records and finds");
    Expect(banks >= 0, "the Records and finds section is there");
    if (banks < 0) return;
    const std::vector<Field> defeated = SectionFields(banks, 0, rows), learned = SectionFields(banks, 1, rows),
                             identified = SectionFields(banks, 2, rows), chests = SectionFields(banks, 3, rows),
                             passages = SectionFields(banks, 4, rows);
    Expect(defeated.size() == 256 && defeated[12].label == "Enemies defeated 12 - Goblin" &&
               defeated[13].label == "Enemies defeated 13",
           "an enemy bit shows the kind's name, a bit with no name its number");
    Expect(identified[12].label == "Enemies identified 12 - Goblin", "the identified bank has the same names");
    Expect(learned[1].label == "Skills learned 1 - Flame" && learned[0].label == "Skills learned 0",
           "a skill bit shows the ability's name");
    Expect(chests[40].label == "Chests and field objects 40 - area004 (34, 56): Vitamin" && chests[40].at == 0x6EC + 5 &&
               chests[40].size == 0,
           "a chest bit shows its place, at bit n & 7 of byte n >> 3");
    Expect(passages[1].label == "Passage finds 1", "a passage bit with no name keeps its number");
}

// --- The install's image (launcher/exe_image.h; docs/exe-retire-round.md X4) ---

std::string Hex(const std::vector<unsigned char>& b) {
    std::string h;
    bof3x::Sha256HexBytes(b.data(), b.size(), h);
    return h;
}

void WriteBytes(const fs::path& p, const std::vector<unsigned char>& b) {
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void WriteText(const fs::path& p, const std::string& t) {
    std::ofstream f(p, std::ios::binary);
    f << t;
}

// A cache of our own bytes, in the shape tools/exe_tables.py writes: an image
// at 0x1000 of 0x100 bytes, four ranges (the file's, a table file, a gap, the
// PC's zeros) and the table's file. No byte of the game's.
struct TestCache {
    fs::path root;
    std::vector<unsigned char> bin, table, whole;
    void Write(const std::string& image_sha_override = "") const {
        const fs::path exe = root / "base" / "exe";
        std::error_code ec;
        fs::create_directories(exe / "tables", ec);
        WriteBytes(exe / "data.bin", bin);
        WriteBytes(exe / "tables" / "demo_table.bin", table);
        WriteText(exe / "data.toml",
                  "# a test's\n\n[image]\nfile = \"data.bin\"\nva = 0x001000\nsize = 256\nbss_end = 0x002000\n"
                  "sha256 = \"" + Hex(bin) + "\"\nimage_sha256 = \"" +
                      (image_sha_override.empty() ? Hex(whole) : image_sha_override) +
                      "\"\nbuild = \"test\"\nsource = \"test\"\n\nranges = [\n"
                      "  [0x001000, 0x001040, \"exe\", \".data\"],\n"
                      "  [0x001040, 0x001080, \"file\", \"demo_table\"],\n"
                      "  [0x001080, 0x0010C0, \"gap\", \"x y\"],\n"
                      "  [0x0010C0, 0x001100, \"none\", \"\"],\n]\n\naccepted = [\n  [\"layer\", 0x001080, 0x0010C0],\n]\n");
        WriteText(exe / "tables" / "tables.toml", "build = \"test\"\n\ntables = [\n  [\"demo_table\", 0x001040, 0x001080, 16, 4, \"" +
                                                      Hex(table) + "\", \"exe .data\"],\n]\n");
    }
};

void TestImage(const fs::path& temp) {
    std::error_code ec;
    fs::remove_all(temp, ec);
    TestCache c;
    c.root = temp;
    c.bin.assign(0x100, 0);
    for (unsigned i = 0; i < 0x40; ++i) c.bin[i] = static_cast<unsigned char>(i + 1);
    c.table.assign(0x40, 0);
    for (unsigned i = 0; i < 0x40; ++i) c.table[i] = static_cast<unsigned char>(0x80 + i);
    c.whole = c.bin;
    std::memcpy(c.whole.data() + 0x40, c.table.data(), 0x40);
    c.Write();

    bof3x::ExeImage img;
    std::string why;
    std::vector<unsigned char> out;
    Expect(!bof3x::ExeImageFromCache((temp / "none").wstring(), img, why) && why.find("no image") != std::string::npos,
           "a cache with no base\\exe has no image, and says so");
    Expect(bof3x::ExeImageFromCache(temp.wstring(), img, why), "the test cache's image is read (" + why + ")");
    Expect(img.build == "test" && img.runs.size() == 1 && img.ranges.size() == 4, "one run, four ranges, the build");
    Expect(bof3x::ExeImageRead(img, 0x1000, 0x40, out, why) && out == std::vector<unsigned char>(c.bin.begin(), c.bin.begin() + 0x40),
           "an `exe` range reads data.bin's bytes");
    Expect(bof3x::ExeImageRead(img, 0x1040, 0x40, out, why) && out == c.table, "a `file` range reads its table file, laid in");
    Expect(bof3x::ExeImageRead(img, 0x1030, 0x20, out, why), "a read across two held ranges is one read");
    Expect(bof3x::ExeImageRead(img, 0x10C0, 0x40, out, why), "a `none` range is held (the PC's zeros)");
    Expect(!bof3x::ExeImageRead(img, 0x1070, 0x20, out, why) && why.find("class gap") != std::string::npos && img.not_held == 1 &&
               img.refused_how == "gap",
           "a read that touches a `gap` gets nothing and names the class (" + why + ")");
    Expect(!img.At(0x10F0, 0x20) && img.outside == 1, "a read past the image gets nothing");
    Expect(!img.At(0xFFF, 2) && img.outside == 2, "a read before the image gets nothing");

    // Each file checked against its recorded hash.
    TestCache d = c;
    d.bin[3] ^= 1;
    d.whole[3] ^= 1;
    WriteBytes(temp / "base" / "exe" / "data.bin", d.bin);   // data.toml still names the old bytes
    Expect(!bof3x::ExeImageFromCache(temp.wstring(), img, why) && why.find("data.bin") != std::string::npos,
           "one byte of data.bin changed: refused, named (" + why + ")");
    c.Write();
    d = c;
    d.table[5] ^= 1;
    WriteBytes(temp / "base" / "exe" / "tables" / "demo_table.bin", d.table);
    Expect(!bof3x::ExeImageFromCache(temp.wstring(), img, why) && why.find("demo_table") != std::string::npos,
           "one byte of a table file changed: refused, named (" + why + ")");
    c.Write(std::string(64, '0'));
    Expect(!bof3x::ExeImageFromCache(temp.wstring(), img, why) && why.find("image_sha256") != std::string::npos,
           "the image with its table files against image_sha256 (" + why + ")");
    c.Write();
    {
        // A class this reader does not know is refused, not read as held.
        std::ifstream f(temp / "base" / "exe" / "data.toml", std::ios::binary);
        std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        f.close();
        t.replace(t.find("\"none\""), 6, "\"other\"");
        WriteText(temp / "base" / "exe" / "data.toml", t);
        Expect(!bof3x::ExeImageFromCache(temp.wstring(), img, why) && why.find("other") != std::string::npos,
               "a range of a class the reader does not know: refused (" + why + ")");
    }
    fs::remove_all(temp, ec);
}

// The developer's oracle (docs/exe-retire-round.md X4 step 4): the save
// editor's readers on BOF3.exe (BOF3X_ORACLE_EXE, the file) and on a cache's
// image (BOF3X_ORACLE_CACHE), each alone or both compared answer for answer.
// It prints counts and addresses, never a value read. BOF3X_ORACLE_TRACE=1
// also prints, for the cache's image, what each reader touched: its reads,
// their lowest and highest address, the bytes by data.toml class, the reads
// the image refused.
struct Answers {
    bool party = false, names = false, links = false, finds = false;
    std::string party_why, names_why, links_why, finds_why;
    std::vector<unsigned char> table;
    bof3x::DefaultNameTables tables;
    std::vector<bof3x::AreaLink> area_links;
    std::vector<bof3x::save::Find> chests, passages;
};

const char* Env(const char* name) {
    const char* v = std::getenv(name);
    return v && *v ? v : nullptr;
}

void Trace(const char* reader, const bof3x::ExeImage& img, const std::vector<std::pair<std::uint32_t, std::uint32_t>>& reads,
           std::uint32_t refused) {
    if (img.runs.empty()) return;
    const std::uint32_t va = img.runs[0].va;
    std::vector<bool> seen(img.runs[0].size, false);
    std::uint32_t lo = 0xFFFFFFFFu, hi = 0, outside = 0;
    for (const auto& r : reads) {
        if (r.first < va || r.first + r.second > va + img.runs[0].size) {
            ++outside;
            continue;
        }
        lo = std::min(lo, r.first);
        hi = std::max(hi, r.first + r.second);
        for (std::uint32_t a = r.first; a < r.first + r.second; ++a) seen[a - va] = true;
    }
    std::map<std::string, std::uint32_t> by;
    for (const bof3x::ExeImage::Range& g : img.ranges)
        for (std::uint32_t a = g.lo; a < g.hi; ++a)
            if (seen[a - va]) ++by[g.how + (g.held ? "" : " (not held)")];
    std::printf("  trace %s: %u reads, 0x%06X..0x%06X, %u outside .data, %u refused;", reader, (unsigned)reads.size(),
                (unsigned)(lo == 0xFFFFFFFFu ? 0 : lo), (unsigned)hi, (unsigned)outside, (unsigned)refused);
    for (const auto& [how, n] : by) std::printf(" %s %u", how.c_str(), (unsigned)n);
    std::printf("\n");
}

Answers Ask(const bof3x::ExeImage& img, bool trace) {
    Answers a;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> reads;
    const auto step = [&](const char* name, auto&& run) {
        reads.clear();
        img.trace = trace ? &reads : nullptr;
        const std::uint32_t before = img.not_held + img.outside;
        run();
        img.trace = nullptr;
        if (trace) Trace(name, img, reads, img.not_held + img.outside - before);
    };
    step("party table", [&] { a.party = bof3x::ExePartyTable(img, a.table, a.party_why); });
    step("default names", [&] { a.names = bof3x::ExeDefaultNameTables(img, a.tables, a.names_why); });
    step("area links", [&] { a.links = bof3x::ExeAreaLinks(img, a.area_links, a.links_why); });
    step("area finds", [&] { a.finds = bof3x::ExeAreaFinds(img, a.chests, a.passages, a.finds_why); });
    return a;
}

void Print(const char* what, const Answers& a) {
    std::printf("  %s: party table %s (%u bytes); default names %s; %u area links%s; %u chests, %u passages%s\n", what,
                a.party ? "read" : ("not read: " + a.party_why).c_str(), (unsigned)a.table.size(),
                a.names ? "read" : ("not read: " + a.names_why).c_str(), (unsigned)a.area_links.size(),
                a.links ? "" : (" (" + a.links_why + ")").c_str(), (unsigned)a.chests.size(), (unsigned)a.passages.size(),
                a.finds ? "" : (" (" + a.finds_why + ")").c_str());
}

bool SameFinds(const std::vector<bof3x::save::Find>& x, const std::vector<bof3x::save::Find>& y) {
    if (x.size() != y.size()) return false;
    for (std::size_t i = 0; i < x.size(); ++i)
        if (x[i].area != y[i].area || x[i].bit != y[i].bit || x[i].x != y[i].x || x[i].z != y[i].z ||
            x[i].category != y[i].category || x[i].value != y[i].value)
            return false;
    return true;
}

void Oracle() {
    const char* exe = Env("BOF3X_ORACLE_EXE");
    const char* cache = Env("BOF3X_ORACLE_CACHE");
    if (!exe && !cache) return;
    const bool trace = Env("BOF3X_ORACLE_TRACE") != nullptr;
    std::printf("oracle (docs/exe-retire-round.md X4):\n");
    Answers from_file, from_image;
    bof3x::ExeImage file_img, cache_img;
    std::string why;
    if (exe) {
        Expect(bof3x::ExeImageFromFile(fs::path(exe).wstring(), file_img, why), "oracle: BOF3X_ORACLE_EXE reads (" + why + ")");
        from_file = Ask(file_img, false);
        Print("BOF3.exe", from_file);
    }
    if (cache) {
        Expect(bof3x::ExeImageFromCache(fs::path(cache).wstring(), cache_img, why), "oracle: BOF3X_ORACLE_CACHE's image reads (" + why + ")");
        std::printf("  the cache's image: build %s, %u ranges, %u bytes\n", cache_img.build.c_str(), (unsigned)cache_img.ranges.size(),
                    (unsigned)cache_img.b.size());
        from_image = Ask(cache_img, trace);
        Print("the cache's image", from_image);
        std::printf("  the cache's image refused %u reads in no run and %u on a range it does not hold%s%s\n",
                    (unsigned)cache_img.outside, (unsigned)cache_img.not_held, cache_img.not_held ? ", the first " : "",
                    cache_img.refused_how.c_str());
    }
    if (exe && cache) {
        Expect(from_file.party == from_image.party && from_file.table == from_image.table, "oracle: the party table is the same");
        Expect(from_file.names == from_image.names && from_file.tables.chars == from_image.tables.chars &&
                   from_file.tables.faeries == from_image.tables.faeries,
               "oracle: the default name tables are the same");
        bool links = from_file.links == from_image.links && from_file.area_links.size() == from_image.area_links.size();
        for (std::size_t i = 0; links && i < from_file.area_links.size(); ++i) {
            const bof3x::AreaLink &x = from_file.area_links[i], &y = from_image.area_links[i];
            links = x.from == y.from && x.to == y.to && x.x == y.x && x.z == y.z && x.flags == y.flags;
        }
        Expect(links, "oracle: the area links are the same, link for link");
        Expect(from_file.finds == from_image.finds && SameFinds(from_file.chests, from_image.chests) &&
                   SameFinds(from_file.passages, from_image.passages),
               "oracle: the chests and passages are the same, find for find");
    }
}

}  // namespace

int main(int argc, char** argv) {
    TestTable();
    TestText();
    TestFile(fs::temp_directory_path() / "bof3x_save_tests");
    TestCard(fs::temp_directory_path() / "bof3x_save_tests_card");
    TestNames(fs::temp_directory_path() / "bof3x_save_tests_names");
    TestFinds(fs::temp_directory_path() / "bof3x_save_tests_finds");
    TestImage(fs::temp_directory_path() / "bof3x_save_tests_image");
    Oracle();
    int fixtures = 0, cards = 0, card_saves = 0, empty_same = 0, all_default = 0;
    fs::path dump;
    std::vector<NameSet> sets;
    for (int i = 1; i < argc; ++i) {
        std::error_code ec;
        if (std::strcmp(argv[i], "--dump") == 0 && i + 1 < argc) {
            dump = argv[++i];
            fs::create_directories(dump, ec);
            continue;
        }
        if (std::strcmp(argv[i], "--layers") == 0 && i + 1 < argc) {
            const fs::path dir = argv[++i];
            for (const char* tag : {"en-US", "en-150", "fr-FR", "de-DE", "ja-JP"}) {
                const fs::path file = dir / (std::string(tag) + ".FIRST.DAT");
                if (!fs::exists(file, ec)) continue;
                NameSet disc, layer;
                Expect(NameSetFromDisc(file.wstring(), tag, disc) && disc.Known(), std::string("--layers: ") + tag + " has its disc's names");
                bool sixty = disc.faeries.size() == kNameFaeries;
                for (const NameBytes& n : disc.faeries) sixty = sixty && !n.empty() && n.size() <= 5;
                Expect(sixty, std::string("--layers: ") + tag + " has sixty faerie names");
                Expect(NameSetFromLayer(file.wstring(), std::string("pc-") + tag, NameSet(), layer) && layer.Known(),
                       std::string("--layers: ") + tag + " has the names as the PC plays them");
                std::printf("  %s: card file name %s\n", tag, disc.prefix.c_str());
                sets.push_back(disc);
                sets.push_back(layer);
            }
            continue;
        }
        for (const fs::directory_entry& e : fs::recursive_directory_iterator(argv[i], ec)) {
            if (e.is_regular_file(ec) && e.file_size(ec) == kCardSize) {
                Card card;
                std::string why;
                if (!ReadCardFile(e.path().wstring(), card, why)) continue;
                ++cards;
                card_saves += TestCardFixture(e.path(), dump, sets, all_default);
                // An emulator's empty card whose blocks are all zero is the card EmptyCard makes.
                bool zero = CardEntries(card).empty() && CardFreeSlot(card) == 1;
                for (std::size_t k = 0x2000; k < kCardSize && zero; ++k) zero = card[k] == 0;
                if (zero) {
                    ++empty_same;
                    Expect(card == EmptyCard(), e.path().filename().string() + ": EmptyCard is this empty card");
                }
                continue;
            }
            if (!e.is_regular_file(ec) || e.file_size(ec) != kPcFileSize) continue;
            Block b;
            std::string why;
            if (!ReadPcFile(e.path().wstring(), b, why)) continue;
            ++fixtures;
            TestFixture(e.path(), b);
        }
    }
    std::printf("%d checks, %d failures, %d fixture(s); %d card(s) with %d save(s), %d empty card(s) compared; "
                "%d card save(s) with default names only\n",
                g_checks, g_failures, fixtures, cards, card_saves, empty_same, all_default);
    return g_failures ? 1 : 0;
}
