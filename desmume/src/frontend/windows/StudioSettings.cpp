#include "StudioSettings.h"
#include "resource.h"

namespace StudioSettings
{
namespace
{
const wchar_t kClassName[] = L"DeSmuME.StudioSettings";
const int kCategoryBase = 100;
const int kActionBase = 200;
const int kClose = 300;
const int kMaxActions = 16;
const COLORREF kBackground = RGB(25, 29, 28);
const COLORREF kSidebar = RGB(20, 24, 23);
const COLORREF kCard = RGB(36, 43, 40);
const COLORREF kSelected = RGB(49, 58, 45);
const COLORREF kGreen = RGB(182, 204, 148);
const COLORREF kText = RGB(235, 240, 237);
const COLORREF kMuted = RGB(161, 176, 168);

struct Action
{
    const wchar_t* title;
    const wchar_t* detail;
    UINT command;
};
struct Category
{
    const wchar_t* title;
    const wchar_t* description;
    const Action* actions;
    int count;
};
#define ACTION_COUNT(a) static_cast<int>(sizeof(a) / sizeof(a[0]))
const Action kDisplay[] = {
    { L"\u041a\u043e\u043c\u043f\u043e\u043d\u043e\u0432\u043a\u0430 Studio", L"\u041e\u0441\u043d\u043e\u0432\u043d\u043e\u0439 \u044d\u043a\u0440\u0430\u043d \u0438 \u043c\u0430\u043b\u044b\u0439 \u0441\u043f\u0440\u0430\u0432\u0430 \u043f\u043e \u0446\u0435\u043d\u0442\u0440\u0443", IDM_STUDIO_LAYOUT },
    { L"\u042d\u043a\u0440\u0430\u043d\u044b \u043f\u043e \u0432\u0435\u0440\u0442\u0438\u043a\u0430\u043b\u0438", L"\u041e\u0434\u0438\u043d \u044d\u043a\u0440\u0430\u043d \u043d\u0430\u0434 \u0434\u0440\u0443\u0433\u0438\u043c", ID_LCDS_VERTICAL },
    { L"\u042d\u043a\u0440\u0430\u043d\u044b \u043f\u043e \u0433\u043e\u0440\u0438\u0437\u043e\u043d\u0442\u0430\u043b\u0438", L"\u0414\u0432\u0430 \u044d\u043a\u0440\u0430\u043d\u0430 \u0440\u044f\u0434\u043e\u043c", ID_LCDS_HORIZONTAL },
    { L"\u041e\u0434\u0438\u043d \u044d\u043a\u0440\u0430\u043d", L"\u041f\u043e\u043a\u0430\u0437\u0430\u0442\u044c \u0442\u043e\u043b\u044c\u043a\u043e \u043e\u0434\u0438\u043d \u044d\u043a\u0440\u0430\u043d", ID_LCDS_ONE },
    { L"\u041f\u043e\u043c\u0435\u043d\u044f\u0442\u044c \u044d\u043a\u0440\u0430\u043d\u044b", L"\u041d\u0438\u0436\u043d\u0438\u0439 \u044d\u043a\u0440\u0430\u043d \u043f\u0435\u0440\u0432\u044b\u043c", ID_LCDS_SWAP },
    { L"\u041e\u0431\u044b\u0447\u043d\u044b\u0439 \u043f\u043e\u0440\u044f\u0434\u043e\u043a", L"\u0412\u0435\u0440\u0445\u043d\u0438\u0439 \u044d\u043a\u0440\u0430\u043d \u043f\u0435\u0440\u0432\u044b\u043c", ID_LCDS_NOSWAP },
    { L"\u0420\u0430\u0437\u043c\u0435\u0440 \u043e\u043a\u043d\u0430: 2x", L"\u0414\u0432\u043e\u0439\u043d\u043e\u0439 \u0440\u0430\u0437\u043c\u0435\u0440 \u043e\u043a\u043d\u0430", IDC_WINDOW2X },
    { L"\u0421\u043e\u0445\u0440\u0430\u043d\u044f\u0442\u044c \u043f\u0440\u043e\u043f\u043e\u0440\u0446\u0438\u0438", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 \u043f\u0440\u043e\u043f\u043e\u0440\u0446\u0438\u0439", IDC_FORCERATIO },
    { L"\u041e\u043a\u043e\u043d\u043d\u044b\u0439 \u043f\u043e\u043b\u043d\u044b\u0439 \u044d\u043a\u0440\u0430\u043d", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u043e\u043a\u043e\u043d\u043d\u044b\u0439 \u043f\u043e\u043b\u043d\u043e\u044d\u043a\u0440\u0430\u043d\u043d\u044b\u0439 \u0440\u0435\u0436\u0438\u043c", IDM_FS_WINDOW },
    { L"\u041c\u0435\u043d\u044e \u0432 \u043f\u043e\u043b\u043d\u043e\u043c \u044d\u043a\u0440\u0430\u043d\u0435", L"\u041f\u043e\u043a\u0430\u0437\u0430\u0442\u044c \u0438\u043b\u0438 \u0441\u043a\u0440\u044b\u0442\u044c \u0441\u0442\u0440\u043e\u043a\u0443 \u043c\u0435\u043d\u044e", IDM_FS_MENU },
    { L"\u0421\u043a\u0440\u044b\u0432\u0430\u0442\u044c \u043a\u0443\u0440\u0441\u043e\u0440", L"\u0410\u0432\u0442\u043e\u0441\u043a\u0440\u044b\u0442\u0438\u0435 \u0432 \u043f\u043e\u043b\u043d\u043e\u044d\u043a\u0440\u0430\u043d\u043d\u043e\u043c \u0440\u0435\u0436\u0438\u043c\u0435", IDM_FS_HIDE_CURSOR },
    { L"\u041f\u043e\u0432\u043e\u0440\u043e\u0442: 0 \u0433\u0440\u0430\u0434\u0443\u0441\u043e\u0432", L"\u041e\u0431\u044b\u0447\u043d\u0430\u044f \u043e\u0440\u0438\u0435\u043d\u0442\u0430\u0446\u0438\u044f \u044d\u043a\u0440\u0430\u043d\u043e\u0432", IDC_ROTATE0 },
    { L"\u041f\u043e\u0432\u043e\u0440\u043e\u0442: 90 \u0433\u0440\u0430\u0434\u0443\u0441\u043e\u0432", L"\u041f\u043e\u0432\u043e\u0440\u043e\u0442 \u043f\u043e \u0447\u0430\u0441\u043e\u0432\u043e\u0439 \u0441\u0442\u0440\u0435\u043b\u043a\u0435", IDC_ROTATE90 },
    { L"\u0421\u043e\u043e\u0442\u043d\u043e\u0448\u0435\u043d\u0438\u0435 \u044d\u043a\u0440\u0430\u043d\u043e\u0432 1,3 : 0,7", L"\u0423\u0432\u0435\u043b\u0438\u0447\u0438\u0442\u044c \u043e\u0441\u043d\u043e\u0432\u043d\u043e\u0439 \u044d\u043a\u0440\u0430\u043d", IDC_SCR_RATIO_1p3 },
    { L"\u041f\u043e \u0446\u0435\u043d\u0442\u0440\u0443 \u0432\u0435\u0440\u0442\u0438\u043a\u0430\u043b\u0438", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0432\u044b\u0440\u0430\u0432\u043d\u0438\u0432\u0430\u043d\u0438\u0435 \u044d\u043a\u0440\u0430\u043d\u043e\u0432", IDC_SCR_VCENTER }
};
const Action kGraphics[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 3D...", L"\u0420\u0435\u043d\u0434\u0435\u0440\u0435\u0440, \u0442\u043e\u0447\u043d\u043e\u0441\u0442\u044c \u0438 \u0443\u043b\u0443\u0447\u0448\u0435\u043d\u0438\u044f", IDM_3DCONFIG },
    { L"\u0412\u044b\u0432\u043e\u0434 OpenGL", L"\u0412\u044b\u0432\u043e\u0434 \u0438\u0437\u043e\u0431\u0440\u0430\u0436\u0435\u043d\u0438\u044f \u0447\u0435\u0440\u0435\u0437 OpenGL", ID_DISPLAYMETHOD_OPENGL },
    { L"\u0410\u043f\u043f\u0430\u0440\u0430\u0442\u043d\u044b\u0439 DirectDraw", L"\u0410\u043f\u043f\u0430\u0440\u0430\u0442\u043d\u044b\u0439 \u0432\u044b\u0432\u043e\u0434 \u0447\u0435\u0440\u0435\u0437 DirectDraw", ID_DISPLAYMETHOD_DIRECTDRAWHW },
    { L"\u0424\u0438\u043b\u044c\u0442\u0440\u0430\u0446\u0438\u044f \u0432\u044b\u0432\u043e\u0434\u0430", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0444\u0438\u043b\u044c\u0442\u0440\u0430\u0446\u0438\u044e \u0438\u0437\u043e\u0431\u0440\u0430\u0436\u0435\u043d\u0438\u044f", ID_DISPLAYMETHOD_FILTER },
    { L"\u0412\u0435\u0440\u0442\u0438\u043a\u0430\u043b\u044c\u043d\u0430\u044f \u0441\u0438\u043d\u0445\u0440\u043e\u043d\u0438\u0437\u0430\u0446\u0438\u044f", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0441\u0438\u043d\u0445\u0440\u043e\u043d\u0438\u0437\u0430\u0446\u0438\u044e \u043a\u0430\u0434\u0440\u043e\u0432", ID_DISPLAYMETHOD_VSYNC },
    { L"\u0411\u0435\u0437 \u0444\u0438\u043b\u044c\u0442\u0440\u0430 \u0443\u0432\u0435\u043b\u0438\u0447\u0435\u043d\u0438\u044f", L"\u041e\u0442\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u0444\u0438\u043b\u044c\u0442\u0440 \u043c\u0430\u0441\u0448\u0442\u0430\u0431\u0438\u0440\u043e\u0432\u0430\u043d\u0438\u044f", IDM_RENDER_NORMAL },
    { L"\u041c\u0430\u0441\u0448\u0442\u0430\u0431\u0438\u0440\u043e\u0432\u0430\u043d\u0438\u0435 HQ2x", L"\u0418\u0441\u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u044c \u0444\u0438\u043b\u044c\u0442\u0440 HQ2x", IDM_RENDER_HQ2X },
    { L"\u0411\u0438\u043b\u0438\u043d\u0435\u0439\u043d\u043e\u0435 \u0443\u0432\u0435\u043b\u0438\u0447\u0435\u043d\u0438\u0435", L"\u0418\u0441\u043f\u043e\u043b\u044c\u0437\u043e\u0432\u0430\u0442\u044c \u0431\u0438\u043b\u0438\u043d\u0435\u0439\u043d\u044b\u0439 \u0444\u0438\u043b\u044c\u0442\u0440", IDM_RENDER_BILINEAR }
};
const Action kAudio[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u0437\u0432\u0443\u043a\u0430...", L"\u0423\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u043e \u0432\u044b\u0432\u043e\u0434\u0430, \u0433\u0440\u043e\u043c\u043a\u043e\u0441\u0442\u044c \u0438 \u0441\u0438\u043d\u0445\u0440\u043e\u043d\u0438\u0437\u0430\u0446\u0438\u044f", IDM_SOUNDSETTINGS },
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u043c\u0438\u043a\u0440\u043e\u0444\u043e\u043d\u0430...", L"\u0418\u0441\u0442\u043e\u0447\u043d\u0438\u043a \u043c\u0438\u043a\u0440\u043e\u0444\u043e\u043d\u0430 \u0438 \u0437\u0432\u0443\u043a\u043e\u0432\u044b\u0435 \u043e\u0431\u0440\u0430\u0437\u0446\u044b", IDM_MICROPHONESETTINGS },
    { L"\u0421\u043e\u0441\u0442\u043e\u044f\u043d\u0438\u0435 \u0437\u0432\u0443\u043a\u0430", L"\u041f\u0440\u043e\u0441\u043c\u043e\u0442\u0440 \u0437\u0432\u0443\u043a\u043e\u0432\u044b\u0445 \u043a\u0430\u043d\u0430\u043b\u043e\u0432 \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u0430", IDM_SOUND_VIEW }
};
const Action kControls[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u0443\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u044f...", L"\u041d\u0430\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u044f \u043a\u043b\u0430\u0432\u0438\u0430\u0442\u0443\u0440\u044b \u0438 \u0433\u0435\u0439\u043c\u043f\u0430\u0434\u0430", IDM_CONFIG },
    { L"\u0413\u043e\u0440\u044f\u0447\u0438\u0435 \u043a\u043b\u0430\u0432\u0438\u0448\u0438...", L"\u041d\u0430\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u044f \u043a\u043e\u043c\u0430\u043d\u0434 \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u0430", IDM_HOTKEY_CONFIG },
    { L"\u0424\u043e\u043d\u043e\u0432\u044b\u0439 \u0432\u0432\u043e\u0434", L"\u0412\u0432\u043e\u0434 \u043f\u0440\u0438 \u043d\u0435\u0430\u043a\u0442\u0438\u0432\u043d\u043e\u043c \u043e\u043a\u043d\u0435 \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u0430", IDC_BACKGROUNDINPUT },
    { L"\u041f\u0430\u0443\u0437\u0430 \u0432 \u0444\u043e\u043d\u0435", L"\u041f\u0430\u0443\u0437\u0430 \u043f\u0440\u0438 \u043f\u043e\u0442\u0435\u0440\u0435 \u0444\u043e\u043a\u0443\u0441\u0430", IDC_BACKGROUNDPAUSE }
};
const Action kEmulation[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u044d\u043c\u0443\u043b\u044f\u0446\u0438\u0438...", L"\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u044f\u0434\u0440\u0430 \u0438 \u0441\u043e\u0432\u043c\u0435\u0441\u0442\u0438\u043c\u043e\u0441\u0442\u0438", IDM_EMULATIONSETTINGS },
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u043f\u0440\u043e\u0448\u0438\u0432\u043a\u0438...", L"\u041f\u0440\u043e\u0444\u0438\u043b\u044c \u044d\u043c\u0443\u043b\u0438\u0440\u0443\u0435\u043c\u043e\u0439 Nintendo DS", IDM_FIRMSETTINGS },
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 Wi-Fi...", L"\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u0441\u0435\u0442\u0435\u0432\u043e\u0433\u043e \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u044f", IDM_WIFISETTINGS },
    { L"\u041e\u0433\u0440\u0430\u043d\u0438\u0447\u0435\u043d\u0438\u0435 \u0447\u0430\u0441\u0442\u043e\u0442\u044b \u043a\u0430\u0434\u0440\u043e\u0432", L"\u041f\u0435\u0440\u0435\u043a\u043b\u044e\u0447\u0438\u0442\u044c \u043e\u0433\u0440\u0430\u043d\u0438\u0447\u0438\u0442\u0435\u043b\u044c \u0441\u043a\u043e\u0440\u043e\u0441\u0442\u0438", IDC_FRAMELIMIT },
    { L"\u0411\u0435\u0437 \u043f\u0440\u043e\u043f\u0443\u0441\u043a\u0430 \u043a\u0430\u0434\u0440\u043e\u0432", L"\u041e\u0442\u043e\u0431\u0440\u0430\u0436\u0430\u0442\u044c \u043a\u0430\u0436\u0434\u044b\u0439 \u043a\u0430\u0434\u0440", IDC_FRAMESKIP0 }
};
const Action kSaves[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u043f\u0443\u0442\u0435\u0439...", L"\u041f\u0430\u043f\u043a\u0438 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0439, \u0441\u043e\u0441\u0442\u043e\u044f\u043d\u0438\u0439 \u0438 \u0441\u043d\u0438\u043c\u043a\u043e\u0432", IDM_PATHSETTINGS },
    { L"\u0412\u0441\u0442\u0440\u043e\u0435\u043d\u043d\u043e\u0435 \u043e\u043f\u0440\u0435\u0434\u0435\u043b\u0435\u043d\u0438\u0435", L"\u041e\u043f\u0440\u0435\u0434\u0435\u043b\u044f\u0442\u044c \u0442\u0438\u043f \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u043e\u043c", IDM_AUTODETECTSAVETYPE_INTERNAL },
    { L"\u041e\u043f\u0440\u0435\u0434\u0435\u043b\u0435\u043d\u0438\u0435 \u043f\u043e \u0431\u0430\u0437\u0435", L"\u041e\u043f\u0440\u0435\u0434\u0435\u043b\u044f\u0442\u044c \u0442\u0438\u043f \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f \u043f\u043e \u0431\u0430\u0437\u0435 \u0434\u0430\u043d\u043d\u044b\u0445", IDM_AUTODETECTSAVETYPE_FROMDATABASE },
    { L"\u0418\u043c\u043f\u043e\u0440\u0442 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f...", L"\u0417\u0430\u0433\u0440\u0443\u0437\u0438\u0442\u044c \u0438\u0433\u0440\u043e\u0432\u043e\u0435 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 \u0438\u0437 \u0444\u0430\u0439\u043b\u0430", IDM_IMPORTBACKUPMEMORY },
    { L"\u042d\u043a\u0441\u043f\u043e\u0440\u0442 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f...", L"\u0417\u0430\u043f\u0438\u0441\u0430\u0442\u044c \u0438\u0433\u0440\u043e\u0432\u043e\u0435 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0435 \u0432 \u0444\u0430\u0439\u043b", IDM_EXPORTBACKUPMEMORY }
};
const Action kSlots[] = {
    { L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u0441\u043b\u043e\u0442\u0430 1...", L"\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u0441\u043b\u043e\u0442\u0430 \u043a\u0430\u0440\u0442\u0440\u0438\u0434\u0436\u0430 DS", IDM_SLOT1 },
    { L"\u0421\u043b\u043e\u0442 2 / GBA...", L"\u0423\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u0430 \u0440\u0430\u0441\u0448\u0438\u0440\u0435\u043d\u0438\u044f \u0438 \u0441\u043b\u043e\u0442 GBA", IDM_GBASLOT }
};
const Action kTools[] = {
    { L"\u0421\u043f\u0438\u0441\u043e\u043a \u0447\u0438\u0442\u043e\u0432...", L"\u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435 \u0447\u0438\u0442\u0430\u043c\u0438 \u0442\u0435\u043a\u0443\u0449\u0435\u0439 \u0438\u0433\u0440\u044b", IDM_CHEATS_LIST },
    { L"\u041f\u043e\u0438\u0441\u043a \u0447\u0438\u0442\u043e\u0432...", L"\u041f\u043e\u0438\u0441\u043a \u0437\u043d\u0430\u0447\u0435\u043d\u0438\u0439 \u0432 \u043f\u0430\u043c\u044f\u0442\u0438 \u0438\u0433\u0440\u044b", IDM_CHEATS_SEARCH },
    { L"\u041d\u0430\u0431\u043b\u044e\u0434\u0435\u043d\u0438\u0435 \u0437\u0430 \u043f\u0430\u043c\u044f\u0442\u044c\u044e...", L"\u041e\u0442\u0441\u043b\u0435\u0436\u0438\u0432\u0430\u043d\u0438\u0435 \u0432\u044b\u0431\u0440\u0430\u043d\u043d\u044b\u0445 \u0430\u0434\u0440\u0435\u0441\u043e\u0432", ID_RAM_WATCH },
    { L"\u041f\u043e\u0438\u0441\u043a \u0432 \u043f\u0430\u043c\u044f\u0442\u0438...", L"\u041f\u043e\u0438\u0441\u043a \u0432 \u043f\u0430\u043c\u044f\u0442\u0438 \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u0430", ID_RAM_SEARCH },
    { L"\u041f\u0440\u043e\u0441\u043c\u043e\u0442\u0440 \u043f\u0430\u043c\u044f\u0442\u0438", L"\u041e\u0442\u043a\u0440\u044b\u0442\u044c \u0438\u043d\u0441\u0442\u0440\u0443\u043c\u0435\u043d\u0442 \u043f\u0440\u043e\u0441\u043c\u043e\u0442\u0440\u0430 \u043f\u0430\u043c\u044f\u0442\u0438", IDM_MEMORY },
    { L"\u0414\u0438\u0437\u0430\u0441\u0441\u0435\u043c\u0431\u043b\u0435\u0440", L"\u041e\u0442\u043a\u0440\u044b\u0442\u044c \u0448\u0442\u0430\u0442\u043d\u044b\u0439 \u043e\u0442\u043b\u0430\u0434\u0447\u0438\u043a", IDM_DISASSEMBLER },
    { L"\u041f\u0440\u043e\u0441\u043c\u043e\u0442\u0440 NitroFS", L"\u0424\u0430\u0439\u043b\u043e\u0432\u0430\u044f \u0441\u0438\u0441\u0442\u0435\u043c\u0430 \u0437\u0430\u0433\u0440\u0443\u0436\u0435\u043d\u043d\u043e\u0433\u043e ROM", ID_TOOLS_VIEWFSNITRO },
    { L"\u0418\u043d\u0444\u043e\u0440\u043c\u0430\u0446\u0438\u044f \u043e\u0431 \u0438\u0433\u0440\u0435", L"\u0421\u0432\u0435\u0434\u0435\u043d\u0438\u044f \u043e \u0442\u0435\u043a\u0443\u0449\u0435\u043c ROM", IDM_GAME_INFO }
};
const Category kCategories[] = {
    { L"\u042d\u043a\u0440\u0430\u043d \u0438 \u043f\u043e\u043b\u043d\u044b\u0439 \u044d\u043a\u0440\u0430\u043d", L"\u0420\u0430\u0441\u043f\u043e\u043b\u043e\u0436\u0435\u043d\u0438\u0435 \u044d\u043a\u0440\u0430\u043d\u043e\u0432 \u0438 \u043f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u043e\u0442\u043e\u0431\u0440\u0430\u0436\u0435\u043d\u0438\u044f.", kDisplay, ACTION_COUNT(kDisplay) },
    { L"\u0413\u0440\u0430\u0444\u0438\u043a\u0430", L"\u041f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u0432\u044b\u0432\u043e\u0434\u0430 \u0438 \u043f\u043e\u043b\u043d\u0430\u044f \u043d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0430 \u0440\u0435\u043d\u0434\u0435\u0440\u0435\u0440\u0430.", kGraphics, ACTION_COUNT(kGraphics) },
    { L"\u0417\u0432\u0443\u043a \u0438 \u043c\u0438\u043a\u0440\u043e\u0444\u043e\u043d", L"\u0412\u043e\u0441\u043f\u0440\u043e\u0438\u0437\u0432\u0435\u0434\u0435\u043d\u0438\u0435 \u0438 \u043c\u0438\u043a\u0440\u043e\u0444\u043e\u043d \u0432 \u0448\u0442\u0430\u0442\u043d\u044b\u0445 \u0434\u0438\u0430\u043b\u043e\u0433\u0430\u0445 \u043d\u0430\u0441\u0442\u0440\u043e\u0435\u043a.", kAudio, ACTION_COUNT(kAudio) },
    { L"\u0423\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435 \u0438 \u043a\u043b\u0430\u0432\u0438\u0448\u0438", L"\u041d\u0430\u0437\u043d\u0430\u0447\u0435\u043d\u0438\u044f \u043a\u043d\u043e\u043f\u043e\u043a \u0438 \u0433\u043e\u0440\u044f\u0447\u0438\u0445 \u043a\u043b\u0430\u0432\u0438\u0448 \u044d\u043c\u0443\u043b\u044f\u0442\u043e\u0440\u0430.", kControls, ACTION_COUNT(kControls) },
    { L"\u042d\u043c\u0443\u043b\u044f\u0446\u0438\u044f \u0438 \u043f\u0440\u043e\u0448\u0438\u0432\u043a\u0430", L"\u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438 \u044f\u0434\u0440\u0430, \u043f\u0440\u043e\u0444\u0438\u043b\u044c DS \u0438 \u0441\u0435\u0442\u0435\u0432\u043e\u0435 \u043f\u043e\u0434\u043a\u043b\u044e\u0447\u0435\u043d\u0438\u0435.", kEmulation, ACTION_COUNT(kEmulation) },
    { L"\u0421\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u044f \u0438 \u043f\u0443\u0442\u0438", L"\u041f\u0430\u043f\u043a\u0438 \u0444\u0430\u0439\u043b\u043e\u0432 \u0438 \u043f\u0430\u0440\u0430\u043c\u0435\u0442\u0440\u044b \u0438\u0433\u0440\u043e\u0432\u044b\u0445 \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u0438\u0439.", kSaves, ACTION_COUNT(kSaves) },
    { L"\u0421\u043b\u043e\u0442\u044b \u043a\u0430\u0440\u0442\u0440\u0438\u0434\u0436\u0435\u0439", L"\u041a\u0430\u0440\u0442\u0440\u0438\u0434\u0436\u0438 DS \u0438 \u0443\u0441\u0442\u0440\u043e\u0439\u0441\u0442\u0432\u0430 \u0440\u0430\u0441\u0448\u0438\u0440\u0435\u043d\u0438\u044f \u0441\u043b\u043e\u0442\u0430 2.", kSlots, ACTION_COUNT(kSlots) },
    { L"\u0418\u043d\u0441\u0442\u0440\u0443\u043c\u0435\u043d\u0442\u044b", L"\u0428\u0442\u0430\u0442\u043d\u044b\u0435 \u0438\u043d\u0441\u0442\u0440\u0443\u043c\u0435\u043d\u0442\u044b \u043f\u0440\u043e\u0441\u043c\u043e\u0442\u0440\u0430, \u043e\u0442\u043b\u0430\u0434\u043a\u0438 \u0438 \u0443\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u044f \u0447\u0438\u0442\u0430\u043c\u0438.", kTools, ACTION_COUNT(kTools) }
};
#undef ACTION_COUNT
const int kCategoryCount = sizeof(kCategories) / sizeof(kCategories[0]);
struct State
{
    HWND owner;
    HWND categories[kCategoryCount];
    HWND actions[kMaxActions];
    HWND close;
    HFONT font;
    HFONT heading;
    HFONT detailFont;
    HBRUSH background;
    int dpi;
    int category;
};
HWND g_window = NULL;
HHOOK g_keyboard = NULL;
WNDPROC g_buttonProc = NULL;
bool g_dispatching = false;

State* GetState(HWND window)
{
    return reinterpret_cast<State*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}
int Scale(const State* state, int value)
{
    return MulDiv(value, state->dpi, 96);
}
void Fill(HDC dc, const RECT& rect, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}
void Text(HDC dc, HFONT font, COLORREF color, RECT rect, const wchar_t* text, UINT flags)
{
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &rect, flags | DT_NOPREFIX);
    SelectObject(dc, old);
}
UINT MenuState(State* state, UINT command)
{
    HMENU menu = GetMenu(state->owner);
    return menu ? GetMenuState(menu, command, MF_BYCOMMAND) : static_cast<UINT>(-1);
}
void Refresh(HWND window)
{
    State* state = GetState(window);
    const Category& category = kCategories[state->category];
    for (int i = 0; i < category.count; ++i)
    {
        UINT flags = MenuState(state, category.actions[i].command);
        EnableWindow(state->actions[i], flags == static_cast<UINT>(-1) || !(flags & (MF_DISABLED | MF_GRAYED)));
        InvalidateRect(state->actions[i], NULL, FALSE);
    }
}
void Layout(HWND window)
{
    State* state = GetState(window);
    RECT rect;
    GetClientRect(window, &rect);
    const int side = Scale(state, 222);
    const int margin = Scale(state, 24);
    for (int i = 0; i < kCategoryCount; ++i)
        MoveWindow(state->categories[i], Scale(state, 12), Scale(state, 111 + i * 43), side - Scale(state, 24), Scale(state, 38), TRUE);
    const int left = side + margin;
    const int gap = Scale(state, 12);
    const int width = (rect.right - left - margin - gap) / 2;
    for (int i = 0; i < kMaxActions; ++i)
        MoveWindow(state->actions[i], left + (i % 2) * (width + gap), Scale(state, 152 + (i / 2) * 67), width, Scale(state, 57), TRUE);
    MoveWindow(state->close, rect.right - Scale(state, 118), rect.bottom - Scale(state, 48), Scale(state, 94), Scale(state, 32), TRUE);
    InvalidateRect(window, NULL, TRUE);
}
void SelectCategory(HWND window, int index)
{
    State* state = GetState(window);
    state->category = index;
    const Category& category = kCategories[index];
    for (int i = 0; i < kMaxActions; ++i)
    {
        SetWindowTextW(state->actions[i], i < category.count ? category.actions[i].title : L"");
        ShowWindow(state->actions[i], i < category.count ? SW_SHOW : SW_HIDE);
    }
    Refresh(window);
    InvalidateRect(window, NULL, FALSE);
    for (int i = 0; i < kCategoryCount; ++i)
        InvalidateRect(state->categories[i], NULL, FALSE);
}
LRESULT CALLBACK ButtonProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == WM_ENABLE)
        InvalidateRect(window, NULL, FALSE);
    if (message == WM_KEYDOWN && (wParam == VK_UP || wParam == VK_DOWN))
    {
        int id = GetDlgCtrlID(window) - kCategoryBase;
        if (id >= 0 && id < kCategoryCount)
        {
            int next = (id + (wParam == VK_DOWN ? 1 : kCategoryCount - 1)) % kCategoryCount;
            HWND parent = GetParent(window);
            SelectCategory(parent, next);
            SetFocus(GetState(parent)->categories[next]);
            return 0;
        }
    }
    return CallWindowProcW(g_buttonProc, window, message, wParam, lParam);
}
HWND Button(HWND parent, const wchar_t* title, int id)
{
    HWND button = CreateWindowExW(0, L"BUTTON", title, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0, 0, 0, 0, parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(NULL), NULL);
    if (button)
    {
        WNDPROC original = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(button, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(ButtonProc)));
        if (!g_buttonProc) g_buttonProc = original;
    }
    return button;
}
LRESULT CALLBACK KeyboardHook(int code, WPARAM wParam, LPARAM lParam)
{
    if (code >= 0 && wParam == PM_REMOVE && g_window && IsWindowEnabled(g_window))
    {
        MSG* message = reinterpret_cast<MSG*>(lParam);
        if (message->message == WM_KEYDOWN && (message->hwnd == g_window || IsChild(g_window, message->hwnd)))
        {
            bool handled = true;
            if (message->wParam == VK_TAB)
            {
                HWND next = GetNextDlgTabItem(g_window, GetFocus(), (GetKeyState(VK_SHIFT) & 0x8000) != 0);
                if (next) SetFocus(next);
            }
            else if (message->wParam == VK_ESCAPE)
                PostMessageW(g_window, WM_CLOSE, 0, 0);
            else if (message->wParam == VK_RETURN)
            {
                HWND focus = GetFocus();
                if (focus && IsChild(g_window, focus)) SendMessageW(focus, BM_CLICK, 0, 0);
            }
            else handled = false;
            if (handled) message->message = WM_NULL;
        }
    }
    return CallNextHookEx(g_keyboard, code, wParam, lParam);
}
void DrawButton(HWND window, const DRAWITEMSTRUCT* item)
{
    State* state = GetState(window);
    int category = static_cast<int>(item->CtlID) - kCategoryBase;
    int action = static_cast<int>(item->CtlID) - kActionBase;
    bool sidebar = category >= 0 && category < kCategoryCount;
    bool selected = sidebar && category == state->category;
    bool disabled = (item->itemState & ODS_DISABLED) != 0;
    Fill(item->hDC, item->rcItem, selected || (item->itemState & ODS_SELECTED) ? kSelected : sidebar ? kSidebar : kCard);
    RECT text = item->rcItem;
    text.left += Scale(state, 12);
    text.right -= Scale(state, 10);
    wchar_t title[160];
    GetWindowTextW(item->hwndItem, title, sizeof(title) / sizeof(title[0]));
    if (action >= 0 && action < kCategories[state->category].count)
    {
        const Action& entry = kCategories[state->category].actions[action];
        UINT flags = MenuState(state, entry.command);
        text.top += Scale(state, 8);
        text.bottom = text.top + Scale(state, 20);
        Text(item->hDC, state->font, disabled ? kMuted : kText, text, title, DT_SINGLELINE | DT_END_ELLIPSIS);
        text.top += Scale(state, 23);
        text.bottom += Scale(state, 23);
        Text(item->hDC, state->detailFont, disabled ? RGB(108, 121, 114) : kMuted, text, entry.detail, DT_SINGLELINE | DT_END_ELLIPSIS);
        if (flags != static_cast<UINT>(-1) && (flags & MF_CHECKED))
        {
            RECT mark = item->rcItem;
            mark.right = mark.left + Scale(state, 3);
            Fill(item->hDC, mark, kGreen);
        }
    }
    else
        Text(item->hDC, state->font, selected ? kGreen : kText, text, title, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    if (item->itemState & ODS_FOCUS)
    {
        RECT focus = item->rcItem;
        InflateRect(&focus, -Scale(state, 3), -Scale(state, 3));
        SetTextColor(item->hDC, kGreen);
        SetBkColor(item->hDC, kCard);
        DrawFocusRect(item->hDC, &focus);
    }
}
void Paint(HWND window)
{
    State* state = GetState(window);
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(window, &paint);
    RECT client;
    GetClientRect(window, &client);
    Fill(dc, client, kBackground);
    RECT side = client;
    side.right = Scale(state, 222);
    Fill(dc, side, kSidebar);
    RECT text = { Scale(state, 24), Scale(state, 28), side.right - Scale(state, 10), Scale(state, 60) };
    Text(dc, state->heading, kText, text, L"STUDIO", DT_SINGLELINE);
    text.top = Scale(state, 65); text.bottom = Scale(state, 90);
    Text(dc, state->detailFont, kGreen, text, L"\u0426\u0415\u041d\u0422\u0420 \u041d\u0410\u0421\u0422\u0420\u041e\u0415\u041a", DT_SINGLELINE);
    text.left = side.right + Scale(state, 24);
    text.right = client.right - Scale(state, 24);
    text.top = Scale(state, 30); text.bottom = Scale(state, 70);
    Text(dc, state->heading, kText, text, kCategories[state->category].title, DT_SINGLELINE | DT_END_ELLIPSIS);
    text.top = Scale(state, 81); text.bottom = Scale(state, 126);
    Text(dc, state->font, kMuted, text, kCategories[state->category].description, DT_WORDBREAK);
    text.top = client.bottom - Scale(state, 100); text.bottom = client.bottom - Scale(state, 58);
    Text(dc, state->detailFont, kMuted, text,
        L"\u0417\u0434\u0435\u0441\u044c \u0434\u043e\u0441\u0442\u0443\u043f\u043d\u044b \u0448\u0442\u0430\u0442\u043d\u044b\u0435 \u0440\u0430\u0431\u043e\u0447\u0438\u0435 \u0434\u0438\u0430\u043b\u043e\u0433\u0438. \u0418\u0445 \u043e\u0444\u043e\u0440\u043c\u043b\u0435\u043d\u0438\u0435 \u0437\u0430\u0434\u0430\u0451\u0442 \u043c\u043e\u0434\u0443\u043b\u044c \u0442\u0435\u043c\u044b Studio.\n\u0421\u0432\u0435\u0442\u043b\u0430\u044f \u043f\u043e\u043b\u043e\u0441\u0430 \u043e\u0442\u043c\u0435\u0447\u0430\u0435\u0442 \u0432\u043a\u043b\u044e\u0447\u0451\u043d\u043d\u044b\u0439 \u043f\u0430\u0440\u0430\u043c\u0435\u0442\u0440.", DT_WORDBREAK);
    EndPaint(window, &paint);
}
LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    State* state = GetState(window);
    switch (message)
    {
    case WM_NCCREATE:
        state = static_cast<State*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        return TRUE;
    case WM_CREATE:
        for (int i = 0; i < kCategoryCount; ++i)
            state->categories[i] = Button(window, kCategories[i].title, kCategoryBase + i);
        for (int i = 0; i < kMaxActions; ++i)
            state->actions[i] = Button(window, L"", kActionBase + i);
        state->close = Button(window, L"\u0417\u0430\u043a\u0440\u044b\u0442\u044c", kClose);
        SelectCategory(window, 0);
        Layout(window);
        SetTimer(window, 1, 700, NULL);
        return 0;
    case WM_SIZE:
        if (state) Layout(window);
        return 0;
    case WM_GETMINMAXINFO:
        if (state)
        {
            MINMAXINFO* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = Scale(state, 860);
            info->ptMinTrackSize.y = Scale(state, 835);
        }
        return 0;
    case WM_PAINT: Paint(window); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_DRAWITEM:
        DrawButton(window, reinterpret_cast<DRAWITEMSTRUCT*>(lParam));
        return TRUE;
    case WM_TIMER:
        if (!g_dispatching) Refresh(window);
        return 0;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE && !g_dispatching) Refresh(window);
        return 0;
    case WM_SETFOCUS:
        if (state) SetFocus(state->categories[state->category]);
        return 0;
    case WM_COMMAND:
        if (HIWORD(wParam) == BN_CLICKED && !g_dispatching)
        {
            int id = LOWORD(wParam);
            if (id == kClose) SendMessageW(window, WM_CLOSE, 0, 0);
            else if (id >= kCategoryBase && id < kCategoryBase + kCategoryCount)
                SelectCategory(window, id - kCategoryBase);
            else if (id >= kActionBase && id < kActionBase + kCategories[state->category].count)
            {
                UINT command = kCategories[state->category].actions[id - kActionBase].command;
                UINT flags = MenuState(state, command);
                if (flags != static_cast<UINT>(-1) && (flags & (MF_DISABLED | MF_GRAYED))) return 0;
                HWND owner = state->owner;
                HWND focus = GetFocus();
                if (!IsWindow(owner) || !IsWindowEnabled(owner)) return 0;
                // Keep the real main window as dialog owner; its modal loop disables it.
                g_dispatching = true;
                EnableWindow(window, FALSE);
                SendMessageW(owner, WM_COMMAND, MAKEWPARAM(command, 0), 0);
                g_dispatching = false;
                if (IsWindow(window))
                {
                    EnableWindow(window, TRUE);
                    Refresh(window);
                    SetForegroundWindow(window);
                    if (IsWindow(focus) && IsWindowEnabled(focus)) SetFocus(focus);
                }
            }
        }
        return 0;
    case WM_CLOSE:
        if (!g_dispatching) DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        KillTimer(window, 1);
        return 0;
    case WM_NCDESTROY:
        if (g_window == window)
        {
            g_window = NULL;
            if (g_keyboard) UnhookWindowsHookEx(g_keyboard);
            g_keyboard = NULL;
        }
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        if (state)
        {
            DeleteObject(state->font);
            DeleteObject(state->heading);
            DeleteObject(state->detailFont);
            DeleteObject(state->background);
            delete state;
        }
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}

void Open(HWND owner)
{
    if (g_dispatching || !IsWindow(owner)) return;
    if (g_window && IsWindow(g_window))
    {
        ShowWindow(g_window, SW_RESTORE);
        SetForegroundWindow(g_window);
        return;
    }
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = GetModuleHandleW(NULL);
    windowClass.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    windowClass.lpszClassName = kClassName;
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;
    State* state = new State();
    state->owner = owner;
    HDC dc = GetDC(owner);
    state->dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(owner, dc);
    if (state->dpi <= 0) state->dpi = 96;
    state->font = CreateFontW(-Scale(state, 14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    state->heading = CreateFontW(-Scale(state, 25), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    state->detailFont = CreateFontW(-Scale(state, 12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    state->background = CreateSolidBrush(kBackground);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_CLIPCHILDREN;
    RECT bounds = { 0, 0, Scale(state, 980), Scale(state, 810) };
    AdjustWindowRectEx(&bounds, style, FALSE, WS_EX_CONTROLPARENT);
    RECT ownerRect;
    GetWindowRect(owner, &ownerRect);
    MONITORINFO monitor = {};
    monitor.cbSize = sizeof(monitor);
    GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &monitor);
    int width = bounds.right - bounds.left;
    int height = bounds.bottom - bounds.top;
    int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
    int y = ownerRect.top + (ownerRect.bottom - ownerRect.top - height) / 2;
    if (x + width > monitor.rcWork.right) x = monitor.rcWork.right - width;
    if (y + height > monitor.rcWork.bottom) y = monitor.rcWork.bottom - height;
    if (x < monitor.rcWork.left) x = monitor.rcWork.left;
    if (y < monitor.rcWork.top) y = monitor.rcWork.top;
    // WM_NCDESTROY owns the state after WM_NCCREATE, including creation failure.
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT, kClassName, L"DeSmuME \u2014 \u041d\u0430\u0441\u0442\u0440\u043e\u0439\u043a\u0438",
        style, x, y, width, height, owner, NULL, GetModuleHandleW(NULL), state);
    if (!window) return;
    g_window = window;
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm)
    {
        typedef HRESULT (WINAPI *SetAttribute)(HWND, DWORD, LPCVOID, DWORD);
        SetAttribute setAttribute = reinterpret_cast<SetAttribute>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (setAttribute)
        {
            const BOOL dark = TRUE;
            if (FAILED(setAttribute(window, 20, &dark, sizeof(dark))))
                setAttribute(window, 19, &dark, sizeof(dark));
            const COLORREF caption = kSidebar;
            const COLORREF captionText = kText;
            setAttribute(window, 35, &caption, sizeof(caption));
            setAttribute(window, 36, &captionText, sizeof(captionText));
        }
        FreeLibrary(dwm);
    }
    g_keyboard = SetWindowsHookExW(WH_GETMESSAGE, KeyboardHook, NULL, GetCurrentThreadId());
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(GetState(window)->categories[0]);
}
}
