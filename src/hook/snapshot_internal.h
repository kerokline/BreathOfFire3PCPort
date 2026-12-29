// Internal snapshot data structures and helpers shared between
// src/hook/snapshot.cpp (core) and src/hook/snapshot_selftest.cpp (self-tests).
// Not part of the public snapshot API (src/hook/snapshot.h).
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "hook/snapshot.h"
#include "hook/span_words.h"
#include "hook/task_yield.h"
#include "os/file_move.h"

namespace bof3::snapshot_detail {

using U = std::uint32_t;

// The save half: Save_WriteFile's 0x12B0 bytes, the summary at 0xCA0 where
// Save_ReadSummaries reads its 0x1C bytes (docs/save-files.md 1 and 2).
constexpr U kSaveHalf = 0x12B0;
constexpr U kSummaryAt = 0xCA0;
constexpr U kSummaryBytes = 0x1C;
constexpr U kBlockBytes = 0x10B0;
constexpr U kChecksumAt = 0x70;

constexpr unsigned kFirstSlot = 0x10, kLastSlot = 0x1F;
constexpr U kFormat1 = 1;
constexpr U kFormat = 2;
constexpr U kHostBof3 = 0, kHostExe = 1;
constexpr std::size_t kTagBytes = 16;
constexpr U kStVersion = 1;

// The state revision (docs/state-by-name-round.md 3.4).
struct Revision {
  U number;
  const char* raised_by;
  const char* what;
};
constexpr Revision kRevisions[] = {
    {1, "-", "the first: the span, the participants' records and the TASKS record as format 2 has them (2026-11-25)"},
};
constexpr U kStateRevision = kRevisions[sizeof kRevisions / sizeof kRevisions[0] - 1].number;

#pragma pack(push, 1)
struct Header {
  char magic[8];
  U format;
  U header_bytes;
  U file_bytes;
  U host;
  char tag[32];
  char dll_sha256[64];
  U dll_base;
  U frame_counter;
  U span_base, span_bytes;
  U pool_base, pool_bytes;
  U arena_top, arena_bytes;
  U rdata_fnv;
  U participants;
};
struct HeaderExt {
  U state_revision;
  U portable;
  U not_portable;
  U settings_fnv;
  U settings_bytes;
  U tasks_bytes;
  U words;
  U table_lo;
  U bind_rows, bind_fnv;
  U image_base;
  U pointer_bytes;
};
struct TaskRec {
  U kind;
  U name;
  U bytes;
  unsigned char locals[task_yield::kLocalsMax];
};
struct RecordHead {
  char tag[kTagBytes];
  U bytes;
};
#pragma pack(pop)
static_assert(sizeof(Header) == 8 + 4 * 4 + 32 + 64 + 4 * 10, "the header's layout is the file's");
static_assert(sizeof(HeaderExt) == 4 * 12, "the extension's layout is the file's");
static_assert(sizeof(TaskRec) == 12 + task_yield::kLocalsMax, "a TASKS entry's layout is the file's");

enum TaskKind : U {
  kTaskFree = 0,
  kTaskCreated = 1,
  kTaskSite = 2,
  kTaskNowhere = 3,
};

enum NotPortable : U {
  kIsPortable = 0,
  kNpHosted = 1,
  kNpTableUnmeasured = 2,
  kNpTaskNowhere = 3,
  kNpTaskEntry = 4,
  kNpSlotCode = 5,
  kNpRuntimeSlot = 6,
  kNpTextOurs = 7,
};

enum WordKind : U {
  kWordCode = 0,
  kWordFold = 1,
  kWordFold24 = 2,
  kWordPool = 3,
  kWordText = 4,
  kWordTextCopy = 5,
  kWordCodeValue = 6,
};

struct Participant {
  std::string tag;
  SnapshotSaveFn save;
  SnapshotRestoreFn restore;
  SnapshotDiscardFn discard = nullptr;
  SnapshotCheckFn check = nullptr;
};
using Registry = std::vector<Participant>;

struct Range {
  U base = 0, bytes = 0;
};
struct Span {
  Range image, pool;
};

struct BuildId {
  U host = 0;
  char tag[32] = {};
  char sha[64] = {};
  U dll_base = 0;
};

struct WordPlace {
  U pool = 0, pool_bytes = 0;
  U image_base = span_words::kExeLo;
  bool code = false;
  std::vector<std::pair<U, U>> texts;
};

enum class Answer {
  Refused,
  Exact,
  Portable,
};

struct Parsed {
  bool save_half = false;
  bool save_whole = false;
  bool ok = false;
  Answer answer = Answer::Refused;
  bool offer_save = false;
  std::string why;
  std::string detail;
  Header header{};
  HeaderExt ext{};
  const unsigned char* image = nullptr;
  const unsigned char* pool = nullptr;
  const unsigned char* arena = nullptr;
  std::vector<unsigned char> placed;
  TaskRec tasks[task_yield::kTasks] = {};
  struct Rec {
    std::size_t participant;
    const unsigned char* data;
    U bytes;
  };
  std::vector<Rec> records;
};

using SaveHalfFn = void (*)(unsigned char* to);
using MoveFn = os::MoveResult (*)(const std::filesystem::path& from, const std::filesystem::path& to);

// Defined in src/hook/snapshot.cpp.
U SliceBytes();
U ArenaBytes();
U PageBytes();
U DrawPoolCount();
unsigned char* At(U va);
Span CurrentSpan();
void WriteRange(U base, const unsigned char* from, U bytes);
bool ArenaReady(U top, U bytes);
void Stamp(std::vector<unsigned char>& file, const BuildId& build);
U FnvBytes(const void* data, std::size_t n, U h = 0x811C9DC5u);
bool Unnamed(U va);
bool CodeWordPlace(U va);
bool NameWord(const WordPlace& wp, U off, U w, U* kind, U* stored, U* np);
bool PlaceWord(const WordPlace& wp, U kind, U stored, U live, bool keep_live, U* w, std::string& why);
std::uint16_t U16(const unsigned char* p);
U U32(const unsigned char* p);
std::vector<unsigned char> Take(const Registry& registry, const Span& span, U arena_top, SaveHalfFn save_half,
                                U format = kFormat);
Parsed Parse(const std::vector<unsigned char>& file, const BuildId& build, const Span& span, U arena_top,
             const Registry& registry);
void Restore(const Parsed& p, const Registry& registry);
std::string SlotName(unsigned slot);
std::filesystem::path SlotPath(const std::filesystem::path& dir, unsigned slot);
std::string PathText(const std::filesystem::path& path);
bool Exists(const std::filesystem::path& path);
bool EmptySlotFile(const std::filesystem::path& path);
bool WriteAll(const std::filesystem::path& path, const std::vector<unsigned char>& bytes, std::string& why);
bool WriteNewest(const std::filesystem::path& dir, const std::vector<unsigned char>& bytes, std::string& why,
                 MoveFn move = nullptr);
bool ReadSlot(const std::filesystem::path& dir, unsigned slot, std::vector<unsigned char>& bytes, std::string& why);
void OnOwnStack(const std::function<void()>& job);
void StSave(SnapshotWriter& w);
bool StCheck(SnapshotReader& r, std::string& why, std::string& detail);

// Game-state self-test helpers (defined in src/hook/snapshot.cpp so
// snapshot_selftest.cpp needs no src/game/ includes).
struct StandInArena {
  U top = 0;
  unsigned char* low = nullptr;
  std::shared_ptr<void> storage;
};
StandInArena MakeStandInArena();
void ZeroTaskRecords();
void CreateTaskAt(unsigned slot, U entry_va);
void SetTaskSleeping(unsigned slot, std::uint16_t frames, U top, U stack_delta);
bool CheckTaskFreshFrame(unsigned slot, U top, U expected_entry_va);

// Defined in src/hook/snapshot_selftest.cpp.
void RunSelfTest();

}  // namespace bof3::snapshot_detail
