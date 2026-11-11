#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>
#include <bcrypt.h>
#include <libusb.h>
#include <tommath.h>
#include "stb_image.h"
#include "stb_image_resize.h"
#include "stb_image_write.h"
#include "resource.h"

#include <algorithm>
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
constexpr UINT ID_TRAY = 1;
constexpr UINT ID_TIMER_RECONNECT = 1;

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

HWND g_main{}, g_status{}, g_path{}, g_mode{};
std::wstring g_imagePath;
std::wstring g_statusText=L"Ready to send a wallpaper to your Neutron display.";
std::wstring g_settingsPath;
std::atomic<bool> g_busy{false};
std::thread g_worker;
libusb_context* g_usb{};
libusb_device_handle* g_dev{};
int g_width = 462, g_height = 1920, g_format = 0x10;
int g_displayMode = 0;
bool g_startWithWindows = false;
bool g_startMinimized = false;
bool g_closeToTray = true;
bool g_autoApply = true;
bool g_autoReconnect = true;
bool g_exitAfterApply = false;
bool g_shouldMaintain = false;
bool g_exitRequested = false;
HICON g_icon{};
NOTIFYICONDATAW g_nid{};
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
  if(id>=301&&id<=306){
    bool on=GetWindowLongPtrW(d->hwndItem,GWLP_USERDATA)!=0;
    fillRound(dc,r,12,C_CARD,C_BORDER);RECT tr{r.left+16,r.top,r.right-72,r.bottom};drawTextAt(dc,text,tr,g_font,C_TEXT);
    RECT sw{r.right-58,r.top+(r.bottom-r.top-24)/2,r.right-16,r.top+(r.bottom-r.top-24)/2+24};fillRound(dc,sw,24,on?C_ACCENT:RGB(190,198,211));
    int cx=on?sw.right-12:sw.left+12;HBRUSH dot=CreateSolidBrush(RGB(255,255,255));auto old=SelectObject(dc,dot);Ellipse(dc,cx-9,sw.top+3,cx+9,sw.bottom-3);SelectObject(dc,old);DeleteObject(dot);return;
  }
  bool mode=id>=201&&id<=204;bool selected=mode&&(id-201)==g_displayMode;
  COLORREF bg=C_CARD,fg=C_TEXT,bd=C_BORDER;
  if(id==104||id==IDOK){bg=down?C_ACCENT_DARK:C_ACCENT;fg=RGB(255,255,255);bd=bg;}
  else if(selected){bg=RGB(232,238,255);fg=C_ACCENT;bd=C_ACCENT;}
  else if(down)bg=RGB(235,238,244);
  fillRound(dc,r,12,bg,bd);drawTextAt(dc,text,r,mode?g_fontSmall:g_fontMedium,fg,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
}

std::wstring exePath() {
  std::vector<wchar_t> b(32768);
  DWORD n=GetModuleFileNameW(nullptr,b.data(),static_cast<DWORD>(b.size()));
  return std::wstring(b.data(),n);
}

bool readBool(const wchar_t* key, bool fallback) {
  return GetPrivateProfileIntW(L"Options",key,fallback?1:0,g_settingsPath.c_str())!=0;
}

void loadSettings() {
  g_settingsPath=(std::filesystem::path(exePath()).parent_path()/L"settings.ini").wstring();
  wchar_t p[32768]{};
  GetPrivateProfileStringW(L"Wallpaper",L"Image",L"",p,32768,g_settingsPath.c_str()); g_imagePath=p;
  g_displayMode=std::clamp((int)GetPrivateProfileIntW(L"Wallpaper",L"Mode",0,g_settingsPath.c_str()),0,3);
  g_startWithWindows=readBool(L"StartWithWindows",false);
  g_startMinimized=readBool(L"StartMinimized",false);
  g_closeToTray=readBool(L"CloseToTray",true);
  g_autoApply=readBool(L"AutoApply",true);
  g_autoReconnect=readBool(L"AutoReconnect",true);
  g_exitAfterApply=readBool(L"ExitAfterApply",false);
}

void writeBool(const wchar_t* key,bool value) {
  WritePrivateProfileStringW(L"Options",key,value?L"1":L"0",g_settingsPath.c_str());
}

void saveSettings() {
  WritePrivateProfileStringW(L"Wallpaper",L"Image",g_imagePath.c_str(),g_settingsPath.c_str());
  auto mode=std::to_wstring(g_displayMode); WritePrivateProfileStringW(L"Wallpaper",L"Mode",mode.c_str(),g_settingsPath.c_str());
  writeBool(L"StartWithWindows",g_startWithWindows); writeBool(L"StartMinimized",g_startMinimized);
  writeBool(L"CloseToTray",g_closeToTray); writeBool(L"AutoApply",g_autoApply); writeBool(L"AutoReconnect",g_autoReconnect);
  writeBool(L"ExitAfterApply",g_exitAfterApply);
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

void applyWorker(std::wstring path, int mode) {
  postStatus(L"Preparing image…");
  auto jpg = composeJpeg(path, mode);
  if (jpg.empty()) { postStatus(L"Could not read that image. Try a JPG, PNG, BMP, or TGA file."); g_busy=false; return; }
  std::wstring error;
  postStatus(L"Opening ArtInChip USB interface…");
  if (!connectDisplay(error)) { postStatus(error); g_busy=false; return; }
  postStatus(L"Authenticated. Sending " + std::to_wstring(g_width) + L" × " + std::to_wstring(g_height) + L" frame…");
  Header h{FRAME_MAGIC, static_cast<uint32_t>(jpg.size()), 0, static_cast<uint16_t>(g_format), 0, FRAME_MAGIC};
  bool ok = bulkOut(&h, sizeof h, 10000);
  for (size_t pos=0; ok && pos<jpg.size(); pos += 262144)
    ok = bulkOut(jpg.data()+pos, static_cast<int>(std::min<size_t>(262144, jpg.size()-pos)), 10000);
  postStatus(ok ? (g_exitAfterApply ? L"Wallpaper applied. The image remains on screen after exit."
                                      : L"Wallpaper applied. Neutron Screen is monitoring the display.")
                : L"The USB connection opened, but frame transfer failed.");
  if(ok){ g_shouldMaintain=!g_exitAfterApply; PostMessageW(g_main,WM_APPLIED,0,0); }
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

void addTrayIcon() {
  if(g_nid.cbSize) return;
  g_nid.cbSize=sizeof(g_nid); g_nid.hWnd=g_main; g_nid.uID=ID_TRAY;
  g_nid.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP; g_nid.uCallbackMessage=WM_TRAY; g_nid.hIcon=g_icon;
  wcscpy_s(g_nid.szTip,L"Neutron Screen Magic"); Shell_NotifyIconW(NIM_ADD,&g_nid);
}

void removeTrayIcon() { if(g_nid.cbSize){Shell_NotifyIconW(NIM_DELETE,&g_nid); g_nid={};} }

void showMain() { ShowWindow(g_main,SW_SHOW); ShowWindow(g_main,SW_RESTORE); SetForegroundWindow(g_main); }

void beginApply() {
  if(g_busy.exchange(true)) return;
  if(g_imagePath.empty()){g_busy=false;chooseImage();return;}
  saveSettings();
  closeDisplay(); if(g_worker.joinable())g_worker.join();
  g_worker=std::thread(applyWorker,g_imagePath,g_displayMode);
}

struct OptionHandles { HWND start{}, minimized{}, closeTray{}, autoApply{}, reconnect{}, exitApply{}; } g_opt;

LRESULT CALLBACK optionsProc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
    case WM_CREATE:{
      g_opt.start=CreateWindowW(L"BUTTON",L"Start with Windows",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,80,492,48,h,(HMENU)301,nullptr,nullptr);
      g_opt.minimized=CreateWindowW(L"BUTTON",L"Start minimized",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,136,492,48,h,(HMENU)302,nullptr,nullptr);
      g_opt.autoApply=CreateWindowW(L"BUTTON",L"Apply the last image automatically",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,192,492,48,h,(HMENU)303,nullptr,nullptr);
      g_opt.exitApply=CreateWindowW(L"BUTTON",L"Exit after applying",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,286,492,48,h,(HMENU)304,nullptr,nullptr);
      g_opt.closeTray=CreateWindowW(L"BUTTON",L"Close to the notification area",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,342,492,48,h,(HMENU)305,nullptr,nullptr);
      g_opt.reconnect=CreateWindowW(L"BUTTON",L"Reconnect automatically",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,24,398,492,48,h,(HMENU)306,nullptr,nullptr);
      CreateWindowW(L"BUTTON",L"Save changes",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,292,470,142,42,h,(HMENU)IDOK,nullptr,nullptr);
      CreateWindowW(L"BUTTON",L"Cancel",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,444,470,72,42,h,(HMENU)IDCANCEL,nullptr,nullptr);
      SetWindowLongPtrW(g_opt.start,GWLP_USERDATA,g_startWithWindows);SetWindowLongPtrW(g_opt.minimized,GWLP_USERDATA,g_startMinimized);
      SetWindowLongPtrW(g_opt.autoApply,GWLP_USERDATA,g_autoApply);SetWindowLongPtrW(g_opt.exitApply,GWLP_USERDATA,g_exitAfterApply);
      SetWindowLongPtrW(g_opt.closeTray,GWLP_USERDATA,g_closeToTray);SetWindowLongPtrW(g_opt.reconnect,GWLP_USERDATA,g_autoReconnect);
      return 0;
    }
    case WM_COMMAND:
      if(LOWORD(w)>=301&&LOWORD(w)<=306){HWND b=GetDlgItem(h,LOWORD(w));SetWindowLongPtrW(b,GWLP_USERDATA,!GetWindowLongPtrW(b,GWLP_USERDATA));InvalidateRect(b,nullptr,TRUE);return 0;}
      if(LOWORD(w)==IDOK){
        g_startWithWindows=GetWindowLongPtrW(g_opt.start,GWLP_USERDATA)!=0;g_startMinimized=GetWindowLongPtrW(g_opt.minimized,GWLP_USERDATA)!=0;
        g_autoApply=GetWindowLongPtrW(g_opt.autoApply,GWLP_USERDATA)!=0;g_exitAfterApply=GetWindowLongPtrW(g_opt.exitApply,GWLP_USERDATA)!=0;
        g_closeToTray=GetWindowLongPtrW(g_opt.closeTray,GWLP_USERDATA)!=0;g_autoReconnect=GetWindowLongPtrW(g_opt.reconnect,GWLP_USERDATA)!=0;
        saveSettings();updateStartupEntry();DestroyWindow(h);return 0;
      }
      if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return 0;}
      break;
    case WM_DRAWITEM:drawButton((DRAWITEMSTRUCT*)l);return TRUE;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT c;GetClientRect(h,&c);HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&c,bg);DeleteObject(bg);
      RECT t{24,18,516,50};drawTextAt(dc,L"Options",t,g_fontTitle,C_TEXT);RECT s{24,48,516,70};drawTextAt(dc,L"Choose how Neutron Screen Magic behaves",s,g_fontSmall,C_MUTED);
      RECT sh{24,250,516,278};drawTextAt(dc,L"AFTER APPLYING",sh,g_fontSmall,C_MUTED);EndPaint(h,&ps);return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_CLOSE:DestroyWindow(h);return 0;
  }
  return DefWindowProcW(h,m,w,l);
}

void showOptions(){
  static bool registered=false; HINSTANCE inst=(HINSTANCE)GetWindowLongPtrW(g_main,GWLP_HINSTANCE);
  if(!registered){WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=optionsProc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);wc.lpszClassName=L"NeutronScreenOptions";wc.hIcon=g_icon;RegisterClassExW(&wc);registered=true;}
  HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,L"NeutronScreenOptions",L"Neutron Screen Magic — Options",WS_CAPTION|WS_SYSMENU,
      CW_USEDEFAULT,CW_USEDEFAULT,564,570,g_main,nullptr,inst,nullptr);ShowWindow(h,SW_SHOW);SetForegroundWindow(h);
}

LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_CREATE: {
      g_path=CreateWindowExW(0,L"EDIT",g_imagePath.empty()?L"Choose an image…":g_imagePath.c_str(),WS_CHILD|WS_VISIBLE|ES_READONLY|ES_AUTOHSCROLL,90,112,374,32,h,(HMENU)101,nullptr,nullptr);
      SendMessageW(g_path,WM_SETFONT,(WPARAM)g_font,TRUE);SendMessageW(g_path,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(5,5));
      CreateWindowW(L"BUTTON",L"Browse",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,476,108,104,40,h,(HMENU)102,nullptr,nullptr);
      CreateWindowW(L"BUTTON",L"Options",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,476,28,104,38,h,(HMENU)106,nullptr,nullptr);
      const wchar_t* modes[]={L"Fill",L"Fit",L"Center",L"Stretch"};for(int i=0;i<4;i++)CreateWindowW(L"BUTTON",modes[i],WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32+i*137,208,125,40,h,(HMENU)(INT_PTR)(201+i),nullptr,nullptr);
      CreateWindowW(L"BUTTON",L"Apply to screen",WS_CHILD|WS_VISIBLE|BS_OWNERDRAW,32,268,548,48,h,(HMENU)104,nullptr,nullptr);
      g_status=CreateWindowW(L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_OWNERDRAW,32,336,548,54,h,(HMENU)105,nullptr,nullptr);
      SetTimer(h,ID_TIMER_RECONNECT,5000,nullptr);
      return 0;
    }
    case WM_COMMAND:
      if (LOWORD(w)==102) chooseImage();
      if (LOWORD(w)==104) beginApply();
      if (LOWORD(w)==106) showOptions();
      if(LOWORD(w)>=201&&LOWORD(w)<=204){g_displayMode=LOWORD(w)-201;saveSettings();for(int i=201;i<=204;i++)InvalidateRect(GetDlgItem(h,i),nullptr,TRUE);}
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
      RECT card{24,88,588,164};fillRound(dc,card,18,C_CARD,C_BORDER);RECT il{42,103,78,148};drawTextAt(dc,L"✦",il,g_fontTitle,C_ACCENT,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
      RECT ml{32,176,580,201};drawTextAt(dc,L"DISPLAY MODE",ml,g_fontSmall,C_MUTED);
      RECT foot{32,402,580,426};drawTextAt(dc,L"Direct USB  •  Portable  •  Zero monitoring",foot,g_fontSmall,C_MUTED,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
      EndPaint(h,&ps);return 0;
    }
    case WM_CTLCOLOREDIT:{SetBkColor((HDC)w,C_CARD);SetTextColor((HDC)w,C_TEXT);return (LRESULT)GetStockObject(WHITE_BRUSH);}
    case WM_ERASEBKGND:return 1;
    case WM_APPLIED:
      if(g_exitAfterApply){g_exitRequested=true;DestroyWindow(h);}return 0;
    case WM_TIMER:
      if(w==ID_TIMER_RECONNECT&&g_autoReconnect&&g_shouldMaintain&&!g_busy){
        bool lost=!g_dev; if(g_dev){int cfg=0;lost=libusb_get_configuration(g_dev,&cfg)==LIBUSB_ERROR_NO_DEVICE;}
        if(lost)beginApply();
      }return 0;
    case WM_SIZE:
      if(w==SIZE_MINIMIZED&&g_closeToTray&&!g_exitAfterApply){addTrayIcon();ShowWindow(h,SW_HIDE);}return 0;
    case WM_TRAY:
      if(l==WM_LBUTTONDBLCLK){showMain();return 0;}
      if(l==WM_RBUTTONUP){
        POINT p;GetCursorPos(&p);HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,401,L"Open Neutron Screen Magic");AppendMenuW(menu,MF_STRING,402,L"Apply wallpaper");AppendMenuW(menu,MF_STRING,403,L"Options…");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,404,L"Exit");
        SetForegroundWindow(h);int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,h,nullptr);DestroyMenu(menu);
        if(cmd==401)showMain();else if(cmd==402)beginApply();else if(cmd==403)showOptions();else if(cmd==404){g_exitRequested=true;DestroyWindow(h);}return 0;
      }break;
    case WM_CLOSE:
      if(g_closeToTray&&!g_exitAfterApply&&!g_exitRequested){addTrayIcon();ShowWindow(h,SW_HIDE);return 0;}
      DestroyWindow(h);return 0;
    case WM_DESTROY:
      KillTimer(h,ID_TIMER_RECONNECT);removeTrayIcon();
      if (g_worker.joinable()) g_worker.join();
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
  g_main=CreateWindowExW(0,wc.lpszClassName,L"Neutron Screen Magic 0.4",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
                         CW_USEDEFAULT,CW_USEDEFAULT,628,478,nullptr,nullptr,inst,nullptr);
  bool startup=wcsstr(GetCommandLineW(),L"--startup")!=nullptr;
  if(startup&&(g_startMinimized||(g_autoApply&&g_exitAfterApply))){
    if(!g_exitAfterApply)addTrayIcon();
    ShowWindow(g_main,SW_HIDE);
  }else ShowWindow(g_main,show);
  UpdateWindow(g_main);
  if(startup&&g_autoApply&&!g_imagePath.empty())PostMessageW(g_main,WM_COMMAND,MAKEWPARAM(104,BN_CLICKED),0);
  MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
  DeleteObject(g_font);DeleteObject(g_fontMedium);DeleteObject(g_fontTitle);DeleteObject(g_fontSmall);return 0;
}
