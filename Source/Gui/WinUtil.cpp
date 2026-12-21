#include "WinUtil.h"

#if defined (_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <string>

namespace winutil
{
namespace
{
    struct Search { const wchar_t* title; HWND found; };

    BOOL CALLBACK enumWindows (HWND hwnd, LPARAM lParam)
    {
        auto* s = reinterpret_cast<Search*> (lParam);

        if (! IsWindowVisible (hwnd))
            return TRUE;

        wchar_t cls[64] = {};
        GetClassNameW (hwnd, cls, 64);

        if (std::wstring (cls) != L"CabinetWClass")          // an Explorer folder window
            return TRUE;

        wchar_t caption[512] = {};
        GetWindowTextW (hwnd, caption, 512);

        if (std::wstring (caption).find (s->title) == std::wstring::npos)
            return TRUE;

        s->found = hwnd;
        return FALSE;
    }
}

bool raiseExplorerWindow (const wchar_t* title)
{
    Search s { title, nullptr };
    EnumWindows (enumWindows, reinterpret_cast<LPARAM> (&s));

    if (s.found == nullptr)
        return false;

    if (IsIconic (s.found))
        ShowWindow (s.found, SW_RESTORE);

    SetWindowPos (s.found, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    SetForegroundWindow (s.found);
    return true;
}
}
#else
namespace winutil
{
bool raiseExplorerWindow (const wchar_t*)   { return false; }
}
#endif
