#ifndef DESMUME_WINDOWS_STUDIO_SETTINGS_H
#define DESMUME_WINDOWS_STUDIO_SETTINGS_H

#include <windows.h>

namespace StudioSettings
{
// Call on the main window's UI thread. Reuses the existing settings center.
void Open(HWND owner);
}

#endif
