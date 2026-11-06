/* Native display decoration shared by the OpenGL and DirectDraw presenters. */
#ifndef DESMUME_STUDIO_LAYOUT_H
#define DESMUME_STUDIO_LAYOUT_H

#include <windows.h>

namespace StudioLayout
{
	static const COLORREF Background = RGB(22, 25, 28);
	static const COLORREF Panel = RGB(28, 32, 35);
	static const COLORREF Edge = RGB(48, 56, 59);
	static const COLORREF Accent = RGB(119, 191, 145);
	static const COLORREF Text = RGB(186, 196, 195);
	static const COLORREF Muted = RGB(112, 128, 129);

	// Five-column glyphs keep the same crisp typography on both native backends.
	inline const unsigned char* Glyph(char c)
	{
		static const unsigned char glyphs[][5] = {
			{0,0,0,0,0}, {0x7e,0x11,0x11,0x11,0x7e}, {0x7f,0x49,0x49,0x49,0x36},
			{0x3e,0x41,0x41,0x41,0x22}, {0x7f,0x41,0x41,0x22,0x1c}, {0x7f,0x49,0x49,0x49,0x41},
			{0x7f,0x09,0x09,0x09,0x01}, {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f},
			{0,0x41,0x7f,0x41,0}, {0x20,0x40,0x41,0x3f,0x01}, {0x7f,0x08,0x14,0x22,0x41},
			{0x7f,0x40,0x40,0x40,0x40}, {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f},
			{0x3e,0x41,0x41,0x41,0x3e}, {0x7f,0x09,0x09,0x09,0x06}, {0x3e,0x41,0x51,0x21,0x5e},
			{0x7f,0x09,0x19,0x29,0x46}, {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01},
			{0x3f,0x40,0x40,0x40,0x3f}, {0x1f,0x20,0x40,0x20,0x1f}, {0x3f,0x40,0x38,0x40,0x3f},
			{0x63,0x14,0x08,0x14,0x63}, {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43}
		};
		return glyphs[(c >= 'A' && c <= 'Z') ? c - 'A' + 1 : 0];
	}

	template<typename Painter> void Label(Painter& paint, int x, int y, const char* text, int scale, COLORREF color)
	{
		for (; *text; ++text, x += 6 * scale)
		{
			const unsigned char* glyph = Glyph(*text);
			for (int col = 0; col < 5; ++col)
				for (int row = 0; row < 7; ++row)
					if (glyph[col] & (1 << row))
						paint(x + col * scale, y + row * scale, x + (col + 1) * scale, y + (row + 1) * scale, color);
		}
	}

	template<typename Painter> void DrawPanel(Painter& paint, RECT r, bool upper, const char* status)
	{
		const int width = r.right - r.left;
		const int height = r.bottom - r.top;
		if (width < 150 || height < 44) return;
		const int inset = max(10, min(24, width / 16));
		const int scale = (width >= 310 && height >= 94) ? 2 : 1;
		const int x = r.left + inset;
		const bool subtitle = height >= 44 * scale;
		const int y = r.top + (height - (subtitle ? 25 * scale : 7 * scale)) / 2;
		paint(r.left + 5, r.top + 5, r.right - 5, r.bottom - 5, Panel);
		paint(x, r.top + 5, r.right - inset, r.top + 6, Edge);
		paint(x, r.top + 5, x + min(28, width / 6), r.top + 6, Accent);
		Label(paint, x, y, upper ? "DUAL SCREEN" : status, scale, upper ? Text : Accent);
		if (subtitle)
			Label(paint, x, y + 18 * scale, upper ? "NATIVE LCD" : "HORIZONTAL", scale, Muted);
	}

	template<typename Painter> void Draw(Painter& paint, const RECT& client, const RECT& main, const RECT& sub,
		bool horizontal, const char* status)
	{
		// Subtract LCDs rather than painting under them: DirectDraw must not flash the live screens.
		RECT pieces[16];
		pieces[0] = client;
		int count = 1;
		const RECT screens[2] = { main, sub };
		for (int screen = 0; screen < 2; ++screen)
		{
			RECT next[16];
			int nextCount = 0;
			for (int i = 0; i < count; ++i)
			{
				RECT cut;
				if (!IntersectRect(&cut, &pieces[i], &screens[screen]))
					next[nextCount++] = pieces[i];
				else
				{
					const RECT splits[4] = {
						{pieces[i].left, pieces[i].top, pieces[i].right, cut.top},
						{pieces[i].left, cut.bottom, pieces[i].right, pieces[i].bottom},
						{pieces[i].left, cut.top, cut.left, cut.bottom},
						{cut.right, cut.top, pieces[i].right, cut.bottom}
					};
					for (int j = 0; j < 4; ++j)
						if (!IsRectEmpty(&splits[j])) next[nextCount++] = splits[j];
				}
			}
			count = nextCount;
			for (int i = 0; i < count; ++i) pieces[i] = next[i];
		}
		for (int i = 0; i < count; ++i)
			paint(pieces[i].left, pieces[i].top, pieces[i].right, pieces[i].bottom, Background);

		if (!horizontal || sub.left < main.right || IsRectEmpty(&sub)) return;
		RECT above = {sub.left, max(client.top, main.top), min(client.right, sub.right), min(client.bottom, sub.top)};
		RECT below = {sub.left, max(client.top, sub.bottom), min(client.right, sub.right), min(client.bottom, main.bottom)};
		DrawPanel(paint, above, true, status);
		DrawPanel(paint, below, false, status);
	}
}

#endif
