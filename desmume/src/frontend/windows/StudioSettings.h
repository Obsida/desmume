#ifndef DESMUME_WINDOWS_STUDIO_SETTINGS_H
#define DESMUME_WINDOWS_STUDIO_SETTINGS_H

#include <windows.h>

namespace StudioSettings
{
enum Section { Screens, Appearance, Fullscreen, Graphics, Audio, Controls, Hotkeys, Core, Firmware, Paths, Slots, Tools, SectionCount };
void Open(HWND owner, Section section = Screens);
bool HandleCommand(HWND owner, UINT command);
void LocalizeMenu(HMENU menu);
bool Checked(UINT command);
bool OpenWeb(HWND owner, Section section);
void ReportWebError(HWND owner);
}

#endif
