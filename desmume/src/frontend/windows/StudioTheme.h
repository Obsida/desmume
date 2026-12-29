#ifndef DESMUME_WINDOWS_STUDIO_THEME_H
#define DESMUME_WINDOWS_STUDIO_THEME_H

#include <windows.h>

namespace StudioTheme
{
// Call on the dialog-owning UI thread, after InitCommonControlsEx and before
// creating dialogs. Repeated calls on that thread are harmless. Returns false
// if the hook or required resources could not be installed.
bool Install();
void ApplyMainWindow(HWND window);
void RefreshMainWindow(HWND window);
void SetTheme(int themeId);
int GetTheme();

// Call on the same thread, after the UI message loop and before unloading code.
// Removes the hook/subclasses and releases all theme-owned GDI resources.
void Shutdown();
}

#endif
