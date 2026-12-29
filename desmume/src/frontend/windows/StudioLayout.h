// Geometry is shared by the DirectDraw, OpenGL and input paths.
#pragma once
#include <windows.h>

namespace StudioLayout
{
	inline int Min(int a, int b) { return a < b ? a : b; }
	inline int Max(int a, int b) { return a > b ? a : b; }
	constexpr int ThemeForest=0;
	struct Palette
	{
		COLORREF bg, sidebar, panel, raised, hover, selected, edge, accent,
			accentDark, text, muted, paused, slotFill, slotBorder, well;
		bool light;
	};

	constexpr Palette themes[]={
#include "StudioThemes.inc"
	};
	constexpr int ThemeCount=_countof(themes);
	inline int ValidTheme(int theme)
	{
		return theme>=0 && theme<ThemeCount ? theme : ThemeForest;
	}
	inline Palette GetPalette(int theme)
	{
		return themes[ValidTheme(theme)];
	}
	inline COLORREF BlendColor(COLORREF a, COLORREF b, int n, int d)
	{
		return RGB((GetRValue(a)*(d-n)+GetRValue(b)*n)/d,
			(GetGValue(a)*(d-n)+GetGValue(b)*n)/d, (GetBValue(a)*(d-n)+GetBValue(b)*n)/d);
	}
	inline RECT Box(int x, int y, int w, int h) { return RECT{x,y,x+w,y+h}; }
	inline int Width(const RECT& r) { return r.right-r.left; }
	inline int Height(const RECT& r) { return r.bottom-r.top; }
	inline int MidY(const RECT& r) { return (r.top+r.bottom)/2; }
	inline int BottomBarHeight() { return 134; }
	bool BottomBarActive(HWND hwnd);
	int WorkspaceWidth(int clientWidth);

	enum BarHit {
		BarHitNone, BarHitPlay, BarHitStep, BarHitReset, BarHitSpeed, BarHitMute, BarHitVolume,
		BarHitSwap, BarHitLayout, BarHitSettings, BarHitFullscreen, BarHitBackground, BarHitKeys,
		BarHitOpen, BarHitDemo, BarHitCount
	};
	struct BarGeometry {
		RECT controls, status, item[BarHitCount], volMeter;
		bool compact;
	};
	inline void BottomBarGeometry(const RECT& client, BarGeometry& g, bool floating)
	{
		g = {};
		const int w = Width(client);
		const int cw = floating ? Min(940,w-24) : WorkspaceWidth(w);
		const int x = client.left+(w-cw)/2;
		const int h = floating ? 80 : 72;
		const int y = client.bottom-(floating ? 18 : 58)-h;
		g.controls = Box(x,y,cw,h);
		const int mid = y+h/2;
		g.compact = cw < 730;
		const int edge = g.compact ? 8 : 20;
		int l = x+edge, r = x+cw-edge;
		auto left = [&](BarHit id,int width,int gap) { g.item[id]=Box(l,mid-20,width,40); l+=width+gap; };
		auto right = [&](BarHit id,int width,int gap) { r-=width; g.item[id]=Box(r,mid-20,width,40); r-=gap; };
		const int step = g.compact ? 32 : 40;
		const int gap = g.compact ? 1 : 8;
		left(BarHitPlay,40,gap);
		if (cw >= 390) left(BarHitStep,step,gap);
		if (cw >= 285) left(BarHitReset,step,gap);
		if (cw >= 340) left(BarHitSpeed,g.compact?54:94,gap);
		right(BarHitFullscreen,step,gap);
		if (floating) right(BarHitSettings,step,gap);
		if (cw >= 245) right(BarHitLayout,g.compact?step:130,gap);
		if (cw >= 370) right(BarHitSwap,step,gap);
		if (r-l > step+10)
		{
			l+=g.compact?2:14;
			left(BarHitMute,step,gap);
			if (r-l > 85)
			{
				g.volMeter=Box(l+5,mid-2,Min(126,r-l-52),5);
				g.item[BarHitVolume]=Box(l-3,mid-20,Width(g.volMeter)+16,40);
			}
		}
		if (!floating)
		{
			g.status=Box(client.left,client.bottom-36,w,36);
			if(w>=520) g.item[BarHitKeys]=Box(client.right-184,g.status.top,170,36);
		}
	}
	inline int VolumeAt(const RECT& meter, int x)
	{
		const int w=Max(1,Width(meter));
		return Min(100,Max(0,((x-meter.left)*100+w/2)/w));
	}
	inline BarHit HitTestBottomBar(const RECT& client, POINT pt, int* volume, bool floating)
	{
		BarGeometry g;
		BottomBarGeometry(client,g,floating);
		for(int i=1;i<BarHitCount;i++)
			if(PtInRect(&g.item[i],pt))
			{
				if(i==BarHitVolume && volume) *volume=VolumeAt(g.volMeter,pt.x);
				return static_cast<BarHit>(i);
			}
		return PtInRect(&g.controls,pt)||PtInRect(&g.status,pt)?BarHitBackground:BarHitNone;
	}
	inline RECT EmptyAction(const RECT& client, bool demo)
	{
		const int width=Min(166,Width(client)/2-12);
		const int cx=(client.left+client.right)/2;
		return Box(demo?cx+6:cx-6-width,MidY(client)+56,width,40);
	}
	inline RECT SlotsArea(const RECT& main, const RECT& sub)
	{
		return RECT{sub.left,sub.bottom+12,sub.right,main.bottom};
	}
	inline bool HasSlots(const RECT& r) {return Height(r)>=76 && Width(r)>=148;}
	inline RECT Slot(const RECT& r,int i)
	{
		const bool rows=Height(r)>=170;
		const int gap=rows?8:6;
		const int y=r.top+(rows?38:29);
		const int h=rows?(r.bottom-y-gap*2)/3:r.bottom-y;
		const int w=rows?Width(r):(Width(r)-gap*2)/3;
		return Box(r.left+(rows?0:i*(w+gap)), y+(rows?i*(h+gap):0),w,h);
	}
	inline int HitTestSlots(const RECT&,const RECT& main,const RECT& sub,POINT pt,bool horizontal,bool)
	{
		const RECT r=SlotsArea(main,sub);
		if(!horizontal || !HasSlots(r) || !PtInRect(&r,pt)) return -1;
		for(int i=0;i<3;i++) { RECT box=Slot(r,i); if(PtInRect(&box,pt)) return i; }
		if(pt.y < Slot(r,0).top && pt.x>=r.right-94) return 3;
		return -1;
	}
}
