#pragma once
#include "StudioLayout.h"
#include "StudioIcons.h"
#pragma comment(lib, "msimg32.lib")

// Small GDI primitives shared by the toolbar and the cached display panels.
namespace StudioPaint
{
	using namespace StudioLayout;

	inline void Solid(HDC dc, RECT r, COLORREF c)
	{
		SetDCBrushColor(dc,c);
		FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
	}
	// Source pixels are already premultiplied and at the final destination size.
	// Keep the blend 1:1, as GDI stretches alpha bitmaps using nearest-neighbour.
	template<typename Paint>
	inline void Blend(HDC dc, int x, int y, int width, int height, Paint paint)
	{
		BITMAPINFO info={};
		info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
		info.bmiHeader.biWidth=width; info.bmiHeader.biHeight=-height;
		info.bmiHeader.biBitCount=32; info.bmiHeader.biPlanes=1;
		void* bits=nullptr;
		HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0);
		if(!bitmap) return;
		paint(static_cast<DWORD*>(bits));
		HDC image=CreateCompatibleDC(dc);
		HGDIOBJ old=SelectObject(image,bitmap);
		BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
		AlphaBlend(dc,x,y,width,height,image,0,0,width,height,blend);
		SelectObject(image,old); DeleteDC(image); DeleteObject(bitmap);
	}
	inline DWORD Pixel(COLORREF c, DWORD a=255)
	{
		return (a<<24) | (((a*GetRValue(c)+127)/255)<<16) |
			(((a*GetGValue(c)+127)/255)<<8) | ((a*GetBValue(c)+127)/255);
	}
	// Evaluate coverage on a subpixel grid only near the two circular boundaries.
	// Odd-sized knobs use a half-pixel centre, including at the ends of the track.
	inline DWORD CornerPixel(int x,int y,int diameter,COLORREF fill,COLORREF edge)
	{
		const int dx=diameter-2*x-1, dy=diameter-2*y-1;
		const int d2=dx*dx+dy*dy;
		if(d2>(diameter+2)*(diameter+2)) return 0;
		const int inset=diameter-(fill==edge?0:2);
		if(inset>=2 && d2<=(inset-2)*(inset-2)) return Pixel(fill);
		int outer=0,inner=0;
		for(int j=-7;j<=7;j+=2) for(int i=-7;i<=7;i+=2)
		{
			const int u=dx*8+i,v=dy*8+j;
			const int d=u*u+v*v;
			outer+=d<=64*diameter*diameter;
			inner+=inset>0 && d<=64*inset*inset;
		}
		if(!outer) return 0;
		return Pixel(BlendColor(edge,fill,inner,outer),(outer*255+32)/64);
	}
	inline void Card(HDC dc, RECT r, COLORREF fill, COLORREF border, int radius=8)
	{
		if(IsRectEmpty(&r)) return;
		const int w=Width(r),h=Height(r);
		const int diameter=Min(2*radius,Min(w,h));
		if(diameter<2){ Solid(dc,r,fill); return; }
		const int half=(diameter+1)/2;
		Blend(dc,r.left,r.top,w,h,[=](DWORD* pixels){
			const DWORD body=Pixel(fill),edge=Pixel(border);
			for(int y=0;y<(h+1)/2;++y)
			{
				DWORD* row=pixels+w*y;
				for(int x=0;x<w;++x) row[x]=y?body:edge;
				if(y<half)
					for(int x=0;x<half;++x)
						row[x]=row[w-1-x]=CornerPixel(x,y,diameter,fill,border);
				else row[0]=row[w-1]=edge;
				if(y!=h-1-y) CopyMemory(pixels+w*(h-1-y),row,w*sizeof(DWORD));
			}
		});
	}
	inline void Label(HDC dc, RECT r, const wchar_t* text, COLORREF color, int size=14,
		int weight=FW_NORMAL, UINT align=DT_LEFT, const wchar_t* face=L"Segoe UI")
	{
		if (IsRectEmpty(&r)) return;
		HFONT font=CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
		HGDIOBJ old=SelectObject(dc,font);
		SetBkMode(dc,TRANSPARENT);
		SetTextColor(dc,color);
		DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|align);
		SelectObject(dc,old);
		DeleteObject(font);
	}
	inline void Icon(HDC dc,RECT r,wchar_t glyph,COLORREF color,int size=17)
	{
		if(IsRectEmpty(&r)) return;
		int w=Min(size,Min(Width(r),Height(r)));
		const unsigned char* mask=StudioGlyph(glyph,w);
		if(mask)
		{
			Blend(dc,(r.left+r.right-w)/2,(r.top+r.bottom-w)/2,w,w,[=](DWORD* pixels){
				for(int j=0;j<w*w;j++) pixels[j]=Pixel(color,mask[j]);
			});
			return;
		}
		const wchar_t str[]={glyph,0};
		Label(dc,r,str,color,size,FW_NORMAL,DT_CENTER,L"Segoe MDL2 Assets");
	}
	inline void ButtonFace(HDC dc,RECT r,const Palette& p,const wchar_t* label,wchar_t glyph,bool hot,bool primary=false)
	{
		if (IsRectEmpty(&r)) return;
		const COLORREF bg=primary?(hot?BlendColor(p.accent,p.text,1,5):p.accent):(hot?p.raised:p.panel);
		const COLORREF c=primary?p.accentDark:p.text;
		Card(dc,r,bg,primary?bg:(hot?p.slotBorder:p.edge));
		if (Width(r)<=46) { Icon(dc,r,glyph,c); return; }
		if (glyph)
		{
			Icon(dc,Box(r.left+10,r.top,22,Height(r)),glyph,c,16);
			r.left+=38;
		}
		Label(dc,r,label,c,13,primary?FW_SEMIBOLD:FW_NORMAL,glyph?DT_LEFT:DT_CENTER);
	}
	inline void Logo(HDC dc,int x,int y,const Palette& p)
	{
		Card(dc,Box(x+3,y,25,13),p.sidebar,p.accent,3);
		Card(dc,Box(x+4,y+1,23,11),p.sidebar,p.accent,3);
		Card(dc,Box(x,y+16,31,15),p.accent,p.accent,3);
		Solid(dc,Box(x+10,y+19,11,9),p.sidebar);
		Solid(dc,Box(x+3,y+23,5,1),p.sidebar);
		Solid(dc,Box(x+5,y+21,1,5),p.sidebar);
		Solid(dc,Box(x+24,y+24,2,2),p.sidebar);
		Solid(dc,Box(x+26,y+21,2,2),p.sidebar);
	}
}
