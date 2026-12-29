// Pure leaf alignment, non-elidable zeroing, and ScopedFile RAII helpers.
// Zero OS, hook, game, render, audio, input, launcher, or SDL dependencies.
#pragma once

#include <cstddef>
#include <cstdio>
#include <string>

namespace bof3::mem {

constexpr bool IsPowerOf2(std::size_t n) noexcept {
    return n != 0 && (n & (n - 1)) == 0;
}

// Precondition: IsPowerOf2(align).
constexpr std::size_t AlignUp(std::size_t n, std::size_t align) noexcept {
    const std::size_t mask = align - 1;
    return (n + mask) & ~mask;
}

// Precondition: IsPowerOf2(align).
constexpr std::size_t AlignDown(std::size_t n, std::size_t align) noexcept {
    return n & ~(align - 1);
}

// Precondition: IsPowerOf2(align).
constexpr bool IsAligned(std::size_t n, std::size_t align) noexcept {
    return (n & (align - 1)) == 0;
}

// Zero memory through volatile bytes so the compiler does not elide the wipe.
inline void SecureZero(void* p, std::size_t n) noexcept {
    if (!p || n == 0) return;
    volatile unsigned char* vp = static_cast<volatile unsigned char*>(p);
    for (std::size_t i = 0; i < n; ++i) vp[i] = 0;
}

inline void SecureClear(std::string& s) noexcept {
    if (!s.empty()) SecureZero(s.data(), s.size());
    s.clear();
}

class ScopedFile {
public:
    ScopedFile() noexcept = default;
    explicit ScopedFile(std::FILE* f) noexcept : file_(f) {}
    ~ScopedFile() noexcept { reset(); }

    ScopedFile(const ScopedFile&) = delete;
    ScopedFile& operator=(const ScopedFile&) = delete;

    ScopedFile(ScopedFile&& other) noexcept : file_(other.release()) {}
    ScopedFile& operator=(ScopedFile&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    std::FILE* get() const noexcept { return file_; }
    explicit operator bool() const noexcept { return file_ != nullptr; }

    std::FILE* release() noexcept {
        std::FILE* f = file_;
        file_ = nullptr;
        return f;
    }

    void reset(std::FILE* f = nullptr) noexcept {
        if (file_) std::fclose(file_);
        file_ = f;
    }

private:
    std::FILE* file_ = nullptr;
};

static_assert(sizeof(ScopedFile) == sizeof(std::FILE*));

}  // namespace bof3::mem
