// WinUtil.h
// Small Windows-only helpers (no-ops on other systems).
#pragma once

#include <cstddef>

namespace winutil
{
/** Brings the Explorer window whose title contains `title` in front of everything (also in front of a host
    window that is "always on top"). Returns true if such a window was found. Not Windows: returns false. */
bool raiseExplorerWindow (const wchar_t* title);

/** Device pixels per logical pixel of the window (1.75 at 175 % Windows scaling), whether or not the host
    process is DPI aware. `nativeHandle` = the HWND. Not Windows: 1.0. */
double getWindowScale (void* nativeHandle);

/** Puts a picture on the clipboard (as bitmap and as "PNG"). `bgra` = width * height pixels, 4 bytes each
    (blue, green, red, alpha), top row first. `png` = the same picture as PNG file (may be empty).
    Not Windows: returns false. */
bool copyImageToClipboard (const unsigned char* bgra, int width, int height, const unsigned char* png, size_t pngSize);
}
