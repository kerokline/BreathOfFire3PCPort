#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
// bof3::os::ModuleImage / ModuleExportByOrdinal / ModuleBuildId on POSIX: the ELF program
// headers of the loaded object that holds the address (dl_iterate_phdr); on macOS
// the Mach headers of dyld's images. See os/module.h.
#include "os/module.h"
#if defined(__APPLE__)
// macOS (docs/macos-round.md 1.3, seam 3): no dl_iterate_phdr and no ELF.
// dyld's image list and each image's Mach header give the same three answers:
// the engine's own range (exe_host_posix.cpp's start, its "the ELF at" line;
// task_census.cpp), a module's range by address (span_words.h, the state
// hash's names of our module), and the build's identity (ModuleBuildId: the
// linker's LC_UUID in place of the GNU build-id note; dllmain.cpp's and the
// start's "build:" line, snapshot.cpp's quicksave name). The list's order is
// not relied on: every image is asked whether one of its segments holds the
// address. Image 0 is the program (lowmem_probe.cpp reads its __PAGEZERO
// there); a library of the program's is any other index.
#include <mach-o/dyld.h>
#include <mach-o/loader.h>

#include <cstring>

namespace bof3::os {

namespace {

// One image: its Mach header and the slide dyld moved it by.
struct Image {
    const mach_header_64* mh = nullptr;
    std::uintptr_t slide = 0;
};

bool IsPageZero(const segment_command_64* seg) {
    return std::strncmp(seg->segname, "__PAGEZERO", sizeof seg->segname) == 0;
}

// Calls `each` for every LC_SEGMENT_64 of the image but __PAGEZERO (which has
// no file and no access: it is the low 4 GB itself, not the image's), until
// `each` answers true.
template <class F>
bool EachSegment(const Image& im, F each) {
    const auto* lc = reinterpret_cast<const load_command*>(im.mh + 1);
    for (std::uint32_t i = 0; i < im.mh->ncmds; ++i) {
        if (lc->cmd == LC_SEGMENT_64) {
            const auto* const seg = reinterpret_cast<const segment_command_64*>(lc);
            if (!IsPageZero(seg) && seg->vmsize != 0 && each(seg)) return true;
        }
        lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
    }
    return false;
}

// The image one of whose segments holds `at`. dyld's list may grow while it
// is read (another thread's dlopen): an index past its end answers null and
// is skipped.
bool ImageOf(std::uintptr_t at, Image* out) {
    const std::uint32_t n = _dyld_image_count();
    for (std::uint32_t i = 0; i < n; ++i) {
        const auto* const mh = reinterpret_cast<const mach_header_64*>(_dyld_get_image_header(i));
        if (!mh || mh->magic != MH_MAGIC_64) continue;
        const Image im{mh, static_cast<std::uintptr_t>(_dyld_get_image_vmaddr_slide(i))};
        if (EachSegment(im, [&](const segment_command_64* seg) {
                const std::uintptr_t a = im.slide + seg->vmaddr, b = a + seg->vmsize;
                return at >= a && at < b;
            })) {
            *out = im;
            return true;
        }
    }
    return false;
}

}  // namespace

// The load address is the Mach header's, which is where __TEXT begins (a
// Windows module handle's analogue, as the ELF header is on Linux); the parts
// are the segments in the header's order, each its vmsize (whole pages); the
// extent reaches the last segment's end (__LINKEDIT's, read-only and mapped).
bool ModuleImage(const void* inside, ModuleImageInfo* out) {
    Image im;
    if (!ImageOf(reinterpret_cast<std::uintptr_t>(inside), &im)) return false;
    const auto base = reinterpret_cast<std::uintptr_t>(im.mh);
    std::uintptr_t hi = base;
    out->parts.clear();
    EachSegment(im, [&](const segment_command_64* seg) {
        ModulePart part;
        part.lo = im.slide + seg->vmaddr;
        part.hi = part.lo + seg->vmsize;
        part.readable = (seg->initprot & VM_PROT_READ) != 0;
        part.executable = (seg->initprot & VM_PROT_EXECUTE) != 0;
        out->parts.push_back(part);
        if (part.hi > hi) hi = part.hi;
        return false;
    });
    out->base = base;
    out->extent = hi - base;
    return true;
}

// The linker's LC_UUID, its 16 bytes in order as lowercase hex: ld64 writes
// one in every image it links, new for every build that differs, and a strip
// keeps it (the dSYM a crash's symbols come from is matched by it).
bool ModuleBuildId(const void* inside, std::string* hex) {
    Image im;
    if (!ImageOf(reinterpret_cast<std::uintptr_t>(inside), &im)) return false;
    const auto* lc = reinterpret_cast<const load_command*>(im.mh + 1);
    for (std::uint32_t i = 0; i < im.mh->ncmds; ++i) {
        if (lc->cmd == LC_UUID) {
            const auto* const u = reinterpret_cast<const uuid_command*>(lc);
            static const char kHex[] = "0123456789abcdef";
            hex->clear();
            for (unsigned k = 0; k < sizeof u->uuid; ++k) {
                hex->push_back(kHex[u->uuid[k] >> 4]);
                hex->push_back(kHex[u->uuid[k] & 15]);
            }
            return true;
        }
        lc = reinterpret_cast<const load_command*>(reinterpret_cast<const char*>(lc) + lc->cmdsize);
    }
    return false;
}

// Mach-O numbers no export either (os/module.h): no module answers an ordinal.
void* ModuleExportByOrdinal(const char*, unsigned) { return nullptr; }

}  // namespace bof3::os
#else

#include <link.h>
#include <unistd.h>

#include <cstring>

namespace bof3::os {

namespace {

struct Search {
    std::uintptr_t at;
    std::uintptr_t page;   // the system's page size (sysconf): 4 KB on x86-64, 4, 16 or 64 KB on aarch64
    ModuleImageInfo* out;
    bool found;
};

int Visit(dl_phdr_info* info, std::size_t, void* data) {
    auto* s = static_cast<Search*>(data);
    bool holds = false;
    std::uintptr_t lo = ~std::uintptr_t{0}, hi = 0;
    for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& p = info->dlpi_phdr[i];
        if (p.p_type != PT_LOAD) continue;
        const std::uintptr_t a = info->dlpi_addr + p.p_vaddr, b = a + p.p_memsz;
        if (s->at >= a && s->at < b) holds = true;
        if (a < lo) lo = a;
        if (b > hi) hi = b;
    }
    if (!holds) return 0;
    // The load address: the first segment's page, which is where the ELF
    // header lies (a Windows module handle's analogue).
    s->out->base = lo & ~(s->page - 1);
    s->out->extent = hi - s->out->base;
    s->out->parts.clear();
    for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& p = info->dlpi_phdr[i];
        if (p.p_type != PT_LOAD) continue;
        ModulePart part;
        part.lo = info->dlpi_addr + p.p_vaddr;
        part.hi = part.lo + p.p_memsz;
        part.readable = (p.p_flags & PF_R) != 0;
        part.executable = (p.p_flags & PF_X) != 0;
        s->out->parts.push_back(part);
    }
    s->found = true;
    return 1;
}

}  // namespace

bool ModuleImage(const void* inside, ModuleImageInfo* out) {
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) return false;   // no page size, no load address to name
    Search s{reinterpret_cast<std::uintptr_t>(inside), static_cast<std::uintptr_t>(page), out, false};
    dl_iterate_phdr(&Visit, &s);
    return s.found;
}

namespace {

struct NoteSearch {
    std::uintptr_t at;
    std::string* hex;
    bool found;
};

int VisitNotes(dl_phdr_info* info, std::size_t, void* data) {
    auto* s = static_cast<NoteSearch*>(data);
    bool holds = false;
    for (unsigned i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& p = info->dlpi_phdr[i];
        if (p.p_type == PT_LOAD && s->at >= info->dlpi_addr + p.p_vaddr && s->at < info->dlpi_addr + p.p_vaddr + p.p_memsz)
            holds = true;
    }
    if (!holds) return 0;
    for (unsigned i = 0; i < info->dlpi_phnum && !s->found; ++i) {
        const ElfW(Phdr)& p = info->dlpi_phdr[i];
        if (p.p_type != PT_NOTE) continue;
        const auto* at = reinterpret_cast<const unsigned char*>(info->dlpi_addr + p.p_vaddr);
        const unsigned char* const end = at + p.p_memsz;
        // Each note: a header, the name and the description, each padded to 4 bytes.
        while (at + sizeof(ElfW(Nhdr)) <= end) {
            ElfW(Nhdr) note;
            std::memcpy(&note, at, sizeof note);
            const unsigned char* const name = at + sizeof note;
            const unsigned char* const desc = name + ((note.n_namesz + 3u) & ~3u);
            if (desc > end || note.n_descsz > static_cast<std::size_t>(end - desc)) break;
            if (note.n_type == NT_GNU_BUILD_ID && note.n_namesz == 4 && std::memcmp(name, "GNU", 4) == 0) {
                static const char kHex[] = "0123456789abcdef";
                s->hex->clear();
                for (unsigned k = 0; k < note.n_descsz; ++k) {
                    s->hex->push_back(kHex[desc[k] >> 4]);
                    s->hex->push_back(kHex[desc[k] & 15]);
                }
                s->found = note.n_descsz != 0;
                break;
            }
            at = desc + ((note.n_descsz + 3u) & ~3u);
        }
    }
    return 1;
}

}  // namespace

bool ModuleBuildId(const void* inside, std::string* hex) {
    NoteSearch s{reinterpret_cast<std::uintptr_t>(inside), hex, false};
    dl_iterate_phdr(&VisitNotes, &s);
    return s.found;
}

// ELF numbers no export (os/module.h): no module answers an ordinal.
void* ModuleExportByOrdinal(const char*, unsigned) { return nullptr; }

}  // namespace bof3::os
#endif  // !__APPLE__
