// Self-tests for the snapshot core (src/hook/snapshot.cpp), split out for SRP.
// Run under BOF3X_SELFTEST_ONLY (exe host) or BOF3X_SHADOW=snapshot (hosted).
#include "hook/snapshot_internal.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

#include "bof3/symbols.gen.h"
#include "common/image_base.h"
#include "hook/bind.h"
#include "hook/host.h"
#include "hook/log.h"
#include "os/env.h"

namespace bof3::snapshot_detail {
namespace {

namespace fs = std::filesystem;

int g_fails = 0;
void Check(bool ok, const char* what) {
  if (!ok) {
    ++g_fails;
    Log("shadow      snapshot: FAIL %s", what);
  }
}

std::vector<unsigned char> g_test_record;
std::vector<unsigned char> g_test_restored;
void TestSave(SnapshotWriter& w) {
  w.Put(g_test_record.data(), g_test_record.size());
}
void TestRestore(SnapshotReader& r) {
  g_test_restored.resize(r.Left());
  r.Get(g_test_restored.data(), g_test_restored.size());
}
void TestEmptySave(SnapshotWriter&) {}
void TestEmptyRestore(SnapshotReader&) {}
bool TestRefuse(SnapshotReader&, std::string& why, std::string& detail) {
  why = "refused by its check";
  detail = "the self-test's";
  return false;
}

// StCheck on ST records made by StSave, then with the pool's presence turned
// the other way: the language swap refused, the same language let through.
void SelfTestStCheck() {
  std::vector<unsigned char> rec;
  SnapshotWriter w(rec);
  StSave(w);
  std::string why, detail;
  SnapshotReader same("ST", rec.data(), rec.size());
  Check(StCheck(same, why, detail), "ST's check lets a record of this process's language through");
  const std::size_t at = 3 * sizeof(U) + std::size_t{DrawPoolCount()} * sizeof(unsigned short);
  std::uint32_t pool_bytes = 0;
  std::memcpy(&pool_bytes, rec.data() + at, sizeof pool_bytes);
  std::vector<unsigned char> other(rec.begin(), rec.begin() + at);
  const std::uint32_t flipped = pool_bytes ? 0 : 0x8000;
  const auto* f = reinterpret_cast<const unsigned char*>(&flipped);
  other.insert(other.end(), f, f + sizeof flipped);
  other.resize(other.size() + flipped + 1, 0);
  SnapshotReader swapped("ST", other.data(), other.size());
  Check(!StCheck(swapped, why, detail) && why == "another language",
        "ST's check refuses a record from the original Chinese under a translation, or the reverse");
  const auto refused = [&why, &detail](const std::vector<unsigned char>& bytes, const char* want) {
    SnapshotReader reader("ST", bytes.data(), bytes.size());
    return !StCheck(reader, why, detail) && why == want;
  };
  std::vector<unsigned char> d = rec;
  const U v2 = kStVersion + 1;
  std::memcpy(d.data(), &v2, sizeof v2);
  Check(refused(d, "another state record"), "ST's check refuses another version");
  d = rec;
  const U ring = DrawPoolCount() == 1024 ? 2048 : 1024;
  std::memcpy(d.data() + 2 * sizeof(U), &ring, sizeof ring);
  Check(refused(d, "other settings (DrawPool)"), "ST's check refuses a draw-item ring of another size");
  d = rec;
  d.pop_back();
  Check(refused(d, "damaged"), "ST's check refuses a record a byte short");
  d = rec;
  d.push_back(0);
  Check(refused(d, "damaged"), "ST's check refuses a byte past the record's end");
}

// A save half of noise whose block sums as a save's (SaveHalfWhole), so a
// refusal offers it.
void FakeSaveHalf(unsigned char* to) {
  for (U i = 0; i < kSaveHalf; ++i) to[i] = static_cast<unsigned char>(i * 7 + 3);
  U sum = 0;
  for (U i = 0; i < kBlockBytes; ++i) sum += (i == kChecksumAt || i == kChecksumAt + 1) ? 0 : to[i];
  to[kChecksumAt] = static_cast<unsigned char>(sum);
  to[kChecksumAt + 1] = static_cast<unsigned char>(sum >> 8);
}

// Format 2's extension of a file, and its TASKS record's and settings' places.
HeaderExt ExtOf(const std::vector<unsigned char>& f) {
  HeaderExt x;
  std::memcpy(&x, f.data() + kSaveHalf + sizeof(Header), sizeof x);
  return x;
}
void PutExt(std::vector<unsigned char>& f, const HeaderExt& x) {
  std::memcpy(f.data() + kSaveHalf + sizeof(Header), &x, sizeof x);
}
std::size_t TasksAt(const std::vector<unsigned char>& f) {
  Header h;
  std::memcpy(&h, f.data() + kSaveHalf, sizeof h);
  return kSaveHalf + h.header_bytes + std::size_t{h.span_bytes} + h.pool_bytes + h.arena_bytes;
}
std::size_t SettingsAt(const std::vector<unsigned char>& f) {
  return TasksAt(f) + ExtOf(f).tasks_bytes;
}
std::size_t WordsAt(const std::vector<unsigned char>& f) {
  return SettingsAt(f) + ExtOf(f).settings_bytes;
}

// A copy of a file marked not portable, as a take with a task nested would be.
std::vector<unsigned char> NotPortableCopy(const std::vector<unsigned char>& f) {
  std::vector<unsigned char> c = f;
  HeaderExt x = ExtOf(c);
  x.portable = 0;
  x.not_portable = kNpTaskNowhere | (1u << 8);
  PutExt(c, x);
  return c;
}

bool StartsWith(const std::string& s, const char* head) {
  return s.rfind(head, 0) == 0;
}

std::vector<unsigned char> ReadRaw(const Range& r) {
  std::vector<unsigned char> v(r.bytes);
  if (r.bytes) std::memcpy(v.data(), At(r.base), r.bytes);
  return v;
}

void Scribble(const Range& r, U seed) {
  std::vector<unsigned char> v(r.bytes);
  for (U i = 0; i < r.bytes; ++i) v[i] = static_cast<unsigned char>((i * 2654435761u + seed) >> 13);
  WriteRange(r.base, v.data(), r.bytes);
}

bool Same(const Range& r, const std::vector<unsigned char>& v) {
  return r.bytes == v.size() && std::memcmp(At(r.base), v.data(), r.bytes) == 0;
}

// The span and the arena: a take into a file, a scribble over every page,
// the file read back and restored, the pages equal but the process-owned
// words, which keep the live (scribbled) values; then the participant cases
// and the build. The game's memory is put back from a raw copy at the end.
void SelfTestSpan(const fs::path& dir) {
  std::size_t kept_count = 0;
  const SnapshotKept* kept = Snapshot_Kept(kept_count);
  const U arena_bytes = ArenaBytes();
  const Span span = CurrentSpan();
  const auto image0 = ReadRaw(span.image), pool0 = ReadRaw(span.pool);
  // A stand-in arena on the heap: at start-up Task_StackTop is not set yet.
  const StandInArena arena = MakeStandInArena();
  const U top = arena.top;
  for (U i = 0; i < arena_bytes; ++i) arena.low[i] = static_cast<unsigned char>(i ^ (i >> 8));
  const std::vector<unsigned char> arena0(arena.low, arena.low + arena_bytes);
  {
    const U t = top;
    WriteRange(Img(Task_StackTop_addr), reinterpret_cast<const unsigned char*>(&t), 4);
  }
  const auto image1 = ReadRaw(span.image);  // with the stand-in top

  Registry reg{{"TEST", &TestSave, &TestRestore}, {"EMPTY", &TestEmptySave, &TestEmptyRestore}};
  g_test_record.assign(300, 0);
  for (std::size_t i = 0; i < g_test_record.size(); ++i) g_test_record[i] = static_cast<unsigned char>(0xA5 ^ i);
  BuildId build;
  build.host = IsExeHost() ? kHostExe : kHostBof3;
  std::snprintf(build.tag, sizeof build.tag, "self-test");
  std::memset(build.sha, 'a', sizeof build.sha);
  build.dll_base = 0x10000000;

  std::vector<unsigned char> file;
  OnOwnStack([&] { file = Take(reg, span, top, &FakeSaveHalf); });  // the game's path: a fiber of its own
  Stamp(file, build);
  Check(Same(span.image, image1), "a take leaves the span as it found it");
  {
    const HeaderExt x = ExtOf(file);
    Check(file.size() == kSaveHalf + sizeof(Header) + sizeof(HeaderExt) + span.image.bytes + span.pool.bytes +
                             arena_bytes + sizeof(TaskRec) * task_yield::kTasks + x.settings_bytes +
                             std::size_t{x.words} * sizeof(U) + 2 * sizeof(RecordHead) + 300,
          "the file's size is the save half, the header, the span, the arena, the tasks, the settings, the words and "
          "the records");
    Check(x.state_revision == kStateRevision && x.tasks_bytes == sizeof(TaskRec) * task_yield::kTasks,
          "a take is format 2 at this build's state revision");
  }
  std::string why;
  bool wrote = false, read = false;
  std::vector<unsigned char> back;
  wrote = WriteNewest(dir, file, why);  // directly: hosted, the injects run under the loader lock (no thread)
  Check(wrote, "the take is written to BISLPS10.DAT");

  // The scribble: every page of the span, and the arena.
  Scribble(span.image, 0x1234);
  Scribble(span.pool, 0x5678);
  for (U i = 0; i < arena_bytes; ++i) arena.low[i] = static_cast<unsigned char>(~i);
  std::vector<std::vector<unsigned char>> kept_now(kept_count);
  std::vector<bool> kept_byte(span.image.bytes, false);
  for (std::size_t i = 0; i < kept_count; ++i) {
    const U at = Img(kept[i].at);
    kept_now[i].assign(At(at), At(at + kept[i].bytes));
    for (U b = 0; b < kept[i].bytes; ++b)
      if (at + b >= span.image.base && at + b < span.image.base + span.image.bytes)
        kept_byte[at + b - span.image.base] = true;
  }
  // The scribbled span's Task_StackTop is noise; the restore is checked
  // against the stand-in top, as the game's would be against the live one.
  read = ReadSlot(dir, kFirstSlot, back, why);
  Check(read && back == file, "BISLPS10.DAT reads back as written");

  Parsed p = Parse(back, build, span, top, reg);
  Check(p.ok && p.answer == Answer::Exact, "the file parses under its own build and registry: exact");
  if (p.ok) {
    Check(ArenaReady(top, p.header.arena_bytes), "the stand-in arena is ready");
    g_test_restored.clear();
    OnOwnStack([&] { Restore(p, reg); });
    U wrong = 0;
    for (U at = 0; at < span.image.bytes; ++at) {
      if (!kept_byte[at] && At(span.image.base)[at] != image1[at] && ++wrong <= 4)
        Log("shadow      snapshot: span byte 0x%08X is 0x%02X after the restore, 0x%02X at the take",
            span.image.base + at, At(span.image.base)[at], image1[at]);
    }
    Check(wrong == 0, "the span equals the take's but the keep list");
    bool kept_ok = true;
    for (std::size_t i = 0; i < kept_count; ++i)
      if (std::memcmp(At(Img(kept[i].at)), kept_now[i].data(), kept[i].bytes) != 0) kept_ok = false;
    Check(kept_ok,
          "the keep list's bytes keep their live values (Task_SchedulerEsp, the handles, the settings, the objects)");
    Check(Same(span.pool, pool0), "the pool equals the take's");
    Check(std::memcmp(arena.low, arena0.data(), arena_bytes) == 0, "the task arena equals the take's");
    Check(g_test_restored == g_test_record, "the participant's Restore reads back what its Save wrote");
  }

  // A record with no participant, and a participant with no record: both
  // refused before anything is written.
  Scribble(span.image, 0x9ABC);
  const auto scribbled = ReadRaw(span.image);
  Registry fewer{{"TEST", &TestSave, &TestRestore}};
  Parsed q = Parse(back, build, span, top, fewer);
  Check(!q.ok && q.why == "a record with no participant", "a record with no participant is refused");
  Registry more = reg;
  more.push_back({"EXTRA", &TestEmptySave, &TestEmptyRestore});
  q = Parse(back, build, span, top, more);
  Check(!q.ok && q.why == "a participant with no record", "a participant with no record is refused");
  Registry checked = reg;
  checked[0].check = &TestRefuse;
  q = Parse(back, build, span, top, checked);
  Check(!q.ok && q.why == "refused by its check", "a participant's check refuses its record before the restore");
  Check(Same(span.image, scribbled), "a refused restore writes nothing");

  // Another build, the file not portable: the snapshot half refused, the
  // save half still a save with its summary where the menu reads it, and
  // offered.
  const std::vector<unsigned char> notp = NotPortableCopy(back);
  BuildId other = build;
  std::snprintf(other.tag, sizeof other.tag, "self-test-2");
  q = Parse(notp, other, span, top, reg);
  Check(!q.ok && q.why == "another build (not portable)" && q.offer_save,
        "a build-id mismatch is refused when the file is not portable, its save half offered");
  unsigned char summary[kSummaryBytes];
  std::vector<unsigned char> expect(kSaveHalf);
  FakeSaveHalf(expect.data());
  std::memcpy(summary, back.data() + kSummaryAt, kSummaryBytes);
  Check(q.save_half && std::memcmp(summary, expect.data() + kSummaryAt, kSummaryBytes) == 0,
        "with the build refused, the save half still parses: the summary at 0xCA0");
  other = build;
  other.sha[0] = 'b';
  q = Parse(notp, other, span, top, reg);
  Check(!q.ok && StartsWith(q.why, "another build"), "a DLL hash mismatch is refused when not portable");
  other = build;
  other.dll_base += 0x10000;
  q = Parse(notp, other, span, top, reg);
  Check(!q.ok && StartsWith(q.why, "another process"), "another DLL base is refused when not portable");
  q = Parse(notp, build, span, top + PageBytes(), reg);
  Check(!q.ok && StartsWith(q.why, "another process"), "another task-arena top is refused when not portable");
  std::vector<unsigned char> cut(back.begin(), back.end() - 1);
  q = Parse(cut, build, span, top, reg);
  Check(!q.ok && q.why == "truncated" && q.save_half && q.offer_save,
        "a truncated file is refused, its save half kept and offered");
  std::vector<unsigned char> bad_sum = back;
  bad_sum[kChecksumAt] ^= 1;
  q = Parse(NotPortableCopy(bad_sum), other, span, top, reg);
  Check(!q.ok && q.save_half && !q.offer_save, "a save half that does not sum is not offered");

  // The game's memory as it was.
  WriteRange(span.image.base, image0.data(), span.image.bytes);
  if (span.pool.bytes) WriteRange(span.pool.base, pool0.data(), span.pool.bytes);
  Check(Same(span.image, image0) && Same(span.pool, pool0), "the span is put back after the self-test");
  std::error_code ec;
  fs::remove(SlotPath(dir, kFirstSlot), ec);
  std::vector<unsigned char> none;
  Check(!ReadSlot(dir, kFirstSlot, none, why) && why.rfind("no quicksave in slot", 0) == 0,
        "an empty slot reads as no quicksave, not as an error");
}

// The game's text words name these as they name a room of ours: in the based
// build they lie in the room of ours (docs/based-image-design.md 5.2), so the
// self-test's words are words of the window. Sized by hand: the macro takes
// an array's type whole (a longer text does not compile).
BOF3_IN_WINDOW(const char[31], kTextA, "state-by-name: the take's text");
BOF3_IN_WINDOW(const char[35], kTextB, "state-by-name: this process's text");
BOF3_IN_WINDOW(unsigned char[0x40], g_test_warp_page);  // B1b: stand-in for DIV-0225's page

// Format 2's answers (docs/state-by-name-format.md 6).
void SelfTestFormat2() {
  std::size_t kept_count = 0;
  const SnapshotKept* kept = Snapshot_Kept(kept_count);
  const U arena_bytes = ArenaBytes();
  const U slice_bytes = SliceBytes();
  const Span span = CurrentSpan();
  const auto image0 = ReadRaw(span.image), pool0 = ReadRaw(span.pool);
  task_yield::Entry entries0[task_yield::kTasks];
  std::memcpy(entries0, task_yield::g_entries, sizeof entries0);
  const StandInArena arena = MakeStandInArena();
  const U top = arena.top;
  unsigned char* const low = arena.low;
  const auto scribble_arena = [low, arena_bytes](unsigned char seed) {
    for (U i = 0; i < arena_bytes; ++i) low[i] = static_cast<unsigned char>(i * 13 + seed);
  };
  const auto set_word = [](U va, U value) {
    WriteRange(Img(va), reinterpret_cast<const unsigned char*>(&value), sizeof value);
  };
  const auto word = [](U va) { return U32(At(Img(va))); };
  scribble_arena(0);
  set_word(Task_StackTop_addr, top);
  ZeroTaskRecords();
  for (auto& e : task_yield::g_entries) e = task_yield::Entry{};

  Registry reg{{"TEST", &TestSave, &TestRestore}};
  g_test_record.assign(77, 0);
  for (std::size_t i = 0; i < g_test_record.size(); ++i) g_test_record[i] = static_cast<unsigned char>(0x3C + i * 5);
  BuildId build;
  build.host = IsExeHost() ? kHostExe : kHostBof3;
  std::snprintf(build.tag, sizeof build.tag, "self-test");
  std::memset(build.sha, 'a', sizeof build.sha);
  build.dll_base = 0x10000000;
  BuildId other = build;
  std::snprintf(other.tag, sizeof other.tag, "self-test-2");
  std::memset(other.sha, 'c', sizeof other.sha);

  // Equal to `want` but the keep list and the bytes of `but`.
  const auto same_but = [&span, kept, kept_count](const std::vector<unsigned char>& want, U but, const char* what) {
    U wrong = 0;
    for (U at = 0; at < span.image.bytes; ++at) {
      const U va = span_words::kDataLo + at;
      bool is_kept = va >= but && va < but + 4;
      for (std::size_t i = 0; i < kept_count && !is_kept; ++i)
        is_kept = va >= kept[i].at && va < kept[i].at + kept[i].bytes;
      if (!is_kept && At(span.image.base)[at] != want[at] && ++wrong <= 4)
        Log("shadow      snapshot: %s: span byte 0x%08X is 0x%02X, 0x%02X wanted", what, span.image.base + at,
            At(span.image.base)[at], want[at]);
    }
    return wrong == 0;
  };

  // (1) Format 1: exact in its own build, the save elsewhere.
  std::vector<unsigned char> f1;
  OnOwnStack([&] { f1 = Take(reg, span, top, &FakeSaveHalf, kFormat1); });
  Stamp(f1, build);
  const auto take1 = ReadRaw(span.image);
  const std::vector<unsigned char> arena1(low, low + arena_bytes);
  Scribble(span.image, 0x4242);
  scribble_arena(0x55);
  Parsed q = Parse(f1, build, span, top, reg);
  Check(q.ok && q.answer == Answer::Exact && q.header.format == kFormat1,
        "a format-1 file parses exactly in its own build");
  if (q.ok) {
    g_test_restored.clear();
    OnOwnStack([&] { Restore(q, reg); });
    Check(same_but(take1, 0, "format 1") && std::memcmp(low, arena1.data(), arena_bytes) == 0 &&
              g_test_restored == g_test_record,
          "a format-1 file restores exactly: the span but the keep list, the arena, the record");
  }
  q = Parse(f1, other, span, top, reg);
  Check(!q.ok && q.why == "another build" && q.offer_save,
        "a format-1 file of another build is refused, its save offered");

  const U text_a = Low32(kTextA), text_b = Low32(kTextB);
  const bool can =
      IsExeHost() && Bind_Active() && Bind_TableMeasured() && Bind_Rows() > 0 && Bind_Ours(bof3::addr::Boot_Task);
  if (!can) {
    Log("shadow      snapshot: the portable cases need bof3x.exe's code places, which this host has not: not run");
  } else {
    // (2) A portable take: task 0 created (WinMain's Boot_Task, as
    // magic_080.cpp creates it), the rest free; a slot of Capcom's with
    // text of ours in it.
    WriteRange(span.image.base, take1.data(), span.image.bytes);  // the live span again: the code places as bound
    set_word(Task_StackTop_addr, top);
    scribble_arena(0);
    CreateTaskAt(0, bof3::addr::Boot_Task);
    U slot = 0;
    for (const U off : span_words::g_slots) {
      const U va = span_words::kDataLo + off;
      if (Unnamed(va) || Bind_VaOf(word(va))) continue;
      bool runtime = false;
      for (U i = 0; i < span_words::kRuntimeSlots; ++i) runtime = runtime || va == span_words::RuntimeSlot(i);
      if (!runtime) {
        slot = va;
        break;
      }
    }
    Check(slot != 0, "a slot of Capcom's to hold text of ours");
    const span_words::Section* sa = span_words::g_ours.Named(text_a);
    Check(sa && sa->content, "a string of ours lies in a section of ours a pointer names by its bytes");
    if (slot) set_word(slot, text_a);
    std::vector<unsigned char> f;
    OnOwnStack([&] { f = Take(reg, span, top, &FakeSaveHalf); });
    Stamp(f, build);
    const auto take2 = ReadRaw(span.image);
    const std::vector<unsigned char> arena2(low, low + arena_bytes);
    const HeaderExt x = ExtOf(f);
    TaskRec t[task_yield::kTasks];
    std::memcpy(t, f.data() + TasksAt(f), sizeof t);
    U code_words = 0, text_words = 0, first_code = 0;
    for (U i = 0; i < x.words; ++i) {
      const U e = U32(f.data() + WordsAt(f) + std::size_t{i} * sizeof(U));
      if ((e & 7) == kWordCode && !code_words++) first_code = i;
      if ((e & 7) == kWordText && span_words::kDataLo + (e >> 3) * 4 == slot) ++text_words;
    }
    Check(x.portable == 1 && x.not_portable == kIsPortable, "a take with every task free or new is portable");
    Check(t[0].kind == kTaskCreated && t[0].name == bof3::addr::Boot_Task && t[1].kind == kTaskFree,
          "the TASKS record: task 0 new at Boot_Task's VA, task 1 free");
    Check(code_words > 0 && text_words == 1, "the WORDS list holds the code places as VAs and the text slot");
    {
      const unsigned char* image = f.data() + kSaveHalf + sizeof(Header) + sizeof(HeaderExt);
      const U e = U32(f.data() + WordsAt(f) + std::size_t{first_code} * sizeof(U));
      const U off = (e >> 3) * 4;
      Check(U32(image + off) == Bind_VaOf(U32(take2.data() + off)) && U32(image + off) != U32(take2.data() + off),
            "a code place is written as its VA in the file, and the live span keeps the place");
    }

    // Stamped as this build, loaded by another: portable.
    Scribble(span.image, 0x7777);
    scribble_arena(0x99);
    set_word(Task_StackTop_addr, top);  // the live process's own, as the game's is
    if (slot) set_word(slot, text_b);   // this process's text of ours, at its own place
    q = Parse(f, other, span, top, reg);
    Check(q.ok && q.answer == Answer::Portable, "a portable file stamped as another build parses as portable");
    if (q.ok) {
      g_test_restored.clear();
      const unsigned char deep = low[arena_bytes - slice_bytes - 0x100];
      OnOwnStack([&] { Restore(q, reg); });
      Check(same_but(take2, slot, "portable"),
            "a portable restore: the span as at the take but the keep list and the text slot");
      Check(!slot || word(slot) == text_b, "a portable restore keeps the text slot as this process has it");
      Check(CheckTaskFreshFrame(0, top, bof3::addr::Boot_Task),
            "a portable restore starts task 0 on a fresh first frame at the code place of its VA");
      Check(low[arena_bytes - slice_bytes - 0x100] == deep, "a portable restore reads nothing of the file's arena");
      Check(g_test_restored == g_test_record, "a portable restore restores the participant's record");
    }
    // The same file in its own build: exact, the arena and the text slot the file's.
    Scribble(span.image, 0x3131);
    scribble_arena(0x11);
    set_word(Task_StackTop_addr, top);
    if (slot) set_word(slot, text_b);
    q = Parse(f, build, span, top, reg);
    Check(q.ok && q.answer == Answer::Exact, "the portable file parses exactly in its own build");
    if (q.ok) {
      OnOwnStack([&] { Restore(q, reg); });
      Check(same_but(take2, 0, "exact") && std::memcmp(low, arena2.data(), arena_bytes) == 0,
            "an exact restore of format 2: the span (the text slot the take's) and the arena as at the take");
    }

    // (2b) B1b, B1c: a kind-0xF effect object's cursor into a fishing
    // line (masterAndManillo's) follows the line; a word no rule places
    // whose value lies in the same text keeps its value (the proof's
    // finding 2); the message box aimed at a buffer of ours (DIV-0225's
    // town warp page) makes the take not portable.
    if (slot) {
      U copy = 0;
      for (U off = 0; off < span_words::kDataHi - span_words::kDataLo && !copy; off += 4) {
        const U va = span_words::kDataLo + off;
        bool runtime = span_words::IsTextWord(va);
        for (U i = 0; i < span_words::kRuntimeSlots; ++i) runtime = runtime || va == span_words::RuntimeSlot(i);
        if (!span_words::IsSlot(off) && !Unnamed(va) && !runtime && !span_words::LineCursorRecord(va) && word(va) == 0)
          copy = va;
      }
      Check(copy != 0, "a word of .data no rule names, to hold a number");
      const U line = span_words::kLineTexts, line0 = word(line);
      const U rec = span_words::kEffectObjects + (span_words::kEffectRecords - 1) * span_words::kEffectStride,
              cursor = rec + 0x50;
      std::vector<unsigned char> rec0(At(Img(rec)), At(Img(rec)) + span_words::kEffectStride);
      std::vector<unsigned char> live(span_words::kEffectStride, 0);
      live[0] = 1;
      live[5] = static_cast<unsigned char>(span_words::kLineEffectKind);
      WriteRange(Img(rec), live.data(), span_words::kEffectStride);
      set_word(line, text_a);
      set_word(cursor, text_a + 3);  // the typing cursor three bytes into the line
      set_word(copy, text_a + 3);    // a number that happens to lie there
      std::vector<unsigned char> c;
      OnOwnStack([&] { c = Take(reg, span, top, &FakeSaveHalf); });
      Stamp(c, build);
      const HeaderExt cx = ExtOf(c);
      U fold_kind = 0, folded = 0;
      if (ImageBase() != span_words::kExeLo) {
        const U folds[1] = {ImageBase()};
        if (span_words::Fold(folds, 1, text_a + 3, &folded)) fold_kind = kWordFold;
        else if (span_words::Fold24(folds, 1, text_a + 3, &folded)) fold_kind = kWordFold24;
      }
      U copies = 0, raw_named = 0, fold_named = 0;
      const unsigned char* image = c.data() + kSaveHalf + sizeof(Header) + sizeof(HeaderExt);
      for (U i = 0; i < cx.words; ++i) {
        const U e = U32(c.data() + WordsAt(c) + std::size_t{i} * sizeof(U));
        const U at = span_words::kDataLo + (e >> 3) * 4;
        if ((e & 7) == kWordTextCopy && at == cursor &&
            U32(image + (e >> 3) * 4) == (3u << 24 | (line - span_words::kDataLo)))
          ++copies;
        if (at != copy) continue;
        if (fold_kind && (e & 7) == fold_kind && U32(image + (e >> 3) * 4) == folded) ++fold_named;
        else ++raw_named;
      }
      Check(cx.portable == 1 && copies == 1 && raw_named == 0 && fold_named == (fold_kind ? 1u : 0u),
            "the cursor is written as its line and how far in, the number is written raw (or by the fold, its low bits "
            "in a moved image's extent), and the take stays portable");
      set_word(line, text_b);
      set_word(cursor, 0x5A5A5A5A);
      set_word(copy, 0x5A5A5A5A);
      q = Parse(c, other, span, top, reg);
      Check(q.ok && q.answer == Answer::Portable, "the take with the cursor parses as portable in another build");
      if (q.ok) {
        OnOwnStack([&] { Restore(q, reg); });
        Check(word(cursor) == text_b + 3 && word(line) == text_b && word(copy) == text_a + 3,
              "a portable restore places the cursor in this process's line and leaves the number as it was");
      }
      set_word(line, text_b);
      set_word(cursor, 0x5A5A5A5A);
      q = Parse(c, build, span, top, reg);
      Check(q.ok && q.answer == Answer::Exact, "and exactly in its own build");
      if (q.ok) {
        OnOwnStack([&] { Restore(q, reg); });
        Check(word(cursor) == text_a + 3 && word(line) == text_a && word(copy) == text_a + 3,
              "an exact restore places the cursor in the take's line");
      }
      // A file that names a word as a copy where none may be (a build
      // that named copies by value) is refused, not renamed.
      {
        std::vector<unsigned char> bad = c;
        const HeaderExt bx = ExtOf(bad);
        for (U i = 0; i < bx.words; ++i) {
          unsigned char* e = bad.data() + WordsAt(bad) + std::size_t{i} * sizeof(U);
          if (span_words::kDataLo + (U32(e) >> 3) * 4 != cursor) continue;
          const U moved = (copy - span_words::kDataLo) / 4 << 3 | kWordTextCopy;
          std::memcpy(e, &moved, sizeof moved);
          unsigned char* w = bad.data() + kSaveHalf + sizeof(Header) + sizeof(HeaderExt) + (copy - span_words::kDataLo);
          const U named = 3u << 24 | (line - span_words::kDataLo);
          std::memcpy(w, &named, sizeof named);
        }
        q = Parse(bad, other, span, top, reg);
        Check(!q.ok && q.why == "another build (a word this build cannot place)" && q.offer_save,
              "a file naming a copy at a word that holds none is refused, its save offered");
      }
      WriteRange(Img(rec), rec0.data(), span_words::kEffectStride);
      set_word(line, line0);
      set_word(copy, 0);
      const U box0 = word(Msgbox_Base_addr);
      set_word(Msgbox_Base_addr, Low32(g_test_warp_page));
      std::vector<unsigned char> d;
      OnOwnStack([&] { d = Take(reg, span, top, &FakeSaveHalf); });
      Stamp(d, build);
      const HeaderExt dx = ExtOf(d);
      Check(dx.portable == 0 && (dx.not_portable & 0xFF) == kNpTextOurs,
            "the message box aimed at a buffer of ours (the town warp's page): the take is not portable");
      q = Parse(d, other, span, top, reg);
      Check(!q.ok && q.why == "another build (not portable)" && q.offer_save,
            "another build refuses it, not portable, its save half offered");
      q = Parse(d, build, span, top, reg);
      Check(q.ok && q.answer == Answer::Exact, "its own build restores it exactly");
      set_word(Msgbox_Base_addr, box0);
    }

    // (3) Not portable: task 1 asleep inside a body, at no site.
    SetTaskSleeping(1, 3, top, 0x200);
    std::vector<unsigned char> g;
    OnOwnStack([&] { g = Take(reg, span, top, &FakeSaveHalf); });
    Stamp(g, build);
    const HeaderExt gx = ExtOf(g);
    Check(gx.portable == 0 && gx.not_portable == (kNpTaskNowhere | (1u << 8)),
          "a take with task 1 nested is not portable");
    q = Parse(g, other, span, top, reg);
    Check(!q.ok && q.why == "another build (not portable)" && q.save_half && q.offer_save,
          "a file that is not portable is refused by another build, its save half kept and offered");
    // With a site entry for it, the same task stands at a site: portable,
    // and refused here only because this build lists no such site.
    task_yield::g_entries[1] = task_yield::Entry{0xFFFF, 2, {0x12, 0x34}};
    OnOwnStack([&] { g = Take(reg, span, top, &FakeSaveHalf); });
    task_yield::g_entries[1] = task_yield::Entry{};
    Stamp(g, build);
    std::memcpy(t, g.data() + TasksAt(g), sizeof t);
    Check(ExtOf(g).portable == 1 && t[1].kind == kTaskSite && t[1].name == 0xFFFF && t[1].bytes == 2 &&
              t[1].locals[1] == 0x34,
          "a task at a site is portable, its site and locals in the TASKS record");
    q = Parse(g, other, span, top, reg);
    Check(!q.ok && q.why == "another build (a task at an unknown place)" && q.offer_save,
          "a site this build does not list is refused, the save offered");
    // Unit Y2a: a frame list (site 27) this build cannot resume from is
    // the same refusal - a frame no row lists, and a list of another size.
    {
      task_yield::Entry frames{task_yield::kSiteFrames, task_yield::kLocalsMax, {1, 0xEE}};
      task_yield::g_entries[1] = frames;
      OnOwnStack([&] { g = Take(reg, span, top, &FakeSaveHalf); });
      task_yield::g_entries[1] = task_yield::Entry{};
      Stamp(g, build);
      std::memcpy(t, g.data() + TasksAt(g), sizeof t);
      Check(ExtOf(g).portable == 1 && t[1].kind == kTaskSite && t[1].name == task_yield::kSiteFrames &&
                t[1].bytes == task_yield::kLocalsMax && t[1].locals[0] == 1 && t[1].locals[1] == 0xEE,
            "a task at a frame list is portable, the list in the TASKS record");
      q = Parse(g, other, span, top, reg);
      Check(!q.ok && q.why == "another build (a task at an unknown place)" && q.offer_save &&
                !task_yield::kFrames.Find(0xEE),
            "a frame list with a frame this build does not list is refused, the save offered");
      frames.bytes = task_yield::kLocalsMax - 1;
      task_yield::g_entries[1] = frames;
      OnOwnStack([&] { g = Take(reg, span, top, &FakeSaveHalf); });
      task_yield::g_entries[1] = task_yield::Entry{};
      Stamp(g, build);
      q = Parse(g, other, span, top, reg);
      Check(!q.ok && q.why == "another build (a task at an unknown place)" && q.offer_save,
            "a frame list of another size is refused, the save offered");
    }
    {
      const char* failed = task_yield::FramesSelfTest();
      Check(failed == nullptr, failed ? failed : "the frame list packs, checks and walks");
    }

    // (4) Another state revision, other settings, damaged settings.
    std::vector<unsigned char> c = f;
    HeaderExt cx = ExtOf(c);
    cx.state_revision = kStateRevision + 1;
    PutExt(c, cx);
    q = Parse(c, build, span, top, reg);
    Check(!q.ok && q.why == "another state revision" && q.offer_save,
          "another state revision is refused, the save offered");
    c = f;
    {
      const std::size_t at = SettingsAt(c);
      std::string text(reinterpret_cast<const char*>(c.data() + at), ExtOf(c).settings_bytes);
      const std::size_t k = text.find("\npsp=");
      if (k != std::string::npos && k + 5 < text.size()) {
        c[at + k + 5] = text[k + 5] == '9' ? '8' : '9';
        cx = ExtOf(c);
        cx.settings_fnv = FnvBytes(c.data() + at, cx.settings_bytes);
        PutExt(c, cx);
      }
      q = Parse(c, build, span, top, reg);
      Check(k != std::string::npos && !q.ok && q.why == "other settings (psp)" && q.offer_save,
            "a file taken under other PSP rules is refused, the setting named, the save offered");
      cx.settings_fnv ^= 1;
      PutExt(c, cx);
      q = Parse(c, build, span, top, reg);
      Check(!q.ok && q.why == "damaged", "settings whose lines do not hash to the fingerprint are refused as damaged");
    }

    // (5) A code word this build does not bind; another set of bound functions.
    c = f;
    {
      const U e = U32(c.data() + WordsAt(c) + std::size_t{first_code} * sizeof(U));
      unsigned char* image = c.data() + kSaveHalf + sizeof(Header) + sizeof(HeaderExt);
      U unbound = Bind_RowVa(0) + 1;
      while (Bind_Ours(unbound)) ++unbound;
      std::memcpy(image + (e >> 3) * 4, &unbound, 4);
    }
    q = Parse(c, other, span, top, reg);
    Check(!q.ok && q.why == "another build (a word this build cannot place)" && q.offer_save,
          "a code word naming a VA this build does not bind is refused");
    c = f;
    cx = ExtOf(c);
    cx.bind_fnv ^= 1;
    PutExt(c, cx);
    q = Parse(c, other, span, top, reg);
    Check(!q.ok && q.why == "another build (other functions bound)",
          "a build that binds other functions refuses a portable file");

    // (5b) A code word is named by where it is (CodeWordPlace): a place's
    // value at a word that is no code word's keeps its own kind, placed
    // under the take's top byte alone.
    {
      U value_words = 0;
      for (U i = 0; i < x.words; ++i)
        if ((U32(f.data() + WordsAt(f) + std::size_t{i} * sizeof(U)) & 7) == kWordCodeValue) ++value_words;
      Check(value_words == 0, "every code place of the start-up span lies at a code word's place");
      Check(CodeWordPlace(BattleHook_End_addr) &&
                CodeWordPlace(Battle_Enemies_addr + span_words::kEnemyStride + span_words::kEnemyCode) &&
                !CodeWordPlace(Battle_Enemies_addr + 0x10) && !CodeWordPlace(span_words::kDataLo),
            "the battle's hooks and an enemy record's +0xF4 are code words' places, a record's +0x10 and .data's first "
            "word are not");
      WriteRange(span.image.base, take1.data(), span.image.bytes);
      set_word(Task_StackTop_addr, top);
      scribble_arena(0);
      CreateTaskAt(0, bof3::addr::Boot_Task);
      const U place = ::bof3::Code(bof3::addr::Boot_Task);
      const U hook = BattleHook_End_addr, number = Battle_Enemies_addr + 0x10;
      set_word(hook, place);
      set_word(number, place);
      std::vector<unsigned char> g2;
      OnOwnStack([&] { g2 = Take(reg, span, top, &FakeSaveHalf); });
      Stamp(g2, build);
      const HeaderExt gx2 = ExtOf(g2);
      U hook_kind = 7, number_kind = 7, number_entry = 0;
      for (U i = 0; i < gx2.words; ++i) {
        const U e = U32(g2.data() + WordsAt(g2) + std::size_t{i} * sizeof(U));
        const U va = span_words::kDataLo + (e >> 3) * 4;
        if (va == hook) hook_kind = e & 7;
        if (va == number) {
          number_kind = e & 7;
          number_entry = i;
        }
      }
      Check(hook_kind == kWordCode && number_kind == kWordCodeValue && gx2.portable == 1,
            "a place stored in a battle hook is a code word; the same value at another word is named by its value; the "
            "take is portable");
      q = Parse(g2, other, span, top, reg);
      Check(q.ok && q.answer == Answer::Portable, "a place named by its value is placed under the take's own top byte");
      std::vector<unsigned char> d = g2;
      HeaderExt dx = gx2;
      dx.table_lo ^= 0x01000000u;
      PutExt(d, dx);
      q = Parse(d, other, span, top, reg);
      Check(!q.ok && q.why == "another build (a word this build cannot place)" && q.offer_save,
            "a place named by its value is refused under another top byte, the save offered");
      d = g2;
      const U as_code = ((number - span_words::kDataLo) >> 2) << 3 | kWordCode;
      std::memcpy(d.data() + WordsAt(d) + std::size_t{number_entry} * sizeof(U), &as_code, sizeof as_code);
      q = Parse(d, other, span, top, reg);
      Check(!q.ok && q.why == "another build (a word this build cannot place)" && q.offer_save,
            "a file naming a code word where none is kept is refused");
    }
  }

  // (6) The other kinds of word, one at a time.
  {
    WordPlace wp;
    wp.pool = 0x12340000;
    wp.pool_bytes = 0x8000;
    wp.code = false;
    U kind = 0, stored = 0, np = 0, w = 0;
    std::string why;
    const U ring = span_words::RuntimeSlot(3) - span_words::kDataLo;
    Check(NameWord(wp, ring, wp.pool + 0x10, &kind, &stored, &np) && kind == kWordPool && stored == 0x10 && np == 0,
          "a message slot into the pool is written as its offset");
    WordPlace there = wp;
    there.pool = 0x56780000;
    Check(PlaceWord(there, kWordPool, 0x10, 0, false, &w, why) && w == 0x56780010, "and placed at this process's pool");
    Check(!PlaceWord(there, kWordPool, 0x9000, 0, false, &w, why), "an offset past the pool is refused");
    U plain = 0;
    while (span_words::IsSlot(plain) || plain == ring) plain += 4;
    wp.image_base = 0x70000000;
    Check(NameWord(wp, plain, 0x70001234, &kind, &stored, &np) && kind == kWordFold && stored == 0x401234,
          "a pointer into the moved image is written as at 0x400000");
    Check(PlaceWord(wp, kWordFold, stored, 0, false, &w, why) && w == 0x70001234, "and placed at the image's base");
    wp.image_base = 0x00A00000;
    Check(NameWord(wp, plain, 0x0BA01234, &kind, &stored, &np) && kind == kWordFold24 && stored == 0x0B401234,
          "a link into the moved image keeps its top byte, its low 24 bits as at 0x400000");
    Check(PlaceWord(wp, kWordFold24, stored, 0, false, &w, why) && w == 0x0BA01234, "and is placed back so");
    {
      wp.image_base = (text_a & 0xFF0000u) == span_words::kExeLo ? span_words::kExeLo - 0x10000 : text_a & 0xFF0000u;
      U first_slot = 0;
      while (!span_words::IsSlot(first_slot)) first_slot += 4;
      U folded = 0;
      const U folds[1] = {wp.image_base};
      const bool links = !span_words::Fold(folds, 1, text_a, &folded) && span_words::Fold24(folds, 1, text_a, &folded);
      np = 0;
      Check(links && NameWord(wp, first_slot, text_a, &kind, &stored, &np) && kind == kWordText && stored == text_a &&
                np == 0 && NameWord(wp, plain, text_a, &kind, &stored, &np) && kind == kWordFold24 && stored == folded,
            "a slot holding text of ours is named as one before the fold takes its low bits for a link into a moved "
            "image; a word no rule places with that value is the fold's");
      np = 0;
    }
    wp.image_base = span_words::kExeLo;
    Check(!NameWord(wp, plain, span_words::kExeLo + 0x1234, &kind, &stored, &np), "at 0x400000 nothing is folded");
    Check(PlaceWord(wp, kWordText, text_a, text_b, true, &w, why) && w == text_b &&
              PlaceWord(wp, kWordText, text_a, text_b, false, &w, why) && w == text_a &&
              !PlaceWord(wp, kWordText, text_a, 0x1234, true, &w, why),
          "a text slot: the file's at an exact load, the process's at a portable one, refused when the process's is "
          "not ours");
    // B1b: the text words, a copy of a text slot's pointer, and a word no rule names.
    const U box = Msgbox_Base_addr - span_words::kDataLo, battle = span_words::kTextWords[3] - span_words::kDataLo;
    Check(NameWord(wp, box, wp.pool + 0x272, &kind, &stored, &np) && kind == kWordPool && stored == 0x272 && np == 0 &&
              NameWord(wp, battle, wp.pool + 0x399, &kind, &stored, &np) && kind == kWordPool && stored == 0x399 &&
              np == 0,
          "a message box's text word into the pool, and the battle block's, are written as their offsets in it");
    U text_slot = 0;
    while (!span_words::IsSlot(text_slot)) text_slot += 4;
    const U line_slot = span_words::kLineTexts - span_words::kDataLo;
    Check(span_words::IsSlot(line_slot), "the first fishing line's record is one of Capcom's slots");
    wp.texts = {{text_a, line_slot}};
    Check(!NameWord(wp, plain, text_a, &kind, &stored, &np) && !NameWord(wp, plain, text_a + 5, &kind, &stored, &np) &&
              np == 0,
          "a word no rule places is written raw although its value lies in a slot's text (a number, finding 2)");
    Check(NameWord(wp, battle, text_a, &kind, &stored, &np) && kind == kWordTextCopy && stored == line_slot &&
              NameWord(wp, battle, text_a + 5, &kind, &stored, &np) && stored == (5u << 24 | line_slot),
          "a text word holding a slot's pointer, or a cursor into its text, is written as that slot and how far in");
    // A kind-0xF effect object's cursor fields, on a record of the live
    // table made live for the test and put back after.
    const U rec = span_words::kEffectObjects + (span_words::kEffectRecords - 1) * span_words::kEffectStride;
    std::vector<unsigned char> rec0(At(Img(rec)), At(Img(rec)) + span_words::kEffectStride);
    std::vector<unsigned char> live(span_words::kEffectStride, 0);
    live[0] = 1;
    live[5] = static_cast<unsigned char>(span_words::kLineEffectKind);
    WriteRange(Img(rec), live.data(), span_words::kEffectStride);
    const U typing = rec + 0x50 - span_words::kDataLo, scrolling = rec + 0x54 - span_words::kDataLo,
            other_field = rec + 0x58 - span_words::kDataLo;
    const U end = static_cast<U>(sizeof kTextA - 1);
    Check(NameWord(wp, typing, text_a + 5, &kind, &stored, &np) && kind == kWordTextCopy &&
              stored == (5u << 24 | line_slot) && NameWord(wp, scrolling, text_a + end, &kind, &stored, &np) &&
              stored == (end << 24 | line_slot) && !NameWord(wp, scrolling, text_a + end + 1, &kind, &stored, &np) &&
              !NameWord(wp, other_field, text_a + 5, &kind, &stored, &np),
          "a kind-0xF effect object's +0x50 / +0x54 inside a line's text, up to its NUL, is written as the line and "
          "how far in; one past the NUL, and another field of the record, are not");
    live[0] = 0;  // the effect ended: the kind byte and the cursors stay
    WriteRange(Img(rec), live.data(), span_words::kEffectStride);
    Check(NameWord(wp, typing, text_a + 5, &kind, &stored, &np) && kind == kWordTextCopy,
          "a kind-0xF record whose effect has ended keeps its cursors named");
    live[0] = 1;
    WriteRange(Img(rec), live.data(), span_words::kEffectStride);
    np = 0;
    wp.texts = {{text_a, text_slot}};
    Check(!NameWord(wp, typing, text_a + 5, &kind, &stored, &np) && np == kNpTextOurs,
          "a cursor field pointing into a slot's text that is not a fishing line makes the take not portable");
    np = 0;
    live[5] = 0x5;
    WriteRange(Img(rec), live.data(), span_words::kEffectStride);
    wp.texts = {{text_a, line_slot}};
    Check(!NameWord(wp, typing, text_a + 5, &kind, &stored, &np) && np == 0,
          "the same field of an effect object of another kind is written raw");
    WriteRange(Img(rec), rec0.data(), span_words::kEffectStride);
    wp.texts = {{text_a, text_slot}};
    Check(!NameWord(wp, box, text_b, &kind, &stored, &np) && np == kNpTextOurs,
          "a message box's text word naming our module elsewhere (the town warp's page) makes the take not portable");
    np = 0;
    Check(!NameWord(wp, plain, wp.pool + 0x40, &kind, &stored, &np) && np == 0,
          "a word no rule names holding a pool address is written raw (logged at the take), not refused");
    wp.texts.clear();
  }

  WriteRange(span.image.base, image0.data(), span.image.bytes);
  if (span.pool.bytes) WriteRange(span.pool.base, pool0.data(), span.pool.bytes);
  std::memcpy(task_yield::g_entries, entries0, sizeof entries0);
  Check(Same(span.image, image0) && Same(span.pool, pool0), "the span is put back after format 2's self-test");
}

std::vector<unsigned char> Text(const std::string& s) {
  return std::vector<unsigned char>(s.begin(), s.end());
}

bool HoldsText(const fs::path& path, const std::string& want) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return false;
  char buf[64] = {};
  f.read(buf, sizeof buf - 1);
  return std::string(buf, static_cast<std::size_t>(f.gcount())) == want;
}

void ClearDir(const fs::path& dir) {
  std::error_code ec;
  for (unsigned s = kFirstSlot; s <= kLastSlot; ++s) fs::remove(SlotPath(dir, s), ec);
  fs::remove(dir / "BISLPS10.TMP", ec);
}

fs::path g_rival_dir;
os::MoveResult RivalAt1B(const fs::path& from, const fs::path& to) {
  if (from == SlotPath(g_rival_dir, 0x1A)) {
    std::string why;
    WriteAll(to, Text("rival"), why);
  }
  return os::MoveFileKeep(from, to);
}

// The rotation: sixteen files each move up one, 1F's gone, 10 new; a gapped
// set moves the same; a rename that fails stops it with every file present.
void SelfTestRotation(const fs::path& dir) {
  std::string why;
  ClearDir(dir);
  for (unsigned s = kFirstSlot; s <= kLastSlot; ++s) WriteAll(SlotPath(dir, s), Text(SlotName(s)), why);
  bool ok = WriteNewest(dir, Text("new"), why);
  Check(ok, "the rotation over sixteen files");
  bool moved = HoldsText(SlotPath(dir, kFirstSlot), "new");
  for (unsigned s = kFirstSlot + 1; s <= kLastSlot; ++s) moved = moved && HoldsText(SlotPath(dir, s), SlotName(s - 1));
  Check(moved, "sixteen files: each moved up one, the old 1F gone, 10 the new one");

  ClearDir(dir);
  const unsigned gapped[] = {0x10, 0x13, 0x15, 0x1F};
  for (unsigned s : gapped) WriteAll(SlotPath(dir, s), Text(SlotName(s)), why);
  ok = WriteNewest(dir, Text("new"), why);
  bool gap = ok && HoldsText(SlotPath(dir, 0x10), "new") && HoldsText(SlotPath(dir, 0x11), SlotName(0x10)) &&
             HoldsText(SlotPath(dir, 0x14), SlotName(0x13)) && HoldsText(SlotPath(dir, 0x16), SlotName(0x15));
  for (unsigned s : {0x12u, 0x13u, 0x15u, 0x17u, 0x1Fu}) gap = gap && !Exists(SlotPath(dir, s));
  Check(gap, "a gapped set: each file moved up one, the gaps kept, the old 1F gone");

  ClearDir(dir);
  for (unsigned s = kFirstSlot; s <= kLastSlot; ++s) WriteAll(SlotPath(dir, s), Text(SlotName(s)), why);
  g_rival_dir = dir;
  ok = WriteNewest(dir, Text("new"), why, &RivalAt1B);
  bool stopped = !ok && why.find("BISLPS1A.DAT could not be renamed") != std::string::npos &&
                 why.find("the target is there") != std::string::npos;
  stopped = stopped && HoldsText(SlotPath(dir, 0x1B), "rival") && HoldsText(SlotPath(dir, 0x1A), SlotName(0x1A)) &&
            HoldsText(SlotPath(dir, 0x1F), SlotName(0x1E)) && HoldsText(SlotPath(dir, 0x1C), SlotName(0x1B)) &&
            HoldsText(SlotPath(dir, 0x10), SlotName(0x10)) && !Exists(dir / "BISLPS10.TMP");
  Check(stopped,
        "a rename that fails stops the rotation with a refusal, every file present, the rival kept, no new 10");
  if (!ok) Log("shadow      snapshot: the refusal read \"%s\"", why.c_str());

  ClearDir(dir);
  for (unsigned s = kFirstSlot; s <= 0x14; ++s) WriteAll(SlotPath(dir, s), Text(SlotName(s)), why);
  std::ofstream(SlotPath(dir, 0x15), std::ios::binary).close();  // the claim: a file of zero bytes
  for (unsigned s = 0x16; s <= kLastSlot; ++s) WriteAll(SlotPath(dir, s), Text(SlotName(s - 1)), why);
  WriteAll(dir / "BISLPS10.TMP", Text("crashed"), why);
  ok = WriteNewest(dir, Text("new"), why);
  bool crashed = ok && HoldsText(SlotPath(dir, kFirstSlot), "new") && !Exists(SlotPath(dir, 0x16)) &&
                 !Exists(dir / "BISLPS10.TMP");
  for (unsigned s = kFirstSlot + 1; s <= 0x15; ++s) crashed = crashed && HoldsText(SlotPath(dir, s), SlotName(s - 1));
  for (unsigned s = 0x17; s <= kLastSlot; ++s) crashed = crashed && HoldsText(SlotPath(dir, s), SlotName(s - 2));
  for (unsigned s = kFirstSlot; s <= kLastSlot; ++s) crashed = crashed && !EmptySlotFile(SlotPath(dir, s));
  Check(crashed, "an empty slot file a crash left: removed as a gap, the rest moved up one, 10 the new one");
  ClearDir(dir);
}

}  // namespace

void RunSelfTest() {
  std::error_code ec;
  const fs::path temp = fs::temp_directory_path(ec);
  if (ec || temp.empty()) Fatal("snapshot self-test: no temporary directory");
  const fs::path dir = temp / ("bof3x-snapshot-" + std::to_string(bof3::os::ProcessId()));
  fs::create_directory(dir, ec);  // false with no error when it is there already
  if (ec) Fatal("snapshot self-test: cannot create %s (error %d)", PathText(dir).c_str(), ec.value());
  SelfTestSpan(dir);
  SelfTestFormat2();
  SelfTestStCheck();
  SelfTestRotation(dir);
  ClearDir(dir);
  fs::remove(dir, ec);
  if (g_fails) Fatal("snapshot self-test: %d check(s) failed (the log has each)", g_fails);
  const Span span = CurrentSpan();
  Log("shadow      snapshot: self-test passed - span 0x%08X+0x%X and pool 0x%08X+0x%X copied, scribbled and restored "
      "equal; a missing participant either side, a participant's check, another language, another build, DLL base, "
      "arena top and a truncated file refused; format 2: a format-1 file exact, a portable file of another build "
      "restored portably and exactly in its own, one not portable, an unknown site, another state revision, other "
      "settings, damaged settings, an unbound code word and other bound functions refused with the save offered, the "
      "word kinds; the text words into the pool, a line cursor placed by its line and a number in a text left raw, the "
      "message box on a buffer of ours not portable; an empty slot; the rotation over sixteen files, a gapped set, a "
      "failed rename and an empty slot file a crash left",
      span.image.base, span.image.bytes, span.pool.base, span.pool.bytes);
}

}  // namespace bof3::snapshot_detail
