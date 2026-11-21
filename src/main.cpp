#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <bcrypt.h>
#include <libusb.h>
#include <tommath.h>
#include "stb_image.h"
#include "stb_image_resize.h"
#include "stb_image_write.h"
#include "resource.h"
#include "flow_field.h"

#include <algorithm>
#include <cmath>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <chrono>
#include <map>
#include <mutex>
#include <vector>

namespace {
constexpr uint16_t VID = 0x33C3, PID = 0x0E02;
constexpr unsigned char EP_OUT = 0x01, EP_IN = 0x81;
constexpr uint32_t FRAME_MAGIC = 0xA1C62B01;
constexpr uint32_t AUTH_DEV_MAGIC = 0xA1C62B10;
constexpr uint32_t AUTH_HOST_MAGIC = 0xA1C62B11;
constexpr UINT WM_STATUS = WM_APP + 1;
constexpr UINT WM_TRAY = WM_APP + 2;
constexpr UINT WM_APPLIED = WM_APP + 3;
constexpr UINT WM_TELEMETRY_STOPPED = WM_APP + 4;
constexpr UINT ID_TRAY = 1;
constexpr UINT ID_SYSTEM_EXIT = 0x1F00;
constexpr UINT ID_TIMER_RECONNECT = 1;
constexpr UINT ID_WALLPAPER_MODE = 107;
constexpr UINT ID_TELEMETRY_MODE = 108;
constexpr UINT ID_CLOCK_MODE=110;
constexpr UINT ID_FLOW_MODE=111;
constexpr UINT ID_CARD_CPU = 330;
constexpr UINT ID_CARD_GPU = 331;
constexpr UINT ID_CARD_MEMORY = 332;
constexpr UINT ID_CARD_POWER = 333;
constexpr UINT ID_CARD_NETWORK = 334;
constexpr UINT ID_CARD_COOLING = 335;
constexpr uint32_t CARD_CPU=1u<<0,CARD_GPU=1u<<1,CARD_MEMORY=1u<<2,CARD_POWER=1u<<3,CARD_NETWORK=1u<<4,CARD_COOLING=1u<<5,CARD_ALL=0x3Fu;

const char* RSA_N_HEX =
"c9b76dbc1d6e340e1720287ec498b528958ed0661a97894d896ebdcd23082451"
"b36f6c24885057dadc45687e59621d1361dc268f306a8a7cd3b168486ac5b7ae"
"5f5037972fef7cc56a53b72788400d7cf583b8651d507404a0c3dbcd0d50a506"
"01bc03bfe28c1d3a6bb3e07f4f84146b4b384413673787cc3e4d87d140165358"
"ca02f3188e1fd847e30b61b974e1908b94e7d7f7342344155a9fb68b011420bf"
"94116a102502806c60af3ae15ac12aaf75951097b785cfe5dfec0ed64cee419ca"
"4b8b68b8c47b5172ddfb33e6e466f2dfff7695a4056ca99cb93f635711ee8732"
"fe10f983fa40acf6c2e937c566075859fef3cc9d8efdfde2d376f2b8e5e7a87";

#pragma pack(push, 1)
struct Header { uint32_t magic, length; uint16_t frame, format; uint32_t reserved, magic2; };
#pragma pack(pop)

HWND g_main{}, g_status{}, g_path{}, g_browse{}, g_apply{}, g_wallpaperMode{}, g_telemetryMode{},g_screenshot{},g_cardToggles[6]{};
HWND g_clockMode{},g_design{},g_accent{},g_formatClock{},g_seconds{},g_date{},g_overlay{},g_overlaySelect{};
std::atomic<bool> g_clockRunning{false};
HWND g_flowMode{},g_flowControls[7]{};
std::atomic<bool> g_flowRunning{false};
std::atomic<int> g_flowDesign{0}, g_flowPalette{0},g_flowSpeed{100},g_flowDensity{900},g_flowGlow{2},g_flowFps{10};
std::atomic<uint32_t> g_flowSeed{1741};
bool g_wallpaperClock=false,g_clock24=false,g_clockSeconds=false,g_clockDate=true;
int g_clockDesign=0,g_clockAccent=0,g_overlayColor=0;
std::wstring g_imagePath;
std::wstring g_statusText=L"Ready to send a wallpaper to your Neutron display.";
std::wstring g_settingsPath;
std::atomic<bool> g_busy{false};
std::thread g_worker;
std::atomic<bool> g_stopTelemetry{false};
std::atomic<bool> g_telemetryRunning{false};
std::atomic<bool> g_telemetryPaused{false};
std::atomic<int> g_detectedFanCount{0},g_activeFanCount{0};
std::atomic<uint32_t> g_visibleCards{CARD_ALL};
std::atomic<uint64_t> g_dashboardRevision{0};
HANDLE g_helperProcess{};
libusb_context* g_usb{};
libusb_device_handle* g_dev{};
int g_width = 462, g_height = 1920, g_format = 0x10;
int g_displayMode = 0;
int g_operationMode = 0;
int g_refreshSeconds = 3;
int g_fanPageSeconds = 6;
int g_lastActiveState = 0;
int g_optionsTab = 0;
bool g_startWithWindows = false;
bool g_startMinimized = false;
bool g_closeToTray = true;
bool g_restoreLastState = true;
bool g_autoReconnect = true;
bool g_exitAfterApply = false;
bool g_showZeroRpm = false;
bool g_shouldMaintain = false;
bool g_exitRequested = false;
HICON g_icon{};
NOTIFYICONDATAW g_nid{};
std::wstring g_screenshotFolder;
std::vector<uint8_t> g_lastFrameJpeg;
std::mutex g_frameMutex;
HFONT g_font{},g_fontMedium{},g_fontTitle{},g_fontSmall{};
constexpr COLORREF C_BG=RGB(246,248,252),C_CARD=RGB(255,255,255),C_TEXT=RGB(26,32,44);
constexpr COLORREF C_MUTED=RGB(100,112,133),C_ACCENT=RGB(56,104,235),C_ACCENT_DARK=RGB(42,82,196);
constexpr COLORREF C_BORDER=RGB(221,226,236),C_SUCCESS_BG=RGB(232,248,240),C_SUCCESS=RGB(24,142,91);

HFONT makeFont(int px,int weight=FW_NORMAL){return CreateFontW(-px,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");}

void fillRound(HDC dc,const RECT& r,int radius,COLORREF color,COLORREF border=CLR_INVALID){
  HBRUSH b=CreateSolidBrush(color);HPEN p=CreatePen(PS_SOLID,1,border==CLR_INVALID?color:border);auto ob=SelectObject(dc,b);auto op=SelectObject(dc,p);
  RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p);
}

void drawTextAt(HDC dc,const wchar_t* text,RECT r,HFONT font,COLORREF color,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE){
  auto old=SelectObject(dc,font);SetTextColor(dc,color);SetBkMode(dc,TRANSPARENT);DrawTextW(dc,text,-1,&r,flags);SelectObject(dc,old);
}

void drawButton(const DRAWITEMSTRUCT* d){
  HDC dc=d->hDC;RECT r=d->rcItem;int id=(int)d->CtlID;bool down=(d->itemState&ODS_SELECTED)!=0;
  wchar_t text[256]{};GetWindowTextW(d->hwndItem,text,256);
  if(id>=ID_CARD_CPU&&id<=ID_CARD_COOLING){
    bool on=GetWindowLongPtrW(d->hwndItem,GWLP_USERDATA)!=0;
    fillRound(dc,r,12,on?RGB(232,238,255):C_CARD,on?C_ACCENT:C_BORDER);RECT tr{r.left+12,r.top,r.right-50,r.bottom};drawTextAt(dc,text,tr,g_fontSmall,on?C_ACCENT:C_MUTED);
    RECT sw{r.right-42,r.top+(r.bottom-r.top-20)/2,r.right-10,r.top+(r.bottom-r.top-20)/2+20};fillRound(dc,sw,20,on?C_ACCENT:RGB(190,198,211));
    int cx=on?sw.right-10:sw.left+10;HBRUSH dot=CreateSolidBrush(RGB(255,255,255));auto old=SelectObject(dc,dot);Ellipse(dc,cx-7,sw.top+3,cx+7,sw.bottom-3);SelectObject(dc,old);DeleteObject(dot);return;
  }
  if(id>=301&&id<=308&&id!=303){
    bool on=GetWindowLongPtrW(d->hwndItem,GWLP_USERDATA)!=0;
    fillRound(dc,r,12,C_CARD,C_BORDER);RECT tr{r.left+16,r.top,r.right-72,r.bottom};drawTextAt(dc,text,tr,g_font,C_TEXT);
    RECT sw{r.right-58,r.top+(r.bottom-r.top-24)/2,r.right-16,r.top+(r.bottom-r.top-24)/2+24};fillRound(dc,sw,24,on?C_ACCENT:RGB(190,198,211));
    int cx=on?sw.right-12:sw.left+12;HBRUSH dot=CreateSolidBrush(RGB(255,255,255));auto old=SelectObject(dc,dot);Ellipse(dc,cx-9,sw.top+3,cx+9,sw.bottom-3);SelectObject(dc,old);DeleteObject(dot);return;
  }
  bool mode=id>=201&&id<=204;bool operation=id==ID_WALLPAPER_MODE||id==ID_TELEMETRY_MODE||id==ID_CLOCK_MODE||id==ID_FLOW_MODE;bool optionTab=id>=310&&id<=312;
  bool selected=(mode&&(id-201)==g_displayMode)||(operation&&((id==ID_FLOW_MODE?3:id==ID_CLOCK_MODE?2:id==ID_TELEMETRY_MODE?1:0)==g_operationMode))||(optionTab&&(id-310)==g_optionsTab);
  COLORREF bg=C_CARD,fg=C_TEXT,bd=C_BORDER;
  if(id==104||id==IDOK){bg=down?C_ACCENT_DARK:C_ACCENT;fg=RGB(255,255,255);bd=bg;}
  else if(selected){bg=RGB(232,238,255);fg=C_ACCENT;bd=C_ACCENT;}
  else if(down)bg=RGB(235,238,244);
  fillRound(dc,r,12,bg,bd);drawTextAt(dc,text,r,(mode||operation||optionTab)?g_fontSmall:g_fontMedium,fg,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}

std::wstring exePath() {
  std::vector<wchar_t> b(32768);
  DWORD n=GetModuleFileNameW(nullptr,b.data(),static_cast<DWORD>(b.size()));
  return std::wstring(b.data(),n);
}

std::wstring directoryOfExe(){return std::filesystem::path(exePath()).parent_path().wstring();}

bool readBool(const wchar_t* key, bool fallback) {
  return GetPrivateProfileIntW(L"Options",key,fallback?1:0,g_settingsPath.c_str())!=0;
}

void loadSettings() {
  g_settingsPath=(std::filesystem::path(exePath()).parent_path()/L"settings.ini").wstring();
  wchar_t p[32768]{};
  GetPrivateProfileStringW(L"Wallpaper",L"Image",L"",p,32768,g_settingsPath.c_str()); g_imagePath=p;
  g_displayMode=std::clamp((int)GetPrivateProfileIntW(L"Wallpaper",L"Mode",0,g_settingsPath.c_str()),0,3);
  g_operationMode=std::clamp((int)GetPrivateProfileIntW(L"Options",L"OperatingMode",0,g_settingsPath.c_str()),0,3);
  g_refreshSeconds=std::clamp((int)GetPrivateProfileIntW(L"Telemetry",L"RefreshSeconds",3,g_settingsPath.c_str()),1,30);
  g_fanPageSeconds=std::clamp((int)GetPrivateProfileIntW(L"Telemetry",L"FanPageSeconds",6,g_settingsPath.c_str()),3,60);
  g_lastActiveState=std::clamp((int)GetPrivateProfileIntW(L"Options",L"LastActiveState",0,g_settingsPath.c_str()),0,4);
  g_wallpaperClock=readBool(L"WallpaperClock",false);g_clock24=readBool(L"Clock24",false);g_clockSeconds=readBool(L"ClockSeconds",false);g_clockDate=readBool(L"ClockDate",true);
  g_clockDesign=std::clamp((int)GetPrivateProfileIntW(L"Clock",L"Design",0,g_settingsPath.c_str()),0,3);g_clockAccent=std::clamp((int)GetPrivateProfileIntW(L"Clock",L"Accent",0,g_settingsPath.c_str()),0,3);g_overlayColor=std::clamp((int)GetPrivateProfileIntW(L"Clock",L"OverlayColor",0,g_settingsPath.c_str()),0,2);
  auto flowSetting=[&](const wchar_t* key,int fallback,int minimum,int maximum){return std::clamp((int)GetPrivateProfileIntW(L"Generative",key,fallback,g_settingsPath.c_str()),minimum,maximum);};
  g_flowDesign=flowSetting(L"Design",0,0,3);g_flowPalette=flowSetting(L"Palette",0,0,3);g_flowSpeed=flowSetting(L"Speed",100,25,200);g_flowDensity=flowSetting(L"Density",900,150,2400);g_flowGlow=flowSetting(L"Glow",2,0,3);g_flowFps=flowSetting(L"FPS",10,5,30);g_flowSeed=(uint32_t)GetPrivateProfileIntW(L"Generative",L"Seed",1741,g_settingsPath.c_str());
  g_startWithWindows=readBool(L"StartWithWindows",false);
  g_startMinimized=readBool(L"StartMinimized",false);
  g_closeToTray=readBool(L"CloseToTray",true);
  g_restoreLastState=readBool(L"RestoreLastState",readBool(L"AutoApply",true));
  g_autoReconnect=readBool(L"AutoReconnect",true);
  g_exitAfterApply=readBool(L"ExitAfterApply",false);
  g_showZeroRpm=GetPrivateProfileIntW(L"Telemetry",L"ShowZeroRpm",0,g_settingsPath.c_str())!=0;
  g_visibleCards=(uint32_t)std::clamp((int)GetPrivateProfileIntW(L"Telemetry",L"VisibleCards",(int)CARD_ALL,g_settingsPath.c_str()),0,(int)CARD_ALL);
  GetPrivateProfileStringW(L"Screenshots",L"Folder",L"",p,32768,g_settingsPath.c_str());g_screenshotFolder=p;
}

void writeBool(const wchar_t* key,bool value) {
  WritePrivateProfileStringW(L"Options",key,value?L"1":L"0",g_settingsPath.c_str());
}

void saveSettings() {
  auto flowSave=[&](const wchar_t* key,int value){auto v=std::to_wstring(value);WritePrivateProfileStringW(L"Generative",key,v.c_str(),g_settingsPath.c_str());};flowSave(L"Design",g_flowDesign);flowSave(L"Palette",g_flowPalette);flowSave(L"Speed",g_flowSpeed);flowSave(L"Density",g_flowDensity);flowSave(L"Glow",g_flowGlow);flowSave(L"FPS",g_flowFps);auto seed=std::to_wstring(g_flowSeed.load());WritePrivateProfileStringW(L"Generative",L"Seed",seed.c_str(),g_settingsPath.c_str());
  writeBool(L"WallpaperClock",g_wallpaperClock);writeBool(L"Clock24",g_clock24);writeBool(L"ClockSeconds",g_clockSeconds);writeBool(L"ClockDate",g_clockDate);auto design=std::to_wstring(g_clockDesign),accent=std::to_wstring(g_clockAccent),color=std::to_wstring(g_overlayColor);WritePrivateProfileStringW(L"Clock",L"Design",design.c_str(),g_settingsPath.c_str());WritePrivateProfileStringW(L"Clock",L"Accent",accent.c_str(),g_settingsPath.c_str());WritePrivateProfileStringW(L"Clock",L"OverlayColor",color.c_str(),g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Wallpaper",L"Image",g_imagePath.c_str(),g_settingsPath.c_str());
  auto mode=std::to_wstring(g_displayMode); WritePrivateProfileStringW(L"Wallpaper",L"Mode",mode.c_str(),g_settingsPath.c_str());
  auto operatingMode=std::to_wstring(g_operationMode); WritePrivateProfileStringW(L"Options",L"OperatingMode",operatingMode.c_str(),g_settingsPath.c_str());
  auto refresh=std::to_wstring(g_refreshSeconds); WritePrivateProfileStringW(L"Telemetry",L"RefreshSeconds",refresh.c_str(),g_settingsPath.c_str());
  auto fanPage=std::to_wstring(g_fanPageSeconds);WritePrivateProfileStringW(L"Telemetry",L"FanPageSeconds",fanPage.c_str(),g_settingsPath.c_str());
  auto state=std::to_wstring(g_lastActiveState);WritePrivateProfileStringW(L"Options",L"LastActiveState",state.c_str(),g_settingsPath.c_str());
  writeBool(L"StartWithWindows",g_startWithWindows); writeBool(L"StartMinimized",g_startMinimized);
  writeBool(L"CloseToTray",g_closeToTray); writeBool(L"RestoreLastState",g_restoreLastState); writeBool(L"AutoReconnect",g_autoReconnect);
  writeBool(L"ExitAfterApply",g_exitAfterApply);
  WritePrivateProfileStringW(L"Telemetry",L"ShowZeroRpm",g_showZeroRpm?L"1":L"0",g_settingsPath.c_str());
  auto cards=std::to_wstring(g_visibleCards.load());WritePrivateProfileStringW(L"Telemetry",L"VisibleCards",cards.c_str(),g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Screenshots",L"Folder",g_screenshotFolder.c_str(),g_settingsPath.c_str());
}

void updateStartupEntry() {
  HKEY key{};
  if (RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr)!=ERROR_SUCCESS) return;
  if (g_startWithWindows) {
    std::wstring cmd=L"\""+exePath()+L"\" --startup";
    RegSetValueExW(key,L"Neutron Screen Magic",0,REG_SZ,reinterpret_cast<const BYTE*>(cmd.c_str()),static_cast<DWORD>((cmd.size()+1)*sizeof(wchar_t)));
    RegDeleteValueW(key,L"Neutron Screen");
  } else {RegDeleteValueW(key,L"Neutron Screen Magic");RegDeleteValueW(key,L"Neutron Screen");}
  RegCloseKey(key);
}

std::string utf8(const std::wstring& s) {
  if (s.empty()) return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
  std::string out(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), n, nullptr, nullptr);
  out.pop_back();
  return out;
}

void postStatus(const std::wstring& s) {
  auto* p = new std::wstring(s);
  PostMessageW(g_main, WM_STATUS, 0, reinterpret_cast<LPARAM>(p));
}

bool bulkOut(const void* p, int n, unsigned timeout = 5000) {
  int done = 0;
  return libusb_bulk_transfer(g_dev, EP_OUT, (unsigned char*)p, n, &done, timeout) == 0 && done == n;
}

bool bulkIn(void* p, int n, int& done, unsigned timeout = 5000) {
  return libusb_bulk_transfer(g_dev, EP_IN, (unsigned char*)p, n, &done, timeout) == 0;
}

bool rsaPublic(const uint8_t in[256], uint8_t out[256]) {
  mp_int n{}, e{}, x{}, y{};
  if (mp_init_multi(&n, &e, &x, &y, nullptr) != MP_OKAY) return false;
  mp_set_u32(&e, 65537);
  bool ok = mp_read_radix(&n, RSA_N_HEX, 16) == MP_OKAY &&
            mp_from_ubin(&x, in, 256) == MP_OKAY &&
            mp_exptmod(&x, &e, &n, &y) == MP_OKAY;
  if (ok) {
    size_t sz = mp_ubin_size(&y);
    memset(out, 0, 256);
    ok = sz <= 256 && mp_to_ubin(&y, out + 256 - sz, sz, nullptr) == MP_OKAY;
  }
  mp_clear_multi(&n, &e, &x, &y, nullptr);
  return ok;
}

bool randomBytes(uint8_t* p, size_t n) {
  return BCryptGenRandom(nullptr, p, static_cast<ULONG>(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

bool authenticate() {
  std::array<uint8_t, 64> challenge{};
  std::array<uint8_t, 256> encoded{}, encrypted{}, response{}, signedBlob{}, recovered{};
  if (!randomBytes(challenge.data(), challenge.size())) return false;
  encoded[0] = 0; encoded[1] = 2;
  if (!randomBytes(encoded.data() + 2, 189)) return false;
  for (size_t i = 2; i < 191; ++i) if (!encoded[i]) encoded[i] = 1;
  encoded[191] = 0;
  memcpy(encoded.data() + 192, challenge.data(), challenge.size());
  if (!rsaPublic(encoded.data(), encrypted.data())) return false;

  Header h{AUTH_DEV_MAGIC, 0x100, 0, 0, 0, AUTH_DEV_MAGIC};
  int got = 0;
  if (!bulkOut(&h, sizeof h) || !bulkOut(encrypted.data(), 256) ||
      !bulkIn(response.data(), 256, got, 3000) || got < (int)challenge.size() ||
      memcmp(response.data(), challenge.data(), challenge.size()) != 0) return false;

  h.magic = h.magic2 = AUTH_HOST_MAGIC;
  if (!bulkOut(&h, sizeof h) || !bulkIn(signedBlob.data(), 256, got, 3000) || got != 256 ||
      !rsaPublic(signedBlob.data(), recovered.data())) return false;
  if (recovered[0] != 0 || recovered[1] != 1) return false;
  size_t i = 2;
  while (i < 256 && recovered[i] == 0xFF) ++i;
  if (i >= 256 || recovered[i] != 0) return false;
  return bulkOut(recovered.data() + i + 1, static_cast<int>(255 - i));
}

bool connectDisplay(std::wstring& error) {
  if (!g_usb && libusb_init(&g_usb) != 0) { error = L"Could not initialize USB support."; return false; }
  g_dev = libusb_open_device_with_vid_pid(g_usb, VID, PID);
  if (!g_dev) {
    error = L"Could not open VID 33C3 / PID 0E02. The display may be disconnected, or MI_00 may need WinUSB.";
    return false;
  }
  int rc = libusb_claim_interface(g_dev, 0);
  if (rc != 0) {
    error = L"Display opened, but interface MI_00 could not be claimed (" + std::to_wstring(rc) + L"). Close XYZ Nexus; WinUSB may be required.";
    libusb_close(g_dev); g_dev = nullptr; return false;
  }
  std::array<uint8_t, 256> params{};
  rc = libusb_control_transfer(g_dev, 0xC0, 0, 0, 0, params.data(), params.size(), 5000);
  if (rc >= 16) {
    auto rd = [&](int o) { return int(params[o] | (params[o+1] << 8)); };
    g_format = rd(4); g_width = rd(10); g_height = rd(12);
    if (g_width < 64 || g_height < 64 || g_width > 4096 || g_height > 4096) { g_width = 462; g_height = 1920; }
  }
  if (!authenticate()) {
    error = L"USB connection opened, but display authentication failed.";
    libusb_release_interface(g_dev, 0); libusb_close(g_dev); g_dev = nullptr; return false;
  }
  return true;
}

std::vector<uint8_t> composeJpeg(const std::wstring& path, int mode) {
  int sw, sh, sc;
  FILE* f=_wfopen(path.c_str(),L"rb");
  stbi_uc* src=f?stbi_load_from_file(f,&sw,&sh,&sc,3):nullptr;
  if(f) fclose(f);
  if (!src) return {};
  std::vector<uint8_t> canvas(size_t(g_width) * g_height * 3, 0);
  int dw = sw, dh = sh;
  if (mode == 3) { dw = g_width; dh = g_height; }
  else if (mode == 2) { dw = std::min(sw, g_width); dh = std::min(sh, g_height); }
  else {
    double sx = double(g_width) / sw, sy = double(g_height) / sh;
    double scale = mode == 0 ? std::max(sx, sy) : std::min(sx, sy);
    dw = std::max(1, int(sw * scale + .5)); dh = std::max(1, int(sh * scale + .5));
  }
  std::vector<uint8_t> resized(size_t(dw) * dh * 3);
  stbir_resize_uint8(src, sw, sh, 0, resized.data(), dw, dh, 0, 3);
  stbi_image_free(src);
  int sx0 = std::max(0, (dw - g_width) / 2), sy0 = std::max(0, (dh - g_height) / 2);
  int dx0 = std::max(0, (g_width - dw) / 2), dy0 = std::max(0, (g_height - dh) / 2);
  int cw = std::min(dw, g_width), ch = std::min(dh, g_height);
  for (int y = 0; y < ch; ++y)
    memcpy(canvas.data() + (size_t(y + dy0) * g_width + dx0) * 3,
           resized.data() + (size_t(y + sy0) * dw + sx0) * 3, size_t(cw) * 3);
  std::vector<uint8_t> jpg;
  auto cb = [](void* c, void* d, int n) { auto* v=(std::vector<uint8_t>*)c; auto* b=(uint8_t*)d; v->insert(v->end(), b, b+n); };
  stbi_write_jpg_to_func(cb, &jpg, g_width, g_height, 3, canvas.data(), 88);
  return jpg;
}

bool transmitJpeg(const std::vector<uint8_t>& jpg) {
  Header h{FRAME_MAGIC, static_cast<uint32_t>(jpg.size()), 0, static_cast<uint16_t>(g_format), 0, FRAME_MAGIC};
  bool ok = bulkOut(&h, sizeof h, 10000);
  for (size_t pos=0; ok && pos<jpg.size(); pos += 262144)
    ok = bulkOut(jpg.data()+pos, static_cast<int>(std::min<size_t>(262144, jpg.size()-pos)), 10000);
  return ok;
}

void rememberFrame(const std::vector<uint8_t>& jpg){std::lock_guard<std::mutex> lock(g_frameMutex);g_lastFrameJpeg=jpg;}

std::map<std::wstring,double> readTelemetry(const std::wstring& path) {
  const wchar_t* keys[]={L"CpuTemperature",L"CpuLoad",L"CpuPower",L"CpuFan",L"GpuTemperature",L"GpuLoad",L"GpuPower",L"GpuFan",L"MemoryLoad",L"MemoryUsed",L"StorageLoad",L"NetworkDownload",L"NetworkUpload"};
  std::map<std::wstring,double> values;
  for(const auto* key:keys){wchar_t value[64]{};GetPrivateProfileStringW(L"Telemetry",key,L"",value,64,path.c_str());if(*value){wchar_t* end{};double parsed=wcstod(value,&end);if(end!=value)values[key]=parsed;}}
  return values;
}

struct TelemetryFan { std::wstring name; double rpm{}; };

std::vector<TelemetryFan> readTelemetryFans(const std::wstring& path){
  int count=std::clamp((int)GetPrivateProfileIntW(L"Telemetry",L"FanCount",0,path.c_str()),0,64),active=0;std::vector<TelemetryFan> fans;
  for(int i=1;i<=count;i++){auto number=std::to_wstring(i);auto nameKey=L"Fan"+number+L"Name",rpmKey=L"Fan"+number+L"Rpm";wchar_t name[256]{},rpm[64]{};
    GetPrivateProfileStringW(L"Telemetry",nameKey.c_str(),L"",name,256,path.c_str());GetPrivateProfileStringW(L"Telemetry",rpmKey.c_str(),L"",rpm,64,path.c_str());
    if(*name){wchar_t* end{};double value=wcstod(rpm,&end);value=end!=rpm?value:0.0;if(value>0.5)active++;if(g_showZeroRpm||value>0.5)fans.push_back({name,value});}}
  g_detectedFanCount=count;g_activeFanCount=active;
  return fans;
}

std::wstring metric(const std::map<std::wstring,double>& values,const wchar_t* key,const wchar_t* suffix,int decimals=0){
  auto it=values.find(key);if(it==values.end())return L"—";
  wchar_t out[80]{};if(decimals)swprintf_s(out,L"%.*f%s",decimals,it->second,suffix);else swprintf_s(out,L"%.0f%s",it->second,suffix);return out;
}

std::wstring rateMetric(const std::map<std::wstring,double>& values,const wchar_t* key){
  auto it=values.find(key);if(it==values.end())return L"—";double v=it->second;const wchar_t* unit=L"B/s";
  if(v>=1048576){v/=1048576;unit=L"MB/s";}else if(v>=1024){v/=1024;unit=L"KB/s";}
  wchar_t out[80]{};swprintf_s(out,L"%.1f %s",v,unit);return out;
}

void dashboardText(HDC dc,const std::wstring& text,RECT r,HFONT font,COLORREF color,UINT flags=DT_LEFT|DT_VCENTER|DT_SINGLELINE){
  auto old=SelectObject(dc,font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);DrawTextW(dc,text.c_str(),-1,&r,flags);SelectObject(dc,old);
}

std::vector<uint8_t> composeTelemetryJpeg(const std::map<std::wstring,double>& values,const std::vector<TelemetryFan>& fans){
  BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=g_width;bi.bmiHeader.biHeight=-g_height;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  void* pixels{};HDC dc=CreateCompatibleDC(nullptr);HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);if(!dc||!bitmap||!pixels){if(bitmap)DeleteObject(bitmap);if(dc)DeleteDC(dc);return{};}
  auto oldBitmap=SelectObject(dc,bitmap);RECT full{0,0,g_width,g_height};HBRUSH black=CreateSolidBrush(RGB(0,0,0));FillRect(dc,&full,black);DeleteObject(black);
  HFONT fanPowerFont=makeFont(42,FW_SEMIBOLD);
  HFONT brand=makeFont(36,FW_SEMIBOLD),clockFont=makeFont(72,FW_SEMIBOLD),dateFont=makeFont(23,FW_NORMAL),labelFont=makeFont(23,FW_SEMIBOLD),valueFont=makeFont(42,FW_SEMIBOLD),smallFont=makeFont(20,FW_NORMAL);
  const COLORREF white=RGB(245,247,252),muted=RGB(145,154,172),blue=RGB(72,132,255),pink=RGB(255,64,137),orange=RGB(255,171,64),card=RGB(17,20,27),line=RGB(43,49,61);
  RECT brandRect{24,24,g_width-24,78};dashboardText(dc,L"NEUTRON TELEMETRY",brandRect,brand,white,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
  SYSTEMTIME now{};GetLocalTime(&now);wchar_t time[32]{},date[64]{};GetTimeFormatW(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&now,nullptr,time,32);GetDateFormatW(LOCALE_USER_DEFAULT,DATE_LONGDATE,&now,nullptr,date,64);
  RECT timeRect{24,82,g_width-24,176};dashboardText(dc,time,timeRect,clockFont,white,DT_CENTER|DT_VCENTER|DT_SINGLELINE);RECT dateRect{24,172,g_width-24,222};dashboardText(dc,date,dateRect,dateFont,white,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
  auto cardBlock=[&](int y,const wchar_t* title,COLORREF accent,const std::wstring& a,const wchar_t* al,const std::wstring& b,const wchar_t* bl,const std::wstring& c=L"",const wchar_t* cl=L"",const std::wstring& power=L""){
    int height=power.empty()?225:275;RECT box{20,y,g_width-20,y+height};fillRound(dc,box,22,card,line);RECT bar{20,y,28,y+height};HBRUSH brush=CreateSolidBrush(accent);FillRect(dc,&bar,brush);DeleteObject(brush);
    RECT titleRect{48,y+18,g_width-42,y+54};dashboardText(dc,title,titleRect,labelFont,accent);
    RECT aVal{48,y+62,210,y+126};dashboardText(dc,a,aVal,valueFont,white);RECT aLab{50,y+120,210,y+154};dashboardText(dc,al,aLab,smallFont,muted);
    RECT bVal{232,y+62,g_width-42,y+126};dashboardText(dc,b,bVal,valueFont,white,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);RECT bLab{232,y+120,g_width-42,y+154};dashboardText(dc,bl,bLab,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
    if(!c.empty()){RECT divider{48,y+171,g_width-42,y+172};HBRUSH lb=CreateSolidBrush(line);FillRect(dc,&divider,lb);DeleteObject(lb);if(!power.empty()){RECT fl{48,y+237,235,y+263},fv{48,y+178,245,y+237},pl{240,y+237,g_width-42,y+263},pv{240,y+178,g_width-42,y+237};dashboardText(dc,L"FAN",fl,smallFont,muted);dashboardText(dc,c,fv,fanPowerFont,white);dashboardText(dc,L"POWER",pl,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);dashboardText(dc,power,pv,fanPowerFont,white,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);return;}RECT cLab{50,y+181,220,y+220};dashboardText(dc,cl,cLab,smallFont,muted);RECT cVal{220,y+178,g_width-42,y+222};dashboardText(dc,c,cVal,labelFont,white,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
  };
  auto compactBlock=[&](int y,const wchar_t* title,COLORREF accent,const std::wstring& a,const wchar_t* al,const std::wstring& b,const wchar_t* bl){
    RECT box{20,y,g_width-20,y+190};fillRound(dc,box,22,card,line);RECT bar{20,y,28,y+190};HBRUSH brush=CreateSolidBrush(accent);FillRect(dc,&bar,brush);DeleteObject(brush);
    RECT titleRect{48,y+18,g_width-42,y+54};dashboardText(dc,title,titleRect,labelFont,accent);
    auto rate=[&](const std::wstring& text,int left,int right){auto space=text.find(L' ');auto number=text.substr(0,space),unit=space==std::wstring::npos?std::wstring():text.substr(space+1);RECT nr{left,y+62,right,y+119};dashboardText(dc,number,nr,valueFont,white);RECT ur{left,y+115,right,y+140};dashboardText(dc,unit,ur,smallFont,white);};rate(a,48,220);RECT aLab{50,y+145,220,y+180};dashboardText(dc,al,aLab,smallFont,muted);
    rate(b,240,g_width-42);RECT bLab{240,y+145,g_width-42,y+180};dashboardText(dc,bl,bLab,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);
  };
  uint32_t visible=g_visibleCards.load();int y=250;auto advance=[&](int height){y+=height+20;};
  if(visible&CARD_CPU){cardBlock(y,L"CPU",blue,metric(values,L"CpuTemperature",L" °C"),L"TEMPERATURE",metric(values,L"CpuLoad",L"%"),L"LOAD",metric(values,L"CpuFan",L" RPM"),L"FAN",metric(values,L"CpuPower",L" W",1));advance(275);}
  if(visible&CARD_GPU){cardBlock(y,L"GPU",pink,metric(values,L"GpuTemperature",L" °C"),L"TEMPERATURE",metric(values,L"GpuLoad",L"%"),L"LOAD",metric(values,L"GpuFan",L" RPM"),L"FAN",metric(values,L"GpuPower",L" W",1));advance(275);}
  if(visible&CARD_MEMORY){cardBlock(y,L"MEMORY",orange,metric(values,L"MemoryLoad",L"%"),L"USED",metric(values,L"MemoryUsed",L" GB",1),L"ALLOCATED",metric(values,L"StorageLoad",L"%"),L"DISK ACTIVITY");advance(225);}
  if(visible&CARD_NETWORK){compactBlock(y,L"NETWORK",pink,rateMetric(values,L"NetworkDownload"),L"DOWNLOAD",rateMetric(values,L"NetworkUpload"),L"UPLOAD");advance(190);}
  if(visible&CARD_COOLING){int bottom=1900;RECT cooling{20,y,g_width-20,bottom};fillRound(dc,cooling,22,card,line);RECT coolingBar{20,y,28,bottom};HBRUSH coolingBrush=CreateSolidBrush(orange);FillRect(dc,&coolingBar,coolingBrush);DeleteObject(coolingBrush);
    RECT coolingTitle{48,y+16,300,y+60};dashboardText(dc,L"COOLING",coolingTitle,labelFont,orange);size_t fanRows=(size_t)std::clamp((bottom-y-90)/128,1,4);size_t pages=std::max<size_t>(1,(fans.size()+fanRows-1)/fanRows);size_t page=pages>1?(GetTickCount64()/1000/g_fanPageSeconds)%pages:0;
    if(pages>1){std::wstring pageText=std::to_wstring(page+1)+L" / "+std::to_wstring(pages);RECT pageRect{300,y+16,g_width-42,y+60};dashboardText(dc,pageText,pageRect,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}
    if(fans.empty()){RECT empty{48,y+100,g_width-42,std::min(bottom-30,y+240)};dashboardText(dc,g_showZeroRpm?L"No additional cooling fans detected":L"No active additional fans",empty,labelFont,muted,DT_CENTER|DT_VCENTER|DT_WORDBREAK);}
    else for(size_t row=0;row<fanRows;row++){size_t index=page*fanRows+row;if(index>=fans.size())break;int top=y+80+(int)row*128;if(row){RECT divider{48,top-8,g_width-42,top-7};HBRUSH lb=CreateSolidBrush(line);FillRect(dc,&divider,lb);DeleteObject(lb);}auto fullName=fans[index].name;auto separator=fullName.rfind(L" — ");std::wstring fanLabel=separator==std::wstring::npos?L"Fan "+std::to_wstring(index+1):fullName.substr(separator+3);std::wstring hardware=separator==std::wstring::npos?fullName:fullName.substr(0,separator);RECT label{48,top,235,top+34},name{48,top+36,235,top+108};dashboardText(dc,fanLabel,label,labelFont,white,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);dashboardText(dc,hardware,name,smallFont,muted,DT_LEFT|DT_TOP|DT_WORDBREAK|DT_END_ELLIPSIS);wchar_t rpm[48]{};swprintf_s(rpm,L"%.0f",fans[index].rpm);RECT value{240,top-9,g_width-42,top+43},unit{240,top+43,g_width-42,top+69};dashboardText(dc,rpm,value,valueFont,white,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);dashboardText(dc,L"RPM",unit,smallFont,muted,DT_RIGHT|DT_VCENTER|DT_SINGLELINE);}}
  std::vector<uint8_t> rgb(size_t(g_width)*g_height*3);auto* bgra=(uint8_t*)pixels;for(size_t i=0;i<size_t(g_width)*g_height;i++){rgb[i*3]=bgra[i*4+2];rgb[i*3+1]=bgra[i*4+1];rgb[i*3+2]=bgra[i*4];}
  std::vector<uint8_t> jpg;auto cb=[](void* c,void* d,int n){auto* v=(std::vector<uint8_t>*)c;auto* b=(uint8_t*)d;v->insert(v->end(),b,b+n);};stbi_write_jpg_to_func(cb,&jpg,g_width,g_height,3,rgb.data(),90);
  DeleteObject(fanPowerFont);DeleteObject(brand);DeleteObject(clockFont);DeleteObject(dateFont);DeleteObject(labelFont);DeleteObject(valueFont);DeleteObject(smallFont);SelectObject(dc,oldBitmap);DeleteObject(bitmap);DeleteDC(dc);return jpg;
}

std::wstring telemetryFilePath(){wchar_t temp[MAX_PATH]{};GetTempPathW(MAX_PATH,temp);return (std::filesystem::path(temp)/(L"NeutronScreenMagic-"+std::to_wstring(GetCurrentProcessId())+L".ini")).wstring();}

bool pawnIoInstalled(){const wchar_t* path=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PawnIO";HKEY key{};if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_READ|KEY_WOW64_64KEY,&key)==ERROR_SUCCESS){RegCloseKey(key);return true;}if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,path,0,KEY_READ|KEY_WOW64_32KEY,&key)==ERROR_SUCCESS){RegCloseKey(key);return true;}return false;}

void openPawnIoDownload(){ShellExecuteW(g_main,L"open",L"https://pawnio.eu/",nullptr,nullptr,SW_SHOWNORMAL);postStatus(L"PawnIO download page opened. Install it, then return here to start telemetry.");}

bool startTelemetryHelper(const std::wstring& output,std::wstring& error){
  auto helper=(std::filesystem::path(directoryOfExe())/L"NeutronTelemetryHelper.exe").wstring();if(!std::filesystem::exists(helper)){error=L"NeutronTelemetryHelper.exe is missing beside the main application.";return false;}
  std::wstring parameters=L"\""+output+L"\"",directory=directoryOfExe();SHELLEXECUTEINFOW shell{sizeof(shell)};shell.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC; shell.hwnd=g_main;shell.lpVerb=L"runas";shell.lpFile=helper.c_str();shell.lpParameters=parameters.c_str();shell.lpDirectory=directory.c_str();shell.nShow=SW_HIDE;
  if(!ShellExecuteExW(&shell)||!shell.hProcess){error=GetLastError()==ERROR_CANCELLED?L"Telemetry requires administrator permission to read hardware sensors.":L"Could not start the LibreHardwareMonitor sensor helper.";return false;}
  g_helperProcess=shell.hProcess;return true;
}

void stopTelemetryHelper(){
  auto output=telemetryFilePath(),stop=output+L".stop";
  if(g_helperProcess){HANDLE signal=CreateFileW(stop.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_TEMPORARY,nullptr);if(signal!=INVALID_HANDLE_VALUE)CloseHandle(signal);
    if(WaitForSingleObject(g_helperProcess,10000)==WAIT_TIMEOUT){TerminateProcess(g_helperProcess,0);WaitForSingleObject(g_helperProcess,2000);}CloseHandle(g_helperProcess);g_helperProcess=nullptr;}
  DeleteFileW(output.c_str());DeleteFileW((output+L".error").c_str());DeleteFileW(stop.c_str());
}

void closeDisplay();

void telemetryWorker(){
  g_telemetryRunning=true;std::wstring error,output=telemetryFilePath();DeleteFileW(output.c_str());postStatus(L"Starting LibreHardwareMonitor sensors…");
  if(!startTelemetryHelper(output,error)){postStatus(error);g_telemetryRunning=false;g_busy=false;PostMessageW(g_main,WM_TELEMETRY_STOPPED,0,0);return;}
  for(int i=0;i<20&&!g_stopTelemetry&& !std::filesystem::exists(output);i++)std::this_thread::sleep_for(std::chrono::milliseconds(250));
  if(g_stopTelemetry){stopTelemetryHelper();g_telemetryRunning=false;g_busy=false;PostMessageW(g_main,WM_TELEMETRY_STOPPED,0,0);return;}
  postStatus(L"Opening display for live telemetry…");if(!connectDisplay(error)){postStatus(error);stopTelemetryHelper();g_telemetryRunning=false;g_busy=false;PostMessageW(g_main,WM_TELEMETRY_STOPPED,0,0);return;}g_lastActiveState=2;saveSettings();
  while(!g_stopTelemetry){if(g_telemetryPaused){postStatus(L"Telemetry paused. The final dashboard frame remains on screen.");while(g_telemetryPaused&&!g_stopTelemetry)std::this_thread::sleep_for(std::chrono::milliseconds(100));if(g_stopTelemetry)break;}
    auto revision=g_dashboardRevision.load();
    auto values=readTelemetry(output);auto fans=readTelemetryFans(output);auto jpg=composeTelemetryJpeg(values,fans);if(!jpg.empty())rememberFrame(jpg);if(jpg.empty()||!transmitJpeg(jpg)){postStatus(L"Telemetry frame transfer failed. Reconnecting…");closeDisplay();if(g_stopTelemetry||!connectDisplay(error)){if(!g_stopTelemetry)postStatus(error);break;}}
    else postStatus(L"Telemetry dashboard is live • updating every "+std::to_wstring(g_refreshSeconds)+L" seconds");
    for(int i=0;i<g_refreshSeconds*10&&!g_stopTelemetry&&g_dashboardRevision.load()==revision;i++)std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  closeDisplay();stopTelemetryHelper();g_telemetryRunning=false;g_busy=false;postStatus(L"Telemetry stopped. The final dashboard frame remains on screen.");PostMessageW(g_main,WM_TELEMETRY_STOPPED,0,0);
}

#include "clocks.inc"
#include "flow_worker.inc"

void applyWorker(std::wstring path, int mode) {
  postStatus(L"Preparing image…");
  auto jpg = composeJpeg(path, mode);
  if (jpg.empty()) { postStatus(L"Could not read that image. Try a JPG, PNG, BMP, or TGA file."); g_busy=false; return; }
  std::wstring error;
  postStatus(L"Opening ArtInChip USB interface…");
  if (!connectDisplay(error)) { postStatus(error); g_busy=false; return; }
  postStatus(L"Authenticated. Sending " + std::to_wstring(g_width) + L" × " + std::to_wstring(g_height) + L" frame…");
  rememberFrame(jpg);bool ok = transmitJpeg(jpg);
  postStatus(ok ? (g_exitAfterApply ? L"Wallpaper applied. The image remains on screen after exit."
                                      : L"Wallpaper applied. Neutron Screen is monitoring the display.")
                : L"The USB connection opened, but frame transfer failed.");
  if(ok){g_lastActiveState=1;saveSettings();g_shouldMaintain=!g_exitAfterApply;PostMessageW(g_main,WM_APPLIED,0,0);}
  g_busy=false;
}

void closeDisplay() {
  if (g_dev) { libusb_release_interface(g_dev, 0); libusb_close(g_dev); g_dev=nullptr; }
  if (g_usb) { libusb_exit(g_usb); g_usb=nullptr; }
}

void chooseImage() {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{sizeof(ofn)}; ofn.hwndOwner=g_main; ofn.lpstrFile=file; ofn.nMaxFile=MAX_PATH;
  ofn.lpstrFilter=L"Images\0*.jpg;*.jpeg;*.png;*.bmp;*.tga\0All files\0*.*\0";
  ofn.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST;
  if (GetOpenFileNameW(&ofn)) { g_imagePath=file; SetWindowTextW(g_path, file); saveSettings(); }
}

bool writeBytes(const std::wstring& path,const std::vector<uint8_t>& bytes){FILE* file=_wfopen(path.c_str(),L"wb");if(!file)return false;bool ok=fwrite(bytes.data(),1,bytes.size(),file)==bytes.size();fclose(file);return ok;}

void saveCurrentDisplayImage(){
  std::vector<uint8_t> jpg;{std::lock_guard<std::mutex> lock(g_frameMutex);jpg=g_lastFrameJpeg;}
  if(jpg.empty()){MessageBoxW(g_main,L"Apply a wallpaper or start telemetry before saving a screenshot.",L"No display frame available",MB_OK|MB_ICONINFORMATION);return;}
  SYSTEMTIME now{};GetLocalTime(&now);wchar_t defaultName[128]{};swprintf_s(defaultName,L"Neutron-Screen-%04u%02u%02u-%02u%02u%02u.png",now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond);
  wchar_t file[32768]{};wcscpy_s(file,defaultName);OPENFILENAMEW ofn{sizeof(ofn)};ofn.hwndOwner=g_main;ofn.lpstrFile=file;ofn.nMaxFile=32768;ofn.lpstrFilter=L"PNG image (*.png)\0*.png\0JPEG image (*.jpg)\0*.jpg;*.jpeg\0";ofn.nFilterIndex=1;ofn.lpstrDefExt=L"png";ofn.lpstrInitialDir=g_screenshotFolder.empty()?nullptr:g_screenshotFolder.c_str();ofn.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST;
  if(!GetSaveFileNameW(&ofn))return;std::wstring target=file;std::vector<uint8_t> output;auto extension=std::filesystem::path(target).extension().wstring();bool jpeg=ofn.nFilterIndex==2||_wcsicmp(extension.c_str(),L".jpg")==0||_wcsicmp(extension.c_str(),L".jpeg")==0;if(jpeg&&_wcsicmp(extension.c_str(),L".jpg")!=0&&_wcsicmp(extension.c_str(),L".jpeg")!=0)target=std::filesystem::path(target).replace_extension(L".jpg").wstring();else if(!jpeg&&_wcsicmp(extension.c_str(),L".png")!=0)target=std::filesystem::path(target).replace_extension(L".png").wstring();
  bool ok=false;if(jpeg)ok=writeBytes(target,jpg);else{int width{},height{},channels{};stbi_uc* pixels=stbi_load_from_memory(jpg.data(),(int)jpg.size(),&width,&height,&channels,3);if(pixels){auto cb=[](void* context,void* data,int size){auto* bytes=(std::vector<uint8_t>*)context;auto* begin=(uint8_t*)data;bytes->insert(bytes->end(),begin,begin+size);};stbi_write_png_to_func(cb,&output,width,height,3,pixels,width*3);stbi_image_free(pixels);ok=writeBytes(target,output);}}
  if(!ok){MessageBoxW(g_main,L"The screenshot could not be saved to that location.",L"Save screenshot",MB_OK|MB_ICONERROR);return;}
  g_screenshotFolder=std::filesystem::path(target).parent_path().wstring();saveSettings();
  if(MessageBoxW(g_main,L"Screenshot saved. Open its folder?",L"Save screenshot",MB_YESNO|MB_ICONINFORMATION)==IDYES)ShellExecuteW(g_main,L"open",g_screenshotFolder.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
}

void addTrayIcon() {
  if(g_nid.cbSize) return;
  g_nid.cbSize=sizeof(g_nid); g_nid.hWnd=g_main; g_nid.uID=ID_TRAY;
  g_nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP; g_nid.uCallbackMessage=WM_TRAY; g_nid.hIcon=g_icon;
  wcscpy_s(g_nid.szTip,L"Neutron Screen Magic"); Shell_NotifyIconW(NIM_ADD,&g_nid);
}

void removeTrayIcon() { if(g_nid.cbSize){Shell_NotifyIconW(NIM_DELETE,&g_nid); g_nid={};} }

void showMain() { ShowWindow(g_main,SW_SHOW); ShowWindow(g_main,SW_RESTORE); SetForegroundWindow(g_main); }

void stopActiveWorker(){
  g_stopTelemetry=true;g_telemetryPaused=false;
  if(g_worker.joinable())g_worker.join();
  g_stopTelemetry=false;g_busy=false;
}

void updateOperatingModeUi();

void beginApply() {
  if(g_telemetryRunning||g_busy)stopActiveWorker();
  if(g_busy.exchange(true)) return;
  if(g_imagePath.empty()){g_busy=false;chooseImage();return;}
  saveSettings();
  closeDisplay(); if(g_worker.joinable())g_worker.join();
  g_shouldMaintain=false;
  if(g_wallpaperClock)g_worker=std::thread(clockWorker,true,g_imagePath,g_displayMode);else g_worker=std::thread(applyWorker,g_imagePath,g_displayMode);
}

void beginFlow(){
  if(g_flowRunning){stopActiveWorker();updateOperatingModeUi();return;}
  stopActiveWorker();g_shouldMaintain=false;g_busy=true;g_flowRunning=true;SetWindowTextW(g_apply,L"Stop animation");g_worker=std::thread(flowWorker);
}

void beginClock(){stopActiveWorker();g_shouldMaintain=false;g_busy=true;g_worker=std::thread(clockWorker,false,std::wstring(),0);}

void beginTelemetry(){
  if(g_telemetryRunning&&g_telemetryPaused){g_telemetryPaused=false;updateOperatingModeUi();return;}
  if(g_telemetryRunning){stopActiveWorker();updateOperatingModeUi();return;}
  if(g_busy)stopActiveWorker();
  if(!pawnIoInstalled()){openPawnIoDownload();return;}
  stopActiveWorker();if(g_busy.exchange(true))return;g_shouldMaintain=false;g_stopTelemetry=false;SetWindowTextW(g_apply,L"Stop telemetry");
  g_worker=std::thread(telemetryWorker);
}

void toggleTelemetryPause(){if(!g_telemetryRunning)return;g_telemetryPaused=!g_telemetryPaused;updateOperatingModeUi();}

void updateOperatingModeUi(){
  bool wallpaper=g_operationMode==0;ShowWindow(g_path,wallpaper?SW_SHOW:SW_HIDE);ShowWindow(g_browse,wallpaper?SW_SHOW:SW_HIDE);
  for(int i=201;i<=204;i++)ShowWindow(GetDlgItem(g_main,i),wallpaper?SW_SHOW:SW_HIDE);
  for(int i=0;i<6;i++)if(g_cardToggles[i])ShowWindow(g_cardToggles[i],g_operationMode!=1||i==3?SW_HIDE:SW_SHOW);
  for(auto c:{g_design,g_accent,g_formatClock,g_seconds,g_date})ShowWindow(c,g_operationMode==2?SW_SHOW:SW_HIDE);ShowWindow(g_overlay,wallpaper?SW_SHOW:SW_HIDE);ShowWindow(g_overlaySelect,wallpaper?SW_SHOW:SW_HIDE);
  for(auto control:g_flowControls)if(control)ShowWindow(control,g_operationMode==3?SW_SHOW:SW_HIDE);
  SetWindowTextW(g_apply,g_operationMode==3?(g_flowRunning?L"Stop animation":L"Start animation"):g_operationMode==2?L"Apply clock":wallpaper?L"Apply wallpaper":(g_telemetryRunning?L"Stop telemetry":(pawnIoInstalled()?L"Start telemetry":L"Download PawnIO")));
  InvalidateRect(g_flowMode,nullptr,TRUE);InvalidateRect(g_clockMode,nullptr,TRUE);InvalidateRect(g_wallpaperMode,nullptr,TRUE);InvalidateRect(g_telemetryMode,nullptr,TRUE);InvalidateRect(g_main,nullptr,TRUE);
}

struct OptionHandles { HWND tabs[3]{},start{},minimized{},closeTray{},reconnect{},restore{},exitApply{},showZero{},refreshLabel{},refreshEdit{},pageLabel{},pageEdit{},fanInfo{},folderInfo{},wallpaperInfo{}; } g_opt;

void setOptionsTab(int tab){
  g_optionsTab=tab;HWND general[]={g_opt.start,g_opt.minimized,g_opt.closeTray,g_opt.reconnect,g_opt.restore};HWND wallpaper[]={g_opt.exitApply,g_opt.wallpaperInfo};HWND telemetry[]={g_opt.showZero,g_opt.refreshLabel,g_opt.refreshEdit,g_opt.pageLabel,g_opt.pageEdit,g_opt.fanInfo,g_opt.folderInfo};
  for(auto control:general)ShowWindow(control,tab==0?SW_SHOW:SW_HIDE);for(auto control:wallpaper)ShowWindow(control,tab==1?SW_SHOW:SW_HIDE);for(auto control:telemetry)ShowWindow(control,tab==2?SW_SHOW:SW_HIDE);for(auto button:g_opt.tabs)InvalidateRect(button,nullptr,TRUE);
}

HWND optionStatic(HWND parent,const wchar_t* text,int x,int y,int width,int height){HWND control=CreateWindowW(L"STATIC",text,WS_CHILD|WS_VISIBLE, x,y,width,height,parent,nullptr,nullptr,nullptr);SendMessageW(control,WM_SETFONT,(WPARAM)g_font,TRUE);return control;}

void updateFanInfo(){if(!g_opt.fanInfo)return;std::wstring text=L"PawnIO: "+std::wstring(pawnIoInstalled()?L"Installed":L"Not installed")+L"  •  Cooling fans: "+std::to_wstring(g_detectedFanCount.load())+L" detected, "+std::to_wstring(g_activeFanCount.load())+L" active";SetWindowTextW(g_opt.fanInfo,text.c_str());}

bool readInterval(HWND edit,int minimum,int maximum,int& output,const wchar_t* label,HWND owner){wchar_t text[32]{};GetWindowTextW(edit,text,32);wchar_t* end{};long value=wcstol(text,&end,10);if(end==text||*end||value<minimum||value>maximum){std::wstring message=std::wstring(label)+L" must be between "+std::to_wstring(minimum)+L" and "+std::to_wstring(maximum)+L" seconds.";MessageBoxW(owner,message.c_str(),L"Check telemetry settings",MB_OK|MB_ICONWARNING);SetFocus(edit);return false;}output=(int)value;return true;}

LRESULT CALLBACK optionsProc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
    case WM_CREATE:{
      const wchar_t* tabs[]={L"General",L"Wallpaper",L"Telemetry"};for(int i=0;i<3;i++)g_opt.tabs[i]=CreateWindowW(L"BUTTON",tabs[i],WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24+i*178,82,166,42,h,(HMENU)(INT_PTR)(310+i),nullptr,nullptr);
      g_opt.start=CreateWindowW(L"BUTTON",L"Start with Windows",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,146,522,48,h,(HMENU)301,nullptr,nullptr);
      g_opt.minimized=CreateWindowW(L"BUTTON",L"Start minimized",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,202,522,48,h,(HMENU)302,nullptr,nullptr);
      g_opt.closeTray=CreateWindowW(L"BUTTON",L"Minimize to the notification area",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,258,522,48,h,(HMENU)305,nullptr,nullptr);
      g_opt.reconnect=CreateWindowW(L"BUTTON",L"Reconnect automatically",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,314,522,48,h,(HMENU)306,nullptr,nullptr);
      g_opt.restore=CreateWindowW(L"BUTTON",L"Restore the last active display state at startup",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,370,522,48,h,(HMENU)307,nullptr,nullptr);
      g_opt.exitApply=CreateWindowW(L"BUTTON",L"Exit after applying a wallpaper",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,146,522,48,h,(HMENU)304,nullptr,nullptr);
      std::wstring wallpaper=L"Remembered image: "+(g_imagePath.empty()?std::wstring(L"None"):g_imagePath)+L"\r\nDisplay mode: "+std::wstring(g_displayMode==0?L"Fill":g_displayMode==1?L"Fit":g_displayMode==2?L"Center":L"Stretch");g_opt.wallpaperInfo=optionStatic(h,wallpaper.c_str(),32,216,506,100);
      g_opt.showZero=CreateWindowW(L"BUTTON",L"Show cooling fans reporting 0 RPM",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,146,522,48,h,(HMENU)308,nullptr,nullptr);
      g_opt.refreshLabel=optionStatic(h,L"Dashboard refresh interval (1–30 seconds)",32,218,340,28);g_opt.refreshEdit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",std::to_wstring(g_refreshSeconds).c_str(),WS_CHILD|WS_VISIBLE|ES_NUMBER,420,210,118,36,h,(HMENU)320,nullptr,nullptr);
      g_opt.pageLabel=optionStatic(h,L"Cooling page duration (3–60 seconds)",32,274,340,28);g_opt.pageEdit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",std::to_wstring(g_fanPageSeconds).c_str(),WS_CHILD|WS_VISIBLE|ES_NUMBER,420,266,118,36,h,(HMENU)321,nullptr,nullptr);
      SendMessageW(g_opt.refreshEdit,WM_SETFONT,(WPARAM)g_font,TRUE);SendMessageW(g_opt.pageEdit,WM_SETFONT,(WPARAM)g_font,TRUE);
      g_opt.fanInfo=optionStatic(h,L"",32,330,506,30);updateFanInfo();std::wstring folder=L"Screenshot folder: "+(g_screenshotFolder.empty()?std::wstring(L"Chosen when first saved"):g_screenshotFolder);g_opt.folderInfo=optionStatic(h,folder.c_str(),32,378,506,70);
      CreateWindowW(L"BUTTON",L"Save changes",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,322,500,142,42,h,(HMENU)IDOK,nullptr,nullptr);CreateWindowW(L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,474,500,72,42,h,(HMENU)IDCANCEL,nullptr,nullptr);
      SetWindowLongPtrW(g_opt.start,GWLP_USERDATA,g_startWithWindows);SetWindowLongPtrW(g_opt.minimized,GWLP_USERDATA,g_startMinimized);SetWindowLongPtrW(g_opt.exitApply,GWLP_USERDATA,g_exitAfterApply);SetWindowLongPtrW(g_opt.closeTray,GWLP_USERDATA,g_closeToTray);SetWindowLongPtrW(g_opt.reconnect,GWLP_USERDATA,g_autoReconnect);SetWindowLongPtrW(g_opt.restore,GWLP_USERDATA,g_restoreLastState);SetWindowLongPtrW(g_opt.showZero,GWLP_USERDATA,g_showZeroRpm);
      setOptionsTab(0);SetTimer(h,1,1000,nullptr);return 0;
    }
    case WM_COMMAND:
      if(LOWORD(w)>=301&&LOWORD(w)<=308&&LOWORD(w)!=303){HWND button=GetDlgItem(h,LOWORD(w));SetWindowLongPtrW(button,GWLP_USERDATA,!GetWindowLongPtrW(button,GWLP_USERDATA));InvalidateRect(button,nullptr,TRUE);return 0;}
      if(LOWORD(w)>=310&&LOWORD(w)<=312){setOptionsTab(LOWORD(w)-310);return 0;}
      if(LOWORD(w)==IDOK){int refresh{},page{};if(!readInterval(g_opt.refreshEdit,1,30,refresh,L"Dashboard refresh interval",h)||!readInterval(g_opt.pageEdit,3,60,page,L"Cooling page duration",h))return 0;
        g_startWithWindows=GetWindowLongPtrW(g_opt.start,GWLP_USERDATA)!=0;g_startMinimized=GetWindowLongPtrW(g_opt.minimized,GWLP_USERDATA)!=0;g_exitAfterApply=GetWindowLongPtrW(g_opt.exitApply,GWLP_USERDATA)!=0;g_closeToTray=GetWindowLongPtrW(g_opt.closeTray,GWLP_USERDATA)!=0;g_autoReconnect=GetWindowLongPtrW(g_opt.reconnect,GWLP_USERDATA)!=0;g_restoreLastState=GetWindowLongPtrW(g_opt.restore,GWLP_USERDATA)!=0;g_showZeroRpm=GetWindowLongPtrW(g_opt.showZero,GWLP_USERDATA)!=0;g_refreshSeconds=refresh;g_fanPageSeconds=page;saveSettings();updateStartupEntry();DestroyWindow(h);return 0;}
      if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}break;
    case WM_TIMER:updateFanInfo();return 0;
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
    case WM_CTLCOLORSTATIC:SetBkMode((HDC)w,TRANSPARENT);SetTextColor((HDC)w,C_TEXT);return (LRESULT)GetStockObject(NULL_BRUSH);
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT client;GetClientRect(h,&client);HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&client,bg);DeleteObject(bg);RECT title{24,18,546,50};drawTextAt(dc,L"Options",title,g_fontTitle,C_TEXT);RECT subtitle{24,48,546,70};drawTextAt(dc,L"General, wallpaper and telemetry preferences",subtitle,g_fontSmall,C_MUTED);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;case WM_CLOSE:KillTimer(h,1);DestroyWindow(h);return 0;case WM_DESTROY:KillTimer(h,1);return 0;
  }return DefWindowProcW(h,m,w,l);
}

void showOptions(){static bool registered=false;HINSTANCE inst=(HINSTANCE)GetWindowLongPtrW(g_main,GWLP_HINSTANCE);if(!registered){WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=optionsProc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.lpszClassName=L"NeutronScreenOptions";wc.hIcon=g_icon;RegisterClassExW(&wc);registered=true;}HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,L"NeutronScreenOptions",L"Neutron Screen Magic — Options",WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,594,600,g_main,nullptr,inst,nullptr);ShowWindow(h,SW_SHOW);SetForegroundWindow(h);}

LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_CREATE: {
      g_main=h;
      HMENU systemMenu=GetSystemMenu(h,FALSE);if(systemMenu){ModifyMenuW(systemMenu,SC_CLOSE,MF_BYCOMMAND|MF_STRING,ID_SYSTEM_EXIT,L"Exit");}
      g_wallpaperMode=CreateWindowW(L"BUTTON",L"Wallpaper",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32,88,128,40,h,(HMENU)ID_WALLPAPER_MODE,nullptr,nullptr);
      g_telemetryMode=CreateWindowW(L"BUTTON",L"Telemetry",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,172,88,128,40,h,(HMENU)ID_TELEMETRY_MODE,nullptr,nullptr);
      g_clockMode=CreateWindowW(L"BUTTON",L"Clock",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,312,88,128,40,h,(HMENU)ID_CLOCK_MODE,nullptr,nullptr);
      g_flowMode=CreateWindowW(L"BUTTON",L"Generative",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,452,88,128,40,h,(HMENU)ID_FLOW_MODE,nullptr,nullptr);
      auto combo=[&](int id,int x,int y,int width,std::initializer_list<const wchar_t*> items,int selected){HWND c=CreateWindowW(L"COMBOBOX",L"",WS_CHILD|CBS_DROPDOWNLIST|WS_VSCROLL,x,y,width,220,h,(HMENU)(INT_PTR)id,nullptr,nullptr);SendMessageW(c,WM_SETFONT,(WPARAM)g_font,TRUE);for(auto item:items)SendMessageW(c,CB_ADDSTRING,0,(LPARAM)item);SendMessageW(c,CB_SETCURSEL,selected,0);return c;};
      g_flowControls[6]=combo(376,32,154,264,{L"Flow Field",L"Liquid Waves",L"Star Tunnel",L"Orbital Geometry"},g_flowDesign.load());
      g_flowControls[0]=combo(370,308,154,272,{L"Palette: Neon",L"Palette: Ocean",L"Palette: Ember",L"Palette: Silver"},g_flowPalette.load());
      g_flowControls[1]=combo(371,32,194,264,{L"Speed: Slow",L"Speed: Normal",L"Speed: Fast"},g_flowSpeed<75?0:g_flowSpeed>140?2:1);
      g_flowControls[2]=combo(372,308,194,272,{L"Density: Light (450)",L"Density: Balanced (900)",L"Density: Rich (1500)"},g_flowDensity<675?0:g_flowDensity>1200?2:1);
      g_flowControls[3]=combo(373,32,234,264,{L"Glow: Fine",L"Glow: Soft",L"Glow: Luminous",L"Glow: Bloom"},g_flowGlow.load());
      g_flowControls[4]=combo(374,308,234,272,{L"Frame limit: 5 FPS",L"Frame limit: 10 FPS",L"Frame limit: 15 FPS",L"Frame limit: 20 FPS",L"Frame limit: 30 FPS"},g_flowFps<=5?0:g_flowFps<=10?1:g_flowFps<=15?2:g_flowFps<=20?3:4);
      g_flowControls[5]=CreateWindowW(L"BUTTON",L"Randomize",WS_CHILD|BS_OWNERDRAW,32,274,548,30,h,(HMENU)375,nullptr,nullptr);
      g_design=combo(350,32,154,548,{L"Monumental digital",L"Analog instrument",L"Word clock",L"Orbital"},g_clockDesign);g_accent=combo(351,32,206,264,{L"Cobalt accent",L"Magenta accent",L"Amber accent",L"Mint accent"},g_clockAccent);g_formatClock=combo(352,308,206,272,{L"12-hour clock",L"24-hour clock"},g_clock24?1:0);
      g_seconds=CreateWindowW(L"BUTTON",L"Show seconds",WS_CHILD|BS_AUTOCHECKBOX,32,260,264,32,h,(HMENU)353,nullptr,nullptr);g_date=CreateWindowW(L"BUTTON",L"Show date",WS_CHILD|BS_AUTOCHECKBOX,308,260,264,32,h,(HMENU)354,nullptr,nullptr);SendMessageW(g_seconds,BM_SETCHECK,g_clockSeconds?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(g_date,BM_SETCHECK,g_clockDate?BST_CHECKED:BST_UNCHECKED,0);
      g_overlay=CreateWindowW(L"BUTTON",L"Show clock and date",WS_CHILD|BS_AUTOCHECKBOX,32,220,300,30,h,(HMENU)355,nullptr,nullptr);SendMessageW(g_overlay,BM_SETCHECK,g_wallpaperClock?BST_CHECKED:BST_UNCHECKED,0);g_overlaySelect=combo(356,350,220,230,{L"Auto text color",L"White text",L"Black text"},g_overlayColor);
      for(auto c:{g_seconds,g_date,g_overlay})SendMessageW(c,WM_SETFONT,(WPARAM)g_font,TRUE);
      g_path=CreateWindowExW(0,L"EDIT",g_imagePath.empty()?L"Choose an image…":g_imagePath.c_str(),WS_CHILD|WS_VISIBLE|ES_READONLY|ES_AUTOHSCROLL,90,166,374,32,h,(HMENU)101,nullptr,nullptr);
      SendMessageW(g_path,WM_SETFONT,(WPARAM)g_font,TRUE);SendMessageW(g_path,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(5,5));
      g_browse=CreateWindowW(L"BUTTON",L"Browse",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,476,162,104,40,h,(HMENU)102,nullptr,nullptr);
      CreateWindowW(L"BUTTON",L"Options",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,476,28,104,38,h,(HMENU)106,nullptr,nullptr);
      const wchar_t* modes[]={L"Fill",L"Fit",L"Center",L"Stretch"};for(int i=0;i<4;i++)CreateWindowW(L"BUTTON",modes[i],WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32+i*137,256,125,40,h,(HMENU)(INT_PTR)(201+i),nullptr,nullptr);
      const wchar_t* cards[]={L"CPU",L"GPU",L"Memory",L"Power",L"Network",L"Cooling"};for(int i=0;i<6;i++){int slot=i>3?i-1:i;int x=32+(slot%3)*184,y=148+(slot/3)*64;g_cardToggles[i]=CreateWindowW(L"BUTTON",cards[i],WS_CHILD|BS_OWNERDRAW,x,y,172,50,h,(HMENU)(INT_PTR)(ID_CARD_CPU+i),nullptr,nullptr);SetWindowLongPtrW(g_cardToggles[i],GWLP_USERDATA,(g_visibleCards.load()&(1u<<i))!=0);}
      g_apply=CreateWindowW(L"BUTTON",L"Apply to screen",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32,316,548,48,h,(HMENU)104,nullptr,nullptr);
      g_status=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,32,384,548,54,h,(HMENU)105,nullptr,nullptr);
      g_screenshot=CreateWindowW(L"BUTTON",L"Save screenshot",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32,450,164,38,h,(HMENU)109,nullptr,nullptr);
      SetTimer(h,ID_TIMER_RECONNECT,5000,nullptr);
      updateOperatingModeUi();
      return 0;
    }
    case WM_COMMAND:
      if(LOWORD(w)==376&&HIWORD(w)==CBN_SELCHANGE){g_flowDesign=(int)SendMessageW(g_flowControls[6],CB_GETCURSEL,0,0);saveSettings();return 0;}
      if(LOWORD(w)>=370&&LOWORD(w)<=375){int id=LOWORD(w);if(id==375){g_flowSeed=g_flowSeed.load()+0x9E3779B9u;}else if(HIWORD(w)==CBN_SELCHANGE){int selected=(int)SendMessageW(g_flowControls[id-370],CB_GETCURSEL,0,0);if(selected<0)return 0;if(id==370)g_flowPalette=selected;if(id==371){const int values[]={50,100,170};g_flowSpeed=values[std::clamp(selected,0,2)];}if(id==372){const int values[]={450,900,1500};g_flowDensity=values[std::clamp(selected,0,2)];}if(id==373)g_flowGlow=selected;if(id==374){const int values[]={5,10,15,20,30};g_flowFps=values[std::clamp(selected,0,4)];}}else return 0;saveSettings();return 0;}
      if(LOWORD(w)>=350&&LOWORD(w)<=356){int id=LOWORD(w);if(id==350)g_clockDesign=(int)SendMessageW(g_design,CB_GETCURSEL,0,0);if(id==351)g_clockAccent=(int)SendMessageW(g_accent,CB_GETCURSEL,0,0);if(id==352)g_clock24=SendMessageW(g_formatClock,CB_GETCURSEL,0,0)==1;if(id==353)g_clockSeconds=SendMessageW(g_seconds,BM_GETCHECK,0,0)==BST_CHECKED;if(id==354)g_clockDate=SendMessageW(g_date,BM_GETCHECK,0,0)==BST_CHECKED;if(id==355)g_wallpaperClock=SendMessageW(g_overlay,BM_GETCHECK,0,0)==BST_CHECKED;if(id==356)g_overlayColor=(int)SendMessageW(g_overlaySelect,CB_GETCURSEL,0,0);saveSettings();g_dashboardRevision++;return 0;}
      if (LOWORD(w)==102) chooseImage();
      if (LOWORD(w)==104){if(g_operationMode==0)beginApply();else if(g_operationMode==2)beginClock();else if(g_operationMode==3)beginFlow();else beginTelemetry();}
      if (LOWORD(w)==106) showOptions();
      if (LOWORD(w)==109) saveCurrentDisplayImage();
      if(LOWORD(w)==ID_WALLPAPER_MODE||LOWORD(w)==ID_TELEMETRY_MODE||LOWORD(w)==ID_CLOCK_MODE||LOWORD(w)==ID_FLOW_MODE){g_operationMode=LOWORD(w)==ID_FLOW_MODE?3:LOWORD(w)==ID_CLOCK_MODE?2:LOWORD(w)==ID_TELEMETRY_MODE?1:0;saveSettings();updateOperatingModeUi();}
      if(LOWORD(w)>=201&&LOWORD(w)<=204){g_displayMode=LOWORD(w)-201;saveSettings();for(int i=201;i<=204;i++)InvalidateRect(GetDlgItem(h,i),nullptr,TRUE);}
      if(LOWORD(w)>=ID_CARD_CPU&&LOWORD(w)<=ID_CARD_COOLING){int index=LOWORD(w)-ID_CARD_CPU;uint32_t bit=1u<<index;uint32_t cards=g_visibleCards.load();cards^=bit;g_visibleCards=cards;SetWindowLongPtrW(g_cardToggles[index],GWLP_USERDATA,(cards&bit)!=0);InvalidateRect(g_cardToggles[index],nullptr,TRUE);saveSettings();g_dashboardRevision++;return 0;}
      return 0;
    case WM_STATUS: {
      std::unique_ptr<std::wstring> s(reinterpret_cast<std::wstring*>(l));g_statusText=*s;InvalidateRect(g_status,nullptr,TRUE);return 0;
    }
    case WM_DRAWITEM:{
      auto* d=(DRAWITEMSTRUCT*)l;
      if(d->CtlID==105){bool success=g_statusText.find(L"applied")!=std::wstring::npos;fillRound(d->hDC,d->rcItem,14,success?C_SUCCESS_BG:RGB(238,242,249));
        HBRUSH dot=CreateSolidBrush(success?C_SUCCESS:C_ACCENT);auto old=SelectObject(d->hDC,dot);Ellipse(d->hDC,18,20,30,32);SelectObject(d->hDC,old);DeleteObject(dot);
        RECT tr{42,0,d->rcItem.right-16,d->rcItem.bottom};drawTextAt(d->hDC,g_statusText.c_str(),tr,g_font,success?C_SUCCESS:C_MUTED);return TRUE;}
      drawButton(d);return TRUE;
    }
    case WM_PAINT:{
      PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&c,bg);DeleteObject(bg);
      DrawIconEx(dc,32,24,g_icon,44,44,0,nullptr,DI_NORMAL);RECT title{90,22,455,50};drawTextAt(dc,L"Neutron Screen Magic",title,g_fontTitle,C_TEXT);
      RECT sub{90,49,455,72};drawTextAt(dc,L"A little magic for your case display",sub,g_fontSmall,C_MUTED);
      if(g_operationMode==0){RECT card{24,142,588,218};fillRound(dc,card,18,C_CARD,C_BORDER);RECT il{42,157,78,202};drawTextAt(dc,L"✦",il,g_fontTitle,C_ACCENT,DT_CENTER|DT_VCENTER|DT_SINGLELINE);}
      else if(g_operationMode==1){RECT label{32,128,580,146};drawTextAt(dc,L"DASHBOARD CARDS",label,g_fontSmall,C_MUTED);}
      else if(g_operationMode==3){RECT label{32,128,580,150};drawTextAt(dc,L"NATIVE ANIMATION  •  LIVE CONTROLS",label,g_fontSmall,C_MUTED);}
      RECT foot{212,450,580,488};drawTextAt(dc,g_operationMode==3?L"Native animation  •  Live controls":g_operationMode==2?L"Native clock  •  Local time":g_operationMode==0?L"Direct USB  •  Portable  •  Wallpaper":L"LibreHardwareMonitor  •  Live sensors",foot,g_fontSmall,C_MUTED,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
      EndPaint(h,&ps);return 0;
    }
    case WM_CTLCOLOREDIT:{SetBkColor((HDC)w,C_CARD);SetTextColor((HDC)w,C_TEXT);return (LRESULT)GetStockObject(WHITE_BRUSH);}
    case WM_ERASEBKGND:return 1;
    case WM_APPLIED:
      if(g_exitAfterApply){g_exitRequested=true;DestroyWindow(h);}return 0;
    case WM_TELEMETRY_STOPPED:g_telemetryPaused=false;updateOperatingModeUi();return 0;
    case WM_TIMER:
      if(w==ID_TIMER_RECONNECT&&g_autoReconnect&&g_shouldMaintain&&!g_busy){
        bool lost=!g_dev; if(g_dev){int cfg=0;lost=libusb_get_configuration(g_dev,&cfg)==LIBUSB_ERROR_NO_DEVICE;}
        if(lost)beginApply();
      }return 0;
    case WM_SIZE:
      if(w==SIZE_MINIMIZED&&g_closeToTray&&!g_exitAfterApply){addTrayIcon();ShowWindow(h,SW_HIDE);}return 0;
    case WM_TRAY:
      if(l==WM_LBUTTONUP||l==WM_LBUTTONDBLCLK){showMain();return 0;}
      if(l==WM_RBUTTONUP){
        POINT p;GetCursorPos(&p);HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,401,L"Open Neutron Screen Magic");AppendMenuW(menu,MF_STRING,402,g_operationMode==3?(g_flowRunning?L"Stop animation":L"Start animation"):g_operationMode==2?L"Apply clock":g_operationMode==0?L"Apply wallpaper":(g_telemetryRunning?L"Stop telemetry":L"Start telemetry"));if(g_telemetryRunning)AppendMenuW(menu,MF_STRING,405,g_telemetryPaused?L"Resume telemetry":L"Pause telemetry");AppendMenuW(menu,MF_STRING,406,L"Save current display image…");AppendMenuW(menu,MF_STRING,403,L"Options…");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,404,L"Exit");
        SetForegroundWindow(h);int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,h,nullptr);DestroyMenu(menu);
        if(cmd==401)showMain();else if(cmd==402){if(g_operationMode==0)beginApply();else if(g_operationMode==2)beginClock();else if(g_operationMode==3)beginFlow();else beginTelemetry();}else if(cmd==403)showOptions();else if(cmd==405)toggleTelemetryPause();else if(cmd==406)saveCurrentDisplayImage();else if(cmd==404){g_exitRequested=true;DestroyWindow(h);}return 0;
      }break;
    case WM_SYSCOMMAND:if((w&0xFFF0)==ID_SYSTEM_EXIT){g_exitRequested=true;DestroyWindow(h);return 0;}break;
    case WM_CLOSE:addTrayIcon();ShowWindow(h,SW_HIDE);return 0;
    case WM_DESTROY:
      KillTimer(h,ID_TIMER_RECONNECT);removeTrayIcon();
      g_stopTelemetry=true;if (g_worker.joinable()) g_worker.join();stopTelemetryHelper();
      closeDisplay(); PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(h,m,w,l);
}
}

int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show) {
  loadSettings();
  g_font=makeFont(16);g_fontMedium=makeFont(16,FW_SEMIBOLD);g_fontTitle=makeFont(25,FW_SEMIBOLD);g_fontSmall=makeFont(13,FW_SEMIBOLD);
  INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_STANDARD_CLASSES}; InitCommonControlsEx(&ic);
  g_icon=(HICON)LoadImageW(inst,MAKEINTRESOURCEW(IDI_NEUTRON),IMAGE_ICON,0,0,LR_DEFAULTSIZE);
  WNDCLASSEXW wc{sizeof(wc)}; wc.lpfnWndProc=wndProc; wc.hInstance=inst; wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
  wc.hbrBackground=nullptr; wc.lpszClassName=L"NeutronScreenMagicWindow"; wc.hIcon=g_icon; wc.hIconSm=g_icon;
  RegisterClassExW(&wc);
  bool startup=wcsstr(GetCommandLineW(),L"--startup")!=nullptr;bool restore=startup&&g_restoreLastState&&g_lastActiveState!=0&&(g_lastActiveState>=2||!g_imagePath.empty());if(restore)g_operationMode=g_lastActiveState==4?3:g_lastActiveState==3?2:g_lastActiveState==2?1:0;
  g_main=CreateWindowExW(0,wc.lpszClassName,L"Neutron Screen Magic 1.4.2",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
                         CW_USEDEFAULT,CW_USEDEFAULT,628,530,nullptr,nullptr,inst,nullptr);
  if(startup&&(g_startMinimized||(restore&&g_lastActiveState==1&&g_exitAfterApply))){
    if(!g_exitAfterApply)addTrayIcon();
    ShowWindow(g_main,SW_HIDE);
  }else ShowWindow(g_main,show);
  UpdateWindow(g_main);
  if(restore)PostMessageW(g_main,WM_COMMAND,MAKEWPARAM(104,BN_CLICKED),0);
  MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
  DeleteObject(g_font);DeleteObject(g_fontMedium);DeleteObject(g_fontTitle);DeleteObject(g_fontSmall);return 0;
}


