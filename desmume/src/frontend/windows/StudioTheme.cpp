#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "StudioTheme.h"
#include <windows.h>
#include <commctrl.h>
#include <new>
#include <vector>

namespace StudioTheme
{
namespace
{
const COLORREF Background = RGB(27, 32, 31);
const COLORREF Surface = RGB(38, 45, 42);
const COLORREF Raised = RGB(48, 58, 52);
const COLORREF Hover = RGB(59, 76, 65);
const COLORREF Pressed = RGB(35, 66, 47);
const COLORREF Border = RGB(81, 99, 87);
const COLORREF Text = RGB(225, 232, 226);
const COLORREF Muted = RGB(137, 153, 142);
const COLORREF Accent = RGB(182, 204, 148);
const UINT_PTR SubclassId = 0x5354484D;

typedef BOOL (WINAPI *SetSubclassFn)(HWND, SUBCLASSPROC, UINT_PTR, DWORD_PTR);
typedef BOOL (WINAPI *RemoveSubclassFn)(HWND, SUBCLASSPROC, UINT_PTR);
typedef LRESULT (WINAPI *DefSubclassFn)(HWND, UINT, WPARAM, LPARAM);
typedef HRESULT (WINAPI *DwmAttributeFn)(HWND, DWORD, LPCVOID, DWORD);

struct WindowData
{
    HWND window;
    bool dialog;
    bool hot;
    bool fontApplied;
    HFONT oldFont;
};

DWORD ownerThread = 0;
HHOOK hook = NULL;
HMODULE controlsModule = NULL;
HMODULE dwmModule = NULL;
SetSubclassFn setSubclass = NULL;
RemoveSubclassFn removeSubclass = NULL;
DefSubclassFn defSubclass = NULL;
DwmAttributeFn dwmAttribute = NULL;
HBRUSH backgroundBrush = NULL;
HBRUSH surfaceBrush = NULL;
HFONT font = NULL;
std::vector<WindowData*> windows;

LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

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
        || ClassIs(window, L"ListBox") || ClassIs(window, WC_TABCONTROLW);
}

void TitleBar(HWND window, bool dark)
{
    if (!dwmAttribute || (GetWindowLongPtrW(window, GWL_STYLE) & WS_CHILD))
        return;
    BOOL enabled = dark ? TRUE : FALSE;
    // 20 is DWMWA_USE_IMMERSIVE_DARK_MODE; older Windows 10 uses 19.
    if (FAILED(dwmAttribute(window, 20, &enabled, sizeof(enabled))))
        dwmAttribute(window, 19, &enabled, sizeof(enabled));
}

void ApplyFont(WindowData* data)
{
    if (!data->fontApplied && StandardControl(data->window))
    {
        data->oldFont = reinterpret_cast<HFONT>(SendMessageW(data->window, WM_GETFONT, 0, 0));
        data->fontApplied = true;
        SendMessageW(data->window, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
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
    data->fontApplied = false;
    data->oldFont = NULL;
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
        if (active)
            ApplyFont(data);
    }
    RedrawWindow(dialog, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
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

void PaintButton(WindowData* data, HDC dc)
{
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
    SetTextColor(dc, enabled ? Text : Muted);
    // A group box is transparent inside: painting its whole client area can
    // cover sibling controls when it is invalidated independently.
    if (type != BS_GROUPBOX)
        Fill(dc, bounds, Background);

    if (type == BS_GROUPBOX)
    {
        RECT frame = bounds;
        frame.top += unit / 2;
        Outline(dc, frame, Border);
        RECT label = bounds;
        label.left += unit / 2;
        label.right -= unit / 2;
        label.bottom = label.top + unit + 2;
        RECT measure = label;
        DrawTextW(dc, &caption[0], -1, &measure, DT_CALCRECT | DT_SINGLELINE);
        RECT erase = label;
        erase.right = (measure.right + 6 < label.right) ? measure.right + 6 : label.right;
        Fill(dc, erase, Background);
        label.left += 3;
        DrawTextW(dc, &caption[0], -1, &label, DT_SINGLELINE | (format & DT_HIDEPREFIX));
    }
    else if (pushButton)
    {
        const bool checked = (state & (BST_CHECKED | BST_INDETERMINATE)) != 0;
        Fill(dc, bounds, pushed || checked ? Pressed : (data->hot && enabled ? Hover : Raised));
        Outline(dc, bounds, enabled && (focused || type == BS_DEFPUSHBUTTON) ? Accent : Border);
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
            HBRUSH brush = CreateSolidBrush(pushed ? Pressed : Surface);
            HPEN pen = CreatePen(PS_SOLID, 1, enabled && data->hot ? Accent : Border);
            HGDIOBJ oldBrush = SelectObject(dc, brush);
            HGDIOBJ oldPen = SelectObject(dc, pen);
            Ellipse(dc, glyph.left, glyph.top, glyph.right, glyph.bottom);
            if (checked)
            {
                SetDCBrushColor(dc, enabled ? Accent : Muted);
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
            Fill(dc, glyph, pushed ? Pressed : Surface);
            Outline(dc, glyph, enabled && data->hot ? Accent : Border);
            if (state & BST_INDETERMINATE)
            {
                RECT mark = glyph;
                InflateRect(&mark, -3, -size / 3);
                Fill(dc, mark, enabled ? Accent : Muted);
            }
            else if (checked)
            {
                HPEN pen = CreatePen(PS_SOLID, 2, enabled ? Accent : Muted);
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
                    || ClassIs(control, L"Edit") || ClassIs(control, L"ComboBox");
                SetTextColor(dc, IsWindowEnabled(control) ? Text : Muted);
                SetBkColor(dc, input ? Surface : Background);
                SetBkMode(dc, TRANSPARENT);
                return reinterpret_cast<LRESULT>(input ? surfaceBrush : backgroundBrush);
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
    const bool dialog = data->dialog;
    LRESULT result = defSubclass(window, message, wParam, lParam);
    // Native handlers may destroy the window synchronously; do not use data here.
    if (!IsWindow(window))
        return result;
    if (dialog && (message == WM_SETTINGCHANGE || message == WM_THEMECHANGED))
        Refresh(window);
    if (message == WM_ENABLE || message == WM_SETFOCUS || message == WM_KILLFOCUS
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
    if (!window || HighContrast()) return;
    TitleBar(window, true);
}

bool Install()
{
    const DWORD thread = GetCurrentThreadId();
    if (ownerThread)
        return ownerThread == thread && hook != NULL;
    ownerThread = thread;
    controlsModule = LoadLibraryW(L"comctl32.dll");
    dwmModule = LoadLibraryW(L"dwmapi.dll");
    if (controlsModule)
    {
        setSubclass = reinterpret_cast<SetSubclassFn>(GetProcAddress(controlsModule, "SetWindowSubclass"));
        removeSubclass = reinterpret_cast<RemoveSubclassFn>(GetProcAddress(controlsModule, "RemoveWindowSubclass"));
        defSubclass = reinterpret_cast<DefSubclassFn>(GetProcAddress(controlsModule, "DefSubclassProc"));
    }
    if (dwmModule)
        dwmAttribute = reinterpret_cast<DwmAttributeFn>(GetProcAddress(dwmModule, "DwmSetWindowAttribute"));
    backgroundBrush = CreateSolidBrush(Background);
    surfaceBrush = CreateSolidBrush(Surface);
    HDC dc = GetDC(NULL);
    const int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSY) : 96;
    if (dc)
        ReleaseDC(NULL, dc);
    font = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    if (setSubclass && removeSubclass && defSubclass && backgroundBrush && surfaceBrush && font)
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
    while (!windows.empty())
    {
        WindowData* data = windows.back();
        windows.pop_back();
        HWND window = data->window;
        removeSubclass(window, WindowProc, SubclassId);
        if (data->fontApplied && reinterpret_cast<HFONT>(SendMessageW(window, WM_GETFONT, 0, 0)) == font)
            SendMessageW(window, WM_SETFONT, reinterpret_cast<WPARAM>(data->oldFont), TRUE);
        if (data->dialog)
            TitleBar(window, false);
        RedrawWindow(window, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
        delete data;
    }
    if (font) DeleteObject(font);
    if (surfaceBrush) DeleteObject(surfaceBrush);
    if (backgroundBrush) DeleteObject(backgroundBrush);
    font = NULL;
    surfaceBrush = backgroundBrush = NULL;
    setSubclass = NULL;
    removeSubclass = NULL;
    defSubclass = NULL;
    dwmAttribute = NULL;
    if (dwmModule) FreeLibrary(dwmModule);
    if (controlsModule) FreeLibrary(controlsModule);
    dwmModule = controlsModule = NULL;
    ownerThread = 0;
}
}
