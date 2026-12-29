#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "StudioSettings.h"
#ifndef STUDIO_WEBVIEW
bool StudioSettings::OpenWeb(HWND, Section) {return false;}
#else
#include <wrl.h>
#include <WebView2.h>
#include <shlobj.h>
#include <commdlg.h>
#include <map>
#include <string>
#include <sstream>
#include <algorithm>
#include "display.h"
#include "StudioGamepad.h"
#include "StudioLayout.h"
#include "hotkey.h"
#include "movie.h"
#include <vector>
#include "winutil.h"

extern int sndvolume;
extern SJoypad DefaultJoypad[16];
extern bool allowUpAndDown,killStylusTopScreen,killStylusOffScreen;
extern bool S9xGetState(WORD key);
extern bool autoframeskipenab;
namespace StudioSettings
{
namespace
{
using namespace Microsoft::WRL;
using std::wstring;
using Fields=std::map<wstring,wstring>;
const wchar_t* const page[]={
#include "StudioWeb.inc"
};
HWND host=nullptr, parent=nullptr;
Section tab;
ComPtr<ICoreWebView2Controller> controller;
ComPtr<ICoreWebView2> browser;
const UINT applyMessage=WM_APP+320, fileMessage=WM_APP+321, errorMessage=WM_APP+322;
wstring pending;
int listenPort=-1;
bool released=false;
struct Numeric {const wchar_t *id,*group,*key; int def,lo,hi;};
const Numeric numbers[]={
 {L"interpolate",L"3D",L"HighResolutionInterpolateColor",1,0,1},
 {L"texHack",L"3D",L"EnableTXTHack",0,0,1},{L"lineHack",L"3D",L"EnableLineHack",1,0,1},
 {L"deposterize",L"3D",L"TextureDeposterize",0,0,1},{L"depthEqual",L"3D",L"EnableDepthLEqualPolygonFacing",0,0,1},
 {L"advancedAudio",L"Sound",L"SpuAdvanced",1,0,1},{L"externalProfile",L"Firmware",L"UseExtFirmwareSettings",0,0,1},
 {L"opposite",L"Controls",L"AllowUpAndDown",0,0,1},{L"ignoreTop",L"Controls",L"KillStylusTopScreen",0,0,1},
 {L"ignoreOutside",L"Controls",L"KillStylusOffScreen",0,0,1},
 {L"wifiCompat",L"Wifi",L"Compatibility Mode",0,0,1},{L"adapter",L"Wifi",L"BridgeAdapter",0,0,255},
 {L"fatType",L"Slot1",L"fat_path_type",0,0,1},{L"cfType",L"Slot2.CFlash",L"fileMode",2,0,2},
 {L"fullscreenStart",L"Video",L"StudioStartFullscreen",0,0,1},
 {L"format",L"PathSettings",L"defaultFormat",0,0,1},
 {L"cpu",L"Emulation",L"CPUmode",0,0,1},{L"block",L"Emulation",L"JitSize",12,1,100},
 {L"timing",L"Emulation",L"AdvancedTiming",1,0,1},{L"hacks",L"Emulation",L"GameHacks",1,0,1},
 {L"swi",L"BIOS",L"SWIFromBIOS",0,0,1},{L"patch",L"BIOS",L"PatchSWI3",0,0,1},
 {L"debug",L"Emulation",L"DebugConsole",0,0,1},{L"ensata",L"Emulation",L"EnsataEmulation",0,0,1},
 {L"interpolation",L"Sound",L"SPUInterpolation",2,0,3},{L"sync",L"Sound",L"SynchMode",1,0,1},
 {L"method",L"Sound",L"SynchMethod",0,0,2},{L"mic",L"MicSettings",L"MicMode",0,0,3},
 {L"fx0",L"3D",L"EnableTexture",1,0,1},{L"fx1",L"3D",L"EnableEdgeMark",1,0,1},
 {L"fx2",L"3D",L"EnableFog",1,0,1},{L"fx3",L"3D",L"EnableShadowPolygon",1,0,1},
 {L"fx4",L"3D",L"EnableSpecialZeroAlphaBlending",1,0,1},{L"fx5",L"3D",L"TextureSmooth",0,0,1},
 {L"fx6",L"3D",L"EnableNDSDepthCalculation",1,0,1},
 {L"bios",L"BIOS",L"UseExtBIOS",0,0,1},{L"firm",L"Firmware",L"UseExtFirmware",0,0,1},
 {L"boot",L"Firmware",L"BootFromFirmware",0,0,1},{L"language",L"Firmware",L"Language",1,0,5},
 {L"color",L"Firmware",L"favColor",10,0,15},{L"backup",L"General",L"backupSave",0,0,1},
 {L"lastFolder",L"PathSettings",L"lastVisit",1,0,1},{L"detect",L"General",L"autoDetectMethod",0,0,1},
 {L"wifi",L"Wifi",L"Enabled",0,0,1},{L"autoLua",L"Scripting",L"AutoLoad",0,0,1},
 {L"stylus",L"Controls",L"StudioStylus",1,0,1}
};
struct TextValue {const wchar_t *id,*group,*key,*def; int length;};
const TextValue strings[]={
 {L"arm9",L"BIOS",L"ARM9BIOSFile",L"bios9.bin",255},{L"arm7",L"BIOS",L"ARM7BIOSFile",L"bios7.bin",255},
 {L"firmImage",L"Firmware",L"FirmwareFile",L"firmware.bin",255},{L"sample",L"MicSettings",L"MicSampleFile",L"micsample.raw",255},
 {L"nickname",L"Firmware",L"nickName",L"yopyop",10},{L"message",L"Firmware",L"Message",L"",26},
 {L"fat",L"Slot1",L"fat_path",L"",255},{L"gba",L"Slot2.GBAgame",L"filename",L"",255},
 {L"cfDirectory",L"Slot2.CFlash",L"path",L"",255},{L"cfFile",L"Slot2.CFlash",L"filename",L"",255},
 {L"codeReader",L"Slot2.HCV1000",L"barcode",L"",16},
 {L"path9",L"PathSettings",L"SoundSamples",L".\\SoundSamples",255},
 {L"path10",L"PathSettings",L"Firmware",L".\\Firmware",255},
 {L"path0",L"PathSettings",L"Roms",L".",255},{L"path1",L"PathSettings",L"Battery",L".\\Battery",255},
 {L"path2",L"PathSettings",L"SramImportExport",L".\\Battery",255},{L"path3",L"PathSettings",L"States",L".\\States",255},
 {L"path4",L"PathSettings",L"StateSlots",L".\\StateSlots",255},{L"path5",L"PathSettings",L"Screenshots",L".\\Screenshots",255},
 {L"path6",L"PathSettings",L"AviFiles",L".\\AviFiles",255},{L"path7",L"PathSettings",L"Cheats",L".\\Cheats",255},
 {L"path8",L"PathSettings",L"Lua",L".\\Lua",255}
};
struct Switch {const wchar_t* id; UINT command;};
const Switch switches[]={
 {L"console",IDM_CONSOLE_SHOWHIDE},{L"fps",ID_VIEW_DISPLAYFPS},{L"frames",ID_VIEW_FRAMECOUNTER},{L"inputHud",ID_VIEW_DISPLAYINPUT},
 {L"lag",ID_VIEW_DISPLAYLAG},{L"rtcHud",ID_VIEW_DISPLAYRTC},{L"micHud",ID_VIEW_DISPLAYMICROPHONE},
 {L"vsync",ID_DISPLAYMETHOD_VSYNC},{L"top",IDM_ALWAYS_ON_TOP},{L"lock",IDM_LOCKDOWN},
 {L"cursor",IDM_FS_HIDE_CURSOR},{L"windowed",IDM_FS_WINDOW},{L"nativeMenu",IDM_FS_MENU},
 {L"limit",IDC_FRAMELIMIT},{L"blurPause",IDC_BACKGROUNDPAUSE},{L"background",IDC_BACKGROUNDINPUT},
 {L"left",IDM_STUDIO_SUBLEFT},{L"swap",IDM_STUDIO_SWAP},{L"session",IDM_STUDIO_DETAILS},
 {L"header",IDM_SHOWTOOLBAR},{L"bar",IDM_STUDIO_BOTTOMBAR},{L"aspect",IDC_FORCERATIO},
 {L"integer",IDC_VIEW_PADTOINTEGER},{L"autoHide",IDM_STUDIO_AUTOHIDE},{L"black",IDM_STUDIO_BLACK}
};
// Keep the full set of bindings, including modifiers and slot shortcuts, in Studio.
struct Key {wstring name; SCustomKey* key; int index;};
std::vector<Key> bindings()
{
 std::vector<Key> result;
 for(int i=0;!IsLastCustomKey(&CustomKeys.key(i));++i)
 {
  SCustomKey& key=CustomKeys.key(i);
  if(!key.code || (!key.handleKeyDown && !key.handleKeyUp))continue;
  const std::string code(key.code);
  wstring id=L"key_"+wstring(code.begin(),code.end());
  std::replace(id.begin(),id.end(),L' ',L'_');
  if(&key==&CustomKeys.Pause)id=L"hkPause";
  if(&key==&CustomKeys.FrameAdvance)id=L"hkFrame";
  if(&key==&CustomKeys.FastForwardToggle)id=L"hkFast";
  if(&key==&CustomKeys.LCDsSwap)id=L"hkSwap";
  if(&key==&CustomKeys.QuickSave)id=L"hkSave";
  if(&key==&CustomKeys.QuickLoad)id=L"hkLoad";
  if(&key==&CustomKeys.PrintScreen)id=L"hkShot";
  if(&key==&CustomKeys.Microphone)id=L"pad12";
  result.push_back({id,&key,i});
 }
 return result;
}
struct Button {const wchar_t* name; WORD SJoypad::*field;};
const Button buttons[]={{L"Up",&SJoypad::Up},{L"Down",&SJoypad::Down},{L"Left",&SJoypad::Left},{L"Right",&SJoypad::Right},
 {L"A",&SJoypad::A},{L"B",&SJoypad::B},{L"X",&SJoypad::X},{L"Y",&SJoypad::Y},{L"L",&SJoypad::L},{L"R",&SJoypad::R},
 {L"Start",&SJoypad::Start},{L"Select",&SJoypad::Select},{nullptr,nullptr},{L"Lid",&SJoypad::Lid},
 {L"Left_Up",&SJoypad::Left_Up},{L"Right_Up",&SJoypad::Right_Up},
 {L"Left_Down",&SJoypad::Left_Down},{L"Right_Down",&SJoypad::Right_Down},{L"Debug",&SJoypad::Debug}};
const UINT filters[]={IDM_RENDER_NORMAL,IDM_RENDER_HQ2X,IDM_RENDER_2XSAI,IDM_RENDER_SUPER2XSAI,IDM_RENDER_SUPEREAGLE,
 IDM_RENDER_SCANLINE,IDM_RENDER_BILINEAR,IDM_RENDER_NEAREST2X,IDM_RENDER_HQ2XS,IDM_RENDER_LQ2X,IDM_RENDER_LQ2XS,
 IDM_RENDER_EPX,IDM_RENDER_NEARESTPLUS1POINT5,IDM_RENDER_NEAREST1POINT5,IDM_RENDER_EPXPLUS,IDM_RENDER_EPX1POINT5,
 IDM_RENDER_EPXPLUS1POINT5,IDM_RENDER_HQ4X,IDM_RENDER_2XBRZ,IDM_RENDER_3XBRZ,IDM_RENDER_4XBRZ,IDM_RENDER_5XBRZ};
const int firstSlot[]={0xfe,3,4,0xff,2,1},secondSlot[]={0xfe,0xff,3,1,2,4,6,7,9,5,8};
const int scales[]={0,1,kScale1point5x,2,kScale2point5x,3,4,5};
const UINT sizes[]={0,IDC_WINDOW1X,IDC_WINDOW1_5X,IDC_WINDOW2X,IDC_WINDOW2_5X,IDC_WINDOW3X,IDC_WINDOW4X,IDC_WINDOW5X};
const int renderers[]={1,3,2,0}, samples[]={0,2,4,8,16,32};
const int depths[]={15,18,24}, textureScales[]={1,2,4}, audioCores[]={2,3,0};
const UINT layouts[]={IDM_STUDIO_LAYOUT,IDM_STUDIO_PAIR,ID_LCDS_VERTICAL,ID_LCDS_ONE};
const UINT outputs[]={ID_DISPLAYMETHOD_OPENGL,ID_DISPLAYMETHOD_DIRECTDRAWHW,ID_DISPLAYMETHOD_DIRECTDRAWSW};
const UINT rotations[]={IDC_ROTATE0,IDC_ROTATE90,IDC_ROTATE180,IDC_ROTATE270};
void cmd(UINT id, LPARAM value=0){SendMessage(parent,WM_COMMAND,id,value);}
void write(const wchar_t* section,const wchar_t* key,int value)
{
 WritePrivateProfileStringW(section,key,std::to_wstring(value).c_str(),IniNameW);
}
int read(const wchar_t* section,const wchar_t* key,int def)
{
 return (int)GetPrivateProfileIntW(section,key,def,IniNameW);
}
wstring quote(const wchar_t* value)
{
 wstring out=L"\"";
 for(;*value;++value)
 {
  if(*value==L'"' || *value==L'\\')out+=L'\\';
  if(*value>=32)out+=*value;
 }
 return out+L'"';
}
int profile()
{
 const int mode=StudioGamepad::Mode();
 return mode==0?2:mode==3?3:mode-1;
}
int device()
{
 return StudioGamepad::Mode()==StudioGamepad::Manual?0:
  1+std::max(0,StudioGamepad::Preferred()<0?StudioGamepad::Controller():StudioGamepad::Preferred());
}
void send(const wstring& data)
{
 if(browser)browser->PostWebMessageAsJson(data.c_str());
}
void snapshot()
{
 std::wostringstream out;
 out<<L"{\"start\":{\"section\":"<<tab;
 auto add=[&](const wstring& id,int n){out<<L",\""<<id<<L"\":"<<n;};
 for(const auto& item:numbers)add(item.id,read(item.group,item.key,item.def));
 for(const auto& item:strings)
 {
  wchar_t data[512]={};
  GetPrivateProfileStringW(item.group,item.key,item.def,data,_countof(data),IniNameW);
  out<<L",\""<<item.id<<L"\":"<<quote(data);
 }
 for(const auto& item:switches)add(item.id,Checked(item.command));
 const auto shortcuts=bindings();
 for(const auto& item:shortcuts)add(item.name,item.key->key|((item.key->modifiers&7)<<16));

 // Reset uses the emulator's own key map, including the slot shortcuts.
 SCustomKeys defaults={};
 InitCustomKeys(&defaults);
 out<<L",\"defaultKeys\":{";
 bool first=true;
 for(const auto& item:shortcuts)
 {
  const auto& d=defaults.key(item.index);
  if(!first)out<<L",";
  first=false;
  out<<quote(item.name.c_str())<<L":"<<(d.key|((d.modifiers&7)<<16));
 }
 for(int i=0;i<_countof(buttons);i++)if(buttons[i].field)
 {
  if(!first)out<<L",";
  first=false;
  out<<L"\"pad"<<i<<L"\":"<<(DefaultJoypad[0].*buttons[i].field);
 }
 out<<L"}";
 add(L"movieActive",AreMovieEmulationSettingsActive());
 add(L"running",romloaded);
 add(L"filter",gldisplay.useOutputFilter());
 add(L"font",read(L"Display",L"HUD Font",font_Nums-1));
 for(int i=0;i<3;i++)
 {
  if(depths[i]==read(L"3D",L"GpuBpp",18))add(L"depth",i);
  if(textureScales[i]==read(L"3D",L"TextureScalingFactor",1))add(L"texScale",i);
  if(audioCores[i]==read(L"Sound",L"SoundCore2",2))add(L"device",i);
 }
 for(int i=0;i<_countof(buttons);i++)
 {
  if(buttons[i].field)add(L"pad"+std::to_wstring(i),Joypad[0].*buttons[i].field);
  if(i<14)add(L"button"+std::to_wstring(i),StudioGamepad::Binding(i));
 }
 add(L"hkFull",VK_F11);add(L"connected",StudioGamepad::Controller());
 add(L"controller",device());add(L"mapping",profile());add(L"deadzone",StudioGamepad::Deadzone());
 add(L"layout",video.layout==1?(screenSizeRatio==1.0f?1:0):video.layout==0?2:3);
 add(L"gap",video.studioGap);add(L"width",std::max(28,std::min(38,(int)((2.0f-screenSizeRatio)*50+.5f))));
 add(L"theme",video.studioTheme);add(L"delay",video.studioDelay);add(L"rotation",video.rotation_userset/90);
 add(L"output",displayMethod==DISPMETHOD_OPENGL?0:displayMethod);add(L"magnify",video.currentfilter);
 add(L"res",read(L"3D",L"PrescaleHD",1)-1);
 for(int i=0;i<4;i++)
 {
  if(renderers[i]==read(L"3D",L"Renderer",2))add(L"render",i);
 }
 for(int i=0;i<_countof(samples);i++)if(samples[i]==read(L"3D",L"MultisampleSize",0))add(L"msaa",i);
 add(L"sound",sndvolume>0);add(L"volume",sndvolume);
 add(L"day",read(L"Firmware",L"bDay",15)-1);add(L"month",read(L"Firmware",L"bMonth",7)-1);
 add(L"loading",read(L"General",L"ROM Loading Mode",0)?0:1);
 for(int i=0;i<_countof(firstSlot);i++)if(firstSlot[i]==read(L"Slot1",L"id",0xfe))add(L"slot1",i);
 for(int i=0;i<_countof(secondSlot);i++)if(secondSlot[i]==read(L"Slot2",L"id",0xfe))add(L"slot2",i);
 for(int i=0;i<_countof(scales);i++)if(scales[i]==read(L"Video",L"Window Size",0))add(L"zoom",i);
 add(L"skip",autoframeskipenab && frameskiprate ? 0 : frameskiprate+1);
 add(L"capture",0);add(L"buffer",std::max(20,std::min(300,read(L"Sound",L"SoundBufferSize2",5880)*1000/44100)));
 out<<L"}}";
 send(out.str());
}

void apply()
{
 std::wistringstream input(pending);
 wstring action,line;
 std::getline(input,action);
 Fields values;
 while(std::getline(input,line))
 {
  size_t eq=line.find(L'=');
  if(eq!=wstring::npos)values[line.substr(0,eq)]=line.substr(eq+1);
 }
 auto has=[&](const wstring& id){return values.count(id)!=0;};
 auto number=[&](const wstring& id,int low,int high){return std::max(low,std::min(high,_wtoi(values.at(id).c_str())));};
 for(const auto& item:numbers)if(has(item.id))
  write(item.group,item.key,number(item.id,item.lo,item.hi));
 for(const auto& item:strings)if(has(item.id))
  WritePrivateProfileStringW(item.group,item.key,values[item.id].substr(0,item.length).c_str(),IniNameW);
 if(has(L"slot1"))write(L"Slot1",L"id",firstSlot[number(L"slot1",0,_countof(firstSlot)-1)]);
 if(has(L"slot2"))write(L"Slot2",L"id",secondSlot[number(L"slot2",0,_countof(secondSlot)-1)]);
 if(has(L"skip"))
 {
  int choice=number(L"skip",0,10);
  if((choice==0)!=autoframeskipenab)cmd(IDC_FRAMESKIPAUTO);
  cmd(IDC_FRAMESKIP0+(choice?choice-1:9));
 }
 if(has(L"zoom"))
 {
  int choice=number(L"zoom",0,_countof(sizes)-1);
  if(choice)cmd(sizes[choice]);
  else write(L"Video",L"Window Size",0);
 }
 if(has(L"day"))write(L"Firmware",L"bDay",number(L"day",0,30)+1);
 if(has(L"month"))write(L"Firmware",L"bMonth",number(L"month",0,11)+1);
 if(has(L"buffer"))write(L"Sound",L"SoundBufferSize2",number(L"buffer",20,300)*44100/1000);
 if(has(L"loading"))write(L"General",L"ROM Loading Mode",!number(L"loading",0,1));
 if(has(L"res"))write(L"3D",L"PrescaleHD",1+number(L"res",0,3));
 if(has(L"render"))write(L"3D",L"Renderer",renderers[number(L"render",0,3)]);
 if(has(L"msaa"))write(L"3D",L"MultisampleSize",samples[number(L"msaa",0,_countof(samples)-1)]);
 if(has(L"depth"))write(L"3D",L"GpuBpp",depths[number(L"depth",0,2)]);
 if(has(L"texScale"))write(L"3D",L"TextureScalingFactor",textureScales[number(L"texScale",0,2)]);
 if(has(L"device"))write(L"Sound",L"SoundCore2",audioCores[number(L"device",0,2)]);
 if(has(L"font"))
 {
  const int font=number(L"font",0,font_Nums-1);
  write(L"Display",L"HUD Font",font);
  aggDraw.hud->setFont(fonts_list[font].name);
 }
 if(has(L"filter") && gldisplay.useOutputFilter()!=!!number(L"filter",0,1))cmd(ID_DISPLAYMETHOD_FILTER);
 if(has(L"opposite"))allowUpAndDown=number(L"opposite",0,1)!=0;
 if(has(L"ignoreTop"))killStylusTopScreen=number(L"ignoreTop",0,1)!=0;
 if(has(L"ignoreOutside"))killStylusOffScreen=number(L"ignoreOutside",0,1)!=0;
 for(const auto& item:bindings()) if(has(item.name))
 {
  const unsigned binding=number(item.name,0,0x7FFFF);
  const WORD vk=binding&0xFFFF;
  if(vk>254 && (vk<0x8000 || vk>=0x9000 || (vk&255)>58))continue;
  if(vk==VK_F11 || vk==VK_ESCAPE)continue;
  item.key->key=vk;item.key->modifiers=(binding>>16)&7;
  const std::string mod=std::string(item.key->code)+" MOD";
  WritePrivateProfileInt("Hotkeys",(char*)item.key->code,vk,IniName);
  WritePrivateProfileInt("Hotkeys",(char*)mod.c_str(),item.key->modifiers,IniName);
 }
 for(int i=0;i<_countof(buttons);i++)
 {
  const wstring key=L"pad"+std::to_wstring(i);
  if(buttons[i].field && has(key))
  {
   int vk=number(key,0,65535);
   if(vk>254 && (vk<0x8000 || vk>=0x9000 || (vk&255)>58))continue;
   if(vk!=VK_F11 && vk!=VK_ESCAPE)
   {
    Joypad[0].*buttons[i].field=(WORD)vk;
    write(L"Controls",buttons[i].name,vk);
   }
  }
 }
 if(has(L"controller") || has(L"deadzone"))
  StudioGamepad::Configure(has(L"controller")?number(L"controller",0,4)-1:StudioGamepad::Preferred(),
      has(L"deadzone")?number(L"deadzone",0,50):StudioGamepad::Deadzone());
 if(has(L"mapping"))
 {
  const StudioGamepad::Profile modes[]={StudioGamepad::Positions,StudioGamepad::Labels,StudioGamepad::Manual,StudioGamepad::Custom};
  auto target=modes[number(L"mapping",0,3)];
  if(target==StudioGamepad::Custom)
   for(int i=0;i<14;i++)
   {
    const wstring key=L"button"+std::to_wstring(i);
    StudioGamepad::Bind(i,has(key)?number(key,0,16):StudioGamepad::Binding(i));
   }
  StudioGamepad::Select(target);
 }
 if(has(L"theme"))cmd(IDM_STUDIO_SET_THEME,number(L"theme",0,StudioLayout::ThemeCount-1));
 if(has(L"layout"))cmd(layouts[number(L"layout",0,3)]);
 if(has(L"width") && video.layout==1 && screenSizeRatio!=1.0f)
 {
  screenSizeRatio=2.0f-number(L"width",28,38)/50.f;
  char value[24];sprintf_s(value,"%.2f",screenSizeRatio);
  WritePrivateProfileStringA("Display","Screen Size Ratio",value,IniName);
 }
 if(has(L"gap")){video.studioGap=number(L"gap",0,50);write(L"Video",L"StudioGap",video.studioGap);}
 if(has(L"delay"))cmd(IDM_STUDIO_DELAY,number(L"delay",1,10));
 if(has(L"rotation"))
 {
  const int r=number(L"rotation",0,3);
  if(r && video.layout!=0)cmd(ID_LCDS_VERTICAL);
  cmd(rotations[r]);
 }
 if(has(L"magnify"))cmd(filters[number(L"magnify",0,_countof(filters)-1)]);
 if(has(L"output"))cmd(outputs[number(L"output",0,2)]);
 if(has(L"volume"))cmd(IDM_STUDIO_VOLUME,number(L"volume",0,100));
 if(has(L"sound") && (!!sndvolume)!=!!number(L"sound",0,1))cmd(IDM_STUDIO_MUTE);
 for(const auto& item:switches)
  if(has(item.id) && Checked(item.command)!=!!number(item.id,0,1))cmd(item.command);
 UpdateWndRects(parent);InvalidateStudioShell();Display();
 if(MainWindowToolbar)MainWindowToolbar->Refresh();
 UINT next=0;
 if(action==L"launch:record" && romloaded)
 {
  const UINT modes[]={IDM_FILE_RECORDAVI,IDM_FILE_RECORDWAV,IDM_FILE_RECORDUSERSPUWAV,IDM_RECORD_MOVIE};
  next=modes[has(L"capture")?number(L"capture",0,3):0];
 }
 if(action==L"launch:playback" && romloaded)next=IDM_PLAY_MOVIE;
 if(action==L"launch:script")next=IDC_NEW_LUA_SCRIPT;
 if(action==L"launch:database")next=IDM_FILE_IMPORT_DB;
 DestroyWindow(host);
 if(next)PostMessage(parent,WM_COMMAND,next,0);
}

void resize()
{
 if(controller && host)
 {
  RECT bounds;GetClientRect(host,&bounds);controller->put_Bounds(bounds);
 }
}
void pick()
{
 const wstring name=pending.substr(5);
 if(name.find(L"path")==0 || name==L"cfDirectory" || name==L"fat")
 {
  ComPtr<IFileOpenDialog> dialog;
  if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return;
  FILEOPENDIALOGOPTIONS flags=0;
  dialog->GetOptions(&flags);
  dialog->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_NOCHANGEDIR);
  dialog->SetTitle(L"Выберите папку");
  dialog->SetOkButtonLabel(L"Выбрать");
  if(FAILED(dialog->Show(host)))return;
  ComPtr<IShellItem> item;
  PWSTR pathName=nullptr;
  if(SUCCEEDED(dialog->GetResult(&item)) && SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&pathName)))
  {
   send(L"{\"file\":"+quote(name.c_str())+L",\"value\":"+quote(pathName)+L"}");
   CoTaskMemFree(pathName);
  }
  return;
 }
 if(name!=L"cfFile" && name!=L"gba" && name!=L"arm9" && name!=L"arm7" && name!=L"firmImage" && name!=L"sample")return;
 wchar_t buffer[256]={};
 OPENFILENAMEW dialog={sizeof(dialog)};
 dialog.hwndOwner=host;dialog.lpstrFile=buffer;dialog.nMaxFile=_countof(buffer);
 dialog.lpstrFilter=name==L"sample"?L"Аудиофайлы\0*.wav;*.raw\0\0":L"Образ BIOS или прошивки\0*.bin;*.rom\0\0";
 dialog.lpstrTitle=L"Выберите файл";
 if(name==L"cfFile")dialog.lpstrFilter=L"Образ карты памяти\0*.img;*.bin;*.raw\0Все файлы\0*.*\0\0";
 if(name==L"gba")dialog.lpstrFilter=L"Картридж Game Boy Advance\0*.gba\0\0";
 dialog.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
 if(GetOpenFileNameW(&dialog))send(L"{\"file\":"+quote(name.c_str())+L",\"value\":"+quote(buffer)+L"}");
}
LRESULT CALLBACK Window(HWND hwnd,UINT message,WPARAM wp,LPARAM lp)
{
 switch(message)
 {
 case WM_SIZE: resize();return 0;
 case WM_GETMINMAXINFO:
  ((MINMAXINFO*)lp)->ptMinTrackSize={760,520};return 0;
 case WM_ERASEBKGND:
 {
  RECT r;GetClientRect(hwnd,&r);
  SetDCBrushColor((HDC)wp,StudioLayout::GetPalette(video.studioTheme).panel);FillRect((HDC)wp,&r,(HBRUSH)GetStockObject(DC_BRUSH));return 1;
 }
 case WM_SETFOCUS:
  if(controller)controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
  return 0;
 case WM_TIMER:
  if(wp==1)
  {
   int b=-1;
   if(listenPort==-1)
   {
    for(int pad=0;pad<16 && b<0;++pad)
     for(int code=0;code<=58;code++)
     {
      const WORD vk=(WORD)(0x8000|(pad<<8)|code);
      if(!S9xGetState(vk)){b=vk; break;}
     }
   }
   else b=StudioGamepad::Pressed(listenPort);
   if(b<0)released=true;
   else if(released){KillTimer(hwnd,1);send(L"{\"button\":"+std::to_wstring(b)+L"}");}
  }
  else if(wp==2)PostMessage(hwnd,errorMessage,0,0);
  return 0;
 case fileMessage: pick();return 0;
 case applyMessage: apply();return 0;
 case errorMessage: DestroyWindow(hwnd);ReportWebError(parent);return 0;
 case WM_DESTROY:
  if(controller)controller->Close();
  browser.Reset();controller.Reset();host=nullptr;
  if(IsWindow(parent)){EnableWindow(parent,TRUE);SetActiveWindow(parent);}
  return 0;
 }
 return DefWindowProcW(hwnd,message,wp,lp);
}

HRESULT ready(HWND window,ICoreWebView2Controller* created)
{
 controller=created;
 if(FAILED(controller->get_CoreWebView2(&browser)))return E_FAIL;
 ComPtr<ICoreWebView2Settings> settings;
 if(SUCCEEDED(browser->get_Settings(&settings)))
 {
  settings->put_AreDefaultContextMenusEnabled(FALSE);
  settings->put_AreDevToolsEnabled(FALSE);
  settings->put_IsZoomControlEnabled(FALSE);
  settings->put_AreHostObjectsAllowed(FALSE);
 }
 EventRegistrationToken token={};
 browser->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
 [initial=true](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* args) mutable ->HRESULT
 {
  LPWSTR uri=nullptr;args->get_Uri(&uri);
  if(!initial || !uri || (wcscmp(uri,L"about:blank") && wcsncmp(uri,L"data:text/html",14)))args->put_Cancel(TRUE);
  initial=false;
  CoTaskMemFree(uri); return S_OK;
 }).Get(),&token);
 browser->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
 [window](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* args)->HRESULT
 {
  if(window!=host)return S_OK;
  LPWSTR message=nullptr;
  if(FAILED(args->TryGetWebMessageAsString(&message)) || !message)return S_OK;
  wstring data(message);CoTaskMemFree(message);
  if(data==L"ready"){snapshot();}
  else if(data==L"loaded"){KillTimer(window,2);controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);}
  else if(data==L"drag")
  {
   POINT pt;GetCursorPos(&pt);
   PostMessage(window,WM_NCLBUTTONDOWN,HTCAPTION,MAKELPARAM(pt.x,pt.y));
  }
  else if(data==L"close")PostMessage(window,WM_CLOSE,0,0);
  else if(data==L"stopListening")KillTimer(window,1);
  else if(data.find(L"listen:")==0)
  {
   listenPort=_wtoi(data.c_str()+7);
   released=false;SetTimer(window,1,25,NULL);
  }
  else if(data.find(L"pick:")==0){pending=data;PostMessage(window,fileMessage,0,0);}
  else if(data.find(L"apply")==0 || data.find(L"launch:")==0)
  {pending=data;PostMessage(window,applyMessage,0,0);}
  return S_OK;
 }).Get(),&token);
 resize();controller->put_IsVisible(TRUE);
 wstring html;for(const auto* part:page)html+=part;
 return browser->NavigateToString(html.c_str());
}
}
bool OpenWeb(HWND owner,Section section)
{
 tab=section;
 if(host)
 {
  SetForegroundWindow(host);
  send(L"{\"tab\":"+std::to_wstring((int)section)+L"}");
  return true;
 }
 wchar_t folder[MAX_PATH]={};
 if(FAILED(SHGetFolderPathW(NULL,CSIDL_LOCAL_APPDATA,NULL,0,folder)))return false;
 const wstring profileDir=wstring(folder)+L"\\DeSmuMEStudio\\WebView2";
 WNDCLASSW cls={};
 cls.hInstance=GetModuleHandle(NULL);cls.lpfnWndProc=Window;cls.lpszClassName=L"DeSmuME.StudioWebSettings";
 cls.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512));
 if(!RegisterClassW(&cls) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
 RECT r;GetWindowRect(owner,&r);
 MONITORINFO m={sizeof(m)};GetMonitorInfo(MonitorFromWindow(owner,MONITOR_DEFAULTTONEAREST),&m);
 const RECT work=m.rcWork;
 int w=std::min<int>(990,work.right-work.left-20),h=std::min<int>(744,work.bottom-work.top-20);
 int x=std::max<int>(work.left,std::min<int>(work.right-w,(r.left+r.right-w)/2));
 int y=std::max<int>(work.top,std::min<int>(work.bottom-h,(r.top+r.bottom-h)/2));
 parent=owner;
 host=CreateWindowExW(0,cls.lpszClassName,L"Настройки DeSmuME Studio",WS_POPUP|WS_CLIPCHILDREN,
     x,y,w,h,owner,NULL,cls.hInstance,NULL);
 if(!host)return false;
 SetWindowRgn(host,CreateRoundRectRgn(0,0,w+1,h+1,28,28),FALSE);
 EnableWindow(owner,FALSE);ShowWindow(host,SW_SHOW);
 SetTimer(host,2,20000,NULL);
 HWND window=host;
 HRESULT hr=CreateCoreWebView2EnvironmentWithOptions(nullptr,profileDir.c_str(),nullptr,
  Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
   [window](HRESULT hr,ICoreWebView2Environment* env)->HRESULT
   {
    if(host!=window)return S_OK;

    if(FAILED(hr) || !env || FAILED(env->CreateCoreWebView2Controller(window,
     Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
      [window](HRESULT hr,ICoreWebView2Controller* control)->HRESULT
      {
       if(host!=window)return S_OK;

       if(FAILED(hr) || !control || FAILED(ready(window,control)))PostMessage(window,errorMessage,0,0);
       return S_OK;
      }).Get())))PostMessage(window,errorMessage,0,0);
    return S_OK;
   }).Get());

 if(FAILED(hr)){DestroyWindow(window);return false;}
 return true;
}
}
#endif
