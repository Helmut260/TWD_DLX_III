// WinUtil.h
// Small Windows-only helpers (no-ops on other systems).
#pragma once

namespace winutil
{
/** Brings the Explorer window whose title contains `title` in front of everything (also in front of a host
    window that is "always on top"). Returns true if such a window was found. Not Windows: returns false. */
bool raiseExplorerWindow (const wchar_t* title);
}
