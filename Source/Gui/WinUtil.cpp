#include "WinUtil.h"

#if defined (_WIN32)
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <algorithm>
 #include <cstring>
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

namespace
{
    HGLOBAL makeGlobal (const void* data, size_t size)
    {
        HGLOBAL h = GlobalAlloc (GMEM_MOVEABLE, size);
        if (h == nullptr)
            return nullptr;

        if (void* p = GlobalLock (h))
        {
            memcpy (p, data, size);
            GlobalUnlock (h);
            return h;
        }

        GlobalFree (h);
        return nullptr;
    }
}

double getWindowScale (void* nativeHandle)
{
    const auto hwnd = static_cast<HWND> (nativeHandle);
    double scale = 1.0;

    if (hwnd == nullptr)
        return scale;

    // dpi of the window (Windows 10 and newer)
    if (HMODULE user32 = GetModuleHandleW (L"user32.dll"))
        if (auto fn = reinterpret_cast<UINT (WINAPI*) (HWND)> (reinterpret_cast<void*> (GetProcAddress (user32, "GetDpiForWindow"))))
            if (const UINT dpi = fn (hwnd))
                scale = (std::max) (scale, (double) dpi / 96.0);

    // the scaling the user chose for the monitor (in percent), also reported to programs that are not DPI aware
    if (HMODULE shcore = LoadLibraryW (L"shcore.dll"))
    {
        using GetScaleFn = HRESULT (WINAPI*) (HMONITOR, int*);

        if (auto fn = reinterpret_cast<GetScaleFn> (reinterpret_cast<void*> (GetProcAddress (shcore, "GetScaleFactorForMonitor"))))
        {
            int percent = 0;

            if (SUCCEEDED (fn (MonitorFromWindow (hwnd, MONITOR_DEFAULTTONEAREST), &percent)) && percent > 0)
                scale = (std::max) (scale, (double) percent / 100.0);
        }

        FreeLibrary (shcore);
    }

    return scale;
}

bool copyImageToClipboard (const unsigned char* bgra, int width, int height, const unsigned char* png, size_t pngSize)
{
    if (bgra == nullptr || width <= 0 || height <= 0)
        return false;

    // 24 bit DIB, rows bottom up, each row padded to 4 bytes (understood by every program)
    const size_t rowBytes = (((size_t) width * 3) + 3) & ~(size_t) 3;
    std::string dib (sizeof (BITMAPINFOHEADER) + rowBytes * (size_t) height, '\0');

    BITMAPINFOHEADER header = {};
    header.biSize = sizeof (BITMAPINFOHEADER);
    header.biWidth = width;
    header.biHeight = height;
    header.biPlanes = 1;
    header.biBitCount = 24;
    header.biCompression = BI_RGB;
    header.biSizeImage = (DWORD) (rowBytes * (size_t) height);
    memcpy (&dib[0], &header, sizeof (header));

    auto* out = reinterpret_cast<unsigned char*> (&dib[0]) + sizeof (BITMAPINFOHEADER);

    for (int y = 0; y < height; ++y)
    {
        const unsigned char* src = bgra + (size_t) (height - 1 - y) * (size_t) width * 4;
        unsigned char* dst = out + (size_t) y * rowBytes;

        for (int x = 0; x < width; ++x)
        {
            dst[x * 3 + 0] = src[x * 4 + 0];
            dst[x * 3 + 1] = src[x * 4 + 1];
            dst[x * 3 + 2] = src[x * 4 + 2];
        }
    }

    // another program may have the clipboard open for a moment
    bool opened = false;
    for (int attempt = 0; attempt < 10 && ! opened; ++attempt)
    {
        opened = OpenClipboard (nullptr) != 0;
        if (! opened)
            Sleep (20);
    }

    if (! opened)
        return false;

    EmptyClipboard();

    bool ok = false;

    if (HGLOBAL h = makeGlobal (dib.data(), dib.size()))
    {
        if (SetClipboardData (CF_DIB, h) != nullptr)
            ok = true;
        else
            GlobalFree (h);
    }

    if (png != nullptr && pngSize > 0)
        if (const UINT pngFormat = RegisterClipboardFormatW (L"PNG"))
            if (HGLOBAL h = makeGlobal (png, pngSize))
                if (SetClipboardData (pngFormat, h) == nullptr)
                    GlobalFree (h);

    CloseClipboard();
    return ok;
}
}
#else
namespace winutil
{
bool raiseExplorerWindow (const wchar_t*)   { return false; }
double getWindowScale (void*)               { return 1.0; }
bool copyImageToClipboard (const unsigned char*, int, int, const unsigned char*, size_t)   { return false; }
}
#endif
