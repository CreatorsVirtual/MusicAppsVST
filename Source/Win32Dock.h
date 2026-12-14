#pragma once
// Small Win32 helpers kept out of the JUCE translation units (avoids windows.h macro clashes).
// All rectangles are physical pixels; dock coordinates are relative to the parent's client area.

namespace ma::win32
{
void ensureWebViewBrowserArguments();                        // sets WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS once
void prepareParkedWindow (void* hwnd);                       // tool window, never activates, not in taskbar/Alt-Tab
void dock (void* child, void* parent, int x, int y, int w, int h);
void undock (void* child, int screenX, int screenY, int w, int h);
void setChildBounds (void* child, int x, int y, int w, int h);
bool isWindow (void* hwnd);
void* getParent (void* hwnd);
}
