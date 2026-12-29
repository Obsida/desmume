/*
Copyright (C) 2018-2025 DeSmuME team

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

#include "display.h"

#include <mmsystem.h>
#include <windowsx.h>

#include "main.h"
#include "aviout.h"
#include "windriver.h"
#include "winutil.h"
#include "StudioLayout.h"
#include "StudioPaint.h"
#include "movie.h"
#include "saves.h"
#include "throttle.h"

extern int sndvolume; // defined in main.cpp, shared with the Studio bottom bar


DDRAW ddraw;
GLDISPLAY gldisplay;
u32 displayMethod;

Win32GPUEventHandler* WinGPUEvent = NULL;
VideoInfo video;

int gpu_bpp = 18;


int frameskiprate = 0;
int lastskiprate = 0;
int emu_paused = 0;
bool frameAdvance = false;

bool SeparationBorderDrag = true;
int ScreenGapColor = 0xFFFFFF;
/*const u32 gapColors[16] = {
Color::Gray,
Color::Brown,
Color::Red,
Color::Pink,
Color::Orange,
Color::Yellow,
Color::LightGreen,
Color::Lime,
Color::Green,
Color::SeaGreen,
Color::SkyBlue,
Color::Blue,
Color::DarkBlue,
Color::DarkViolet,
Color::Purple,
Color::Fuchsia
};*/

RECT FullScreenRect, MainScreenRect, SubScreenRect, GapRect;
RECT MainScreenSrcRect, SubScreenSrcRect;

bool ForceRatio = true;
bool PadToInteger = false;
float screenSizeRatio = 1.0f;
bool vCenterResizedScr = true;

sthread_t *display_thread = NULL;
volatile bool displayNeedsBufferUpdates = true;
volatile bool display_die = false;
HANDLE display_wakeup_event = INVALID_HANDLE_VALUE;
HANDLE display_done_event = INVALID_HANDLE_VALUE;

int displayPostponeType = 0;
DWORD displayPostponeUntil = ~0;
bool displayNoPostponeNext = false;

DWORD display_invoke_argument = 0;
void(*display_invoke_function)(DWORD) = NULL;
HANDLE display_invoke_ready_event = INVALID_HANDLE_VALUE;
HANDLE display_invoke_done_event = INVALID_HANDLE_VALUE;
DWORD display_invoke_timeout = 500;
CRITICAL_SECTION display_invoke_handler_cs;
static void InvokeOnMainThread(void(*function)(DWORD), DWORD argument);

int scanline_filter_a = 0;
int scanline_filter_b = 2;
int scanline_filter_c = 2;
int scanline_filter_d = 4;

#pragma pack(push,1)
struct pix24
{
	u8 b, g, r;
	FORCEINLINE pix24(u32 s) : b(s & 0xFF), g((s & 0xFF00) >> 8), r((s & 0xFF0000) >> 16) {}
};
struct pix16
{
	u16 c;
	FORCEINLINE pix16(u32 s) : c(((s & 0xF8) >> 3) | ((s & 0xFC00) >> 5) | ((s & 0xF80000) >> 8)) {}
};
struct pix15
{
	u16 c;
	FORCEINLINE pix15(u32 s) : c(((s & 0xF8) >> 3) | ((s & 0xF800) >> 6) | ((s & 0xF80000) >> 9)) {}
};
#pragma pack(pop)

void GetNdsScreenRect(RECT* r)
{
	RECT zero;
	SetRect(&zero, 0, 0, 0, 0);
	if (zero == MainScreenRect) *r = SubScreenRect;
	else if (zero == SubScreenRect || video.layout == 2) *r = MainScreenRect;
	else
	{
		RECT* dstRects[2] = { &MainScreenRect, &SubScreenRect };
		int left = min(dstRects[0]->left, dstRects[1]->left);
		int top = min(dstRects[0]->top, dstRects[1]->top);
		int right = max(dstRects[0]->right, dstRects[1]->right);
		int bottom = max(dstRects[0]->bottom, dstRects[1]->bottom);
		SetRect(r, left, top, right, bottom);
	}
}

struct DisplayLayoutInfo
{
	int vx, vy, vw, vh;
	float widthScale, heightScale;
	int bufferWidth, bufferHeight;
};
//performs aspect ratio letterboxing correction and integer clamping
DisplayLayoutInfo CalculateDisplayLayout(RECT rcClient, bool maintainAspect, bool maintainInteger, int targetWidth, int targetHeight)
{
	DisplayLayoutInfo ret;

	//do maths on the viewport and the native resolution and the user settings to get a display rectangle
	SIZE sz = { rcClient.right - rcClient.left, rcClient.bottom - rcClient.top };

	float widthScale = (float)sz.cx / targetWidth;
	float heightScale = (float)sz.cy / targetHeight;
	if (maintainAspect)
	{
		if (widthScale > heightScale) widthScale = heightScale;
		if (heightScale > widthScale) heightScale = widthScale;
	}
	if (maintainInteger)
	{
		widthScale = floorf(widthScale);
		heightScale = floorf(heightScale);
	}
	ret.vw = (int)(widthScale * targetWidth);
	ret.vh = (int)(heightScale * targetHeight);
	ret.vx = (sz.cx - ret.vw) / 2;
	ret.vy = (sz.cy - ret.vh) / 2;
	ret.widthScale = widthScale;
	ret.heightScale = heightScale;
	ret.bufferWidth = sz.cx;
	ret.bufferHeight = sz.cy;

	return ret;
}
//reformulates CalculateDisplayLayout() into a format more convenient for this purpose
RECT CalculateDisplayLayoutWrapper(RECT rcClient, int targetWidth, int targetHeight, int tbHeight, bool maximized)
{
	bool maintainInteger = !!PadToInteger;
	bool maintainAspect = !!ForceRatio;

	if (maintainInteger) maintainAspect = true;

	//nothing to do here if maintain aspect isnt chosen
	if (!maintainAspect) return rcClient;

	RECT rc = { rcClient.left, rcClient.top + tbHeight, rcClient.right, rcClient.bottom };
	DisplayLayoutInfo dli = CalculateDisplayLayout(rc, maintainAspect, maintainInteger, targetWidth, targetHeight);
	rc.left = rcClient.left + dli.vx;
	rc.top = rcClient.top + dli.vy;
	rc.right = rc.left + dli.vw;
	rc.bottom = rc.top + dli.vh + tbHeight;
	return rc;
}

template<typename T> static void doRotate(u32 *__restrict src, u8 *__restrict dst)
{
	u8 *__restrict buffer = dst;
	int size = video.size();
	int width = video.width;
	int height = video.height;
	int pitch = ddraw.surfDescBack.lPitch;

	switch (video.rotation)
	{
	case 0:
	case 180:
	{
		if (pitch == 1024)
		{
			if (video.rotation == 0)
				if (sizeof(T) == sizeof(u32))
					memcpy(buffer, src, size * sizeof(u32));
				else
					for (int i = 0; i < size; i++)
						((T*)buffer)[i] = src[i];
			else // if(video.rotation==180)
				for (int i = 0, j = size - 1; j >= 0; i++, j--)
					((T*)buffer)[i] = src[j];
		}
		else
		{
			if (video.rotation == 0)
				if (sizeof(T) != sizeof(u32))
					for (int y = 0; y < height; y++)
					{
						for (int x = 0; x < width; x++)
							((T*)buffer)[x] = src[(y * width) + x];

						buffer += pitch;
					}
				else
					for (int y = 0; y < height; y++)
					{
						memcpy(buffer, &src[y * width], width * sizeof(u32));
						buffer += pitch;
					}
			else // if(video.rotation==180)
				for (int y = 0; y < height; y++)
				{
					for (int x = 0; x < width; x++)
						((T*)buffer)[x] = src[height*width - (y * width) - x - 1];

					buffer += pitch;
				}
		}
	}
	break;
	case 90:
	case 270:
	{
		if (video.rotation == 90)
			for (int y = 0; y < width; y++)
			{
				for (int x = 0; x < height; x++)
					((T*)buffer)[x] = src[(((height - 1) - x) * width) + y];

				buffer += pitch;
			}
		else
			for (int y = 0; y < width; y++)
			{
				for (int x = 0; x < height; x++)
					((T*)buffer)[x] = src[((x)* width) + (width - 1) - y];

				buffer += pitch;
			}
	}
	break;
	}
}
static void OGL_DrawTexture(RECT* srcRects, RECT* dstRects)
{
	//don't change the original rects
	RECT sRects[2];
	sRects[0] = RECT(srcRects[0]);
	sRects[1] = RECT(srcRects[1]);

	//use clear+scissor for gap
	if (video.screengap > 0)
	{
		//adjust client rect into scissor rect (0,0 at bottomleft)
		glScissor(dstRects[2].left, dstRects[2].bottom, dstRects[2].right - dstRects[2].left, dstRects[2].top - dstRects[2].bottom);

		u32 color_rev = (u32)ScreenGapColor;
		int r = (color_rev >> 0) & 0xFF;
		int g = (color_rev >> 8) & 0xFF;
		int b = (color_rev >> 16) & 0xFF;
		glClearColor(r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
		glEnable(GL_SCISSOR_TEST);
		glClear(GL_COLOR_BUFFER_BIT);
		glDisable(GL_SCISSOR_TEST);
	}

	//draw two screens
	glBegin(GL_QUADS);
	for (int i = 0; i<2; i++)
	{
		//none of this makes any goddamn sense. dont even try.
		int idx = i;
		int ofs = 0;
		switch (video.rotation)
		{
		case 0:
			break;
		case 90:
			ofs = 3;
			idx = 1 - i;
			std::swap(sRects[idx].right, sRects[idx].bottom);
			std::swap(sRects[idx].left, sRects[idx].top);
			break;
		case 180:
			idx = 1 - i;
			ofs = 2;
			break;
		case 270:
			std::swap(sRects[idx].right, sRects[idx].bottom);
			std::swap(sRects[idx].left, sRects[idx].top);
			ofs = 1;
			break;
		}
		float u1 = sRects[idx].left / (float)video.width;
		float u2 = sRects[idx].right / (float)video.width;
		float v1 = sRects[idx].top / (float)video.height;
		float v2 = sRects[idx].bottom / (float)video.height;
		float u[] = { u1,u2,u2,u1 };
		float v[] = { v1,v1,v2,v2 };

		glTexCoord2f(u[(ofs + 0) % 4], v[(ofs + 0) % 4]);
		glVertex2i(dstRects[i].left, dstRects[i].top);

		glTexCoord2f(u[(ofs + 1) % 4], v[(ofs + 1) % 4]);
		glVertex2i(dstRects[i].right, dstRects[i].top);

		glTexCoord2f(u[(ofs + 2) % 4], v[(ofs + 2) % 4]);
		glVertex2i(dstRects[i].right, dstRects[i].bottom);

		glTexCoord2f(u[(ofs + 3) % 4], v[(ofs + 3) % 4]);
		glVertex2i(dstRects[i].left, dstRects[i].bottom);
	}
	glEnd();
}
int g_studioHoverBar = 0;
int g_studioHoverSlot = -1;
volatile LONG g_studioFsHudVisible = FALSE;
static volatile LONG g_studioShellDirty = TRUE;

void InvalidateStudioShell()
{
	InterlockedExchange(&g_studioShellDirty, TRUE);
}

static void StudioClientRects(HWND hwnd, RECT& client, RECT& main, RECT& sub)
{
	GetClientRect(hwnd, &client);
	if (MainWindowToolbar)
		client.top = min(client.bottom, client.top + MainWindowToolbar->GetHeight());
	main = MainScreenRect;
	sub = SubScreenRect;
	ScreenToClient(hwnd, (LPPOINT)&main.left);
	ScreenToClient(hwnd, (LPPOINT)&main.right);
	if (!IsRectEmpty(&sub))
	{
		ScreenToClient(hwnd, (LPPOINT)&sub.left);
		ScreenToClient(hwnd, (LPPOINT)&sub.right);
	}
}

namespace StudioLayout
{
	int WorkspaceWidth(int width)
	{
		int full=width-(width<680?16:48);
		if(video.layout!=1 || !romloaded || IsRectEmpty(&SubScreenRect)) return Min(1152,full);
		const int span=Max(MainScreenRect.right,SubScreenRect.right)-Min(MainScreenRect.left,SubScreenRect.left);
		return Min(full,Max(750,span));
	}
}

namespace
{
	using namespace StudioPaint;
	// Each small panel is rasterized once per state change. Both presenters use the same
	// pixels. Never allocate a texture the size of the monitor or read back game pixels.
	struct Layer
	{
		RECT rect;
		void* bits;
		HDC dc;
		HBITMAP bitmap;
		HGDIOBJ old;
		Layer() : rect(),bits(NULL),dc(CreateCompatibleDC(NULL)),bitmap(NULL),old(NULL) {}
		~Layer() { clear(); DeleteDC(dc); }
		void clear()
		{
			if(bitmap) { SelectObject(dc,old); DeleteObject(bitmap); }
			bitmap=NULL; bits=NULL;
			SetRectEmpty(&rect);
		}
		bool begin(RECT r,COLORREF bg)
		{
			if(!dc || IsRectEmpty(&r)) { clear(); return false; }
			if(Width(rect)!=Width(r)||Height(rect)!=Height(r))
			{
				clear();
				BITMAPINFO bi={};
				bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
				bi.bmiHeader.biWidth=Width(r); bi.bmiHeader.biHeight=Height(r);
				bi.bmiHeader.biPlanes=1; bi.bmiHeader.biBitCount=32;
				bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,NULL,0);
				if(!bitmap) return false;
				old=SelectObject(dc,bitmap);
			}
			rect=r;
			SetViewportOrgEx(dc,-r.left,-r.top,NULL);
			Solid(dc,r,bg);
			return true;
		}
		void show(HDC target) const
		{
			if(!bitmap) return;
			if(target)
				BitBlt(target,rect.left,rect.top,Width(rect),Height(rect),dc,rect.left,rect.top,SRCCOPY);
			else
			{
				glRasterPos2i(rect.left,rect.bottom);
				glDrawPixels(Width(rect),Height(rect),GL_BGRA,GL_UNSIGNED_BYTE,bits);
			}
		}
	};
	struct ShellKey
	{
		RECT client,main,sub;
		int theme,layout,details,hover,slot,volume,active,rate,backend,fps,seconds;
		bool playing,loaded,dock,floating,fast,left,black;
		savestates_t saved[3];
	};
	struct Shell
	{
		ShellKey last = {};
		Layer controls,status,slots,session,empty;

		void transport(const ShellKey& k, const Palette& p)
		{
			BarGeometry g;
			BottomBarGeometry(k.client,g,k.floating);
			if(k.dock && status.begin(g.status,p.sidebar))
			{
				HDC dc=status.dc;
				RECT s=g.status;
				Solid(dc,Box(s.left,s.top,Width(s),1),p.edge);
				wchar_t text[64];
				swprintf_s(text,L"%d FPS",k.playing?k.fps:0);
				Icon(dc,Box(18,s.top,22,36),0xE9D9,p.accent,16);
				Label(dc,Box(46,s.top,66,36),text,p.accent,13,FW_SEMIBOLD);
				swprintf_s(text,L"%d%%",k.rate);
				Label(dc,Box(118,s.top,65,36),k.fast?L"Турбо":text,p.muted,13);
				Label(dc,Box(192,s.top,98,36),k.backend==DISPMETHOD_OPENGL?L"OpenGL":L"DirectDraw",p.muted,13);
				if(Width(s)>600) Label(dc,Box(300,s.top,120,36),L"256 × 192",p.muted,13);
				RECT keys=g.item[BarHitKeys];
				if(!IsRectEmpty(&keys))
				{
					Icon(dc,Box(keys.left,keys.top,25,36),0xE765,p.muted,17);
					keys.left+=33;
					Label(dc,keys,L"Горячие клавиши",k.hover==BarHitKeys?p.accent:p.muted,13);
				}
			}
			else status.clear();
			if(!(k.floating||k.dock) || (!k.loaded && !k.floating)) { controls.clear(); return; }
			if(!controls.begin(g.controls,p.bg)) return;
			HDC dc=controls.dc;
			Card(dc,g.controls,p.panel,p.edge,k.floating?16:13);
			const COLORREF ink=BlendColor(p.text,p.muted,1,3);
			const int cy=MidY(g.controls);
			for(int i=BarHitPlay;i<=BarHitFullscreen;i++)
			{
				const RECT r=g.item[i];
				if(IsRectEmpty(&r)) continue;
				const bool hot=i==k.hover;
				const COLORREF c=hot?p.accent:ink;
				if(hot && i!=BarHitVolume) Card(dc,r,p.raised,p.raised);
				switch(i)
				{
					case BarHitPlay:
						Card(dc,r,hot?BlendColor(p.accent,p.text,1,5):p.accent,p.accent,10);
						if(k.playing)
						{
							Card(dc,Box(r.left+13,cy-8,5,16),p.accentDark,p.accentDark,2);
							Card(dc,Box(r.left+22,cy-8,5,16),p.accentDark,p.accentDark,2);
						}
						else Icon(dc,r,0xE768,p.accentDark,18);
						break;
					case BarHitStep: Icon(dc,r,0xE893,c,18); break;
					case BarHitReset: Icon(dc,r,0xE72C,c,17); break;
					case BarHitSwap: Icon(dc,r,0xE8AB,c,18); break;
					case BarHitSettings: Icon(dc,r,0xE713,c,18); break;
					case BarHitFullscreen: Icon(dc,r,k.floating?0xE73F:0xE740,c,18); break;
					case BarHitSpeed:
					{
						wchar_t speed[32]; swprintf_s(speed,L"%.3g×",k.rate/100.0);
						if(!g.compact) Icon(dc,Box(r.left+4,r.top,24,40),0xEB9D,c,17);
						Label(dc,r,k.fast?L"FF":speed,k.fast?p.accent:c,14,FW_SEMIBOLD,DT_CENTER);
						Icon(dc,Box(r.right-20,r.top,18,40),0xE70D,p.muted,10);
						break;
					}
					case BarHitMute:
						if(!g.compact) Solid(dc,Box(r.left-10,cy-12,1,24),p.slotBorder);
						Icon(dc,r,k.volume?0xE995:0xE74F,c,19);
						break;
					case BarHitVolume:
					{
						const RECT m=g.volMeter;
						const int x=m.left+Width(m)*k.volume/100;
						Card(dc,m,p.slotBorder,p.slotBorder,3);
						Card(dc,Box(m.left,m.top,x-m.left,5),p.accent,p.accent,3);
						Card(dc,Box(x-7,cy-7,14,14),p.accent,p.accent,7);
						wchar_t pct[12]; swprintf_s(pct,L"%d%%",k.volume);
						Label(dc,Box(m.right+12,cy-20,42,40),pct,p.muted,13);
						break;
					}
					case BarHitLayout:
					{
						const wchar_t* name=k.layout==0?L"По вертикали":k.layout==2?L"Один":screenSizeRatio==1.0f?L"Рядом":L"Studio";
						Icon(dc,Box(r.left+4,r.top,25,40),0xE8A1,c,17);
						if(!g.compact)
						{
							Label(dc,Box(r.left+30,r.top,84,40),name,c,13,FW_SEMIBOLD,DT_CENTER);
							Icon(dc,Box(r.right-19,r.top,16,40),0xE70D,p.muted,10);
							Solid(dc,Box(r.right+3,cy-12,1,24),p.slotBorder);
						}
						break;
					}
				}
			}
		}
		void side(const ShellKey& k,const Palette& p)
		{
			RECT r=SlotsArea(k.main,k.sub);
			if(!k.loaded || !k.dock || k.layout!=1 || IsRectEmpty(&k.sub) || !HasSlots(r))
			{ slots.clear(); session.clear(); return; }
			RECT top={r.left,k.main.top,r.right,k.sub.top-14};
			if(Height(top)>=50 && session.begin(top,p.bg))
			{
				Card(session.dc,top,p.panel,p.edge,10);
				wchar_t time[32];
				swprintf_s(time,L"%02d:%02d:%02d",k.seconds/3600,k.seconds/60%60,k.seconds%60);
				InflateRect(&top,-14,-8);
				const int y=top.top;
				Label(session.dc,Box(top.left,y,70,30),L"Сессия",p.text,14);
				Label(session.dc,Box(top.right-92,y,92,30),time,p.accent,17,FW_SEMIBOLD,DT_RIGHT);
				if(Height(top)>51)
					for(int x=top.left;x<top.right-2;x+=6)
					{
						int h=3+int((Height(top)-36)*fabs(sin(x*.07)*cos(x*.021)));
						Solid(session.dc,Box(x,(top.bottom+y+32-h)/2,3,h),BlendColor(p.panel,p.accent,2,3));
					}
			}
			else session.clear();
			if(!slots.begin(r,p.bg))return;
			HDC dc=slots.dc;
			const bool rows=Height(r)>=170;
			const bool wide=Width(r)>275;
			if(wide) Icon(dc,Box(r.left,r.top,20,28),0xE74E,p.muted,16);
			Label(dc,Box(r.left+(wide?27:0),r.top,Width(r)-(wide?120:90),28),
				wide?L"Быстрые сохранения":L"Сохранения",p.text,wide?15:13,FW_SEMIBOLD);
			Label(dc,Box(r.right-92,r.top,92,28),L"Все слоты  ›",k.slot==3?p.text:p.accent,13,FW_SEMIBOLD,DT_RIGHT);
			for(int i=0;i<3;i++)
			{
				RECT slot=Slot(r,i);
				const bool has=k.saved[i].exists;
				Card(dc,slot,i==k.slot?p.raised:p.panel,i==k.slot?p.accent:p.edge,9);
				wchar_t label[32]; swprintf_s(label,L"Слот %02d",i+1);
				if(!rows)
				{
					Label(dc,slot,Width(slot)<64?label+5:label,has?p.accent:p.text,13,FW_SEMIBOLD,DT_CENTER);
					continue;
				}
				int x=slot.left+12;
				const int y=MidY(slot);
				if(Width(slot)>195)
				{
					int h=Min(50,Height(slot)-12);
					RECT image=Box(x,y-h/2,h*4/3,h);
					Card(dc,image,has?p.selected:p.raised,has?p.slotBorder:p.edge,6);
					Icon(dc,image,has?0xE74E:0xE710,has?p.accent:p.muted,15);
					x=image.right+13;
				}
				Label(dc,Box(x,y-19,slot.right-x-35,20),label,p.text,14,FW_SEMIBOLD);
				wchar_t date[48]={};
				if(has) MultiByteToWideChar(CP_ACP,0,k.saved[i].date,-1,date,48);
				Label(dc,Box(x,y+1,slot.right-x-35,19),has?date:L"Пусто",p.muted,12);
				Icon(dc,Box(slot.right-36,y-14,28,28),has?0xE8DA:0xE74E,i==k.slot?p.accent:p.muted,16);
			}
		}
		void welcome(const ShellKey& k,const Palette& p)
		{
			if(k.loaded){ empty.clear(); return; }
			RECT area=Box(k.client.left,MidY(k.client)-108,Width(k.client),216);
			if(!empty.begin(area,p.bg)) return;
			Icon(empty.dc,Box(area.left,area.top,Width(area),70),0xE7FC,p.accent,56);
			Label(empty.dc,Box(area.left,area.top+74,Width(area),38),L"Откройте игру",p.text,24,FW_SEMIBOLD,DT_CENTER);
			Label(empty.dc,Box(area.left,area.top+114,Width(area),32),L"Перетащите файл .nds сюда или выберите его на компьютере",p.muted,14,FW_NORMAL,DT_CENTER);
			ButtonFace(empty.dc,EmptyAction(k.client,false),p,L"Открыть ROM",0xE8B7,k.hover==BarHitOpen,true);
			ButtonFace(empty.dc,EmptyAction(k.client,true),p,L"Демосцена",0xE768,k.hover==BarHitDemo);
		}
		bool prepare(HWND hwnd,RECT client,RECT main,RECT sub,bool force)
		{
			ShellKey k={};
			k.client=client; k.main=main; k.sub=sub; k.theme=video.studioTheme;
			k.layout=video.layout; k.details=video.studioChromeDetails;
			k.hover=g_studioHoverBar; k.slot=g_studioHoverSlot;
			k.volume=sndvolume; k.active=lastSaveState;
			k.loaded=romloaded!=0; k.playing=k.loaded&&execute&&!emu_paused;
			k.rate=StudioSpeedPercent(); k.fast=FastForward!=0;
			const bool windowed=BottomBarActive(hwnd);
			k.black=!windowed && video.studioBlack;
			k.dock=video.studioBar && windowed;
			k.floating=false; // Fullscreen controls are composited by the window manager.
			k.left=video.studioSubLeft!=0; k.backend=displayMethod;
			k.fps=k.dock ? Hud.fps : 0;
			if(k.sub.top-k.main.top>55) k.seconds=(int)(currFrameCounter/60);
			memcpy(k.saved,savestates+1,sizeof(k.saved));
			if(!force&&!memcmp(&k,&last,sizeof(k)))return false;
			last=k;
			Palette p=GetPalette(k.theme);
			if(k.black) p.bg=0;
			transport(k,p); side(k,p); welcome(k,p);
			GdiFlush();
			return true;
		}
		void draw(HDC target)
		{
			const Palette p=GetPalette(last.theme);
			if(target)
			{
				SaveDC(target);
				if(last.loaded)
				{
					const RECT lcds[]={last.main,last.sub};
					for(int i=0;i<2;i++) if(!IsRectEmpty(&lcds[i]))
						ExcludeClipRect(target,lcds[i].left,lcds[i].top,lcds[i].right,lcds[i].bottom);
				}
				// Clear only uncovered background. Never briefly erase a cached panel.
				const Layer* panels[]={&empty,&session,&slots,&controls,&status};
				for(const Layer* panel : panels)
				{
					const RECT& r=panel->rect;
					if(panel->bitmap) ExcludeClipRect(target,r.left,r.top,r.right,r.bottom);
				}
				Solid(target,last.client,last.black?0:p.bg);
				RestoreDC(target,-1);
			}
			empty.show(target); session.show(target); slots.show(target);
			if(last.dock) controls.show(target);
			if(last.dock) status.show(target);
		}
	};
	Shell& DisplayShell() { static Shell shell; return shell; }
}
static void OGL_DrawStudio(HWND hwnd,const RECT& client,const RECT& main,const RECT& sub)
{
	glDisable(GL_TEXTURE_2D);
	Shell& s=DisplayShell();
	s.prepare(hwnd,client,main,sub,InterlockedExchange(&g_studioShellDirty, FALSE) != 0);
	s.draw(NULL);
}
void PaintStudioShellGdi(HWND hwnd,HDC dc)
{
	RECT client,main,sub;
	StudioClientRects(hwnd,client,main,sub);
	if(IsRectEmpty(&client)) return;
	// WM_PAINT runs on the UI thread, never borrow the presenter's bitmap cache.
	Shell shell;
	shell.prepare(hwnd,client,main,sub,true);
	shell.draw(dc);
}
static void DD_DrawStudio(HWND hwnd)
{
	RECT client,main,sub;
	StudioClientRects(hwnd,client,main,sub);
	Shell& s=DisplayShell();
	if(!s.prepare(hwnd,client,main,sub,InterlockedExchange(&g_studioShellDirty, FALSE) != 0)) return;
	HDC dc=GetDC(hwnd);
	if(!dc)return;
	s.draw(dc);
	ReleaseDC(hwnd,dc);
}
// A click-through layered window lets DWM composite the same antialiased HUD
// over both presenters, without exposing intermediate DirectDraw blits.
void PresentStudioHud(HWND owner, BYTE opacity)
{
	static HWND overlay=NULL;
	static Layer layer;
	static ShellKey previous={};
	static POINT position={};
	static BYTE alpha=0;
	if (!opacity || IsIconic(owner))
	{
		if(alpha && IsWindow(overlay)) ShowWindow(overlay,SW_HIDE);
		alpha=0;
		return;
	}
	if(!IsWindow(overlay))
	{
		overlay=CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
			L"STATIC",L"",WS_POPUP,0,0,0,0,owner,NULL,GetModuleHandle(NULL),NULL);
		if(!overlay) return;
	}
	ShellKey k={};
	GetClientRect(owner,&k.client);
	k.floating=true; k.loaded=romloaded; k.playing=romloaded && execute && !emu_paused;
	k.theme=video.studioTheme; k.layout=video.layout; k.hover=g_studioHoverBar;
	k.volume=sndvolume; k.rate=StudioSpeedPercent(); k.fast=FastForward!=0;
	k.details=screenSizeRatio==1.0f;
	BarGeometry geo;
	BottomBarGeometry(k.client,geo,true);
	RECT r=geo.controls;
	POINT dest={r.left,r.top};
	ClientToScreen(owner,&dest);
	const bool redraw=!layer.bitmap || memcmp(&previous,&k,sizeof(k))!=0;
	if(!redraw && opacity==alpha && dest.x==position.x && dest.y==position.y) return;
	SIZE sz={Width(r),Height(r)};
	if(redraw)
	{
		const Palette p=GetPalette(k.theme);
		Shell shell;
		shell.transport(k,p);
		if(!shell.controls.bitmap || !layer.begin(Box(0,0,sz.cx,sz.cy),p.panel)) return;
		BitBlt(layer.dc,0,0,sz.cx,sz.cy,shell.controls.dc,r.left,r.top,SRCCOPY);
		GdiFlush();
		// DWM expects premultiplied alpha. Use the same corner coverage as the docked bar.
		DWORD* px=(DWORD*)layer.bits;
		const int diameter=Min(32,Min(sz.cx,sz.cy));
		for(int y=0;y<sz.cy;++y)
		for(int x=0;x<sz.cx;++x)
		{
			DWORD& c=px[y*sz.cx+x];
			int dx=Min(x,sz.cx-1-x),dy=Min(y,sz.cy-1-y);
			if(dx*2<diameter && dy*2<diameter)
				c=CornerPixel(dx,dy,diameter,p.panel,p.edge);
			else c|=0xFF000000;
		}
		previous=k;
	}
	POINT src={0,0};
	BLENDFUNCTION blend={AC_SRC_OVER,0,opacity,AC_SRC_ALPHA};
	if(UpdateLayeredWindow(overlay,NULL,&dest,&sz,layer.dc,&src,0,&blend,ULW_ALPHA))
	{
		if(!alpha) ShowWindow(overlay,SW_SHOWNOACTIVATE);
		position=dest; alpha=opacity;
	}
}

static void OGL_DoDisplay(NDSColorFormat colorFormat, int videoWidth, int videoHeight, bool useSecondaryVideoBuffer, u8 bufferIndex, void* srcFramebuffer, u32* srcHUD)
{
	if (!gldisplay.begin(MainWindow->getHWnd())) return;

	RECT rc;
	HWND hwnd = MainWindow->getHWnd();
	GetClientRect(hwnd, &rc);
	int windowWidth  = rc.right  - rc.left;
	int windowHeight = rc.bottom - rc.top;

	glViewport(0, 0, windowWidth, windowHeight);

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0.0f, (float)windowWidth, (float)windowHeight, 0.0f, -100.0f, 100.0f);

	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	//clear entire area, for cases where the screen is maximized
	StudioLayout::Palette clearPal = StudioLayout::GetPalette(video.studioTheme);
	if(video.studioBlack && !StudioLayout::BottomBarActive(hwnd)) clearPal.bg=0;
	glClearColor(GetRValue(clearPal.bg) / 255.0f, GetGValue(clearPal.bg) / 255.0f, GetBValue(clearPal.bg) / 255.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	RECT studioClient, studioMain, studioSub;
	StudioClientRects(hwnd, studioClient, studioMain, studioSub);
	OGL_DrawStudio(hwnd, studioClient, studioMain, studioSub);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	// get dest and src rects
	RECT dr[] = { MainScreenRect, SubScreenRect, GapRect };
	for (int i = 0; i<2; i++) //dont change gap rect, for some reason
	{
		ScreenToClient(hwnd, (LPPOINT)&dr[i].left);
		ScreenToClient(hwnd, (LPPOINT)&dr[i].right);
	}
	dr[2].bottom = windowHeight - dr[2].bottom;
	dr[2].top    = windowHeight - dr[2].top;

	RECT srcRects[2];
	const bool isMainGPUFirst = (GPU->GetDisplayInfo().engineID[NDSDisplayID_Main] == GPUEngineID_Main);

	if (video.swap == 0)
	{
		srcRects[0] = MainScreenSrcRect;
		srcRects[1] = SubScreenSrcRect;
		if (osd) osd->swapScreens = false;
	}
	else if (video.swap == 1)
	{
		srcRects[0] = SubScreenSrcRect;
		srcRects[1] = MainScreenSrcRect;
		if (osd) osd->swapScreens = true;
	}
	else if (video.swap == 2)
	{
		srcRects[0] = (!isMainGPUFirst) ? SubScreenSrcRect : MainScreenSrcRect;
		srcRects[1] = (!isMainGPUFirst) ? MainScreenSrcRect : SubScreenSrcRect;
		if (osd) osd->swapScreens = !isMainGPUFirst;
	}
	else if (video.swap == 3)
	{
		srcRects[0] = (!isMainGPUFirst) ? MainScreenSrcRect : SubScreenSrcRect;
		srcRects[1] = (!isMainGPUFirst) ? SubScreenSrcRect : MainScreenSrcRect;
		if (osd) osd->swapScreens = isMainGPUFirst;
	}

	//printf("%d,%d %dx%d  -- %d,%d %dx%d\n",
	//	srcRects[0].left,srcRects[0].top, srcRects[0].right-srcRects[0].left, srcRects[0].bottom-srcRects[0].top,
	//	srcRects[1].left,srcRects[1].top, srcRects[1].right-srcRects[1].left, srcRects[1].bottom-srcRects[1].top
	//	);

	glEnable(GL_TEXTURE_2D);
	gldisplay.applyOutputFilterOGL();

	if (!useSecondaryVideoBuffer)
	{
		WinGPUEvent->VideoFetchLock();
	}

	glBindTexture(GL_TEXTURE_2D, gldisplay.getTexVideoID(bufferIndex));
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)videoWidth, (GLsizei)videoHeight, (useSecondaryVideoBuffer) ? GL_BGRA : GL_RGBA, (colorFormat == NDSColorFormat_BGR555_Rev) ? GL_UNSIGNED_SHORT_1_5_5_5_REV : GL_UNSIGNED_INT_8_8_8_8_REV, srcFramebuffer);

	if (!useSecondaryVideoBuffer)
	{
		WinGPUEvent->VideoFetchUnlock();
	}

	// draw DS display (skip when no game is loaded so the shell background stays visible)
	if (romloaded) OGL_DrawTexture(srcRects, dr);

	// draw HUD
	if (srcHUD != NULL)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glEnable(GL_BLEND);

		glBindTexture(GL_TEXTURE_2D, gldisplay.getTexHudID(bufferIndex));
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, GPU_FRAMEBUFFER_NATIVE_WIDTH, GPU_FRAMEBUFFER_NATIVE_HEIGHT * 2, GL_BGRA, GL_UNSIGNED_BYTE, srcHUD);

		OGL_DrawTexture(srcRects, dr);
		glDisable(GL_BLEND);
	}


	gldisplay.showPage();

	gldisplay.end();
}

static void DD_DoDisplay(u32* srcFramebuffer, int videoWidth, int videoHeight)
{
	if ( (ddraw.surfDescBack.dwWidth != videoWidth) || (ddraw.surfDescBack.dwHeight != videoHeight) )
		ddraw.createBackSurface(videoWidth, videoHeight);

	if (!ddraw.lock()) return;
	char* buffer = (char*)ddraw.surfDescBack.lpSurface;

	switch (ddraw.surfDescBack.ddpfPixelFormat.dwRGBBitCount)
	{
	case 32:
		doRotate<u32>(srcFramebuffer, (u8*)ddraw.surfDescBack.lpSurface);
		break;
	case 24:
		doRotate<pix24>(srcFramebuffer, (u8*)ddraw.surfDescBack.lpSurface);
		break;
	case 16:
		if (ddraw.surfDescBack.ddpfPixelFormat.dwGBitMask != 0x3E0)
			doRotate<pix16>(srcFramebuffer, (u8*)ddraw.surfDescBack.lpSurface);
		else
			doRotate<pix15>(srcFramebuffer, (u8*)ddraw.surfDescBack.lpSurface);
		break;
	case 0:
		break;
	default:
		INFO("Unsupported color depth: %i bpp\n", ddraw.surfDescBack.ddpfPixelFormat.dwRGBBitCount);
		//emu_halt();
		break;
	}
	if (!ddraw.unlock()) return;

	RECT* dstRects[2] = { &MainScreenRect, &SubScreenRect };
	RECT* srcRects[2];
	const bool isMainGPUFirst = (GPU->GetDisplayInfo().engineID[NDSDisplayID_Main] == GPUEngineID_Main);

	if (video.swap == 0)
	{
		srcRects[0] = &MainScreenSrcRect;
		srcRects[1] = &SubScreenSrcRect;
		if (osd) osd->swapScreens = false;
	}
	else if (video.swap == 1)
	{
		srcRects[0] = &SubScreenSrcRect;
		srcRects[1] = &MainScreenSrcRect;
		if (osd) osd->swapScreens = true;
	}
	else if (video.swap == 2)
	{
		srcRects[0] = (!isMainGPUFirst) ? &SubScreenSrcRect : &MainScreenSrcRect;
		srcRects[1] = (!isMainGPUFirst) ? &MainScreenSrcRect : &SubScreenSrcRect;
		if (osd) osd->swapScreens = !isMainGPUFirst;
	}
	else if (video.swap == 3)
	{
		srcRects[0] = (!isMainGPUFirst) ? &MainScreenSrcRect : &SubScreenSrcRect;
		srcRects[1] = (!isMainGPUFirst) ? &SubScreenSrcRect : &MainScreenSrcRect;
		if (osd) osd->swapScreens = isMainGPUFirst;
	}

	HWND hwnd = MainWindow->getHWnd();
	if (!ddraw.OK()) return;
	DD_DrawStudio(hwnd);


	for (int i = 0; i < 2 && romloaded; i++)
	{
		if (i && video.layout == 2)
			break;

		if (!ddraw.blt(dstRects[i], srcRects[i])) return;
	}

	if (video.layout == 0 && video.screengap > 0)
	{
		HDC dc=GetDC(hwnd);
		Solid(dc, GapRect, (COLORREF)ScreenGapColor);
		ReleaseDC(hwnd,dc);
	}

}

void displayThread(void *arg)
{
	do
	{
		DWORD waitTime = ( (emu_paused || !execute || !romloaded) && HudNeedsDrawStateSlots() ) ? 16 : INFINITE;
		WaitForSingleObject(display_wakeup_event, waitTime);

		if (display_die)
		{
			break;
		}

		DoDisplay();
		SetEvent(display_done_event);
	} while (!display_die);
}

static void DoDisplay_DrawHud()
{
	osd->update();
	DrawHUD();
	osd->clear();
}

void Display()
{
	if (CommonSettings.single_core())
	{
		DoDisplay();
	}
	else
	{
		if (display_thread == NULL)
		{
			display_thread = sthread_create(&displayThread, nullptr);
		}

		WaitForSingleObject(display_done_event, WIN32_MAX_FRAME_WAIT_TIME);
		SetEvent(display_wakeup_event);
	}
}

//does a single display work unit. only to be used from the display thread
void DoDisplay()
{
	const NDSDisplayInfo& dispInfo = GPU->GetDisplayInfo();
	video.srcBuffer = (u8*)dispInfo.masterCustomBuffer;
	video.srcBufferSize = dispInfo.customWidth * dispInfo.customHeight * dispInfo.pixelBytes * 2;

	const bool isRunningDirectDraw = (displayMethod == DISPMETHOD_DDRAW_HW) || (displayMethod == DISPMETHOD_DDRAW_SW);
	const bool needsVideoFiltering = (video.currentfilter != video.NONE);
	const bool needsBacklightApply = (dispInfo.backlightIntensity[NDSDisplayID_Main] < 1.0f) || (dispInfo.backlightIntensity[NDSDisplayID_Touch] < 1.0f);

	const bool needsHUDDrawing = (
		CommonSettings.hud.ShowInputDisplay ||
		CommonSettings.hud.ShowGraphicalInputDisplay ||
		CommonSettings.hud.FpsDisplay ||
		CommonSettings.hud.FrameCounterDisplay ||
		CommonSettings.hud.ShowLagFrameCounter ||
		CommonSettings.hud.ShowMicrophone ||
		CommonSettings.hud.ShowRTC ||
		HudEditorMode ||
		HudNeedsDrawStateSlots() ||
		AnyLuaActive()
	);

	bool useSecondaryVideoBuffer = false;

	if (displayPostponeType && !displayNoPostponeNext && (displayPostponeType < 0 || timeGetTime() < displayPostponeUntil))
		return;
	displayNoPostponeNext = false;

	if (displayNeedsBufferUpdates)
	{
		video.ResizeBuffers();

		if (!isRunningDirectDraw)
		{
			if ( gldisplay.begin(MainWindow->getHWnd()) )
			{
				gldisplay.initVideoTexture(dispInfo.colorFormat, video.width, video.height);
				gldisplay.end();
			}
		}

		displayNeedsBufferUpdates = false;
	}

	if (isRunningDirectDraw || needsVideoFiltering || needsBacklightApply)
	{
		//we have to do a copy here because we're about to draw the OSD onto it. bummer.
		WinGPUEvent->VideoFetchLock();

		if (dispInfo.colorFormat == NDSColorFormat_BGR555_Rev)
			ColorspaceConvertBuffer555xTo8888Opaque<true, false, BESwapNone>((u16*)video.srcBuffer, video.buffer, video.srcBufferSize / sizeof(u16));
		else
			ColorspaceConvertBuffer888xTo8888Opaque<true, false>((u32*)video.srcBuffer, video.buffer, video.srcBufferSize / sizeof(u32));

		WinGPUEvent->VideoFetchUnlock();

		//some games use the backlight for fading effects
		const size_t pixCount = video.prefilterWidth * video.prefilterHeight / 2;
		ColorspaceApplyIntensityToBuffer32<false, false>(video.buffer, pixCount, dispInfo.backlightIntensity[NDSDisplayID_Main]);
		ColorspaceApplyIntensityToBuffer32<false, false>(video.buffer + pixCount, pixCount, dispInfo.backlightIntensity[NDSDisplayID_Touch]);

		useSecondaryVideoBuffer = true;
	}

	aggDraw.hud->clear();

	if (needsHUDDrawing)
	{
		if (AnyLuaActive())
		{
			if (sthread_isself(display_thread))
			{
				InvokeOnMainThread((void(*)(DWORD))
				CallRegisteredLuaFunctions, LUACALL_AFTEREMULATIONGUI);
			}
			else
			{
				CallRegisteredLuaFunctions(LUACALL_AFTEREMULATIONGUI);
			}
		}

		// draw hud
		DoDisplay_DrawHud();

		// DirectDraw doesn't support alpha blending, so we must scale and overlay the HUD ourselves.
		if (isRunningDirectDraw)
		{
			T_AGG_RGBA target((u8*)video.buffer, video.prefilterWidth, video.prefilterHeight, video.prefilterWidth * sizeof(u32));
			target.transformImage(aggDraw.hud->image<T_AGG_PF_RGBA>(), 0, 0, video.prefilterWidth, video.prefilterHeight);
		}
	}

	//apply user's filter
	if (needsVideoFiltering)
	{
		video.filter();
	}

	if (isRunningDirectDraw)
	{
		gldisplay.kill();

		u32* srcFramebuffer = (needsVideoFiltering) ? (u32*)video.filteredbuffer : (u32*)video.buffer;
		DD_DoDisplay(srcFramebuffer, video.rotatedwidth(), video.rotatedheight());
	}
	else
	{
		u32* srcHUD = (needsHUDDrawing) ? (u32*)aggDraw.hud->buf().buf() : NULL;

		if (useSecondaryVideoBuffer)
		{
			void* srcFramebuffer = (needsVideoFiltering) ? video.filteredbuffer : video.buffer;
			OGL_DoDisplay(NDSColorFormat_BGR888_Rev, video.width, video.height, true, dispInfo.bufferIndex, srcFramebuffer, srcHUD);
		}
		else
		{
			OGL_DoDisplay(dispInfo.colorFormat, dispInfo.customWidth, dispInfo.customHeight * 2, false, dispInfo.bufferIndex, dispInfo.masterCustomBuffer, srcHUD);
		}
	}
}

void KillDisplay()
{
	display_die = true;
	SetEvent(display_wakeup_event);
	if (display_thread)
		sthread_join(display_thread);
}

void SetDisplayNeedsBufferUpdates()
{
	displayNeedsBufferUpdates = true;
}

void UpdateScreenRects()
{
	if (video.layout == 1)
	{
		// Main screen
		MainScreenSrcRect.left = 0;
		MainScreenSrcRect.top = 0;
		MainScreenSrcRect.right = video.width;
		MainScreenSrcRect.bottom = video.height / 2;

		// Sub screen
		SubScreenSrcRect.left = 0;
		SubScreenSrcRect.top = video.height / 2;
		SubScreenSrcRect.right = video.width;
		SubScreenSrcRect.bottom = video.height;
	}
	else if (video.layout == 2)
	{
		// Main screen
		MainScreenSrcRect.left = 0;
		MainScreenSrcRect.top = 0;
		MainScreenSrcRect.right = video.width;
		MainScreenSrcRect.bottom = video.height / 2;

		// Sub screen
		SubScreenSrcRect.left = 0;
		SubScreenSrcRect.top = video.height / 2;
		SubScreenSrcRect.right = video.width;
		SubScreenSrcRect.bottom = video.height;
	}
	else
	{
		if ((video.rotation == 90) || (video.rotation == 270))
		{
			// Main screen
			MainScreenSrcRect.left = 0;
			MainScreenSrcRect.top = 0;
			MainScreenSrcRect.right = video.height / 2;
			MainScreenSrcRect.bottom = video.width;

			// Sub screen
			SubScreenSrcRect.left = video.height / 2;
			SubScreenSrcRect.top = 0;
			SubScreenSrcRect.right = video.height;
			SubScreenSrcRect.bottom = video.width;
		}
		else
		{
			// Main screen
			MainScreenSrcRect.left = 0;
			MainScreenSrcRect.top = 0;
			MainScreenSrcRect.right = video.width;
			MainScreenSrcRect.bottom = video.height / 2;

			// Sub screen
			SubScreenSrcRect.left = 0;
			SubScreenSrcRect.top = video.height / 2;
			SubScreenSrcRect.right = video.width;
			SubScreenSrcRect.bottom = video.height;
		}
	}
}

void UpdateWndRects(HWND hwnd, RECT* newClientRect)
{
	POINT ptClient;
	RECT rc;

	GapRect.left = 0;
	GapRect.top = 0;
	GapRect.right = 0;
	GapRect.bottom = 0;

	bool maximized = IsZoomed(hwnd) != FALSE;

	int wndWidth, wndHeight;
	int defHeight = video.height;
	if (video.layout == 0)
		defHeight += video.scaledscreengap();
	float ratio;
	int oneScreenHeight, gapHeight;
	int tbheight;

	//if we're in the middle of resizing the window, GetClientRect will return the old rect
	if (newClientRect)
		rc = RECT(*newClientRect);
	else
		GetClientRect(hwnd, &rc);

	if (maximized && !(video.layout==1 && video.studioBar && !PadToInteger))
		rc = FullScreenRect;

	// Reserve the Studio bottom control strip; real fullscreen keeps the original layout.
	if (video.studioBar && StudioLayout::BottomBarActive(hwnd))
		rc.bottom = max(rc.top, rc.bottom - StudioLayout::BottomBarHeight());

	tbheight = MainWindowToolbar->GetHeight();

	if (video.layout == 1) //horizontal
	{
		if (video.studioBar && !PadToInteger && (rc.right - rc.left) >= 620 && ((rc.bottom - rc.top) - tbheight) >= 320)
		{
			const int padX = StudioLayout::BottomBarActive(hwnd)?24:0;
			const int padTop = 0;
			const int padBottom = StudioLayout::BottomBarActive(hwnd)?16:0;
			const int colGap = video.studioGap;
			const int innerW = max(200, (int)(rc.right - rc.left) - padX * 2);
			const int workW = max(180, innerW - colGap);
			const int workH = max(150, ((int)(rc.bottom - rc.top) - tbheight) - padTop - padBottom);
			const float ratioClamped = max(0.5f, min(1.5f, screenSizeRatio));
			const float subRatio = 2.0f - ratioClamped;
			const float maxRatio = max(ratioClamped, subRatio);

			int mainW, subW, mainH, subH;
			if (ForceRatio)
			{
				mainW = (int)std::floor(min((float)workW * (ratioClamped / 2.0f), (float)workH * (4.0f / 3.0f) * (ratioClamped / maxRatio)));
				subW = (int)std::floor((float)mainW * (subRatio / ratioClamped));
				mainH = (int)std::floor((float)mainW * 0.75f);
				subH = (int)std::floor((float)subW * 0.75f);
			}
			else
			{
				mainW = (int)std::floor((float)workW * (ratioClamped / 2.0f));
				subW = workW - mainW;
				mainH = workH;
				subH = workH;
			}

			const int totalW = mainW + colGap + subW;
			const int startX = rc.left + padX + (innerW - totalW) / 2;
			const int blockH = max(mainH, subH);
			const int baseTop = rc.top + padTop + (workH - blockH) / 2;
			const int mainY = baseTop + (blockH - mainH) / 2;
			const int subY = (video.studioChromeDetails && vCenterResizedScr && ForceRatio) ? (baseTop + (blockH - subH) / 2) : baseTop;
			const int mainX = video.studioSubLeft ? (startX + subW + colGap) : startX;
			const int subX = video.studioSubLeft ? startX : (startX + mainW + colGap);

			ptClient.x = mainX; ptClient.y = mainY;
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.left = ptClient.x; MainScreenRect.top = ptClient.y;
			ptClient.x = mainX + mainW; ptClient.y = mainY + mainH;
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.right = ptClient.x; MainScreenRect.bottom = ptClient.y;

			ptClient.x = subX; ptClient.y = subY;
			ClientToScreen(hwnd, &ptClient);
			SubScreenRect.left = ptClient.x; SubScreenRect.top = ptClient.y;
			ptClient.x = subX + subW; ptClient.y = subY + subH;
			ClientToScreen(hwnd, &ptClient);
			SubScreenRect.right = ptClient.x; SubScreenRect.bottom = ptClient.y;
		}
		else
		{
			rc = CalculateDisplayLayoutWrapper(rc, (int)((float)GPU_FRAMEBUFFER_NATIVE_WIDTH * 2 / screenSizeRatio), GPU_FRAMEBUFFER_NATIVE_HEIGHT, tbheight, maximized);

			wndWidth = (rc.bottom - rc.top) - tbheight;
			wndHeight = (rc.right - rc.left);

			ratio = ((float)wndHeight / (float)512);
			oneScreenHeight    = (int)( ((float)GPU_FRAMEBUFFER_NATIVE_WIDTH  * ratio) + 0.5f );
			int oneScreenWidth = (int)( ((float)GPU_FRAMEBUFFER_NATIVE_HEIGHT * ratio) + 0.5f );
			int vResizedScrOffset = 0;
			const int mainW = (int)std::floor(oneScreenHeight * screenSizeRatio);
			const int subW = oneScreenHeight * 2 - mainW;
			const int mainX = video.studioSubLeft ? (rc.left + subW) : rc.left;
			const int subX = video.studioSubLeft ? rc.left : (rc.left + mainW);

			// Main screen
			ptClient.x = mainX;
			ptClient.y = rc.top;
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.left = ptClient.x;
			MainScreenRect.top = ptClient.y;
			ptClient.x = mainX + mainW;
			ptClient.y = (rc.top + wndWidth);
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.right = ptClient.x;
			MainScreenRect.bottom = ptClient.y;

			// Sub screen
			ptClient.x = subX;
			if (vCenterResizedScr && ForceRatio)
				vResizedScrOffset = (wndWidth - oneScreenWidth * (2 - screenSizeRatio)) / 2;
			ptClient.y = rc.top + vResizedScrOffset;
			ClientToScreen(hwnd, &ptClient);
			SubScreenRect.left = ptClient.x;
			SubScreenRect.top = ptClient.y;
			ptClient.x = subX + subW;
			if (ForceRatio)
				ptClient.y = (rc.top + vResizedScrOffset + oneScreenWidth * (2 - screenSizeRatio));
			else
				ptClient.y = (rc.top + wndWidth);
			ClientToScreen(hwnd, &ptClient);
			SubScreenRect.right = ptClient.x;
			SubScreenRect.bottom = ptClient.y;
		}
	}
	else
		if (video.layout == 2) //one screen
		{
			rc = CalculateDisplayLayoutWrapper(rc, GPU_FRAMEBUFFER_NATIVE_WIDTH, GPU_FRAMEBUFFER_NATIVE_HEIGHT, tbheight, maximized);

			wndWidth = (rc.bottom - rc.top) - tbheight;
			wndHeight = (rc.right - rc.left);

			ratio = ((float)wndHeight / (float)defHeight);
			oneScreenHeight = (int)((video.height) * ratio);

			// Main screen
			ptClient.x = rc.left;
			ptClient.y = rc.top;
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.left = ptClient.x;
			MainScreenRect.top = ptClient.y;
			ptClient.x = (rc.left + oneScreenHeight);
			ptClient.y = (rc.top + wndWidth);
			ClientToScreen(hwnd, &ptClient);
			MainScreenRect.right = ptClient.x;
			MainScreenRect.bottom = ptClient.y;
			SetRectEmpty(&SubScreenRect);
		}
		else
			if (video.layout == 0) //vertical
			{
				//apply logic to correct things if forced integer is selected
				if ((video.rotation == 90) || (video.rotation == 270))
				{
					rc = CalculateDisplayLayoutWrapper(rc, (GPU_FRAMEBUFFER_NATIVE_HEIGHT * 2) + video.screengap, GPU_FRAMEBUFFER_NATIVE_WIDTH, tbheight, maximized);
				}
				else
				{
					rc = CalculateDisplayLayoutWrapper(rc, GPU_FRAMEBUFFER_NATIVE_WIDTH, (GPU_FRAMEBUFFER_NATIVE_HEIGHT * 2) + video.screengap, tbheight, maximized);
				}

				if ((video.rotation == 90) || (video.rotation == 270))
				{
					wndWidth = (rc.bottom - rc.top) - tbheight;
					wndHeight = (rc.right - rc.left);
				}
				else
				{
					wndWidth = (rc.right - rc.left);
					wndHeight = (rc.bottom - rc.top) - tbheight;
				}

				ratio = ((float)wndHeight / (float)defHeight);

				oneScreenHeight = (int)((video.height / 2) * ratio);
				gapHeight = (wndHeight - (oneScreenHeight * 2));

				if ((video.rotation == 90) || (video.rotation == 270))
				{
					// Main screen
					ptClient.x = rc.left;
					ptClient.y = rc.top;
					ClientToScreen(hwnd, &ptClient);
					MainScreenRect.left = ptClient.x;
					MainScreenRect.top = ptClient.y;
					ptClient.x = (rc.left + oneScreenHeight);
					ptClient.y = (rc.top + wndWidth);
					ClientToScreen(hwnd, &ptClient);
					MainScreenRect.right = ptClient.x;
					MainScreenRect.bottom = ptClient.y;

					//if there was no specified screen gap, extend the top screen to cover the extra column
					if (video.screengap == 0) MainScreenRect.right += gapHeight;

					// Sub screen
					ptClient.x = (rc.left + oneScreenHeight + gapHeight);
					ptClient.y = rc.top;
					ClientToScreen(hwnd, &ptClient);
					SubScreenRect.left = ptClient.x;
					SubScreenRect.top = ptClient.y;
					ptClient.x = (rc.left + oneScreenHeight + gapHeight + oneScreenHeight);
					ptClient.y = (rc.top + wndWidth);
					ClientToScreen(hwnd, &ptClient);
					SubScreenRect.right = ptClient.x;
					SubScreenRect.bottom = ptClient.y;

					// Gap
					GapRect.left = (rc.left + oneScreenHeight);
					GapRect.top = rc.top;
					GapRect.right = (rc.left + oneScreenHeight + gapHeight);
					GapRect.bottom = (rc.top + wndWidth);
				}
				else
				{


					// Main screen
					ptClient.x = rc.left;
					ptClient.y = rc.top;
					ClientToScreen(hwnd, &ptClient);
					MainScreenRect.left = ptClient.x;
					MainScreenRect.top = ptClient.y;
					ptClient.x = (rc.left + wndWidth);
					ptClient.y = (rc.top + oneScreenHeight);
					ClientToScreen(hwnd, &ptClient);
					MainScreenRect.right = ptClient.x;
					MainScreenRect.bottom = ptClient.y;

					//if there was no specified screen gap, extend the top screen to cover the extra row
					if (video.screengap == 0) MainScreenRect.bottom += gapHeight;

					// Sub screen
					ptClient.x = rc.left;
					ptClient.y = (rc.top + oneScreenHeight + gapHeight);
					ClientToScreen(hwnd, &ptClient);
					SubScreenRect.left = ptClient.x;
					SubScreenRect.top = ptClient.y;
					ptClient.x = (rc.left + wndWidth);
					ptClient.y = (rc.top + oneScreenHeight + gapHeight + oneScreenHeight);
					ClientToScreen(hwnd, &ptClient);
					SubScreenRect.right = ptClient.x;
					SubScreenRect.bottom = ptClient.y;

					// Gap
					GapRect.left = rc.left;
					GapRect.top = (rc.top + oneScreenHeight);
					GapRect.right = (rc.left + wndWidth);
					GapRect.bottom = (rc.top + oneScreenHeight + gapHeight);
				}
			}

	MainScreenRect.top += tbheight;
	MainScreenRect.bottom += tbheight;
	SubScreenRect.top += tbheight;
	SubScreenRect.bottom += tbheight;
	GapRect.top += tbheight;
	GapRect.bottom += tbheight;
}

static void InvokeOnMainThread(void(*function)(DWORD), DWORD argument)
{
	ResetEvent(display_invoke_ready_event);
	display_invoke_argument = argument;
	display_invoke_function = function;
	PostMessage(MainWindow->getHWnd(), WM_CUSTINVOKE, 0, 0); // in case a modal dialog or menu is open
	SignalObjectAndWait(display_invoke_ready_event, display_invoke_done_event, display_invoke_timeout, FALSE);
	display_invoke_function = NULL;
}
void _ServiceDisplayThreadInvocation()
{
	Lock lock(display_invoke_handler_cs);
	DWORD res = WaitForSingleObject(display_invoke_ready_event, display_invoke_timeout);
	if (res != WAIT_ABANDONED && display_invoke_function)
		display_invoke_function(display_invoke_argument);
	display_invoke_function = NULL;
	SetEvent(display_invoke_done_event);
}

void TwiddleLayer(UINT ctlid, int core, int layer)
{
	GPUEngineBase *gpu = ((GPUEngineID)core == GPUEngineID_Main) ? (GPUEngineBase *)GPU->GetEngineMain() : (GPUEngineBase *)GPU->GetEngineSub();

	const bool newLayerState = !CommonSettings.dispLayers[core][layer];
	gpu->SetLayerEnableState(layer, newLayerState);
	MainWindow->checkMenu(ctlid, newLayerState);
}

void SetLayerMasks(int mainEngineMask, int subEngineMask)
{
	static const size_t numCores = sizeof(CommonSettings.dispLayers) / sizeof(CommonSettings.dispLayers[0]);
	static const size_t numLayers = sizeof(CommonSettings.dispLayers[0]) / sizeof(CommonSettings.dispLayers[0][0]);
	static const UINT ctlids[numCores][numLayers] = {
		{IDM_MBG0, IDM_MBG1, IDM_MBG2, IDM_MBG3, IDM_MOBJ},
		{IDM_SBG0, IDM_SBG1, IDM_SBG2, IDM_SBG3, IDM_SOBJ},
	};

	for (int core = 0; core < 2; core++)
	{
		GPUEngineBase *gpu = (GPUEngineID)core == GPUEngineID_Main ? (GPUEngineBase *)GPU->GetEngineMain() : (GPUEngineBase *)GPU->GetEngineSub();
		const int mask = core == 0 ? mainEngineMask : subEngineMask;
		for (size_t layer = 0; layer < numLayers; layer++)
		{
			const bool newLayerState = ((mask >> layer) & 0x01) != 0;
			if (newLayerState != CommonSettings.dispLayers[core][layer])
			{
				gpu->SetLayerEnableState(layer, newLayerState);
				MainWindow->checkMenu(ctlids[core][layer], newLayerState);
			}
		}
	}
}

Win32GPUEventHandler::Win32GPUEventHandler()
{
	_colorFormatPending = NDSColorFormat_BGR666_Rev;
	_widthPending       = GPU_FRAMEBUFFER_NATIVE_WIDTH;
	_heightPending      = GPU_FRAMEBUFFER_NATIVE_HEIGHT;
	_pageCountPending   = WIN32_FRAMEBUFFER_COUNT;
	_scaleFactorIntegerPending = 1;

	_didColorFormatChange = true;
	_didWidthChange       = true;
	_didHeightChange      = true;
	_didPageCountChange   = true;

	_inProcessBufferIndex = 0;
	_latestAvailableBufferIndex = 0;
	_currentLockedPageIndex = 0;

	_mutexApplyGPUSettings = slock_new();
	_mutexVideoFetch = slock_new();

	for (size_t i = 0; i < WIN32_FRAMEBUFFER_COUNT; i++)
	{
		_mutexFramebufferPage[i] = slock_new();
	}
}

Win32GPUEventHandler::~Win32GPUEventHandler()
{
	slock_free(this->_mutexApplyGPUSettings);
	slock_free(this->_mutexVideoFetch);

	for (size_t i = 0; i < WIN32_FRAMEBUFFER_COUNT; i++)
	{
		slock_free(this->_mutexFramebufferPage[i]);
	}
}

void Win32GPUEventHandler::SetFramebufferDimensions(size_t w, size_t h)
{
	if (w < GPU_FRAMEBUFFER_NATIVE_WIDTH)
	{
		w = GPU_FRAMEBUFFER_NATIVE_WIDTH;
	}

	if (h < GPU_FRAMEBUFFER_NATIVE_HEIGHT)
	{
		h = GPU_FRAMEBUFFER_NATIVE_HEIGHT;
	}

	slock_lock(this->_mutexApplyGPUSettings);

	const NDSDisplayInfo& dispInfo = GPU->GetDisplayInfo();
	this->_didWidthChange  = (w != dispInfo.customWidth);
	this->_didHeightChange = (h != dispInfo.customHeight);
	this->_widthPending    = w;
	this->_heightPending   = h;
	this->_scaleFactorIntegerPending = ((w / GPU_FRAMEBUFFER_NATIVE_WIDTH) + (h / GPU_FRAMEBUFFER_NATIVE_HEIGHT)) / 2;

	slock_unlock(this->_mutexApplyGPUSettings);
}

void Win32GPUEventHandler::GetFramebufferDimensions(size_t& outWidth, size_t& outHeight)
{
	outWidth  = this->_widthPending;
	outHeight = this->_heightPending;
}

void Win32GPUEventHandler::SetFramebufferDimensionsByScaleFactorInteger(size_t scaleFactor)
{
	const size_t w = GPU_FRAMEBUFFER_NATIVE_WIDTH  * scaleFactor;
	const size_t h = GPU_FRAMEBUFFER_NATIVE_HEIGHT * scaleFactor;
	this->SetFramebufferDimensions(w, h);
}

size_t Win32GPUEventHandler::GetFramebufferDimensionsByScaleFactorInteger()
{
	return this->_scaleFactorIntegerPending;
}

void Win32GPUEventHandler::SetColorFormat(NDSColorFormat colorFormat)
{
	slock_lock(this->_mutexApplyGPUSettings);
	const NDSDisplayInfo& dispInfo = GPU->GetDisplayInfo();
	this->_didColorFormatChange = (colorFormat != dispInfo.colorFormat);
	this->_colorFormatPending = colorFormat;
	slock_unlock(this->_mutexApplyGPUSettings);
}

NDSColorFormat Win32GPUEventHandler::GetColorFormat()
{
	return this->_colorFormatPending;
}

void Win32GPUEventHandler::VideoFetchLock()
{
	slock_lock(this->_mutexFramebufferPage[this->_latestAvailableBufferIndex]);
	this->_currentLockedPageIndex = this->_latestAvailableBufferIndex;
}

void Win32GPUEventHandler::VideoFetchUnlock()
{
	slock_unlock(this->_mutexFramebufferPage[this->_currentLockedPageIndex]);
}

void Win32GPUEventHandler::DidFrameBegin(const size_t line, const bool isFrameSkipRequested, const size_t pageCount, u8& selectedBufferIndexInOut)
{
	this->GPUEventHandlerDefault::DidFrameBegin(line, isFrameSkipRequested, pageCount, selectedBufferIndexInOut);

	if (!isFrameSkipRequested)
	{
		slock_lock(this->_mutexFramebufferPage[selectedBufferIndexInOut]);
		this->_inProcessBufferIndex = selectedBufferIndexInOut;
	}
}

void Win32GPUEventHandler::DidFrameEnd(bool isFrameSkipped, const NDSDisplayInfo& latestDisplayInfo)
{
	if (isFrameSkipped)
	{
		return;
	}

	this->_latestAvailableBufferIndex = latestDisplayInfo.bufferIndex;
	DRV_AviVideoUpdate(latestDisplayInfo);
	slock_unlock(this->_mutexFramebufferPage[this->_inProcessBufferIndex]);

	Display();
}

void Win32GPUEventHandler::DidApplyGPUSettingsBegin()
{
	slock_lock(this->_mutexApplyGPUSettings);

	if (this->_didWidthChange || this->_didHeightChange || this->_didColorFormatChange || this->_didPageCountChange)
	{
		WaitForSingleObject(display_done_event, WIN32_MAX_FRAME_WAIT_TIME);

		if (this->_didWidthChange || this->_didHeightChange)
		{
			for (size_t i = 0; i < WIN32_FRAMEBUFFER_COUNT; i++)
			{
				slock_lock(this->_mutexFramebufferPage[i]);
			}
		}

		GPU->SetCustomFramebufferSize(this->_widthPending, this->_heightPending);
		GPU->SetColorFormat(this->_colorFormatPending);
		GPU->SetFramebufferPageCount(this->_pageCountPending);
	}
}

void Win32GPUEventHandler::DidApplyGPUSettingsEnd()
{
	if (this->_didWidthChange || this->_didHeightChange || this->_didColorFormatChange || this->_didPageCountChange)
	{
		const NDSDisplayInfo& dispInfo = GPU->GetDisplayInfo();

		if (this->_didWidthChange || this->_didHeightChange)
		{
			video.SetPrescale(((dispInfo.customWidth / GPU_FRAMEBUFFER_NATIVE_WIDTH) + (dispInfo.customHeight / GPU_FRAMEBUFFER_NATIVE_HEIGHT)) / 2, 1);
			UpdateScreenRects();
			SetDisplayNeedsBufferUpdates();

			for (size_t i = 0; i < WIN32_FRAMEBUFFER_COUNT; i++)
			{
				slock_unlock(this->_mutexFramebufferPage[i]);
			}
		}

		// Update all the change flags now that settings are applied.
		// In theory, all these flags should get cleared.
		this->_didWidthChange       = (this->_widthPending       != dispInfo.customWidth);
		this->_didHeightChange      = (this->_heightPending      != dispInfo.customHeight);
		this->_didColorFormatChange = (this->_colorFormatPending != dispInfo.colorFormat);
		this->_didPageCountChange   = (this->_pageCountPending   != dispInfo.framebufferPageCount);
	}

	slock_unlock(this->_mutexApplyGPUSettings);
}
