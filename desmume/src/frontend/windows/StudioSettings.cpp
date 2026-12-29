#include "StudioSettings.h"
#include "resource.h"
#include "main.h"

namespace StudioSettings
{
namespace
{
    // Commands from menus, the toolbar and accelerators all use the same editor.
    struct Route { UINT command; Section section; const wchar_t* caption; };
    const Route routes[]={
        {IDM_STUDIO_SETTINGS, Screens, L"Настройки"},
        {IDM_STUDIO_CONTROLS, Controls, L"Управление"},
        {IDM_STUDIO_HOTKEYS, Hotkeys, L"Горячие клавиши"},
        {IDM_CONFIG, Controls, L"Управление"},
        {IDM_HOTKEY_CONFIG, Hotkeys, L"Горячие клавиши"},
        {IDM_3DCONFIG, Graphics, L"Графика и 3D"},
        {IDD_FONTCONFIG, Appearance, L"Шрифт индикаторов"},
        {IDM_SOUNDSETTINGS, Audio, L"Звук"},
        {IDM_MICROPHONESETTINGS, Audio, L"Микрофон"},
        {IDM_EMULATIONSETTINGS, Core, L"Эмуляция"},
        {IDM_FIRMSETTINGS, Firmware, L"BIOS и прошивка"},
        {IDM_PATHSETTINGS, Paths, L"Сохранения и пути"},
        {IDM_SLOT1, Slots, L"Картридж DS"},
        {IDM_GBASLOT, Slots, L"Слот расширения GBA"},
        {IDM_WIFISETTINGS, Slots, L"Беспроводная связь"}
    };

    void Caption(HMENU menu, UINT id, const wchar_t* label, BOOL position=FALSE)
    {
        MENUITEMINFOW info={sizeof(info)};
        info.fMask=MIIM_STRING;
        info.dwTypeData=const_cast<wchar_t*>(label);
        SetMenuItemInfoW(menu,id,position,&info);
    }
}

void ReportWebError(HWND owner)
{
    MessageBoxW(owner,L"Не удалось открыть настройки Studio. Проверьте, установлен ли компонент Microsoft Edge WebView2.",
        L"Настройки DeSmuME Studio",MB_OK|MB_ICONWARNING);
}

void Open(HWND owner, Section section)
{
    if(!IsWindow(owner)) return;
    if(!OpenWeb(owner,section)) ReportWebError(owner);
}

bool HandleCommand(HWND owner, UINT command)
{
    for(const Route& route:routes)
    {
        if(route.command!=command) continue;
        Open(owner,route.section);
        return true;
    }
    return false;
}

void LocalizeMenu(HMENU menu)
{
    const wchar_t* titles[]={L"Файл",L"Вид",L"Настройки",L"Инструменты",L"Справка"};
    for(UINT i=0;i<_countof(titles);++i) Caption(menu,i,titles[i],TRUE);
    for(const Route& route:routes) Caption(menu,route.command,route.caption);
    Caption(menu,IDM_STUDIO_LAYOUT,L"Компоновка Studio");
    Caption(menu,IDC_FRAMELIMIT,L"Ограничение частоты кадров");
    Caption(menu,IDC_FRAMESKIPAUTO,L"Автоматический пропуск кадров");
    Caption(menu,IDC_FRAMESKIP0,L"Без пропуска кадров");
    Caption(menu,IDM_AUTODETECTSAVETYPE_INTERNAL,L"Встроенное определение");
    Caption(menu,IDM_AUTODETECTSAVETYPE_FROMDATABASE,L"По базе данных");
    Caption(menu,ID_LOADTORAM,L"Загрузить в память");
    Caption(menu,ID_STREAMFROMDISK,L"Читать с диска");
    Caption(menu,IDC_BACKGROUNDPAUSE,L"Пауза при потере фокуса");
    Caption(menu,IDC_BACKGROUNDINPUT,L"Фоновый ввод");
    Caption(menu,ID_DISPLAYMETHOD_DIRECTDRAWHW,L"DirectDraw · аппаратный");
    Caption(menu,ID_DISPLAYMETHOD_DIRECTDRAWSW,L"DirectDraw · программный");
    Caption(menu,ID_DISPLAYMETHOD_FILTER,L"Сглаживание при масштабировании");
    Caption(menu,ID_DISPLAYMETHOD_VSYNC,L"Вертикальная синхронизация");
    const struct { UINT command; const wchar_t* text; } captions[]={
        {ID_LCDS_VERTICAL,L"По вертикали"},{ID_LCDS_HORIZONTAL,L"По горизонтали"},{ID_LCDS_ONE,L"Один экран"},
        {ID_LCDS_NOSWAP,L"Сначала верхний экран"},{ID_LCDS_SWAP,L"Сначала нижний экран"},
        {ID_LCDS_MAINGPU,L"Сначала основной экран"},{ID_LCDS_SUBGPU,L"Сначала второй экран"},
        {IDM_ALWAYS_ON_TOP,L"Поверх других окон"},{IDM_LOCKDOWN,L"Зафиксировать размер окна"},
        {IDC_SCR_VCENTER,L"По центру по вертикали"},{IDM_SCREENSEP_NONE,L"Без промежутка"},
        {IDM_SCREENSEP_BORDER,L"Узкая рамка\t5 пкс"},{IDM_SCREENSEP_NDSGAP,L"Малый DS\t64 пкс"},
        {IDM_SCREENSEP_NDSGAP2,L"Большой DS\t90 пкс"},{IDM_SCREENSEP_DRAGEDIT,L"Изменять перетаскиванием"},
        {IDM_SCREENSEP_COLORWHITE,L"Белый"},{IDM_SCREENSEP_COLORGRAY,L"Серый"},{IDM_SCREENSEP_COLORBLACK,L"Чёрный"},
        {IDM_FS_WINDOW,L"Окно без рамки"},{IDM_FS_MENU,L"Показывать меню"},{IDM_FS_HIDE_CURSOR,L"Скрывать курсор"},
        {IDM_RENDER_NORMAL,L"Без фильтра"},{IDM_RENDER_SCANLINE,L"Строки развёртки"},{IDM_RENDER_BILINEAR,L"Билинейный"},
        {IDM_RENDER_NEAREST2X,L"Ближайший пиксель 2×"},{IDM_RENDER_NEAREST1POINT5,L"Ближайший пиксель 1,5×"},
        {IDM_RENDER_NEARESTPLUS1POINT5,L"Ближайший пиксель+ 1,5×"},
        {IDC_FORCERATIO,L"Сохранять пропорции"},{IDC_VIEW_PADTOINTEGER,L"Целочисленный масштаб"},
        {IDM_SHOWTOOLBAR,L"Показывать панель инструментов"},{ID_VIEW_DISPLAYFPS,L"Частота кадров"},
        {ID_VIEW_DISPLAYINPUT,L"Нажатия кнопок"},{ID_VIEW_DISPLAYGRAPHICALINPUT,L"Нажатия на схеме кнопок"},
        {ID_VIEW_FRAMECOUNTER,L"Счётчик кадров"},{ID_VIEW_DISPLAYLAG,L"Счётчик задержек"},
        {ID_VIEW_DISPLAYRTC,L"Часы консоли"},{ID_VIEW_DISPLAYMICROPHONE,L"Микрофон"},
        {ID_VIEW_HUDEDITOR,L"Переместить индикаторы"},
        {IDM_OPEN,L"Открыть игру…"},{ID_FILE_RECENTROM,L"Недавние игры"},{IDM_GAME_INFO,L"Сведения об игре"},
        {IDM_PAUSE,L"Пауза"},{IDM_SHUT_UP,L"Отключить звук"},{IDM_STATE_SAVE,L"Сохранить состояние в файл…"},
        {IDM_STATE_LOAD,L"Загрузить состояние из файла…"},{IDM_IMPORTBACKUPMEMORY,L"Импорт сохранения…"},
        {IDM_EXPORTBACKUPMEMORY,L"Экспорт сохранения…"},{IDM_FILE_IMPORT_DB,L"Импорт базы ADVANsCEne…"},
        {IDM_PRINTSCREEN,L"Сохранить снимок как…"},{IDM_QUICK_PRINTSCREEN,L"Быстрый снимок"},
        {IDM_FILE_RECORDWAV,L"Запись звука в WAV"},{IDM_FILE_RECORDUSERSPUWAV,L"Запись звука процессора DS в WAV"},
        {IDM_FILE_RECORDAVI,L"Запись видео в AVI"},{IDM_PLAY_MOVIE,L"Воспроизвести запись…"},
        {IDM_RECORD_MOVIE,L"Записать прохождение…"},{IDM_STOPMOVIE,L"Остановить запись или воспроизведение"},
        {IDM_RESET,L"Перезапустить"},{IDM_CLOSEROM,L"Закрыть игру"},{IDM_QUIT,L"Выйти\tAlt+F4"},
        {IDM_DISASSEMBLER,L"Дизассемблер"},{IDM_MEMORY,L"Память"},{IDM_IOREG,L"Регистры"},
        {IDM_PAL,L"Палитра"},{IDM_TILE,L"Тайлы"},{IDM_MAP,L"Карты"},{IDM_OAM,L"Атрибуты объектов"},
        {IDM_MATRIX_VIEWER,L"Матрицы"},{IDM_LIGHT_VIEWER,L"Освещение"},{IDM_SOUND_VIEW,L"Звуковые каналы"},
        {ID_TOOLS_VIEWFSNITRO,L"Файловая система NitroFS"},{IDM_CHEATS_LIST,L"Список читов"},
        {IDM_CHEATS_SEARCH,L"Поиск читов"},{IDM_CHEATS_DISABLE,L"Отключить читы"},
        {ID_RAM_WATCH,L"Наблюдение за памятью…"},{ID_RAM_SEARCH,L"Поиск в памяти…"},
        {IDM_MGPU,L"Основной экран · все слои"},{IDM_MOBJ,L"Основной экран · объекты"},
        {IDM_MBG0,L"Основной экран · фон 0"},{IDM_MBG1,L"Основной экран · фон 1"},
        {IDM_MBG2,L"Основной экран · фон 2"},{IDM_MBG3,L"Основной экран · фон 3"},
        {IDM_SGPU,L"Второй экран · все слои"},{IDM_SOBJ,L"Второй экран · объекты"},
        {IDM_SBG0,L"Второй экран · фон 0"},{IDM_SBG1,L"Второй экран · фон 1"},
        {IDM_SBG2,L"Второй экран · фон 2"},{IDM_SBG3,L"Второй экран · фон 3"},
        {IDM_CONSOLE_SHOWHIDE,L"Показывать консоль"},{IDM_CONSOLE_ALWAYS_ON_TOP,L"Поверх других окон"},
        {IDC_NEW_LUA_SCRIPT,L"Новое окно сценария Lua…"},{IDC_CLOSE_LUA_SCRIPTS,L"Закрыть все окна сценариев"},
        {IDM_WEBSITE,L"Сайт проекта"},{IDM_FORUM,L"Форум"},{IDM_WIKI,L"Документация"},
        {IDM_FAQ,L"Частые вопросы"},{IDM_SUBMITBUGREPORT,L"Сообщить об ошибке"},{IDM_ABOUT,L"О программе"}
    };
    for(const auto& entry:captions) Caption(menu,entry.command,entry.text);
    for(int top=0;top<GetMenuItemCount(menu);++top)
    {
        HMENU branch=GetSubMenu(menu,top);
        for(int i=0;i<GetMenuItemCount(branch);++i)
        {
            HMENU child=GetSubMenu(branch,i);
            if(!child) continue;
            const wchar_t* title=nullptr;
            switch(GetMenuItemID(child,0))
            {
            case IDM_STATE_SAVE_F1: title=L"Сохранить в слот"; break;
            case IDM_STATE_LOAD_F1: title=L"Загрузить из слота"; break;
            case ID_LCDS_VERTICAL: title=L"Расположение экранов"; break;
            case IDC_ROTATE0: title=L"Поворот"; break;
            case IDC_WINDOW1X: title=L"Размер окна"; break;
            case IDC_SCR_RATIO_1p0: title=L"Соотношение размеров экранов"; break;
            case IDM_SCREENSEP_NONE: title=L"Промежуток между экранами"; break;
            case IDM_FS_WINDOW: title=L"Полный экран"; break;
            case IDM_RENDER_NORMAL: title=L"Фильтр увеличения"; break;
            case ID_VIEW_DISPLAYFPS: title=L"Индикаторы поверх игры"; break;
            case IDC_FRAMELIMIT: title=L"Пропуск кадров"; break;
            case IDM_AUTODETECTSAVETYPE_INTERNAL: title=L"Тип сохранения"; break;
            case ID_LOADTORAM: title=L"Загрузка игры"; break;
            case ID_DISPLAYMETHOD_DIRECTDRAWHW: title=L"Вывод изображения"; break;
            case IDM_CHEATS_LIST: title=L"Читы"; break;
            case IDM_MGPU: title=L"Слои изображения"; break;
            case IDM_CONSOLE_SHOWHIDE: title=L"Консоль"; break;
            case IDC_NEW_LUA_SCRIPT: title=L"Сценарии Lua"; break;
            }
            if(title) Caption(branch,i,title,TRUE);
        }
    }
}
}
