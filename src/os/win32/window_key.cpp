// bof3::os, a key posted to a window on Windows: WM_KEYDOWN or WM_KEYUP. See
// os/window_key.h.
#include "os/window_key.h"

#include <windows.h>

namespace bof3::os {

bool PostWindowKey(void* window, unsigned vk, bool down) noexcept {
    return down ? PostMessageA(static_cast<HWND>(window), WM_KEYDOWN, vk, 1) != 0
                : PostMessageA(static_cast<HWND>(window), WM_KEYUP, vk, static_cast<LPARAM>(0xC0000001u)) != 0;
}

int NativeIconSize(bool small_icon) noexcept {
    return GetSystemMetrics(small_icon ? SM_CXSMICON : SM_CXICON);
}

bool SetNativeWindowIcons(void* window, const unsigned char* dib_big, std::size_t big_n, int big_px,
                          const unsigned char* dib_small, std::size_t small_n, int small_px) noexcept {
    HWND hwnd = static_cast<HWND>(window);
    if (!hwnd || !dib_big || big_n == 0 || big_px <= 0 || !dib_small || small_n == 0 || small_px <= 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    HICON hbig = CreateIconFromResourceEx(const_cast<PBYTE>(dib_big), static_cast<DWORD>(big_n), TRUE,
                                          0x00030000u, big_px, big_px, LR_DEFAULTCOLOR);
    if (!hbig) return false;
    HICON hsmall = CreateIconFromResourceEx(const_cast<PBYTE>(dib_small), static_cast<DWORD>(small_n), TRUE,
                                            0x00030000u, small_px, small_px, LR_DEFAULTCOLOR);
    if (!hsmall) {
        const DWORD err = GetLastError();
        DestroyIcon(hbig);
        SetLastError(err);
        return false;
    }
    // Kept for the process's life: the window and its class hold them.
    SendMessageA(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hbig));
    SendMessageA(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hsmall));
    SetClassLongPtrA(hwnd, GCLP_HICON, reinterpret_cast<LONG_PTR>(hbig));
    SetClassLongPtrA(hwnd, GCLP_HICONSM, reinterpret_cast<LONG_PTR>(hsmall));
    return true;
}

}  // namespace bof3::os
