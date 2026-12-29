/*
	Copyright (C) 2006 yopyop
	Copyright (C) 2006-2017 DeSmuME team

	This file is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	This file is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with the this software.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "CWindow.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>

#include "debug.h"

#include "resource.h"
#include "main.h"
#include "display.h"
#include "IORegView.h"
#include "windriver.h"
#include "StudioLayout.h"
#include "StudioTheme.h"
#include "StudioPaint.h"
#include "StudioMenu.h"
#include "StudioGamepad.h"
#include "aviout.h"
#include "movie.h"
#include "path.h"


extern bool fsWindow;

//-----------------------------------------------------------------------------
//   The Toolkit - Helpers
//-----------------------------------------------------------------------------

DWORD GetFontQuality()
{
	BOOL aaEnabled = FALSE;
	UINT aaType = FE_FONTSMOOTHINGSTANDARD;

	SystemParametersInfo(SPI_GETFONTSMOOTHING, 0, &aaEnabled, 0);
	if (aaEnabled == FALSE)
		return NONANTIALIASED_QUALITY;

	if (SystemParametersInfo(SPI_GETFONTSMOOTHINGTYPE, 0, &aaType, 0) == FALSE)
		return ANTIALIASED_QUALITY;

	if (aaType == FE_FONTSMOOTHINGCLEARTYPE)
		return CLEARTYPE_QUALITY;
	else
		return ANTIALIASED_QUALITY;
}

int DrawText(HDC hDC, char* text, int X, int Y, int Width, int Height, UINT format)
{
	RECT rc;
	SetRect(&rc, X, Y, X+Width, Y+Height);
	return DrawText(hDC, text, -1, &rc, format);
}

void GetFontSize(HWND hWnd, HFONT hFont, LPSIZE size)
{
	HDC dc = GetDC(hWnd);
	HFONT oldfont = (HFONT)SelectObject(dc, hFont);
	
	GetTextExtentPoint32(dc, " ", 1, size);

	SelectObject(dc, oldfont);
	ReleaseDC(hWnd, dc);
}

void MakeBitmapPseudoTransparent(HBITMAP hBmp, COLORREF cKeyColor, COLORREF cNewKeyColor)
{
	u8 keyr = (cKeyColor >> 16) & 0xFF;
	u8 keyg = (cKeyColor >> 8) & 0xFF;
	u8 keyb = cKeyColor & 0xFF;
	u8 nkeyr = (cNewKeyColor >> 16) & 0xFF;
	u8 nkeyg = (cNewKeyColor >> 8) & 0xFF;
	u8 nkeyb = cNewKeyColor & 0xFF;

	BITMAP bmp;
	BITMAPINFO bmpinfo;
	u8* bmpdata = NULL;
	
	HDC dc = CreateCompatibleDC(NULL);

	GetObject(hBmp, sizeof(BITMAP), &bmp);

	memset(&bmpinfo, 0, sizeof(BITMAPINFO));
	bmpinfo.bmiHeader.biSize = sizeof(BITMAPINFO);
	bmpinfo.bmiHeader.biBitCount = 24;
	bmpinfo.bmiHeader.biCompression = BI_RGB;
	bmpinfo.bmiHeader.biHeight = bmp.bmHeight;
	bmpinfo.bmiHeader.biWidth = bmp.bmWidth;
	bmpinfo.bmiHeader.biPlanes = bmp.bmPlanes;
	bmpdata = new u8[bmp.bmHeight * bmp.bmWidth * 3];

	GetDIBits(dc, hBmp, 0, bmp.bmHeight, (LPVOID)bmpdata, &bmpinfo, DIB_RGB_COLORS);

	int y2 = 0;
	for (int y = 0; y < bmp.bmHeight; y++)
	{
		for (int x = 0; x < bmp.bmWidth; x++)
		{
			int idx = y2 + x*3;
			u8 r = bmpdata[idx + 0];
			u8 g = bmpdata[idx + 1];
			u8 b = bmpdata[idx + 2];

			if ((r == keyr) && (g == keyg) && (b == keyb))
			{
				bmpdata[idx + 0] = nkeyr;
				bmpdata[idx + 1] = nkeyg;
				bmpdata[idx + 2] = nkeyb;
			}
		}
		y2 += bmp.bmWidth * 3;
	}

	SetDIBits(dc, hBmp, 0, bmp.bmHeight, (LPVOID)bmpdata, &bmpinfo, DIB_RGB_COLORS);
	DeleteDC(dc);
	delete[] bmpdata;
}

//-----------------------------------------------------------------------------
// Window class handling
//-----------------------------------------------------------------------------

vector<wstring> ReggedWndClasses;

bool RegWndClass(wstring name, WNDPROC wndProc, UINT style, int extraSize)
{
	return RegWndClass(name, wndProc, style, NULL, extraSize);
}

bool RegWndClass(wstring name, WNDPROC wndProc, UINT style, HICON icon, int extraSize)
{
	// If the class is already regged, don't re-reg it
	if (find(ReggedWndClasses.begin(), ReggedWndClasses.end(), name) != ReggedWndClasses.end())
		return true;

	WNDCLASSEXW wc;

	wc.cbSize         = sizeof(wc);
	wc.lpszClassName  = name.c_str();
	wc.hInstance      = hAppInst;
	wc.lpfnWndProc    = wndProc;
	wc.hCursor        = LoadCursor(NULL, IDC_ARROW);
	wc.hIcon          = icon;
	wc.lpszMenuName   = 0;
	wc.hbrBackground  = GetSysColorBrush(COLOR_BTNFACE);
	wc.style          = style;
	wc.cbClsExtra     = 0;
	wc.cbWndExtra     = DWLP_USER + extraSize;
	wc.hIconSm        = 0;

	if (RegisterClassExW(&wc) != 0)
	{
		// If registration succeeded, add the class name into the list
		ReggedWndClasses.push_back(name);
		return true;
	}
	else
		return false;
}

void UnregWndClass(wstring name)
{
	vector<wstring>::iterator it = find(ReggedWndClasses.begin(), ReggedWndClasses.end(), name);

	// If the class wasn't regged, we can't unreg it :P
	if (it == ReggedWndClasses.end())
		return;

	// Otherwise unreg the class and remove its name from the list
	// ONLY if unregging was successful. Unregging will fail if one
	// or more windows using the class still exist.
	if (UnregisterClassW(name.c_str(), hAppInst) != 0)
		ReggedWndClasses.erase(it);
}

//-----------------------------------------------------------------------------
// Base toolwindow class
//-----------------------------------------------------------------------------

CToolWindow::CToolWindow(char* _className, WNDPROC _proc, char* _title, int _width, int _height)
	: hWnd(NULL)
	, className(_className)
	, proc((DLGPROC)_proc)
	, title(_title)
	, width(_width)
	, height(_height)
	, whichInit(0)
{
}

CToolWindow::CToolWindow(int _ID, DLGPROC _proc, char* _title)
	: hWnd(NULL)
	, ID(_ID)
	, proc(_proc)
	, title(_title)
	, whichInit(1)
{
}

void CToolWindow::PostInitialize()
{
	if(whichInit==0)
	{
		DWORD style = WS_CAPTION | WS_SYSMENU | WS_SIZEBOX | WS_MINIMIZEBOX | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
		RECT rc;

		rc.left = 0;
		rc.right = width;
		rc.top = 0;
		rc.bottom = height;
		AdjustWindowRect(&rc, style, FALSE);

		hWnd = CreateWindow(className, title.c_str(), style, CW_USEDEFAULT, CW_USEDEFAULT, 
			rc.right - rc.left, rc.bottom - rc.top, HWND_DESKTOP, NULL, hAppInst, (LPVOID)this);
	}
	else
	{
		hWnd = CreateDialogParam(hAppInst, MAKEINTRESOURCE(ID), HWND_DESKTOP, proc, (LPARAM)this);
		if (hWnd == NULL)
			return;

		SetWindowText(hWnd, title.c_str());
		SendMessage(hWnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIcon(hAppInst, MAKEINTRESOURCE(ICONDESMUME)));
	}
}

CToolWindow::~CToolWindow()
{
}

//-----------------------------------------------------------------------------
// Toolwindow handling
//-----------------------------------------------------------------------------

CToolWindow* ToolWindowList = NULL;

bool OpenToolWindow(CToolWindow* wnd)
{
	// A hWnd value of NULL indicates failure to create the window.
	// In this case, just delete the toolwindow and return failure.
	if (wnd->hWnd == NULL)
	{
		delete wnd;
		return false;
	}

	// Add the toolwindow to the list
	if (ToolWindowList == NULL)
	{
		ToolWindowList = wnd;
		wnd->prev = NULL;
		wnd->next = NULL;
	}
	else
	{
		wnd->prev = NULL;
		wnd->next = ToolWindowList;
		wnd->next->prev = wnd;
		ToolWindowList = wnd;
	}

	// Show the toolwindow (otherwise it won't show :P )
	wnd->Show();

	return true;
}

void CloseToolWindow(CToolWindow* wnd)
{
	// Remove the toolwindow from the list
	if (wnd == ToolWindowList)
	{
		ToolWindowList = wnd->next;
		if (wnd->next) wnd->next->prev = NULL;
		wnd->next = NULL;
	}
	else
	{
		wnd->prev->next = wnd->next;
		if (wnd->next) wnd->next->prev = wnd->prev;
		wnd->prev = NULL;
		wnd->next = NULL;
	}

	// Delete the toolwindow object
	// its destructor will destroy the window
	delete wnd;
}

void CloseAllToolWindows()
{
	CToolWindow* wnd;
	CToolWindow* wnd_next;

	wnd = ToolWindowList;
	while (wnd)
	{
		wnd_next = wnd->next;

		wnd->prev = NULL;
		wnd->next = NULL;
		delete wnd;

		wnd = wnd_next;
	}

	ToolWindowList = NULL;
}

void RefreshAllToolWindows()
{
	CToolWindow* wnd;

	if (ToolWindowList == NULL)
		return;

	wnd = ToolWindowList;
	while (wnd)
	{
		wnd->Refresh();
		wnd = wnd->next;
	}
}

//-----------------------------------------------------------------------------
//   The Toolkit - Studio Top Header Toolbar
//-----------------------------------------------------------------------------

namespace
{
	const wchar_t kStudioToolbarClass[] = L"DeSmuME.StudioToolbar";
	enum StudioTbHit { TbHitNone, TbHitOpen, TbHitOpenDrop, TbHitSettings, TbPad, TbShot, TbRecord, TbConfig,
		TbMenu, TbFile, TbEmulation, TbView, TbTools, TbHelp, TbCount };
	const wchar_t* const menuTitles[]={L"Файл",L"Эмуляция",L"Вид",L"Инструменты",L"Справка"};
	void HeaderRects(int width, int height, bool dropdown, RECT (&r)[TbCount])
	{
		using namespace StudioLayout;
		const int pad=width>=800?26:10;
		int x=width-pad;
		auto take=[&](int i,int w,int gap){ r[i]=Box(x-w,13,w,36); x-=w+gap; };
		take(TbHitSettings,36,12);
		if (dropdown) take(TbHitOpenDrop,30,0);
		take(TbHitOpen,width>=610?134:40,18);
		if(width>=500) take(TbPad,width>=920?122:40,20);
		if (x>=718)
		{
			const int widths[]={60,94,52,117,82};
			int pos=228;
			for(int i=0;i<5;i++)
			{
				r[TbFile+i]=Box(pos,13,widths[i],36);
				pos+=widths[i]+2;
			}
		}
		else r[TbMenu]=Box(pad,13,36,36);
		if(height<=62) return;
		x=(width+WorkspaceWidth(width))/2;
		const int top=62+(height-62-38)/2;
		const bool text=width>=780;
		r[TbConfig]=Box(x-(text?136:38),top,text?136:38,38);
		if(width>=420)
		{
			r[TbRecord]=Box(r[TbConfig].left-(text?121:48),top,text?100:38,38);
			r[TbShot]=Box(r[TbRecord].left-(text?111:48),top,text?101:38,38);
		}
	}
	void DrawCover(HDC dc,RECT r,const StudioLayout::Palette& p)
	{
		using namespace StudioPaint;
		Card(dc,r,p.raised,p.edge);
		if (!gameInfo.hasRomBanner()) { Icon(dc,r,0xE7FC,p.accent,24); return; }
		const RomBanner& banner=gameInfo.getRomBanner();
		DWORD pixels[32*32];
		for(int y=0;y<32;y++) for(int x=0;x<32;x++)
		{
			int k=(y/8*4+x/8)*64+y%8*8+x%8;
			int n=(banner.bitmap[k/2]>>((k%2)*4))&15;
			unsigned c=banner.palette[n];
			pixels[y*32+x]=n?((c&31)<<19)|((c&992)<<6)|((c&31744)>>7):RGB(GetBValue(p.raised),GetGValue(p.raised),GetRValue(p.raised));
		}
		BITMAPINFO bi={};
		bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
		bi.bmiHeader.biWidth=32; bi.bmiHeader.biHeight=-32;
		bi.bmiHeader.biBitCount=32; bi.bmiHeader.biPlanes=1;
		StretchDIBits(dc,r.left+4,r.top+4,Width(r)-8,Height(r)-8,0,0,32,32,pixels,&bi,DIB_RGB_COLORS,SRCCOPY);
	}

	std::wstring ToWideTitle(const char* s)
	{
		if (!s || !s[0]) return L"DeSmuME Studio";
		int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, -1, NULL, 0);
		UINT cp = CP_UTF8;
		if (n <= 0)
		{
			cp = CP_ACP;
			n = MultiByteToWideChar(cp, 0, s, -1, NULL, 0);
		}
		if (n <= 0) return L"DeSmuME Studio";
		std::wstring out(static_cast<size_t>(n), L'\0');
		MultiByteToWideChar(cp, 0, s, -1, &out[0], n);
		while (!out.empty() && (out.back() == L'\0' || out.back() == L' ' || out.back() == L'\t'))
			out.pop_back();
		return out.empty() ? std::wstring(L"DeSmuME Studio") : out;
	}
}

LRESULT CALLBACK CToolBar::StudioToolbarProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_NCCREATE)
	{
		CREATESTRUCTW* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
		reinterpret_cast<CToolBar*>(cs->lpCreateParams)->hWnd = hwnd;
		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
		return TRUE;
	}
	CToolBar* self = reinterpret_cast<CToolBar*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
	if (self) return self->HandleMessage(msg, wParam, lParam);
	return DefWindowProcW(hwnd, msg, wParam, lParam);
}

CToolBar::CToolBar(HWND parent)
	: hWnd(NULL)
	, hParent(parent)
	, height(62)
	, hoverItem(TbHitNone)
	, pressedItem(TbHitNone)
	, openDropdown(false)
	, hidden(false)
	, fullscreenHidden(false)
	, trackingMouse(false)
{
	WNDCLASSEXW wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = StudioToolbarProc;
	wc.hInstance = hAppInst;
	wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
	wc.lpszClassName = kStudioToolbarClass;
	RegisterClassExW(&wc);

	RECT rc = {};
	GetClientRect(parent, &rc);
	hWnd = CreateWindowExW(0, kStudioToolbarClass, L"",
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
		0, 0, rc.right - rc.left, height, parent, NULL, hAppInst, this);
	SetTimer(hWnd,1,400,NULL);
}

CToolBar::~CToolBar()
{
	if (hWnd && IsWindow(hWnd))
		DestroyWindow(hWnd);
	hWnd = NULL;

}

void CToolBar::Show(bool bShow)
{
	hidden = !bShow;
	if (hWnd && IsWindow(hWnd))
	{
		ShowWindow(hWnd, (!hidden && !fullscreenHidden) ? SW_SHOW : SW_HIDE);
		if (!hidden && !fullscreenHidden)
		{
			OnSize();
			InvalidateRect(hWnd, NULL, FALSE);
		}
	}
}

void CToolBar::SetFullscreenHidden(bool bHide)
{
	fullscreenHidden = bHide;
	if (hWnd && IsWindow(hWnd))
	{
		ShowWindow(hWnd, (!hidden && !fullscreenHidden) ? SW_SHOW : SW_HIDE);
		if (!hidden && !fullscreenHidden)
		{
			OnSize();
			InvalidateRect(hWnd, NULL, FALSE);
		}
	}
}

void CToolBar::Refresh()
{
	if (height != (romloaded ? 142 : 62))
	{
		height = romloaded ? 142 : 62;
		OnSize();
		UpdateWndRects(hParent);
		InvalidateStudioShell();
		InvalidateRect(hParent,NULL,FALSE);
	}
	if (hWnd && IsWindow(hWnd))
		InvalidateRect(hWnd, NULL, FALSE);
}

void CToolBar::OnSize()
{
	if (!hWnd || !IsWindow(hWnd) || !hParent) return;
	RECT rc = {};
	GetClientRect(hParent, &rc);
	SetWindowPos(hWnd, NULL, 0, 0, rc.right - rc.left, height, SWP_NOZORDER | SWP_NOACTIVATE);
	InvalidateRect(hWnd, NULL, FALSE);
}

void CToolBar::AppendButton(int, int, DWORD, bool bDropdown)
{
	if (bDropdown) openDropdown = true;
}

void CToolBar::AppendSeparator() {}

void CToolBar::EnableButton(int, bool)
{
	Refresh();
}

void CToolBar::CheckButton(int, bool)
{
	Refresh();
}

void CToolBar::ChangeButtonBitmap(int, int)
{
	Refresh();
}

void CToolBar::EnableButtonDropdown(int uID, bool bDropdown)
{
	if (uID == IDM_OPEN)
	{
		openDropdown = bDropdown;
		Refresh();
	}
}

void CToolBar::ChangeButtonID(int, int) {}

int CToolBar::GetHeight()
{
	return (hidden || fullscreenHidden) ? 0 : height;
}

int CToolBar::HitTest(POINT pt) const
{
	RECT rc={}, r[TbCount]={};
	GetClientRect(hWnd,&rc);
	HeaderRects(rc.right,height,openDropdown,r);
	for(int i=1;i<TbCount;i++) if(PtInRect(&r[i],pt)) return i;
	return TbHitNone;
}

void CToolBar::Paint(HDC dc)
{
	using namespace StudioPaint;
	RECT rc={}, r[TbCount]={};
	GetClientRect(hWnd,&rc);
	if (IsRectEmpty(&rc)) return;
	int w=rc.right;
	HDC mem=CreateCompatibleDC(dc);
	HBITMAP bmp=CreateCompatibleBitmap(dc,w,rc.bottom);
	HGDIOBJ old=SelectObject(mem,bmp);
	const Palette p=GetPalette(StudioTheme::GetTheme());
	HeaderRects(w,height,openDropdown,r);
	Solid(mem,rc,p.bg);
	Solid(mem,Box(0,0,w,62),p.sidebar);
	Solid(mem,Box(0,61,w,1),p.edge);
	int start=w>=800?26:10;
	if (!IsRectEmpty(&r[TbMenu]))
	{
		Icon(mem,r[TbMenu],0xE700,hoverItem==TbMenu?p.accent:p.text);
		start+=46;
	}
	if (w>=300) Logo(mem,start,15,p);
	if (w>=410) Label(mem,Box(start+42,0,92,62),L"DeSmuME",p.text,18,FW_BOLD);
	if (w>=610) Label(mem,Box(start+133,0,62,62),L"Studio",p.muted,18);
	if(!IsRectEmpty(&r[TbFile])) Solid(mem,Box(213,20,1,22),p.edge);
	for(int i=TbFile;i<=TbHelp;i++)
	{
		if(hoverItem==i) Card(mem,r[i],p.raised,p.raised);
		Label(mem,r[i],menuTitles[i-TbFile],p.text,14,FW_NORMAL,DT_CENTER);
	}
	const bool connected=StudioGamepad::Controller()>=0;
	if (!IsRectEmpty(&r[TbPad]))
	{
		RECT a=r[TbPad];
		if(hoverItem==TbPad) Card(mem,a,p.raised,p.raised);
		Icon(mem,Box(a.left,a.top,36,36),0xE7FC,connected?p.accent:p.muted,21);
		if(Width(a)>60)
			Label(mem,Box(a.left+38,a.top,83,36),connected?L"XInput":L"Геймпад",connected?p.accent:p.muted,14);
		if(connected) Card(mem,Box(a.right-17,28,7,7),p.accent,p.accent,4);
	}
	ButtonFace(mem,r[TbHitSettings],p,L"",0xE713,hoverItem==TbHitSettings);
	RECT open=r[TbHitOpen];
	if(openDropdown) open.right=r[TbHitOpenDrop].right;
	Card(mem,open,hoverItem==TbHitOpen||hoverItem==TbHitOpenDrop?BlendColor(p.accent,p.text,1,5):p.accent,p.accent);
	Icon(mem,Box(open.left+4,open.top,34,36),0xE8B7,p.accentDark);
	if(Width(r[TbHitOpen])>60) Label(mem,Box(open.left+38,open.top,96,36),L"Открыть ROM",p.accentDark,13,FW_SEMIBOLD);
	if(openDropdown)
	{
		Solid(mem,Box(r[TbHitOpenDrop].left,22,1,18),BlendColor(p.accent,p.accentDark,1,3));
		Icon(mem,r[TbHitOpenDrop],0xE70D,p.accentDark,11);
	}
	if(romloaded && height>62)
	{
		int x=(w-WorkspaceWidth(w))/2;
		const int end=(IsRectEmpty(&r[TbShot])?r[TbConfig]:r[TbShot]).left-12;
		if (end-x>220)
		{
			DrawCover(mem,Box(x,78,48,48),p);
			x+=62;
		}
		const std::wstring name=ToWideTitle(path.GetRomNameWithoutExtension().c_str());
		Label(mem,Box(x,74,end-x,29),name.c_str(),p.text,21,FW_SEMIBOLD);
		const COLORREF state=paused?p.paused:p.accent;
		Card(mem,Box(x,112,7,7),state,state,4);
		Label(mem,Box(x+14,102,Min(end-x-14,85),26),paused?L"На паузе":L"Запущено",state,13,FW_SEMIBOLD);
		if(end-x>=190)
		{
			const unsigned t=(unsigned)(currFrameCounter/60);
			wchar_t clock[32]; swprintf_s(clock,L"%02u:%02u:%02u",t/3600,t/60%60,t%60);
			Icon(mem,Box(x+98,102,19,26),0xE823,p.muted,14);
			Label(mem,Box(x+122,102,80,26),clock,p.muted,13);
		}
		ButtonFace(mem,r[TbShot],p,L"Снимок",0xE722,hoverItem==TbShot);
		ButtonFace(mem,r[TbRecord],p,AVI_IsRecording()?L"Стоп":L"Запись",AVI_IsRecording()?0xE71A:0xE714,hoverItem==TbRecord);
		ButtonFace(mem,r[TbConfig],p,L"Управление",0xE7FC,hoverItem==TbConfig);
	}
	BitBlt(dc,0,0,w,rc.bottom,mem,0,0,SRCCOPY);
	SelectObject(mem,old);
	DeleteObject(bmp); DeleteDC(mem);
}

LRESULT CToolBar::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_TIMER:
	{
		static int lastId=-2;
		static unsigned lastTime=~0u;
		const unsigned time=(unsigned)(currFrameCounter/60);
		if(lastId!=StudioGamepad::Controller() || lastTime!=time)
		{
			lastId=StudioGamepad::Controller(); lastTime=time;
			Refresh();
		}
		return 0;
	}
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC dc = BeginPaint(hWnd, &ps);
		Paint(dc);
		EndPaint(hWnd, &ps);
		return 0;
	}
	case WM_SETCURSOR:
		if (LOWORD(lParam) == HTCLIENT && hoverItem != TbHitNone)
		{
			SetCursor(LoadCursorW(NULL, MAKEINTRESOURCEW(32649)));
			return TRUE;
		}
		break;
	case WM_MOUSEMOVE:
	{
		if (!trackingMouse)
		{
			TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
			TrackMouseEvent(&tme);
			trackingMouse = true;
		}
		POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
		int hit = HitTest(pt);
		if (hit != hoverItem)
		{
			hoverItem = hit;
			InvalidateRect(hWnd, NULL, FALSE);
		}
		return 0;
	}
	case WM_MOUSELEAVE:
		trackingMouse = false;
		if (hoverItem != TbHitNone || pressedItem != TbHitNone)
		{
			hoverItem = TbHitNone;
			pressedItem = TbHitNone;
			InvalidateRect(hWnd, NULL, FALSE);
		}
		return 0;
	case WM_LBUTTONDOWN:
	{
		POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
		pressedItem = HitTest(pt);
		if (pressedItem != TbHitNone)
		{
			SetCapture(hWnd);
			InvalidateRect(hWnd, NULL, FALSE);
		}
		return 0;
	}
	case WM_LBUTTONUP:
	{
		POINT pt={GET_X_LPARAM(lParam),GET_Y_LPARAM(lParam)};
		int act=HitTest(pt);
		if(act!=pressedItem) act=TbHitNone;
		pressedItem=TbHitNone;
		if(GetCapture()==hWnd) ReleaseCapture();
		InvalidateRect(hWnd,NULL,FALSE);
		RECT rc={},r[TbCount]={};
		GetClientRect(hWnd,&rc);
		HeaderRects(rc.right,height,openDropdown,r);
		if(act==TbHitOpenDrop)
		{
			NMTOOLBAR notify={};
			notify.hdr.hwndFrom=hWnd; notify.hdr.code=TBN_DROPDOWN;
			notify.iItem=IDM_OPEN;
			notify.rcButton=r[TbHitOpen]; notify.rcButton.right=r[TbHitOpenDrop].right;
			SendMessage(hParent,WM_NOTIFY,0,reinterpret_cast<LPARAM>(&notify));
		}
		else if(act>=TbMenu)
		{
			POINT pos={r[act].left,r[act].bottom+5};
			ClientToScreen(hWnd,&pos);
			ShowStudioMenu(hParent,act-TbFile,pos);
		}
		else
		{
			const int commands[]={0,IDM_OPEN,0,IDM_STUDIO_SETTINGS,IDM_STUDIO_GAMEPAD,IDM_PRINTSCREEN,IDM_FILE_RECORDAVI,IDM_STUDIO_CONTROLS};
			if(commands[act]) PostMessage(hParent,WM_COMMAND,commands[act],0);
		}
		return 0;
	}
	case WM_CAPTURECHANGED:
		if (pressedItem != TbHitNone)
		{
			pressedItem = TbHitNone;
			InvalidateRect(hWnd, NULL, FALSE);
		}
		return 0;
	}
	return DefWindowProcW(hWnd, msg, wParam, lParam);
}


WINCLASS::WINCLASS(LPSTR rclass, HINSTANCE hInst)
{
	memset(regclass, 0, sizeof(regclass));
	memcpy(regclass, rclass, strlen(rclass));

	hwnd = NULL;
	hmenu = NULL;
	hInstance = hInst;
	
	minWidth = 0;
	minHeight = 0;
}

WINCLASS::WINCLASS(LPWSTR rclass, HINSTANCE hInst)
{
	wcscpy(regclassW,rclass);

	hwnd = NULL;
	hmenu = NULL;
	hInstance = hInst;

	minWidth = 0;
	minHeight = 0;
}

WINCLASS::~WINCLASS()
{
}

bool WINCLASS::create(LPSTR caption, int x, int y, int width, int height, int style, HMENU menu)
{
	if (hwnd != NULL) return false;
	
	hwnd = CreateWindow(regclass, caption, style, x, y, width, height, NULL, menu, hInstance, NULL);
	
	if (hwnd != NULL) return true;
	return false;
}

bool WINCLASS::createW(LPWSTR caption, int x, int y, int width, int height, int style, HMENU menu)
{
	if (hwnd != NULL) return false;

	hwnd = CreateWindowW(regclassW, caption, style, x, y, width, height, NULL, menu, hInstance, NULL);

	if (hwnd != NULL) return true;
	return false;
}

bool WINCLASS::createEx(LPSTR caption, int x, int y, int width, int height, int style,  int styleEx, HMENU menu)
{
	if (hwnd != NULL) return false;

	hwnd = CreateWindowEx(styleEx, regclass, caption, style, x, y, width, height, NULL, menu, hInstance, NULL);
	
	if (hwnd != NULL) return true;
	return false;
}

bool WINCLASS::setMenu(HMENU menu)
{
	hmenu = menu;
	return SetMenu(hwnd, hmenu)!=FALSE;
}

bool WINCLASS::addMenuItem(u32 item, bool byPos, LPCMENUITEMINFO info)
{
	return InsertMenuItem(hmenu, item, byPos, info);
}

DWORD WINCLASS::checkMenu(UINT idd, bool check)
{
	return CheckMenuItem(hmenu, idd, MF_BYCOMMAND | (check?MF_CHECKED:MF_UNCHECKED));
}

void WINCLASS::enableMenu(UINT idd, bool enable)
{
	EnableMenuItem(hmenu, idd, MF_BYCOMMAND | (enable ? (MF_ENABLED) : MF_GRAYED));
}

HWND WINCLASS::getHWnd()
{
	return hwnd;
}

void WINCLASS::Show(int mode)
{
	ShowWindow(hwnd, mode);
}

void WINCLASS::Hide()
{
	ShowWindow(hwnd, SW_HIDE);
}

void WINCLASS::setMinSize(int width, int height)
{
	minWidth = width;
	minHeight = height;
}

static void MyAdjustWindowRectEx(RECT* rect, HWND hwnd)
{
	AdjustWindowRectEx(rect,GetWindowStyle(hwnd),GetMenu(hwnd)!=NULL,GetWindowExStyle(hwnd));
	
	//get height of one menu to subtract off
	int cymenu = GetSystemMetrics(SM_CYMENU);
	
	//get the height of the actual menu to add back on
	MENUBARINFO mbi;
	ZeroMemory(&mbi, sizeof(mbi));
	mbi.cbSize = sizeof(mbi);
	GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi);
	
	//if the menubar exists, its height is off by 1 (frame between bar and client area?)
	int menuHeight = (mbi.rcBar.bottom - mbi.rcBar.top);
	if(menuHeight != 0) menuHeight++;

	rect->bottom -= cymenu;
	rect->bottom += menuHeight;
}

void WINCLASS::sizingMsg(WPARAM wParam, LPARAM lParam, LONG keepRatio)
{
	RECT *rect = (RECT*)lParam;

	int prevRight = rect->right;
	int prevBottom = rect->bottom;

	int _minWidth, _minHeight;

	int tbheight = MainWindowToolbar->GetHeight();

	RECT adjr;
	SetRect(&adjr,0,0,minWidth,minHeight);
	if(!(keepRatio & FULLSCREEN))
		MyAdjustWindowRectEx(&adjr,hwnd);

	RECT frameInfo; 
	SetRect(&frameInfo,0,0,0,0);
	MyAdjustWindowRectEx(&frameInfo,hwnd);
	int frameWidth = frameInfo.right-frameInfo.left;
	int frameHeight = frameInfo.bottom-frameInfo.top + tbheight;

	if((keepRatio & FULLSCREEN))
		if(fsWindow)
			frameWidth = frameHeight = 0;

	// Calculate the minimum size in pixels
	_minWidth = adjr.right-adjr.left;
	_minHeight = adjr.bottom-adjr.top + tbheight;

	//zero 07-aug-2016 - this was really old code. Maybe it isn't needed anymore
	//it effectively let the content overshoot the window size.
	//really we simply should let the window not overshoot the content size (but that restriction is waived for fullscreen mode)
	//SIDE EFFECT: window can now be shrunk under the minimum size, which people have been wanting to do anyway
	////Clamp the size to the minimum size (256x384)
	//rect->right = (rect->left + std::max(_minWidth, (int)(rect->right - rect->left)));
	//rect->bottom = (rect->top + std::max(_minHeight, (int)(rect->bottom - rect->top)));

	bool horizontalDrag = (wParam == WMSZ_LEFT) || (wParam == WMSZ_RIGHT);
	bool verticalDrag = (wParam == WMSZ_TOP) || (wParam == WMSZ_BOTTOM);
	if(verticalDrag && !(keepRatio & KEEPY))
	{
		int clientHeight = rect->bottom - rect->top - frameHeight;
		if(clientHeight < minHeight)
			rect->bottom += minHeight - clientHeight;
	}
	else if(horizontalDrag && !(keepRatio & KEEPX))
	{
		int clientWidth = rect->right - rect->left - frameWidth;
		if(clientWidth < minWidth)
			rect->right += minWidth - clientWidth;
	}
	else
	{
		//Apply the ratio stuff

		float ratio1 = ((rect->right  - rect->left - frameWidth ) / (float)minWidth);
		float ratio2 = ((rect->bottom - rect->top  - frameHeight) / (float)minHeight);
		float ratio = std::min(ratio1,ratio2);
		if(keepRatio & FULLSCREEN)
		{
			keepRatio |= WINCLASS::KEEPX | WINCLASS::KEEPY;
			ratio1 = ratio;
			ratio2 = ratio;
		}

		LONG correctedHeight = (LONG)((rect->top  + frameHeight + (minHeight * ratio1)));
		LONG correctedWidth  = (LONG)((rect->left + frameWidth + (minWidth  * ratio2)));

		if(keepRatio & KEEPX)
		{
			if((keepRatio & KEEPY) || (rect->bottom < correctedHeight))
			{
				if(verticalDrag)
					rect->right = correctedWidth;
				else
					rect->bottom = correctedHeight;
			}
		}
		//else
		{
			if((keepRatio & KEEPY) && (rect->right < correctedWidth) || (keepRatio&FULLSCREEN))
			{
				if(horizontalDrag)
					rect->bottom = correctedHeight;
				else
					rect->right = correctedWidth;
			}
		}
	}

	// prevent "pushing" the window across the screen when resizing from the left or top
	if(wParam == WMSZ_LEFT || wParam == WMSZ_TOPLEFT || wParam == WMSZ_BOTTOMLEFT)
	{
		rect->left -= rect->right - prevRight;
		rect->right = prevRight;
	}
	if(wParam == WMSZ_TOP || wParam == WMSZ_TOPLEFT || wParam == WMSZ_TOPRIGHT)
	{
		rect->top -= rect->bottom - prevBottom;
		rect->bottom = prevBottom;
	}

	// windows screws up the window size if the top of the window goes too high above the top of the screen
	if(keepRatio & KEEPY)
	{
		int titleBarHeight = GetSystemMetrics(SM_CYSIZE);
		int topExceeded = -(titleBarHeight + rect->top);
		if(topExceeded > 0)
		{
			rect->top += topExceeded;
			rect->bottom += topExceeded;
		}
	}
}

void WINCLASS::setClientSize(int width, int height)
{
	height += MainWindowToolbar->GetHeight();

	//yep, do it twice, once in case the menu wraps, and once to accomodate that wrap
	for(int i=0;i<2;i++)
	{
		RECT rect;
		SetRect(&rect,0,0,width,height);
		MyAdjustWindowRectEx(&rect,hwnd);
		SetWindowPos(hwnd,0,0,0,rect.right-rect.left,rect.bottom-rect.top,SWP_NOMOVE|SWP_NOZORDER);
	}
}

//========================================================= Thread class
extern DWORD WINAPI ThreadProc(LPVOID lpParameter)
{
	THREADCLASS *tmp = (THREADCLASS *)lpParameter;
	return tmp->ThreadFunc();
}

THREADCLASS::THREADCLASS()
{
	hThread = NULL;
}

THREADCLASS::~THREADCLASS()
{
	closeThread();
}

void THREADCLASS::closeThread()
{
	if (hThread) 
	{
		CloseHandle(hThread);
		hThread = NULL;
	}
}

bool THREADCLASS::createThread()
{
	if (hThread) return false;

	hThread = CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)ThreadProc, this, 0, &threadID);
	if (!hThread) return false;
	//WaitForSingleObject(hThread, INFINITE);
	return true;
}

//========================================================= Tools class
TOOLSCLASS::TOOLSCLASS(HINSTANCE hInst, int IDD, DLGPROC dlgproc)
{
	this->dlgproc = dlgproc;
	hwnd = NULL;
	hInstance = hInst;
	idd=IDD;
	isOpen = false;
	memset(class_name, 0, sizeof(class_name));
	memset(class_name2, 0, sizeof(class_name2));
}

TOOLSCLASS::~TOOLSCLASS()
{
	close();
}

void TOOLSCLASS::Activate()
{
	SetForegroundWindow(hwnd);
}

bool TOOLSCLASS::open(bool useThread)
{
	if(useThread)
	{
		if (!createThread()) return false;
		else return true;
	}

	if(doOpen()) return false;
	else return true;
}

bool TOOLSCLASS::close()
{
	return true;
}

DWORD TOOLSCLASS::doOpen()
{
	GetLastError();
	hwnd = CreateDialog(hInstance, MAKEINTRESOURCE(idd), NULL, (DLGPROC) dlgproc);

	if (!hwnd) 
	{
		LOG("error creating dialog\n");
		return (-2);
	}

	ShowWindow(hwnd, SW_SHOW);
	UpdateWindow(hwnd);
	isOpen = true;

	return 0;
}

void TOOLSCLASS::doClose()
{
	unregClass();
	hwnd = NULL;
	isOpen = false;
}

DWORD TOOLSCLASS::ThreadFunc()
{
	LOG("Start thread\n");


	DWORD ret = doOpen();
	if(ret) return ret;
	
	MSG messages;
	while (GetMessage (&messages, NULL, 0, 0))
	{
		//we should not be using a thread here, because it takes too many programmer resources to do anything asynchronously.
		//but since someone decided to... better put a lock here so that we cant accidentally emulate with NDS_exec while stuff is going on
		Lock lock; //KLUDGE
		TranslateMessage(&messages);
		DispatchMessage(&messages);
	}

	doClose();

	closeThread();
	return 0;
}

void TOOLSCLASS::regClass(LPSTR class_name, WNDPROC wproc, bool SecondReg)
{
	WNDCLASSEX	wc;

	wc.cbSize         = sizeof(wc);
	if (SecondReg)
		strcpy(this->class_name2, class_name);
	else
		strcpy(this->class_name, class_name);

	wc.lpszClassName  = class_name;
	wc.hInstance      = hInstance;
	wc.lpfnWndProc    = wproc;
	wc.hCursor        = LoadCursor (NULL, IDC_ARROW);
	wc.hIcon          = 0;
	wc.lpszMenuName   = 0;
	wc.hbrBackground  = (HBRUSH)GetSysColorBrush(COLOR_BTNFACE);
	wc.style          = 0;
	wc.cbClsExtra     = 0;
	wc.cbWndExtra     = 0;
	wc.hIconSm        = 0;

	RegisterClassEx(&wc);
}

void TOOLSCLASS::unregClass()
{
	if (class_name[0])
	{
		UnregisterClass(class_name, hInstance);
	}
	if (class_name2[0])
	{
		UnregisterClass(class_name2, hInstance);
	}
	memset(class_name, 0, sizeof(class_name));
	memset(class_name2, 0, sizeof(class_name2));
}
