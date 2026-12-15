#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <string>
#pragma comment (lib, "comctl32.lib")
#include "Win32Dock.h"

namespace ma::win32
{
void ensureWebViewBrowserArguments()
{
    // Keeps the app pages running at full speed while the plugin window is closed (the page is parked
    // off-screen), and lets Web Audio start without a click. Process-wide; only adds missing flags.
    static const wchar_t* flags[] = {
        L"--disable-background-timer-throttling",
        L"--disable-renderer-backgrounding",
        L"--disable-backgrounding-occluded-windows",
        L"--disable-features=CalculateNativeWinOcclusion",
        L"--autoplay-policy=no-user-gesture-required"
    };

    wchar_t buffer[4096] {};
    const auto n = GetEnvironmentVariableW (L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", buffer, 4096);
    std::wstring current = (n > 0 && n < 4096) ? std::wstring (buffer, n) : std::wstring();

    for (auto* f : flags)
    {
        if (current.find (f) == std::wstring::npos)
        {
            if (! current.empty()) current += L' ';
            current += f;
        }
    }

    SetEnvironmentVariableW (L"WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS", current.c_str());
}

void prepareParkedWindow (void* h)
{
    auto hwnd = (HWND) h;
    if (! IsWindow (hwnd)) return;
    auto ex = GetWindowLongPtrW (hwnd, GWL_EXSTYLE);
    ex = (ex & ~(LONG_PTR) WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    SetWindowLongPtrW (hwnd, GWL_EXSTYLE, ex);
    SetWindowPos (hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static void parkHwnd (HWND child, int sx, int sy, int w, int h);

// If the host destroys the editor window before closing the plugin view, move our window out first,
// otherwise Windows would destroy it (and the app page) together with its parent.
static LRESULT CALLBACK parentGuardProc (HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR ref)
{
    if (msg == WM_DESTROY)
    {
        auto child = (HWND) ref;
        if (IsWindow (child) && GetParent (child) == hwnd)
        {
            RECT r {};
            GetWindowRect (child, &r);
            parkHwnd (child, -20000, -20000, r.right - r.left, r.bottom - r.top);
        }
        RemoveWindowSubclass (hwnd, parentGuardProc, id);
    }
    return DefSubclassProc (hwnd, msg, wp, lp);
}

void dock (void* c, void* p, int x, int y, int w, int h)
{
    auto child = (HWND) c, parent = (HWND) p;
    if (! IsWindow (child) || ! IsWindow (parent)) return;

    auto style = GetWindowLongPtrW (child, GWL_STYLE);
    style = (style & ~(LONG_PTR) (WS_POPUP | WS_CAPTION | WS_THICKFRAME)) | WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    SetWindowLongPtrW (child, GWL_STYLE, style);

    auto ex = GetWindowLongPtrW (child, GWL_EXSTYLE);
    ex &= ~(LONG_PTR) (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
    SetWindowLongPtrW (child, GWL_EXSTYLE, ex);

    SetParent (child, parent);
    SetWindowSubclass (parent, parentGuardProc, (UINT_PTR) child, (DWORD_PTR) child);
    SetWindowPos (child, HWND_TOP, x, y, w, h, SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
}

void undock (void* c, int sx, int sy, int w, int h)
{
    auto child = (HWND) c;
    if (! IsWindow (child)) return;

    if (auto parent = GetParent (child))
        RemoveWindowSubclass (parent, parentGuardProc, (UINT_PTR) child);

    parkHwnd (child, sx, sy, w, h);
}

static void parkHwnd (HWND child, int sx, int sy, int w, int h)
{
    // Leave the (dying) parent first, then become a top-level popup again (order matters).
    SetParent (child, nullptr);

    auto style = GetWindowLongPtrW (child, GWL_STYLE);
    style = (style & ~(LONG_PTR) WS_CHILD) | WS_POPUP;
    SetWindowLongPtrW (child, GWL_STYLE, style);

    prepareParkedWindow (child);
    SetWindowPos (child, HWND_BOTTOM, sx, sy, w, h, SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
}

void setChildBounds (void* c, int x, int y, int w, int h)
{
    auto child = (HWND) c;
    if (! IsWindow (child)) return;
    RECT r {};
    GetWindowRect (child, &r);
    POINT tl { r.left, r.top };
    if (auto parent = GetParent (child)) ScreenToClient (parent, &tl);
    if (tl.x == x && tl.y == y && (r.right - r.left) == w && (r.bottom - r.top) == h) return;
    SetWindowPos (child, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
}

bool isWindow (void* h)    { return h != nullptr && IsWindow ((HWND) h) != FALSE; }
void* getParent (void* h)  { return h != nullptr ? (void*) GetParent ((HWND) h) : nullptr; }
} // namespace ma::win32
