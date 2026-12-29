#pragma once
#include <windows.h>
namespace StudioMenu
{
	// Position is in screen coordinates. Menus are borrowed, never destroyed.
	UINT Track(HWND owner, HMENU menu, POINT position);
	void Header(HWND owner, int index, POINT position, HMENU recent, bool playing, bool muted);
}
void ShowStudioMenu(HWND owner, int index, POINT position);
