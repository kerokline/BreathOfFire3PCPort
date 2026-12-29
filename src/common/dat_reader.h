// Pure leaf reader for the .DAT container format (docs/DAT_CONTAINER.md section 1):
// a flat stream of chunks, each a 16-byte little-endian header (kind, tag, size,
// fourth word) followed immediately by `size` payload bytes. Zero OS, hook, or
// game dependencies; zero allocations.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace bof3::dat {

inline constexpr std::size_t kChunkHeaderSize = 16;

struct ChunkHeader {
  std::uint32_t kind = 0;
  std::uint32_t tag = 0;
  std::uint32_t size = 0;
  std::uint32_t word3 = 0;
};

inline std::uint32_t ReadU32Le(const std::uint8_t* p) noexcept {
  return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
         (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

inline void ParseChunkHeader(const std::uint8_t* raw, ChunkHeader& out) noexcept {
  out.kind = ReadU32Le(raw);
  out.tag = ReadU32Le(raw + 4);
  out.size = ReadU32Le(raw + 8);
  out.word3 = ReadU32Le(raw + 12);
}

// Walks chunks in an in-memory .DAT buffer. `visit(hdr, payload)` receives each
// well-formed chunk; if it returns bool, returning false stops the walk and
// causes WalkChunks to return false. Returns true iff the stream ended cleanly
// at data.size().
template <typename VisitFn>
inline bool WalkChunks(std::span<const std::uint8_t> data, VisitFn&& visit) {
  std::size_t off = 0;
  while (off < data.size()) {
    if (kChunkHeaderSize > data.size() - off) return false;
    ChunkHeader hdr{};
    ParseChunkHeader(data.data() + off, hdr);
    const std::size_t payload_off = off + kChunkHeaderSize;
    if (hdr.size > data.size() - payload_off) return false;
    const std::span<const std::uint8_t> payload(data.data() + payload_off, hdr.size);
    if constexpr (std::is_same_v<std::invoke_result_t<VisitFn&, const ChunkHeader&, std::span<const std::uint8_t>>,
                                 bool>) {
      if (!visit(hdr, payload)) return false;
    } else {
      visit(hdr, payload);
    }
    off = payload_off + hdr.size;
  }
  return off == data.size();
}

// Walks chunk headers using `read_at(offset, dst, n) -> bool` without reading
// unwanted payloads. `visit(hdr, payload_offset)` sees each well-formed chunk;
// if it returns bool, returning false stops the walk and returns false.
// `max_chunks == 0` imposes no count limit. Returns true iff the stream ended
// cleanly at `file_size`.
template <typename ReadAtFn, typename VisitFn>
inline bool WalkChunksAt(std::uint64_t file_size, ReadAtFn&& read_at, VisitFn&& visit, std::size_t max_chunks = 0) {
  std::uint64_t off = 0;
  for (std::size_t n = 0; off < file_size && (max_chunks == 0 || n < max_chunks); ++n) {
    if (kChunkHeaderSize > file_size - off) return false;
    std::uint8_t raw[kChunkHeaderSize];
    if (!read_at(off, raw, kChunkHeaderSize)) return false;
    ChunkHeader hdr{};
    ParseChunkHeader(raw, hdr);
    const std::uint64_t payload_off = off + kChunkHeaderSize;
    if (hdr.size > file_size - payload_off) return false;
    if constexpr (std::is_same_v<std::invoke_result_t<VisitFn&, const ChunkHeader&, std::uint64_t>, bool>) {
      if (!visit(hdr, payload_off)) return false;
    } else {
      visit(hdr, payload_off);
    }
    off = payload_off + hdr.size;
  }
  return off == file_size;
}

}  // namespace bof3::dat
