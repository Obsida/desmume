#include "main.h"
#include "StudioMenu.h"
#include "StudioPaint.h"
#include "StudioSettings.h"
#include "StudioTheme.h"
#include "resource.h"
#include <string>
#include <vector>
#include <windowsx.h>

namespace StudioMenu
{
namespace
{
	using namespace StudioPaint;
	const UINT sectionBase = 70000, back = 71000;
	const int padding = 7, rowHeight = 36;
	struct Row
	{
		UINT command;
		wchar_t icon;
		std::wstring label, hint;
		bool enabled;
		HMENU child;
		Row(UINT id=0, wchar_t glyph=0, const wchar_t* name=L"", const wchar_t* help=L"", bool active=true, HMENU sub=NULL)
			: command(id),icon(glyph),label(name),hint(help),enabled(active),child(sub) {}
		int height() const { return label.empty() ? 11 : rowHeight; }
		bool selectable() const { return !label.empty() && enabled; }
	};
	typedef std::vector<Row> Rows;
	Rows ReadMenu(HMENU menu)
	{
		Rows out;
		for(int i=0;i<GetMenuItemCount(menu);++i)
		{
			wchar_t text[1024]={};
			MENUITEMINFOW info={sizeof(info)};
			info.fMask=MIIM_FTYPE|MIIM_STRING|MIIM_STATE|MIIM_ID|MIIM_SUBMENU;
			info.dwTypeData=text; info.cch=_countof(text)-1;
			if(!GetMenuItemInfoW(menu,i,TRUE,&info)) continue;
			if(info.fType&MFT_SEPARATOR) { out.emplace_back(); continue; }
			std::wstring label;
			for(const wchar_t* c=text; *c; ++c)
			{
				if(*c=='&') { if(c[1]!='&') continue; ++c; }
				label+=*c;
			}
			std::wstring hint;
			const size_t split=label.find(L'\t');
			if(split!=std::wstring::npos){ hint=label.substr(split+1); label.resize(split); }
			if(info.hSubMenu) hint=L"›";
			const wchar_t glyph=(info.fState&MFS_CHECKED)?0xE73E:info.hSubMenu?0xE8B7:0;
			out.emplace_back(info.wID,glyph,label.c_str(),hint.c_str(),!(info.fState&MFS_DISABLED),info.hSubMenu);
		}
		return out;
	}

	struct Popup
	{
		Rows rows;
		std::vector<Rows> history;
		POINT anchor;
		HWND window=NULL;
		int hover=-1, scroll=0, limit=0, width=0, height=0;
		bool done=false;
		UINT result=0;
		void layout()
		{
			MONITORINFO monitor={sizeof(monitor)};
			GetMonitorInfo(MonitorFromPoint(anchor,MONITOR_DEFAULTTONEAREST),&monitor);
			RECT bounds=monitor.rcWork;
			InflateRect(&bounds,-7,-7);
			int total=2*padding;
			width=210;
			for(const Row& r:rows)
			{
				total+=r.height();
				width=Max(width,66+int(r.label.size())*8+int(r.hint.size())*7);
			}
			width=Min(Width(bounds),Min(370,width));
			height=Min(Height(bounds),total);
			limit=total-height; scroll=0; hover=-1;
			const int x=Max(bounds.left,Min(anchor.x,bounds.right-width));
			int y=anchor.y;
			if(y+height>bounds.bottom) y=anchor.y-height-6;
			y=Max(bounds.top,Min(y,bounds.bottom-height));
			SetWindowRgn(window,CreateRoundRectRgn(0,0,width+1,height+1,20,20),FALSE);
			SetWindowPos(window,HWND_TOP,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
			InvalidateRect(window,NULL,FALSE);
		}
		void paint()
		{
			PAINTSTRUCT ps;
			HDC target=BeginPaint(window,&ps);
			HDC dc=CreateCompatibleDC(target);
			HBITMAP bmp=CreateCompatibleBitmap(target,width,height);
			HGDIOBJ old=SelectObject(dc,bmp);
			const Palette p=GetPalette(StudioTheme::GetTheme());
			Solid(dc,Box(0,0,width,height),p.panel);
			Card(dc,Box(0,0,width,height),p.panel,p.slotBorder,10);
			IntersectClipRect(dc,4,4,width-4,height-4);
			int y=padding-scroll;
			for(int i=0;i<(int)rows.size();i++)
			{
				const Row& r=rows[i];
				const int top=y; y+=r.height();
				if(y<=4 || top>=height-4) continue;
				if(r.label.empty()){ Solid(dc,Box(14,top+5,width-28,1),p.edge); continue; }
				const bool hot=i==hover && r.enabled;
				if(hot) Card(dc,Box(padding,top,width-2*padding,rowHeight),p.hover,p.hover,6);
				const COLORREF secondary=r.enabled?p.muted:BlendColor(p.muted,p.panel,1,3);
				if(r.icon) Icon(dc,Box(15,top,22,rowHeight),r.icon,r.icon==0xE73E?p.accent:hot?p.text:secondary,16);
				int right=width-18;
				if(!r.hint.empty())
				{
					const int len=Min(width/3,Max(14,(int)r.hint.size()*7));
					Label(dc,Box(right-len,top,len,rowHeight),r.hint.c_str(),secondary,r.hint==L"›"?19:12,FW_NORMAL,DT_RIGHT);
					right-=len+9;
				}
				Label(dc,Box(47,top,right-47,rowHeight),r.label.c_str(),r.enabled?p.text:secondary,14);
			}
			if(limit) Solid(dc,Box(width-7,5+scroll*(height-32)/limit,3,22),p.muted);
			BitBlt(target,0,0,width,height,dc,0,0,SRCCOPY);
			SelectObject(dc,old); DeleteObject(bmp); DeleteDC(dc);
			EndPaint(window,&ps);
		}
		int hit(POINT pt) const
		{
			if(pt.x<padding || pt.x>=width-padding || pt.y<4 || pt.y>=height-4) return -1;
			int top=padding-scroll;
			for(int i=0;i<(int)rows.size();++i)
			{
				if(pt.y>=top && pt.y<top+rows[i].height()) return rows[i].selectable()?i:-1;
				top+=rows[i].height();
			}
			return -1;
		}
		void previous()
		{
			if(history.empty()) { done=true; return; }
			rows.swap(history.back()); history.pop_back(); layout();
		}
		void choose()
		{
			if(hover<0 || !rows[hover].selectable()) return;
			const Row r=rows[hover];
			if(r.child)
			{
				history.push_back(rows);
				rows=ReadMenu(r.child);
				rows.insert(rows.begin(),Row(back,0xE72B,r.label.c_str()));
				layout();
			}
			else if(r.command==back) previous();
			else { result=r.command; done=true; }
		}
		void key(WPARAM key)
		{
			if(key==VK_ESCAPE || key==VK_LEFT) previous();
			else if(key==VK_RETURN || key==VK_SPACE || (key==VK_RIGHT && hover>=0 && rows[hover].child)) choose();
			else if(key==VK_DOWN || key==VK_UP)
			{
				int count=(int)rows.size();
				int next=hover<0 && key==VK_UP?0:hover;
				for(int j=0;j<count;++j)
				{
					next=(next+count+(key==VK_DOWN?1:-1))%count;
					if(!rows[next].selectable()) continue;
					hover=next;
					int top=0;
					for(int i=0;i<hover;++i) top+=rows[i].height();
					scroll=Min(top,Max(scroll,top+rowHeight+2*padding-height));
					InvalidateRect(window,NULL,FALSE);
					break;
				}
			}
		}
		static LRESULT CALLBACK Proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp)
		{
			Popup* p=(Popup*)GetWindowLongPtr(hwnd,GWLP_USERDATA);
			if(msg==WM_NCCREATE)
			{
				p=(Popup*)((CREATESTRUCTW*)lp)->lpCreateParams;
				p->window=hwnd;
				SetWindowLongPtr(hwnd,GWLP_USERDATA,(LONG_PTR)p);
			}
			if(!p) return DefWindowProcW(hwnd,msg,wp,lp);
			switch(msg)
			{
			case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
			case WM_PAINT: p->paint(); return 0;
			case WM_ERASEBKGND: return 1;
			case WM_CANCELMODE: case WM_CAPTURECHANGED: case WM_DESTROY: p->done=true; return 0;
			case WM_MOUSEMOVE: case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
			{
				POINT pt={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
				const int id=p->hit(pt);
				if(id!=p->hover){ p->hover=id; InvalidateRect(hwnd,NULL,FALSE); }
				if(msg!=WM_MOUSEMOVE)
				{
					if(pt.x<0 || pt.x>=p->width || pt.y<0 || pt.y>=p->height) p->done=true;
					else p->choose();
				}
				return 0;
			}
			}
			return DefWindowProcW(hwnd,msg,wp,lp);
		}
		UINT run(HWND owner,POINT pos,const Rows& items)
		{
			if(items.empty()) return 0;
			rows=items; anchor=pos;
			WNDCLASSW wc={};
			wc.style=CS_DROPSHADOW;
			wc.lpfnWndProc=Proc; wc.hInstance=GetModuleHandle(NULL);
			wc.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512));
			wc.lpszClassName=L"DeSmuME.StudioMenu";
			if(!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return 0;
			if(!CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,wc.lpszClassName,L"DeSmuME Studio",
				WS_POPUP,pos.x,pos.y,1,1,owner,NULL,wc.hInstance,this)) return 0;
			layout();
			SetCapture(window);
			MSG msg;
			while(!done && GetCapture()==window)
			{
				int rc=GetMessageW(&msg,NULL,0,0);
				if(rc<=0){ if(!rc) PostQuitMessage((int)msg.wParam); break; }
				if(msg.message==WM_KEYDOWN) { key(msg.wParam); continue; }
				if(msg.message==WM_SYSKEYDOWN || (msg.message==WM_ACTIVATEAPP && !msg.wParam)) done=true;
				if(msg.message==WM_MOUSEWHEEL)
				{
					scroll=Max(0,Min(limit,scroll-(GET_WHEEL_DELTA_WPARAM(msg.wParam)/WHEEL_DELTA)*rowHeight*3));
					hover=-1; InvalidateRect(window,NULL,FALSE); continue;
				}
				TranslateMessage(&msg); DispatchMessageW(&msg);
			}
			if(GetCapture()==window) ReleaseCapture();
			if(IsWindow(window)) DestroyWindow(window);
			return result;
		}
	};
}

UINT Track(HWND owner,HMENU menu,POINT position)
{
	return Popup().run(owner,position,ReadMenu(menu));
}

void Header(HWND owner, int index, POINT position, HMENU recent, bool playing, bool muted)
{
	using namespace StudioSettings;
	const bool game=romloaded;
	if(index<0)
	{
		index=(int)Popup().run(owner,position,{
			{1,0xE8B7,L"Файл",L"›"},{2,0xE768,L"Эмуляция",L"›"},{3,0xE7F4,L"Вид",L"›"},
			{4,0xE90F,L"Инструменты",L"›"},{5,0xE897,L"Справка",L"›"}})-1;
		if(index<0) return;
	}
	if(index>4) return;
	SendMessage(owner,WM_ENTERMENULOOP,TRUE,0);
	Rows rows;
	switch(index)
	{
	case 0:
		rows={
			{IDM_OPEN,0xE8B7,L"Открыть ROM",L"Ctrl+O"},
			{0,0xE81C,L"Недавние ROM",L"›",recent && GetMenuItemCount(recent)>0,recent},
			{IDM_GAME_INFO,0xE946,L"Сведения о ROM",L"",game},{},
			{IDM_STUDIO_SLOTS,0xE74E,L"Слоты сохранений",L"›",game},
			{IDM_IMPORTBACKUPMEMORY,0xE896,L"Импорт сохранения",L"",game},
			{IDM_EXPORTBACKUPMEMORY,0xE898,L"Экспорт сохранения",L"",game},{},
			{IDM_PRINTSCREEN,0xE722,L"Снимок экранов",L"",game},
			{sectionBase+Tools,0xE714,L"Запись и воспроизведение"},{},
			{IDM_CLOSEROM,0xE7E8,L"Закрыть ROM",L"",game}};
		break;
	case 1:
		rows={
			{IDM_PAUSE,wchar_t(playing?0xE769:0xE768),playing?L"Пауза":L"Продолжить",L"Pause",game},
			{IDM_STUDIO_STEP,0xE893,L"Следующий кадр",L"",game},
			{IDM_RESET,0xE72C,L"Перезапустить",L"",game},{},
			{IDM_STUDIO_SPEED,0xEB9D,L"Скорость",L"›",game},
			{IDM_STUDIO_MUTE,wchar_t(muted?0xE995:0xE74F),muted?L"Включить звук":L"Выключить звук"},{},
			{sectionBase+Core,0xE950,L"Эмуляция"},
			{sectionBase+Graphics,0xE7F8,L"Графика и 3D"},
			{sectionBase+Audio,0xE995,L"Звук и микрофон"},
			{sectionBase+Controls,0xE7FC,L"Управление"},
			{sectionBase+Firmware,0xE964,L"BIOS и прошивка"},
			{sectionBase+Slots,0xEDA2,L"Слоты и связь"}};
		break;
	case 2:
		rows={
			{IDM_STUDIO_SELECT_LAYOUT,0xE8A1,L"Расположение экранов",L"›"},
			{IDM_STUDIO_SUBLEFT,0xE8AB,L"Сменить сторону"},
			{IDM_STUDIO_SWAP,0xE8EE,L"Поменять содержимое"},
			{IDM_STUDIO_ROTATE,0xE7AD,L"Повернуть на 90°"},
			{IDM_STUDIO_FULLSCREEN,0xE740,L"Полный экран",L"F11"},{},
			{sectionBase+Screens,0xE7F4,L"Экраны"},
			{sectionBase+Appearance,0xE790,L"Оформление"},
			{sectionBase+Fullscreen,0xE73F,L"Настройки полного экрана"}};
		break;
	case 3:
		rows={
			{IDM_CHEATS_LIST,0xE7FC,L"Читы",L"",game},
			{IDM_CHEATS_SEARCH,0xE721,L"Поиск читов",L"",game},
			{ID_RAM_WATCH,0xE9D9,L"Наблюдение за памятью",L"",game},
			{ID_RAM_SEARCH,0xE950,L"Поиск в памяти",L"",game},
			{IDM_SOUND_VIEW,0xE995,L"Звуковые каналы"},
			{ID_TOOLS_VIEWFSNITRO,0xE8B7,L"NitroFS",L"",game},
			{IDC_NEW_LUA_SCRIPT,0xE756,L"Консоль Lua"},{},
			{sectionBase+Tools,0xE714,L"Запись и Lua"},
			{sectionBase+Paths,0xE74E,L"Сохранения и пути"}};
		break;
	case 4:
		rows={{sectionBase+Hotkeys,0xE765,L"Горячие клавиши"},{IDM_STUDIO_SETTINGS,0xE713,L"Настройки"},
			{IDM_STUDIO_DEMO,0xE768,L"Открыть демосцену",L"",!game},
			{IDM_ABOUT,0xE946,L"О DeSmuME Studio"}};
		break;
	}
	const int nativeIndex[]={0,2,1,3,4};
	HMENU extra=GetSubMenu(mainMenu,nativeIndex[index]);
	if(extra)
	{
		rows.emplace_back();
		rows.emplace_back(0,0xE712,L"Дополнительно",L"›",true,extra);
	}
	const UINT id=Popup().run(owner,position,rows);
	SendMessage(owner,WM_EXITMENULOOP,TRUE,0);
	if(id>=sectionBase && id<sectionBase+SectionCount)
		Open(owner,(Section)(id-sectionBase));
	else if(id) PostMessage(owner,WM_COMMAND,id,0);
}
}
