#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "StudioTheme.h"
#include "StudioLayout.h"
#include <windows.h>
#include <commctrl.h>
#include <new>
#include <vector>

#ifndef WM_UAHDRAWMENU
#define WM_UAHDRAWMENU 0x0091
#endif
#ifndef WM_UAHDRAWMENUITEM
#define WM_UAHDRAWMENUITEM 0x0092
#endif

namespace StudioTheme
{
namespace
{
const UINT_PTR SubclassId = 0x5354484D;
const UINT_PTR MainSubclassId = 0x5354484E;

typedef BOOL (WINAPI *SetSubclassFn)(HWND, SUBCLASSPROC, UINT_PTR, DWORD_PTR);
typedef BOOL (WINAPI *RemoveSubclassFn)(HWND, SUBCLASSPROC, UINT_PTR);
typedef LRESULT (WINAPI *DefSubclassFn)(HWND, UINT, WPARAM, LPARAM);
typedef HRESULT (WINAPI *DwmAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *SetWindowThemeFn)(HWND, LPCWSTR, LPCWSTR);
typedef BOOL (WINAPI *AllowDarkModeForWindowFn)(HWND, BOOL);
typedef int (WINAPI *SetPreferredAppModeFn)(int);
typedef void (WINAPI *FlushMenuThemesFn)();

typedef union tagUAHMENUITEMMETRICS
{
    struct { DWORD cx; DWORD cy; } rgsizeBar[2];
    struct { DWORD cx; DWORD cy; } rgsizePopup[4];
} UAHMENUITEMMETRICS;

typedef struct tagUAHMENUPOPUPMETRICS
{
    DWORD rgcx[4];
    DWORD fUpdateMaxWidths : 2;
} UAHMENUPOPUPMETRICS;

typedef struct tagUAHMENU
{
    HMENU hmenu;
    HDC hdc;
    DWORD dwFlags;
} UAHMENU;

typedef struct tagUAHMENUITEM
{
    int iPosition;
    UAHMENUITEMMETRICS umim;
    UAHMENUPOPUPMETRICS umpm;
} UAHMENUITEM;

typedef struct tagUAHDRAWMENUITEM
{
    DRAWITEMSTRUCT dis;
    UAHMENU um;
    UAHMENUITEM umi;
} UAHDRAWMENUITEM;

struct WindowData
{
    HWND window;
    bool dialog;
    bool hot;
};

int currentTheme = StudioLayout::ThemeForest;
DWORD ownerThread = 0;
HHOOK hook = NULL;
HMODULE controlsModule = NULL;
HMODULE dwmModule = NULL;
HMODULE uxthemeModule = NULL;
SetSubclassFn setSubclass = NULL;
RemoveSubclassFn removeSubclass = NULL;
DefSubclassFn defSubclass = NULL;
DwmAttributeFn dwmAttribute = NULL;
SetWindowThemeFn setWindowTheme = NULL;
AllowDarkModeForWindowFn allowDarkModeForWindow = NULL;
SetPreferredAppModeFn setPreferredAppMode = NULL;
FlushMenuThemesFn flushMenuThemes = NULL;
HBRUSH backgroundBrush = NULL;
HBRUSH surfaceBrush = NULL;
HFONT menuFont = NULL;
HWND mainWindow = NULL;
bool mainWindowSubclassed = false;
std::vector<WindowData*> windows;

LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
LRESULT CALLBACK MainWindowProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

StudioLayout::Palette Pal()
{
    return StudioLayout::GetPalette(currentTheme);
}

bool HighContrast()
{
    HIGHCONTRASTW value = { sizeof(HIGHCONTRASTW), 0, NULL };
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(value), &value, 0)
        && (value.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

bool ClassIs(HWND window, const wchar_t* name)
{
    wchar_t className[80] = {};
    GetClassNameW(window, className, 80);
    return lstrcmpiW(className, name) == 0;
}

bool IsDialog(HWND window)
{
    return ClassIs(window, L"#32770");
}

bool StandardControl(HWND window)
{
    return ClassIs(window, L"Button") || ClassIs(window, L"Static")
        || ClassIs(window, L"Edit") || ClassIs(window, L"ComboBox")
        || ClassIs(window, L"ListBox") || ClassIs(window, WC_TABCONTROLW)
        || ClassIs(window, TRACKBAR_CLASSW) || ClassIs(window, WC_LISTVIEWW)
        || ClassIs(window, WC_TREEVIEWW) || ClassIs(window, UPDOWN_CLASSW);
}

void RebuildBrushes()
{
    const StudioLayout::Palette pal = Pal();
    HBRUSH newBg = CreateSolidBrush(pal.bg);
    HBRUSH newSurface = CreateSolidBrush(pal.panel);
    if (newBg)
    {
        if (backgroundBrush) DeleteObject(backgroundBrush);
        backgroundBrush = newBg;
    }
    if (newSurface)
    {
        if (surfaceBrush) DeleteObject(surfaceBrush);
        surfaceBrush = newSurface;
    }
}

void TitleBar(HWND window, bool active)
{
    if (!window || (GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD))
        return;
    const StudioLayout::Palette pal = Pal();
    const bool dark = active && !pal.light;
    if (allowDarkModeForWindow)
        allowDarkModeForWindow(window, dark ? TRUE : FALSE);
    if (!dwmAttribute)
        return;
    BOOL enabled = dark ? TRUE : FALSE;
    // 20 is DWMWA_USE_IMMERSIVE_DARK_MODE; older Windows 10 uses 19.
    if (FAILED(dwmAttribute(window, 20, &enabled, sizeof(enabled))))
        dwmAttribute(window, 19, &enabled, sizeof(enabled));
    if (active)
    {
        const COLORREF cap = pal.bg;
        const COLORREF txt = pal.text;
        dwmAttribute(window, 35, &cap, sizeof(cap));
        dwmAttribute(window, 36, &txt, sizeof(txt));
    }
}

void ApplyControlTheme(HWND control, bool active)
{
    if (!IsWindow(control))
        return;
    const StudioLayout::Palette pal = Pal();
    const BOOL dark = active && !pal.light;
    if (allowDarkModeForWindow)
        allowDarkModeForWindow(control, dark);
    if (!active)
        return;
    const wchar_t* explorer = dark ? L"DarkMode_Explorer" : L"Explorer";
    if (ClassIs(control, L"ComboBox"))
    {
        if (setWindowTheme)
            setWindowTheme(control, dark ? L"DarkMode_CFD" : NULL, NULL);
        COMBOBOXINFO cbi = { sizeof(cbi) };
        if (GetComboBoxInfo(control, &cbi))
        {
            if (cbi.hwndList)
            {
                if (allowDarkModeForWindow) allowDarkModeForWindow(cbi.hwndList, dark);
                if (setWindowTheme) setWindowTheme(cbi.hwndList, explorer, NULL);
            }
            if (cbi.hwndItem)
            {
                if (allowDarkModeForWindow) allowDarkModeForWindow(cbi.hwndItem, dark);
                if (setWindowTheme) setWindowTheme(cbi.hwndItem, explorer, NULL);
            }
        }
    }
    else if (ClassIs(control, L"Edit") || ClassIs(control, L"ListBox")
        || ClassIs(control, WC_LISTVIEWW) || ClassIs(control, WC_TREEVIEWW)
        || ClassIs(control, UPDOWN_CLASSW) || ClassIs(control, L"SysHeader32"))
    {
        if (setWindowTheme)
            setWindowTheme(control, explorer, NULL);
        if (ClassIs(control, WC_LISTVIEWW))
        {
            ListView_SetBkColor(control, pal.panel);
            ListView_SetTextBkColor(control, pal.panel);
            ListView_SetTextColor(control, pal.text);
        }
        else if (ClassIs(control, WC_TREEVIEWW))
        {
            TreeView_SetBkColor(control, pal.panel);
            TreeView_SetTextColor(control, pal.text);
        }
    }
}

void Attach(HWND window)
{
    for (size_t i = 0; i < windows.size(); ++i)
        if (windows[i]->window == window)
            return;
    WindowData* data = new (std::nothrow) WindowData;
    if (!data)
        return;
    data->window = window;
    data->dialog = IsDialog(window);
    data->hot = false;
    if (!setSubclass(window, WindowProc, SubclassId, reinterpret_cast<DWORD_PTR>(data)))
    {
        delete data;
        return;
    }
    windows.push_back(data);
}

BOOL CALLBACK AttachChild(HWND window, LPARAM)
{
    Attach(window);
    return TRUE;
}

void Refresh(HWND dialog)
{
    const bool active = !HighContrast();
    TitleBar(dialog, active);
    EnumChildWindows(dialog, AttachChild, 0);
    for (size_t i = 0; i < windows.size(); ++i)
    {
        WindowData* data = windows[i];
        if (data->window != dialog && !IsChild(dialog, data->window))
            continue;
        ApplyControlTheme(data->window, active);
    }
    RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void Fill(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

void Outline(HDC dc, const RECT& rect, COLORREF color)
{
    SetDCBrushColor(dc, color);
    FrameRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

bool PaintableComboBox(HWND window)
{
    if (!ClassIs(window, L"ComboBox"))
        return false;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    if (style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE))
        return false;
    const UINT type = static_cast<UINT>(style & 0x0F);
    return type == CBS_DROPDOWNLIST || type == CBS_DROPDOWN;
}

void PaintComboBox(WindowData* data, HDC dc)
{
    const StudioLayout::Palette pal = Pal();
    HWND window = data->window;
    RECT bounds;
    GetClientRect(window, &bounds);
    const int saved = SaveDC(dc);

    COMBOBOXINFO cbi = { sizeof(cbi) };
    const bool haveInfo = GetComboBoxInfo(window, &cbi) != FALSE;
    const bool enabled = IsWindowEnabled(window) != FALSE;
    const bool dropped = SendMessageW(window, CB_GETDROPPEDSTATE, 0, 0) != 0;
    const bool focused = (GetFocus() == window) || (haveInfo && cbi.hwndItem && GetFocus() == cbi.hwndItem);
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    const bool isDropdownList = (style & 0x0F) == CBS_DROPDOWNLIST;

    if (haveInfo && !isDropdownList && cbi.hwndItem && IsWindowVisible(cbi.hwndItem))
    {
        RECT editRc;
        GetWindowRect(cbi.hwndItem, &editRc);
        MapWindowPoints(NULL, window, reinterpret_cast<LPPOINT>(&editRc), 2);
        ExcludeClipRect(dc, editRc.left, editRc.top, editRc.right, editRc.bottom);
    }

    const COLORREF bgColor = dropped ? pal.selected : ((data->hot && enabled) ? pal.raised : pal.panel);
    const COLORREF borderColor = (enabled && (focused || dropped || data->hot)) ? pal.accent : pal.edge;
    Fill(dc, bounds, bgColor);
    Outline(dc, bounds, borderColor);

    RECT btnRc;
    if (haveInfo)
        btnRc = cbi.rcButton;
    else
    {
        btnRc.left = bounds.right - 18;
        btnRc.top = bounds.top + 1;
        btnRc.right = bounds.right - 1;
        btnRc.bottom = bounds.bottom - 1;
    }
    if (btnRc.left > bounds.left + 4)
    {
        RECT sep = { btnRc.left - 1, bounds.top + 3, btnRc.left, bounds.bottom - 3 };
        Fill(dc, sep, pal.edge);
        const int cx = (btnRc.left + btnRc.right) / 2;
        const int cy = (btnRc.top + btnRc.bottom) / 2 - 2;
        const COLORREF arrowColor = enabled ? ((data->hot || dropped) ? pal.accent : pal.muted) : pal.edge;
        for (int row = 0; row < 4; ++row)
        {
            RECT seg = { cx - (3 - row), cy + row, cx + (3 - row) + 1, cy + row + 1 };
            Fill(dc, seg, arrowColor);
        }
    }

    if (isDropdownList)
    {
        RECT textRc = haveInfo ? cbi.rcItem : bounds;
        if (!haveInfo)
        {
            textRc.left += 5;
            textRc.right -= 20;
        }
        else
        {
            textRc.left += 4;
            textRc.right -= 2;
        }
        const int sel = static_cast<int>(SendMessageW(window, CB_GETCURSEL, 0, 0));
        if (sel >= 0)
        {
            const int len = static_cast<int>(SendMessageW(window, CB_GETLBTEXTLEN, sel, 0));
            if (len > 0)
            {
                std::vector<wchar_t> text(static_cast<size_t>(len) + 1, L'\0');
                SendMessageW(window, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(&text[0]));
                HFONT currentFont = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
                if (currentFont)
                    SelectObject(dc, currentFont);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, enabled ? pal.text : pal.muted);
                DrawTextW(dc, &text[0], -1, &textRc, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        }
        if (focused && (SendMessageW(window, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0)
        {
            RECT focusRc = haveInfo ? cbi.rcItem : bounds;
            if (!haveInfo) InflateRect(&focusRc, -3, -3);
            SetTextColor(dc, pal.accent);
            SetBkColor(dc, bgColor);
            DrawFocusRect(dc, &focusRc);
        }
    }

    RestoreDC(dc, saved);
}

bool PaintableButton(HWND window)
{
    if (!ClassIs(window, L"Button"))
        return false;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    if (style & (BS_ICON | BS_BITMAP))
        return false;
    const UINT type = static_cast<UINT>(style & BS_TYPEMASK);
    return type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON || type == BS_GROUPBOX
        || type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_3STATE
        || type == BS_AUTO3STATE || type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
}

void PaintButton(WindowData* data, HDC dc)
{
    const StudioLayout::Palette pal = Pal();
    HWND window = data->window;
    RECT bounds;
    GetClientRect(window, &bounds);
    const int saved = SaveDC(dc);
    HFONT currentFont = reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0));
    if (currentFont)
        SelectObject(dc, currentFont);
    SetBkMode(dc, TRANSPARENT);
    const bool enabled = IsWindowEnabled(window) != FALSE;
    const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    const UINT type = static_cast<UINT>(style & BS_TYPEMASK);
    const LRESULT state = SendMessageW(window, BM_GETSTATE, 0, 0);
    const LRESULT ui = SendMessageW(window, WM_QUERYUISTATE, 0, 0);
    const bool focused = GetFocus() == window && !(ui & UISF_HIDEFOCUS);
    const bool pushed = (state & BST_PUSHED) != 0;
    const bool pushButton = type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON
        || (style & BS_PUSHLIKE) != 0;
    int length = GetWindowTextLengthW(window);
    std::vector<wchar_t> caption(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(window, &caption[0], length + 1);
    TEXTMETRICW metrics = {};
    GetTextMetricsW(dc, &metrics);
    const int unit = metrics.tmHeight > 0 ? metrics.tmHeight : 16;
    UINT format = DT_VCENTER;
    if (ui & UISF_HIDEACCEL)
        format |= DT_HIDEPREFIX;
    if (style & BS_MULTILINE)
        format |= DT_WORDBREAK;
    else
        format |= DT_SINGLELINE;
    SetTextColor(dc, enabled ? pal.text : pal.muted);
    // A group box is transparent inside: painting its whole client area can
    // cover sibling controls when it is invalidated independently.
    if (type != BS_GROUPBOX)
        Fill(dc, bounds, pal.bg);

    if (type == BS_GROUPBOX)
    {
        RECT frame = bounds;
        frame.top += unit / 2;
        Outline(dc, frame, pal.edge);
        RECT label = bounds;
        label.left += unit / 2;
        label.right -= unit / 2;
        label.bottom = label.top + unit + 2;
        RECT measure = label;
        DrawTextW(dc, &caption[0], -1, &measure, DT_CALCRECT | DT_SINGLELINE);
        RECT erase = label;
        erase.right = (measure.right + 6 < label.right) ? measure.right + 6 : label.right;
        Fill(dc, erase, pal.bg);
        label.left += 3;
        DrawTextW(dc, &caption[0], -1, &label, DT_SINGLELINE | (format & DT_HIDEPREFIX));
    }
    else if (pushButton)
    {
        const bool checked = (state & (BST_CHECKED | BST_INDETERMINATE)) != 0;
        Fill(dc, bounds, pushed || checked ? pal.selected : (data->hot && enabled ? pal.hover : pal.raised));
        Outline(dc, bounds, enabled && (focused || type == BS_DEFPUSHBUTTON || data->hot) ? pal.accent : pal.edge);
        RECT label = bounds;
        InflateRect(&label, -5, -3);
        if (pushed)
            OffsetRect(&label, 1, 1);
        DrawTextW(dc, &caption[0], -1, &label, format | DT_CENTER);
        if (focused)
        {
            RECT focus = bounds;
            InflateRect(&focus, -4, -4);
            DrawFocusRect(dc, &focus);
        }
    }
    else
    {
        const int size = unit > 12 ? unit - 2 : 12;
        const bool right = (style & BS_LEFTTEXT) != 0
            || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) != 0;
        RECT glyph = bounds;
        glyph.top += ((bounds.bottom - bounds.top) - size) / 2;
        glyph.bottom = glyph.top + size;
        glyph.left = right ? bounds.right - size - 1 : bounds.left + 1;
        glyph.right = glyph.left + size;
        const bool radio = type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
        const bool checked = (state & BST_CHECKED) != 0;
        if (radio)
        {
            HBRUSH brush = CreateSolidBrush(pushed ? pal.selected : pal.panel);
            HPEN pen = CreatePen(PS_SOLID, 1, enabled && data->hot ? pal.accent : pal.edge);
            HGDIOBJ oldBrush = SelectObject(dc, brush);
            HGDIOBJ oldPen = SelectObject(dc, pen);
            Ellipse(dc, glyph.left, glyph.top, glyph.right, glyph.bottom);
            if (checked)
            {
                SetDCBrushColor(dc, enabled ? pal.accent : pal.muted);
                SelectObject(dc, GetStockObject(DC_BRUSH));
                SelectObject(dc, GetStockObject(NULL_PEN));
                Ellipse(dc, glyph.left + 3, glyph.top + 3, glyph.right - 3, glyph.bottom - 3);
            }
            SelectObject(dc, oldBrush);
            SelectObject(dc, oldPen);
            DeleteObject(brush);
            DeleteObject(pen);
        }
        else
        {
            Fill(dc, glyph, pushed ? pal.selected : pal.panel);
            Outline(dc, glyph, enabled && data->hot ? pal.accent : pal.edge);
            if (state & BST_INDETERMINATE)
            {
                RECT mark = glyph;
                InflateRect(&mark, -3, -size / 3);
                Fill(dc, mark, enabled ? pal.accent : pal.muted);
            }
            else if (checked)
            {
                HPEN pen = CreatePen(PS_SOLID, 2, enabled ? pal.accent : pal.muted);
                HGDIOBJ oldPen = SelectObject(dc, pen);
                MoveToEx(dc, glyph.left + size / 5, glyph.top + size / 2, NULL);
                LineTo(dc, glyph.left + size * 2 / 5, glyph.bottom - size / 4);
                LineTo(dc, glyph.right - size / 5, glyph.top + size / 4);
                SelectObject(dc, oldPen);
                DeleteObject(pen);
            }
        }
        RECT label = bounds;
        if (right)
            label.right = glyph.left - 5;
        else
            label.left = glyph.right + 5;
        const UINT alignment = static_cast<UINT>(style & BS_CENTER);
        format |= alignment == BS_RIGHT ? DT_RIGHT : (alignment == BS_CENTER ? DT_CENTER : DT_LEFT);
        DrawTextW(dc, &caption[0], -1, &label, format);
        if (focused)
            DrawFocusRect(dc, &label);
    }
    RestoreDC(dc, saved);
}

void Forget(WindowData* data)
{
    for (size_t i = 0; i < windows.size(); ++i)
    {
        if (windows[i] == data)
        {
            windows.erase(windows.begin() + i);
            break;
        }
    }
    delete data;
}

void PaintMenuBottomLine(HWND window)
{
    if (!GetMenu(window))
        return;
    RECT rcWin, rcClient;
    GetWindowRect(window, &rcWin);
    GetClientRect(window, &rcClient);
    MapWindowPoints(window, NULL, reinterpret_cast<LPPOINT>(&rcClient), 2);
    HDC dc = GetWindowDC(window);
    if (!dc)
        return;
    RECT line = {
        rcClient.left - rcWin.left,
        rcClient.top - rcWin.top - 1,
        rcClient.right - rcWin.left,
        rcClient.top - rcWin.top
    };
    if (line.bottom > line.top && line.right > line.left)
        Fill(dc, line, Pal().edge);
    ReleaseDC(window, dc);
}

LRESULT CALLBACK MainWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR)
{
    if (message == WM_NCDESTROY)
    {
        if (removeSubclass)
            removeSubclass(window, MainWindowProc, MainSubclassId);
        mainWindowSubclassed = false;
        if (mainWindow == window)
            mainWindow = NULL;
        return defSubclass(window, message, wParam, lParam);
    }

    const bool active = !HighContrast();
    if (active)
    {
        if (message == WM_UAHDRAWMENU)
        {
            UAHMENU* um = reinterpret_cast<UAHMENU*>(lParam);
            MENUBARINFO mbi = { sizeof(mbi) };
            RECT rcWin;
            if (um && um->hdc && GetMenuBarInfo(window, OBJID_MENU, 0, &mbi) && GetWindowRect(window, &rcWin))
            {
                RECT rcBar = mbi.rcBar;
                OffsetRect(&rcBar, -rcWin.left, -rcWin.top);
                const StudioLayout::Palette pal = Pal();
                Fill(um->hdc, rcBar, pal.bg);
                RECT bottom = { rcBar.left, rcBar.bottom - 1, rcBar.right, rcBar.bottom };
                Fill(um->hdc, bottom, pal.edge);
                return 0;
            }
        }
        if (message == WM_UAHDRAWMENUITEM)
        {
            UAHDRAWMENUITEM* udmi = reinterpret_cast<UAHDRAWMENUITEM*>(lParam);
            if (udmi && udmi->dis.hDC)
            {
                wchar_t text[128] = {};
                MENUITEMINFOW mii = {};
                mii.cbSize = sizeof(mii);
                mii.fMask = MIIM_STRING;
                mii.dwTypeData = text;
                mii.cch = sizeof(text) / sizeof(text[0]);
                GetMenuItemInfoW(udmi->um.hmenu, udmi->umi.iPosition, TRUE, &mii);

                const StudioLayout::Palette pal = Pal();
                const bool hot = (udmi->dis.itemState & ODS_HOTLIGHT) != 0;
                const bool selected = (udmi->dis.itemState & ODS_SELECTED) != 0;
                const bool disabled = (udmi->dis.itemState & (ODS_DISABLED | ODS_GRAYED | ODS_INACTIVE)) != 0;
                const bool noAccel = (udmi->dis.itemState & ODS_NOACCEL) != 0;

                const COLORREF bgColor = selected ? pal.selected : (hot ? pal.raised : pal.bg);
                const COLORREF fgColor = disabled ? pal.muted : (selected ? pal.accent : pal.text);
                Fill(udmi->dis.hDC, udmi->dis.rcItem, bgColor);

                const int saved = SaveDC(udmi->dis.hDC);
                if (menuFont)
                    SelectObject(udmi->dis.hDC, menuFont);
                SetBkMode(udmi->dis.hDC, TRANSPARENT);
                SetTextColor(udmi->dis.hDC, fgColor);
                RECT textRc = udmi->dis.rcItem;
                DrawTextW(udmi->dis.hDC, text, -1, &textRc,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | (noAccel ? DT_HIDEPREFIX : 0));
                RestoreDC(udmi->dis.hDC, saved);
                return 0;
            }
        }
        if (message == WM_NCPAINT || message == WM_NCACTIVATE)
        {
            LRESULT res = defSubclass(window, message, wParam, lParam);
            if (IsWindow(window))
                PaintMenuBottomLine(window);
            return res;
        }
    }

    LRESULT res = defSubclass(window, message, wParam, lParam);
    if (IsWindow(window) && (message == WM_SETTINGCHANGE || message == WM_THEMECHANGED))
    {
        TitleBar(window, !HighContrast());
        DrawMenuBar(window);
    }
    return res;
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR reference)
{
    WindowData* data = reinterpret_cast<WindowData*>(reference);
    if (message == WM_NCDESTROY)
    {
        removeSubclass(window, WindowProc, SubclassId);
        Forget(data);
        return defSubclass(window, message, wParam, lParam);
    }
    if (data->dialog && message == WM_INITDIALOG)
    {
        // Let the application populate controls and establish focus first.
        LRESULT result = defSubclass(window, message, wParam, lParam);
        if (IsWindow(window))
            Refresh(window);
        return result;
    }
    const bool active = !HighContrast();
    if (data->dialog && active)
    {
        const StudioLayout::Palette pal = Pal();
        if (message == WM_ERASEBKGND)
        {
            RECT rect;
            GetClientRect(window, &rect);
            FillRect(reinterpret_cast<HDC>(wParam), &rect, backgroundBrush);
            return TRUE;
        }
        if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC)
        {
            HWND control = reinterpret_cast<HWND>(lParam);
            if (StandardControl(control))
            {
                defSubclass(window, message, wParam, lParam);
                HDC dc = reinterpret_cast<HDC>(wParam);
                const bool input = message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX
                    || ClassIs(control, L"Edit") || ClassIs(control, L"ComboBox")
                    || ClassIs(control, L"ListBox");
                SetTextColor(dc, IsWindowEnabled(control) ? pal.text : pal.muted);
                SetBkColor(dc, input ? pal.panel : pal.bg);
                SetBkMode(dc, TRANSPARENT);
                return reinterpret_cast<LRESULT>(input ? surfaceBrush : backgroundBrush);
            }
        }
        if (message == WM_NOTIFY)
        {
            NMHDR* nm = reinterpret_cast<NMHDR*>(lParam);
            if (nm && nm->code == NM_CUSTOMDRAW && ClassIs(nm->hwndFrom, TRACKBAR_CLASSW))
            {
                NMCUSTOMDRAW* cd = reinterpret_cast<NMCUSTOMDRAW*>(lParam);
                if (cd->dwDrawStage == CDDS_PREPAINT)
                {
                    Fill(cd->hdc, cd->rc, pal.bg);
                    return CDRF_NOTIFYITEMDRAW;
                }
                if (cd->dwDrawStage == CDDS_ITEMPREPAINT)
                {
                    if (cd->dwItemSpec == TBCD_TICS)
                        return CDRF_SKIPDEFAULT;
                    if (cd->dwItemSpec == TBCD_CHANNEL)
                    {
                        RECT rail = cd->rc;
                        const int cy = (rail.top + rail.bottom) / 2;
                        rail.top = cy - 2;
                        rail.bottom = cy + 2;
                        Fill(cd->hdc, rail, pal.raised);
                        Outline(cd->hdc, rail, pal.edge);
                        LRESULT mn = SendMessageW(nm->hwndFrom, TBM_GETRANGEMIN, 0, 0);
                        LRESULT mx = SendMessageW(nm->hwndFrom, TBM_GETRANGEMAX, 0, 0);
                        LRESULT pos = SendMessageW(nm->hwndFrom, TBM_GETPOS, 0, 0);
                        if (mx > mn)
                        {
                            double frac = static_cast<double>(pos - mn) / static_cast<double>(mx - mn);
                            if (frac < 0.0) frac = 0.0;
                            if (frac > 1.0) frac = 1.0;
                            RECT activeRail = rail;
                            activeRail.right = activeRail.left + static_cast<LONG>((rail.right - rail.left) * frac);
                            if (activeRail.right > activeRail.left)
                                Fill(cd->hdc, activeRail, pal.accent);
                        }
                        return CDRF_SKIPDEFAULT;
                    }
                    if (cd->dwItemSpec == TBCD_THUMB)
                    {
                        const bool hotOrSel = (cd->uItemState & (CDIS_HOT | CDIS_SELECTED)) != 0;
                        Fill(cd->hdc, cd->rc, hotOrSel ? pal.text : pal.accent);
                        Outline(cd->hdc, cd->rc, pal.accentDark);
                        return CDRF_SKIPDEFAULT;
                    }
                }
            }
        }
    }
    if (active && ClassIs(window, L"Edit"))
    {
        const LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
        const LONG_PTR exStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
        if ((exStyle & WS_EX_CLIENTEDGE) || (style & WS_BORDER))
        {
            if (message == WM_NCPAINT)
            {
                LRESULT res = defSubclass(window, message, wParam, lParam);
                HDC dc = GetWindowDC(window);
                if (dc)
                {
                    const StudioLayout::Palette pal = Pal();
                    RECT rc;
                    GetWindowRect(window, &rc);
                    OffsetRect(&rc, -rc.left, -rc.top);
                    Outline(dc, rc, GetFocus() == window ? pal.accent : pal.edge);
                    if (exStyle & WS_EX_CLIENTEDGE)
                    {
                        InflateRect(&rc, -1, -1);
                        Outline(dc, rc, pal.panel);
                    }
                    ReleaseDC(window, dc);
                }
                return res;
            }
            if (message == WM_SETFOCUS || message == WM_KILLFOCUS)
            {
                LRESULT res = defSubclass(window, message, wParam, lParam);
                if (IsWindow(window))
                    RedrawWindow(window, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
                return res;
            }
        }
    }
    if (active && PaintableButton(window))
    {
        if (message == WM_PAINT)
        {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(window, &paint);
            PaintButton(data, dc);
            EndPaint(window, &paint);
            return 0;
        }
        if (message == WM_PRINTCLIENT)
        {
            PaintButton(data, reinterpret_cast<HDC>(wParam));
            return 0;
        }
        if (message == WM_ERASEBKGND)
            return TRUE;
        if (message == WM_MOUSEMOVE && !data->hot)
        {
            data->hot = true;
            TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, window, 0 };
            TrackMouseEvent(&track);
            InvalidateRect(window, NULL, FALSE);
        }
        if (message == WM_MOUSELEAVE)
        {
            data->hot = false;
            InvalidateRect(window, NULL, FALSE);
        }
    }
    if (active && PaintableComboBox(window))
    {
        if (message == WM_PAINT)
        {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(window, &paint);
            PaintComboBox(data, dc);
            EndPaint(window, &paint);
            return 0;
        }
        if (message == WM_PRINTCLIENT)
        {
            PaintComboBox(data, reinterpret_cast<HDC>(wParam));
            return 0;
        }
        if (message == WM_ERASEBKGND)
            return TRUE;
        if (message == WM_MOUSEMOVE && !data->hot)
        {
            data->hot = true;
            TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, window, 0 };
            TrackMouseEvent(&track);
            InvalidateRect(window, NULL, FALSE);
        }
        if (message == WM_MOUSELEAVE)
        {
            data->hot = false;
            InvalidateRect(window, NULL, FALSE);
        }
    }
    const bool dialog = data->dialog;
    const bool isCombo = PaintableComboBox(window);
    LRESULT result = defSubclass(window, message, wParam, lParam);
    // Native handlers may destroy the window synchronously; do not use data here.
    if (!IsWindow(window))
        return result;
    if (dialog && (message == WM_SETTINGCHANGE || message == WM_THEMECHANGED))
        Refresh(window);
    if (dialog && active && message == WM_COMMAND)
    {
        const WORD code = HIWORD(wParam);
        if (code == CBN_SELCHANGE || code == CBN_DROPDOWN || code == CBN_CLOSEUP)
            InvalidateRect(reinterpret_cast<HWND>(lParam), NULL, FALSE);
    }
    if ((isCombo && (message == CB_SETCURSEL || message == WM_MOUSEWHEEL))
        || message == WM_ENABLE || message == WM_SETFOCUS || message == WM_KILLFOCUS
        || message == BM_SETCHECK || message == BM_SETSTATE || message == BM_SETSTYLE
        || message == WM_SETTEXT || message == WM_UPDATEUISTATE
        || message == WM_LBUTTONDOWN || message == WM_LBUTTONUP
        || message == WM_KEYDOWN || message == WM_KEYUP)
        InvalidateRect(window, NULL, FALSE);
    return result;
}

LRESULT CALLBACK CreationHook(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HCBT_CREATEWND)
    {
        HWND window = reinterpret_cast<HWND>(wParam);
        const CBT_CREATEWND* creation = reinterpret_cast<const CBT_CREATEWND*>(lParam);
        HWND parent = creation->lpcs->hwndParent;
        bool belongs = IsDialog(window);
        // Do not theme separate owned application windows, only dialog children.
        if (creation->lpcs->style & WS_CHILD)
        {
            for (HWND ancestor = parent; ancestor && !belongs; ancestor = GetParent(ancestor))
                belongs = IsDialog(ancestor);
        }
        if (belongs)
            Attach(window);
    }
    return CallNextHookEx(hook, code, wParam, lParam);
}
}

void ApplyMainWindow(HWND window)
{
    if (!window)
        return;
    mainWindow = window;
    if (!HighContrast())
        TitleBar(window, true);
    if (setSubclass && !mainWindowSubclassed)
    {
        if (setSubclass(window, MainWindowProc, MainSubclassId, 0))
            mainWindowSubclassed = true;
    }
    RefreshMainWindow(window);
}

void RefreshMainWindow(HWND window)
{
    if (!window || !IsWindow(window))
        return;
    const bool active = !HighContrast();
    TitleBar(window, active);
    DrawMenuBar(window);
    RedrawWindow(window, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
}

void SetTheme(int themeId)
{
    themeId = StudioLayout::ValidTheme(themeId);
    if (currentTheme == themeId && backgroundBrush && surfaceBrush)
        return;
    currentTheme = themeId;
    RebuildBrushes();
    for (size_t i = 0; i < windows.size(); ++i)
    {
        if (windows[i]->dialog && IsWindow(windows[i]->window))
            Refresh(windows[i]->window);
    }
    if (mainWindow && IsWindow(mainWindow))
        RefreshMainWindow(mainWindow);
}

int GetTheme()
{
    return currentTheme;
}

bool Install()
{
    const DWORD thread = GetCurrentThreadId();
    if (ownerThread)
        return ownerThread == thread && hook != NULL;
    ownerThread = thread;
    controlsModule = LoadLibraryW(L"comctl32.dll");
    dwmModule = LoadLibraryW(L"dwmapi.dll");
    uxthemeModule = LoadLibraryW(L"uxtheme.dll");
    if (controlsModule)
    {
        setSubclass = reinterpret_cast<SetSubclassFn>(GetProcAddress(controlsModule, "SetWindowSubclass"));
        removeSubclass = reinterpret_cast<RemoveSubclassFn>(GetProcAddress(controlsModule, "RemoveWindowSubclass"));
        defSubclass = reinterpret_cast<DefSubclassFn>(GetProcAddress(controlsModule, "DefSubclassProc"));
    }
    if (dwmModule)
        dwmAttribute = reinterpret_cast<DwmAttributeFn>(GetProcAddress(dwmModule, "DwmSetWindowAttribute"));
    if (uxthemeModule)
    {
        setWindowTheme = reinterpret_cast<SetWindowThemeFn>(GetProcAddress(uxthemeModule, "SetWindowTheme"));
        allowDarkModeForWindow = reinterpret_cast<AllowDarkModeForWindowFn>(
            GetProcAddress(uxthemeModule, MAKEINTRESOURCEA(133)));
        setPreferredAppMode = reinterpret_cast<SetPreferredAppModeFn>(
            GetProcAddress(uxthemeModule, MAKEINTRESOURCEA(135)));
        flushMenuThemes = reinterpret_cast<FlushMenuThemesFn>(
            GetProcAddress(uxthemeModule, MAKEINTRESOURCEA(136)));
        if (setPreferredAppMode)
            setPreferredAppMode(1); // AllowDark
        if (flushMenuThemes)
            flushMenuThemes();
    }
    RebuildBrushes();

    NONCLIENTMETRICSW ncm = {};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
        menuFont = CreateFontIndirectW(&ncm.lfMenuFont);

    if (setSubclass && removeSubclass && defSubclass && backgroundBrush && surfaceBrush)
        hook = SetWindowsHookExW(WH_CBT, CreationHook, NULL, thread);
    if (!hook)
    {
        Shutdown();
        return false;
    }
    return true;
}

void Shutdown()
{
    if (!ownerThread || ownerThread != GetCurrentThreadId())
        return;
    if (hook)
    {
        UnhookWindowsHookEx(hook);
        hook = NULL;
    }
    if (mainWindow && mainWindowSubclassed && removeSubclass)
    {
        removeSubclass(mainWindow, MainWindowProc, MainSubclassId);
        mainWindowSubclassed = false;
        mainWindow = NULL;
    }
    while (!windows.empty())
    {
        WindowData* data = windows.back();
        windows.pop_back();
        HWND window = data->window;
        removeSubclass(window, WindowProc, SubclassId);
        if (data->dialog)
            TitleBar(window, false);
        RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
        delete data;
    }
    if (menuFont) DeleteObject(menuFont);
    if (surfaceBrush) DeleteObject(surfaceBrush);
    if (backgroundBrush) DeleteObject(backgroundBrush);
    menuFont = NULL;
    surfaceBrush = backgroundBrush = NULL;
    setSubclass = NULL;
    removeSubclass = NULL;
    defSubclass = NULL;
    dwmAttribute = NULL;
    setWindowTheme = NULL;
    allowDarkModeForWindow = NULL;
    setPreferredAppMode = NULL;
    flushMenuThemes = NULL;
    if (uxthemeModule) FreeLibrary(uxthemeModule);
    if (dwmModule) FreeLibrary(dwmModule);
    if (controlsModule) FreeLibrary(controlsModule);
    uxthemeModule = dwmModule = controlsModule = NULL;
    ownerThread = 0;
}
}
