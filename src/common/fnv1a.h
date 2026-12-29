// 32-bit and 64-bit FNV-1a hashes (pure leaf header: no OS, hook, or game deps).
#pragma once

#include <cstddef>
#include <cstdint>

namespace bof3 {

template <class Word, Word kOffset, Word kPrime> struct Fnv1aEngine {
    static constexpr Word kBasis = kOffset;
    static constexpr Word kMult = kPrime;

    Word value = kOffset;

    constexpr Fnv1aEngine& FeedByte(unsigned char b) noexcept {
        value = (value ^ b) * kPrime;
        return *this;
    }

    Fnv1aEngine& FeedBytes(const void* data, std::size_t bytes) noexcept {
        const auto* p = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < bytes; ++i) FeedByte(p[i]);
        return *this;
    }

    Fnv1aEngine& Feed(const void* data, std::size_t bytes) noexcept { return FeedBytes(data, bytes); }
    Fnv1aEngine& FeedU32(std::uint32_t v) noexcept { return FeedBytes(&v, sizeof v); }
    Fnv1aEngine& FeedFloat(float v) noexcept { return FeedBytes(&v, sizeof v); }

    template <class T> Fnv1aEngine& Put(const T& v) noexcept { return FeedBytes(&v, sizeof v); }

    static Word Hash(const void* data, std::size_t bytes) noexcept {
        return Fnv1aEngine{}.FeedBytes(data, bytes).value;
    }
};

// 32-bit FNV-1a (offset basis 0x811C9DC5, prime 0x01000193).
using Fnv1a = Fnv1aEngine<std::uint32_t, 0x811C9DC5u, 0x01000193u>;

// 64-bit FNV-1a (offset basis 0xCBF29CE484222325, prime 0x100000001B3).
using Fnv1a64 = Fnv1aEngine<std::uint64_t, 0xCBF29CE484222325ull, 0x100000001B3ull>;

} // namespace bof3
