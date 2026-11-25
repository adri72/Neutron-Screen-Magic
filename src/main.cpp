#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include <windows.h>
#include <winhttp.h>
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
#include "version.h"
#include "flow_field.h"
#include "clock_layout.h"
#include "weather_core.h"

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
constexpr UINT ID_CLOCK_MODE = 110;
constexpr UINT ID_FLOW_MODE = 111;
constexpr UINT ID_WEATHER_MODE = 112;
constexpr UINT WM_WEATHER_SEARCH = WM_APP + 9;
constexpr UINT ID_CARD_CPU = 330;
constexpr UINT ID_CARD_GPU = 331;
constexpr UINT ID_CARD_MEMORY = 332;
constexpr UINT ID_CARD_POWER = 333;
constexpr UINT ID_CARD_NETWORK = 334;
constexpr UINT ID_CARD_COOLING = 335;
constexpr uint32_t CARD_CPU = 1u << 0, CARD_GPU = 1u << 1, CARD_MEMORY = 1u << 2,
                   CARD_POWER = 1u << 3, CARD_NETWORK = 1u << 4, CARD_COOLING = 1u << 5,
                   CARD_ALL = 0x3Fu;

const char *RSA_N_HEX = "c9b76dbc1d6e340e1720287ec498b528958ed0661a97894d896ebdcd23082451"
                        "b36f6c24885057dadc45687e59621d1361dc268f306a8a7cd3b168486ac5b7ae"
                        "5f5037972fef7cc56a53b72788400d7cf583b8651d507404a0c3dbcd0d50a506"
                        "01bc03bfe28c1d3a6bb3e07f4f84146b4b384413673787cc3e4d87d140165358"
                        "ca02f3188e1fd847e30b61b974e1908b94e7d7f7342344155a9fb68b011420bf"
                        "94116a102502806c60af3ae15ac12aaf75951097b785cfe5dfec0ed64cee419ca"
                        "4b8b68b8c47b5172ddfb33e6e466f2dfff7695a4056ca99cb93f635711ee8732"
                        "fe10f983fa40acf6c2e937c566075859fef3cc9d8efdfde2d376f2b8e5e7a87";

#pragma pack(push, 1)
struct Header {
  uint32_t magic, length;
  uint16_t frame, format;
  uint32_t reserved, magic2;
};
#pragma pack(pop)

HWND g_optionsWindow{};
HWND g_main{}, g_status{}, g_path{}, g_browse{}, g_apply{}, g_wallpaperMode{}, g_telemetryMode{},
    g_screenshot{}, g_cardToggles[6]{};
HWND g_clockMode{}, g_design{}, g_accent{}, g_formatClock{}, g_seconds{}, g_date{}, g_overlay{},
    g_overlaySelect{}, g_clockSensorsControl{}, g_clockZoneControl{}, g_customColorButton{};
std::atomic<bool> g_clockRunning{false};
HWND g_flowMode{}, g_flowControls[7]{};
std::atomic<bool> g_flowRunning{false};
std::atomic<int> g_flowDesign{0}, g_flowPalette{0}, g_flowSpeed{100}, g_flowDensity{900},
    g_flowGlow{2}, g_flowFps{10};
std::atomic<uint32_t> g_flowSeed{1741};
std::atomic<bool> g_wallpaperClock = false, g_clock24 = false, g_clockSeconds = false,
                  g_clockDate = true;
std::atomic<bool> g_clockSensors{false};
std::atomic<int> g_clockZone{0};
std::atomic<int> g_clockDesign = 0, g_clockAccent = 0, g_overlayColor = 0;
std::atomic<COLORREF> g_clockCustomColor{RGB(72, 132, 255)};
struct WeatherLocation {
  std::wstring label;
  double latitude = 0, longitude = 0;
  bool valid = false;
};
struct WeatherSearchResult {
  std::vector<WeatherLocation> locations;
  std::wstring message;
};
struct WeatherHttpSlot {
  std::mutex mutex;
  HINTERNET request = nullptr;
};
WeatherHttpSlot g_weatherForecastHttp, g_weatherSearchHttp;
std::mutex g_weatherMutex;
WeatherLocation g_weatherLocation;
HWND g_weatherMode{}, g_weatherControls[7]{};
std::vector<WeatherLocation> g_weatherResults;
std::atomic<bool> g_weatherRunning{false}, g_weatherSearchStop{false};
bool g_weatherSearching = false;
std::thread g_weatherSearchThread;
std::atomic<bool> g_weatherFahrenheit{false}, g_weatherHourly{true}, g_weatherDaily{true};
std::atomic<int> g_weatherRefresh{15};
void loadWeatherSettings();
void saveWeatherSettings();
void cancelWeatherHttp(WeatherHttpSlot &slot);
std::wstring g_imagePath;
std::wstring g_statusText = L"Current Mode: None";
bool g_displayPresent = false;
std::wstring g_settingsPath;
std::atomic<bool> g_busy{false};
std::thread g_worker;
std::atomic<bool> g_stopTelemetry{false};
std::atomic<bool> g_telemetryRunning{false};
std::atomic<bool> g_telemetryPaused{false};
std::atomic<int> g_detectedFanCount{0}, g_activeFanCount{0};
std::atomic<uint32_t> g_visibleCards{CARD_ALL};
std::atomic<uint64_t> g_dashboardRevision{0};
HANDLE g_helperProcess{};
libusb_context *g_usb{};
libusb_device_handle *g_dev{};
int g_width = 462, g_height = 1920, g_format = 0x10;
int g_displayMode = 0;
int g_operationMode = 0;
std::atomic<int> g_refreshSeconds = 3;
std::atomic<int> g_fanPageSeconds = 6;
int g_lastActiveState = 0;
int g_optionsTab = 0;
bool g_startWithWindows = false;
bool g_startMinimized = false;
bool g_closeToTray = true;
bool g_xMinimizes = true;
bool g_restoreLastState = true;
std::atomic<bool> g_autoReconnect = true;
std::atomic<bool> g_exitAfterApply = false;
std::atomic<bool> g_showZeroRpm = false;
std::atomic<bool> g_shouldMaintain = false;

HICON g_icon{};
NOTIFYICONDATAW g_nid{};
std::wstring g_screenshotFolder;
std::vector<uint8_t> g_lastFrameJpeg;
std::mutex g_frameMutex;
HFONT g_font{}, g_fontMedium{}, g_fontTitle{}, g_fontSmall{};
constexpr COLORREF C_BG = RGB(246, 248, 252), C_CARD = RGB(255, 255, 255), C_TEXT = RGB(26, 32, 44);
constexpr COLORREF C_MUTED = RGB(100, 112, 133), C_ACCENT = RGB(56, 104, 235),
                   C_ACCENT_DARK = RGB(42, 82, 196);
constexpr COLORREF C_BORDER = RGB(221, 226, 236), C_SUCCESS_BG = RGB(232, 248, 240),
                   C_SUCCESS = RGB(24, 142, 91);

HFONT makeFont(int px, int weight = FW_NORMAL) {
  return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

void fillRound(HDC dc, const RECT &r, int radius, COLORREF color, COLORREF border = CLR_INVALID) {
  HBRUSH b = CreateSolidBrush(color);
  HPEN p = CreatePen(PS_SOLID, 1, border == CLR_INVALID ? color : border);
  auto ob = SelectObject(dc, b);
  auto op = SelectObject(dc, p);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
  SelectObject(dc, ob);
  SelectObject(dc, op);
  DeleteObject(b);
  DeleteObject(p);
}

void drawTextAt(HDC dc, const wchar_t *text, RECT r, HFONT font, COLORREF color,
                UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
  auto old = SelectObject(dc, font);
  SetTextColor(dc, color);
  SetBkMode(dc, TRANSPARENT);
  DrawTextW(dc, text, -1, &r, flags);
  SelectObject(dc, old);
}

void drawButton(const DRAWITEMSTRUCT *d) {
  HDC dc = d->hDC;
  RECT r = d->rcItem;
  int id = (int)d->CtlID;
  bool down = (d->itemState & ODS_SELECTED) != 0;
  wchar_t text[256]{};
  GetWindowTextW(d->hwndItem, text, 256);
  if (id >= ID_CARD_CPU && id <= ID_CARD_COOLING) {
    bool on = GetWindowLongPtrW(d->hwndItem, GWLP_USERDATA) != 0;
    fillRound(dc, r, 12, on ? RGB(232, 238, 255) : C_CARD, on ? C_ACCENT : C_BORDER);
    RECT tr{r.left + 12, r.top, r.right - 50, r.bottom};
    drawTextAt(dc, text, tr, g_fontSmall, on ? C_ACCENT : C_MUTED);
    RECT sw{r.right - 42, r.top + (r.bottom - r.top - 20) / 2, r.right - 10,
            r.top + (r.bottom - r.top - 20) / 2 + 20};
    fillRound(dc, sw, 20, on ? C_ACCENT : RGB(190, 198, 211));
    int cx = on ? sw.right - 10 : sw.left + 10;
    HBRUSH dot = CreateSolidBrush(RGB(255, 255, 255));
    auto old = SelectObject(dc, dot);
    Ellipse(dc, cx - 7, sw.top + 3, cx + 7, sw.bottom - 3);
    SelectObject(dc, old);
    DeleteObject(dot);
    return;
  }
  if (id >= 301 && id <= 308) {
    bool on = GetWindowLongPtrW(d->hwndItem, GWLP_USERDATA) != 0;
    fillRound(dc, r, 12, C_CARD, C_BORDER);
    RECT tr{r.left + 16, r.top, r.right - 72, r.bottom};
    drawTextAt(dc, text, tr, g_font, C_TEXT);
    RECT sw{r.right - 58, r.top + (r.bottom - r.top - 24) / 2, r.right - 16,
            r.top + (r.bottom - r.top - 24) / 2 + 24};
    fillRound(dc, sw, 24, on ? C_ACCENT : RGB(190, 198, 211));
    int cx = on ? sw.right - 12 : sw.left + 12;
    HBRUSH dot = CreateSolidBrush(RGB(255, 255, 255));
    auto old = SelectObject(dc, dot);
    Ellipse(dc, cx - 9, sw.top + 3, cx + 9, sw.bottom - 3);
    SelectObject(dc, old);
    DeleteObject(dot);
    return;
  }
  bool mode = id >= 201 && id <= 204;
  bool operation = id == ID_WALLPAPER_MODE || id == ID_TELEMETRY_MODE || id == ID_CLOCK_MODE ||
                   id == ID_FLOW_MODE || id == ID_WEATHER_MODE;
  bool optionTab = id >= 310 && id <= 312;
  bool selected = (mode && (id - 201) == g_displayMode) ||
                  (operation && ((id == ID_WEATHER_MODE     ? 4
                                  : id == ID_FLOW_MODE      ? 3
                                  : id == ID_CLOCK_MODE     ? 2
                                  : id == ID_TELEMETRY_MODE ? 1
                                                            : 0) == g_operationMode)) ||
                  (optionTab && (id - 310) == g_optionsTab);
  COLORREF bg = C_CARD, fg = C_TEXT, bd = C_BORDER;
  if (id == 104 || id == IDOK) {
    bg = down ? C_ACCENT_DARK : C_ACCENT;
    fg = RGB(255, 255, 255);
    bd = bg;
  } else if (selected) {
    bg = RGB(232, 238, 255);
    fg = C_ACCENT;
    bd = C_ACCENT;
  } else if (down)
    bg = RGB(235, 238, 244);
  fillRound(dc, r, 12, bg, bd);
  drawTextAt(dc, text, r, (mode || operation || optionTab) ? g_fontSmall : g_fontMedium, fg,
             DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

std::wstring exePath() {
  std::vector<wchar_t> b(32768);
  DWORD n = GetModuleFileNameW(nullptr, b.data(), static_cast<DWORD>(b.size()));
  return std::wstring(b.data(), n);
}

std::wstring directoryOfExe() { return std::filesystem::path(exePath()).parent_path().wstring(); }

#include "settings.inc"

std::string utf8(const std::wstring &s) {
  if (s.empty())
    return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
  std::string out(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), n, nullptr, nullptr);
  out.pop_back();
  return out;
}

void postStatus(const std::wstring &s) {
  auto *p = new std::wstring(s);
  if (!PostMessageW(g_main, WM_STATUS, 0, reinterpret_cast<LPARAM>(p)))
    delete p;
}

bool bulkOut(const void *p, int n, unsigned timeout = 5000) {
  int done = 0;
  return libusb_bulk_transfer(g_dev, EP_OUT, (unsigned char *)p, n, &done, timeout) == 0 &&
         done == n;
}

bool bulkIn(void *p, int n, int &done, unsigned timeout = 5000) {
  return libusb_bulk_transfer(g_dev, EP_IN, (unsigned char *)p, n, &done, timeout) == 0;
}

bool rsaPublic(const uint8_t in[256], uint8_t out[256]) {
  mp_int n{}, e{}, x{}, y{};
  if (mp_init_multi(&n, &e, &x, &y, nullptr) != MP_OKAY)
    return false;
  mp_set_u32(&e, 65537);
  bool ok = mp_read_radix(&n, RSA_N_HEX, 16) == MP_OKAY && mp_from_ubin(&x, in, 256) == MP_OKAY &&
            mp_exptmod(&x, &e, &n, &y) == MP_OKAY;
  if (ok) {
    size_t sz = mp_ubin_size(&y);
    memset(out, 0, 256);
    ok = sz <= 256 && mp_to_ubin(&y, out + 256 - sz, sz, nullptr) == MP_OKAY;
  }
  mp_clear_multi(&n, &e, &x, &y, nullptr);
  return ok;
}

bool randomBytes(uint8_t *p, size_t n) {
  return BCryptGenRandom(nullptr, p, static_cast<ULONG>(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

bool authenticate() {
  std::array<uint8_t, 64> challenge{};
  std::array<uint8_t, 256> encoded{}, encrypted{}, response{}, signedBlob{}, recovered{};
  if (!randomBytes(challenge.data(), challenge.size()))
    return false;
  encoded[0] = 0;
  encoded[1] = 2;
  if (!randomBytes(encoded.data() + 2, 189))
    return false;
  for (size_t i = 2; i < 191; ++i)
    if (!encoded[i])
      encoded[i] = 1;
  encoded[191] = 0;
  memcpy(encoded.data() + 192, challenge.data(), challenge.size());
  if (!rsaPublic(encoded.data(), encrypted.data()))
    return false;

  Header h{AUTH_DEV_MAGIC, 0x100, 0, 0, 0, AUTH_DEV_MAGIC};
  int got = 0;
  if (!bulkOut(&h, sizeof h) || !bulkOut(encrypted.data(), 256) ||
      !bulkIn(response.data(), 256, got, 3000) || got < (int)challenge.size() ||
      memcmp(response.data(), challenge.data(), challenge.size()) != 0)
    return false;

  h.magic = h.magic2 = AUTH_HOST_MAGIC;
  if (!bulkOut(&h, sizeof h) || !bulkIn(signedBlob.data(), 256, got, 3000) || got != 256 ||
      !rsaPublic(signedBlob.data(), recovered.data()))
    return false;
  if (recovered[0] != 0 || recovered[1] != 1)
    return false;
  size_t i = 2;
  while (i < 256 && recovered[i] == 0xFF)
    ++i;
  if (i >= 256 || recovered[i] != 0)
    return false;
  return bulkOut(recovered.data() + i + 1, static_cast<int>(255 - i));
}

bool connectDisplay(std::wstring &error) {
  if (!g_usb && libusb_init(&g_usb) != 0) {
    error = L"Could not initialize USB support.";
    return false;
  }
  g_dev = libusb_open_device_with_vid_pid(g_usb, VID, PID);
  if (!g_dev) {
    error = L"Could not open VID 33C3 / PID 0E02. The display may be disconnected, or MI_00 may "
            L"need WinUSB.";
    return false;
  }
  int rc = libusb_claim_interface(g_dev, 0);
  if (rc != 0) {
    error = L"Display opened, but interface MI_00 could not be claimed (" + std::to_wstring(rc) +
            L"). Close XYZ Nexus; WinUSB may be required.";
    libusb_close(g_dev);
    g_dev = nullptr;
    return false;
  }
  std::array<uint8_t, 256> params{};
  rc = libusb_control_transfer(g_dev, 0xC0, 0, 0, 0, params.data(), params.size(), 5000);
  if (rc >= 16) {
    auto rd = [&](int o) { return int(params[o] | (params[o + 1] << 8)); };
    g_format = rd(4);
    g_width = rd(10);
    g_height = rd(12);
    if (g_width < 64 || g_height < 64 || g_width > 4096 || g_height > 4096) {
      g_width = 462;
      g_height = 1920;
    }
  }
  if (!authenticate()) {
    error = L"USB connection opened, but display authentication failed.";
    libusb_release_interface(g_dev, 0);
    libusb_close(g_dev);
    g_dev = nullptr;
    return false;
  }
  return true;
}

std::vector<uint8_t> composeJpeg(const std::wstring &path, int mode) {
  int sw, sh, sc;
  FILE *f = _wfopen(path.c_str(), L"rb");
  stbi_uc *src = f ? stbi_load_from_file(f, &sw, &sh, &sc, 3) : nullptr;
  if (f)
    fclose(f);
  if (!src)
    return {};
  std::vector<uint8_t> canvas(size_t(g_width) * g_height * 3, 0);
  int dw = sw, dh = sh;
  if (mode == 3) {
    dw = g_width;
    dh = g_height;
  } else if (mode == 2) {
    dw = std::min(sw, g_width);
    dh = std::min(sh, g_height);
  } else {
    double sx = double(g_width) / sw, sy = double(g_height) / sh;
    double scale = mode == 0 ? std::max(sx, sy) : std::min(sx, sy);
    dw = std::max(1, int(sw * scale + .5));
    dh = std::max(1, int(sh * scale + .5));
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
  auto cb = [](void *c, void *d, int n) {
    auto *v = (std::vector<uint8_t> *)c;
    auto *b = (uint8_t *)d;
    v->insert(v->end(), b, b + n);
  };
  stbi_write_jpg_to_func(cb, &jpg, g_width, g_height, 3, canvas.data(), 88);
  return jpg;
}

bool transmitJpeg(const std::vector<uint8_t> &jpg) {
  Header h{FRAME_MAGIC, static_cast<uint32_t>(jpg.size()), 0, static_cast<uint16_t>(g_format), 0,
           FRAME_MAGIC};
  bool ok = !g_stopTelemetry && bulkOut(&h, sizeof h, 10000);
  for (size_t pos = 0; ok && pos < jpg.size(); pos += 262144)
    ok = !g_stopTelemetry &&
         bulkOut(jpg.data() + pos, static_cast<int>(std::min<size_t>(262144, jpg.size() - pos)),
                 10000);
  return ok;
}

void rememberMode(int mode) {
  auto state = std::to_wstring(mode);
  WritePrivateProfileStringW(L"Options", L"LastActiveState", state.c_str(), g_settingsPath.c_str());
}
void closeDisplay();

bool awaitDisplay(std::wstring &error) {
  closeDisplay();
  while (!g_stopTelemetry) {
    if (connectDisplay(error))
      return true;
    closeDisplay();
    if (!g_autoReconnect)
      break;
    postStatus(error);
    for (int i = 0; i < 20 && !g_stopTelemetry && g_autoReconnect; ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    if (!g_autoReconnect)
      break;
  }
  return false;
}

// Commit a screenshot only after every transfer in the frame succeeds.
bool deliverFrame(const std::vector<uint8_t> &jpg) {
  if (jpg.empty())
    return false;
  while (!g_stopTelemetry) {
    if (g_dev && transmitJpeg(jpg)) {
      std::lock_guard<std::mutex> guard(g_frameMutex);
      g_lastFrameJpeg = jpg;
      return true;
    }
    closeDisplay();
    if (!g_autoReconnect)
      break;
    postStatus(L"Waiting for the display to reconnect…");
    for (int i = 0; i < 20 && !g_stopTelemetry && g_autoReconnect; ++i)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    if (g_stopTelemetry || !g_autoReconnect)
      break;
    std::wstring error;
    if (!awaitDisplay(error))
      return false;
  }
  return false;
}

#include "telemetry.inc"

#include "clocks.inc"
#include "flow_worker.inc"
#include "weather_win.inc"

void applyWorker(std::wstring path, int mode) {
  postStatus(L"Preparing image…");
  auto jpg = composeJpeg(path, mode);
  if (jpg.empty()) {
    postStatus(L"Could not read that image. Try a JPG, PNG, BMP, or TGA file.");
    g_busy = false;
    return;
  }
  std::wstring error;
  postStatus(L"Opening ArtInChip USB interface…");
  if (!awaitDisplay(error)) {
    postStatus(error);
    g_busy = false;
    return;
  }
  postStatus(L"Authenticated. Sending " + std::to_wstring(g_width) + L" × " +
             std::to_wstring(g_height) + L" frame…");
  bool ok = deliverFrame(jpg);
  postStatus(ok ? L"Current Mode: Wallpaper"
                : L"The USB connection opened, but frame transfer failed.");
  if (ok) {
    rememberMode(1);
    g_shouldMaintain = !g_exitAfterApply;
    PostMessageW(g_main, WM_APPLIED, 0, 0);
  }
  g_busy = false;
}

void closeDisplay() {
  if (g_dev) {
    libusb_release_interface(g_dev, 0);
    libusb_close(g_dev);
    g_dev = nullptr;
  }
  if (g_usb) {
    libusb_exit(g_usb);
    g_usb = nullptr;
  }
}

void chooseImage() {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{sizeof(ofn)};
  ofn.hwndOwner = g_main;
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.lpstrFilter = L"Images\0*.jpg;*.jpeg;*.png;*.bmp;*.tga\0All files\0*.*\0";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
  if (GetOpenFileNameW(&ofn)) {
    g_imagePath = file;
    SetWindowTextW(g_path, file);
    saveSettings();
  }
}

bool writeBytes(const std::wstring &path, const std::vector<uint8_t> &bytes) {
  FILE *file = _wfopen(path.c_str(), L"wb");
  if (!file)
    return false;
  bool ok = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
  fclose(file);
  return ok;
}

void saveCurrentDisplayImage() {
  std::vector<uint8_t> jpg;
  {
    std::lock_guard<std::mutex> lock(g_frameMutex);
    jpg = g_lastFrameJpeg;
  }
  if (jpg.empty()) {
    MessageBoxW(g_main, L"Apply a wallpaper or start telemetry before saving a screenshot.",
                L"No display frame available", MB_OK | MB_ICONINFORMATION);
    return;
  }
  SYSTEMTIME now{};
  GetLocalTime(&now);
  wchar_t defaultName[128]{};
  swprintf_s(defaultName, L"Neutron-Screen-%04u%02u%02u-%02u%02u%02u.png", now.wYear, now.wMonth,
             now.wDay, now.wHour, now.wMinute, now.wSecond);
  wchar_t file[32768]{};
  wcscpy_s(file, defaultName);
  OPENFILENAMEW ofn{sizeof(ofn)};
  ofn.hwndOwner = g_main;
  ofn.lpstrFile = file;
  ofn.nMaxFile = 32768;
  ofn.lpstrFilter = L"PNG image (*.png)\0*.png\0JPEG image (*.jpg)\0*.jpg;*.jpeg\0";
  ofn.nFilterIndex = 1;
  ofn.lpstrDefExt = L"png";
  ofn.lpstrInitialDir = g_screenshotFolder.empty() ? nullptr : g_screenshotFolder.c_str();
  ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
  if (!GetSaveFileNameW(&ofn))
    return;
  std::wstring target = file;
  std::vector<uint8_t> output;
  auto extension = std::filesystem::path(target).extension().wstring();
  bool jpeg = ofn.nFilterIndex == 2 || _wcsicmp(extension.c_str(), L".jpg") == 0 ||
              _wcsicmp(extension.c_str(), L".jpeg") == 0;
  if (jpeg && _wcsicmp(extension.c_str(), L".jpg") != 0 &&
      _wcsicmp(extension.c_str(), L".jpeg") != 0)
    target = std::filesystem::path(target).replace_extension(L".jpg").wstring();
  else if (!jpeg && _wcsicmp(extension.c_str(), L".png") != 0)
    target = std::filesystem::path(target).replace_extension(L".png").wstring();
  bool ok = false;
  if (jpeg)
    ok = writeBytes(target, jpg);
  else {
    int width{}, height{}, channels{};
    stbi_uc *pixels =
        stbi_load_from_memory(jpg.data(), (int)jpg.size(), &width, &height, &channels, 3);
    if (pixels) {
      auto cb = [](void *context, void *data, int size) {
        auto *bytes = (std::vector<uint8_t> *)context;
        auto *begin = (uint8_t *)data;
        bytes->insert(bytes->end(), begin, begin + size);
      };
      stbi_write_png_to_func(cb, &output, width, height, 3, pixels, width * 3);
      stbi_image_free(pixels);
      ok = writeBytes(target, output);
    }
  }
  if (!ok) {
    MessageBoxW(g_main, L"The screenshot could not be saved to that location.", L"Save screenshot",
                MB_OK | MB_ICONERROR);
    return;
  }
  g_screenshotFolder = std::filesystem::path(target).parent_path().wstring();
  saveSettings();
  if (MessageBoxW(g_main, L"Screenshot saved. Open its folder?", L"Save screenshot",
                  MB_YESNO | MB_ICONINFORMATION) == IDYES)
    ShellExecuteW(g_main, L"open", g_screenshotFolder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void addTrayIcon() {
  if (g_nid.cbSize)
    return;
  g_nid.cbSize = sizeof(g_nid);
  g_nid.hWnd = g_main;
  g_nid.uID = ID_TRAY;
  g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  g_nid.uCallbackMessage = WM_TRAY;
  g_nid.hIcon = g_icon;
  wcscpy_s(g_nid.szTip, L"Neutron Screen Magic");
  Shell_NotifyIconW(NIM_ADD, &g_nid);
}

void removeTrayIcon() {
  if (g_nid.cbSize) {
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_nid = {};
  }
}

void showMain() {
  ShowWindow(g_main, SW_SHOW);
  ShowWindow(g_main, SW_RESTORE);
  SetForegroundWindow(g_main);
}

#include "mode_controller.inc"

void toggleTelemetryPause() {
  if (!g_telemetryRunning)
    return;
  g_telemetryPaused = !g_telemetryPaused;
  updateOperatingModeUi();
}

void refreshDisplayPresence() {
  libusb_context *context = nullptr;
  bool present = false;
  if (libusb_init(&context) == 0) {
    libusb_device **devices = nullptr;
    ssize_t count = libusb_get_device_list(context, &devices);
    for (ssize_t i = 0; i < count; i++) {
      libusb_device_descriptor descriptor{};
      if (libusb_get_device_descriptor(devices[i], &descriptor) == 0 &&
          descriptor.idVendor == VID && descriptor.idProduct == PID) {
        present = true;
        break;
      }
    }
    if (devices)
      libusb_free_device_list(devices, 1);
    libusb_exit(context);
  }
  if (g_displayPresent != present) {
    g_displayPresent = present;
    if (!present)
      g_statusText = L"Current Mode: None";
    InvalidateRect(g_status, nullptr, TRUE);
  }
}

void updateOperatingModeUi() {
  bool wallpaper = g_operationMode == 0;
  ShowWindow(g_path, wallpaper ? SW_SHOW : SW_HIDE);
  ShowWindow(g_browse, wallpaper ? SW_SHOW : SW_HIDE);
  for (int i = 201; i <= 204; i++)
    ShowWindow(GetDlgItem(g_main, i), wallpaper ? SW_SHOW : SW_HIDE);
  for (int i = 0; i < 6; i++)
    if (g_cardToggles[i])
      ShowWindow(g_cardToggles[i], g_operationMode != 1 || i == 3 ? SW_HIDE : SW_SHOW);
  for (auto c : {g_design, g_accent, g_formatClock, g_seconds, g_date, g_clockSensorsControl,
                 g_clockZoneControl, g_customColorButton})
    ShowWindow(c, g_operationMode == 2 ? SW_SHOW : SW_HIDE);
  ShowWindow(g_overlay, wallpaper ? SW_SHOW : SW_HIDE);
  ShowWindow(g_overlaySelect, wallpaper ? SW_SHOW : SW_HIDE);
  for (auto control : g_flowControls)
    if (control)
      ShowWindow(control, g_operationMode == 3 ? SW_SHOW : SW_HIDE);
  for (auto control : g_weatherControls)
    if (control)
      ShowWindow(control, g_operationMode == 4 ? SW_SHOW : SW_HIDE);
  SetWindowTextW(
      g_apply, g_operationMode == 4   ? (g_weatherRunning ? L"Stop weather" : L"Start weather")
               : g_operationMode == 3 ? (g_flowRunning ? L"Stop animation" : L"Start animation")
               : g_operationMode == 2 ? L"Apply clock"
               : wallpaper ? L"Apply wallpaper"
                           : (g_telemetryRunning
                                  ? L"Stop telemetry"
                                  : (pawnIoInstalled() ? L"Start telemetry" : L"Download PawnIO")));
  InvalidateRect(g_weatherMode, nullptr, TRUE);
  InvalidateRect(g_flowMode, nullptr, TRUE);
  InvalidateRect(g_clockMode, nullptr, TRUE);
  InvalidateRect(g_wallpaperMode, nullptr, TRUE);
  InvalidateRect(g_telemetryMode, nullptr, TRUE);
  InvalidateRect(g_main, nullptr, TRUE);
}

struct OptionHandles {
  HWND tabs[3]{}, start{}, minimized{}, xMinimizes{}, closeTray{}, reconnect{}, restore{},
      exitApply{}, showZero{}, refreshLabel{}, refreshEdit{}, pageLabel{}, pageEdit{}, fanInfo{},
      folderInfo{}, wallpaperInfo{};
} g_opt;

#include "options.inc"

LRESULT CALLBACK wndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_CREATE: {
    g_main = h;
    HMENU systemMenu = GetSystemMenu(h, FALSE);
    if (systemMenu) {
      AppendMenuW(systemMenu, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(systemMenu, MF_STRING, ID_SYSTEM_EXIT, L"Exit");
    }
    g_wallpaperMode = CreateWindowW(L"BUTTON", L"Wallpaper", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                    32, 88, 100, 40, h, (HMENU)ID_WALLPAPER_MODE, nullptr, nullptr);
    g_telemetryMode =
        CreateWindowW(L"BUTTON", L"Telemetry", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 144, 88, 100,
                      40, h, (HMENU)ID_TELEMETRY_MODE, nullptr, nullptr);
    g_clockMode = CreateWindowW(L"BUTTON", L"Clock", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 256, 88,
                                100, 40, h, (HMENU)ID_CLOCK_MODE, nullptr, nullptr);
    g_flowMode = CreateWindowW(L"BUTTON", L"Generative", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 368,
                               88, 100, 40, h, (HMENU)ID_FLOW_MODE, nullptr, nullptr);
    g_weatherMode = CreateWindowW(L"BUTTON", L"Weather", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 480,
                                  88, 100, 40, h, (HMENU)ID_WEATHER_MODE, nullptr, nullptr);
    auto combo = [&](int id, int x, int y, int width, std::initializer_list<const wchar_t *> items,
                     int selected) {
      HWND c = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL, x, y,
                             width, 220, h, (HMENU)(INT_PTR)id, nullptr, nullptr);
      SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
      for (auto item : items)
        SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)item);
      SendMessageW(c, CB_SETCURSEL, selected, 0);
      return c;
    };
    g_flowControls[6] = combo(376, 32, 154, 264,
                              {L"Flow Field", L"Liquid Waves", L"Star Tunnel", L"Orbital Geometry"},
                              g_flowDesign.load());
    g_flowControls[0] =
        combo(370, 308, 154, 272,
              {L"Palette: Neon", L"Palette: Ocean", L"Palette: Ember", L"Palette: Silver"},
              g_flowPalette.load());
    g_flowControls[1] = combo(371, 32, 194, 264, {L"Speed: Slow", L"Speed: Normal", L"Speed: Fast"},
                              g_flowSpeed < 75    ? 0
                              : g_flowSpeed > 140 ? 2
                                                  : 1);
    g_flowControls[2] =
        combo(372, 308, 194, 272,
              {L"Density: Light (450)", L"Density: Balanced (900)", L"Density: Rich (1500)"},
              g_flowDensity < 675    ? 0
              : g_flowDensity > 1200 ? 2
                                     : 1);
    g_flowControls[3] =
        combo(373, 32, 234, 264, {L"Glow: Fine", L"Glow: Soft", L"Glow: Luminous", L"Glow: Bloom"},
              g_flowGlow.load());
    g_flowControls[4] =
        combo(374, 308, 234, 272,
              {L"Frame limit: 5 FPS", L"Frame limit: 10 FPS", L"Frame limit: 15 FPS",
               L"Frame limit: 20 FPS", L"Frame limit: 30 FPS"},
              g_flowFps <= 5    ? 0
              : g_flowFps <= 10 ? 1
              : g_flowFps <= 15 ? 2
              : g_flowFps <= 20 ? 3
                                : 4);
    g_flowControls[5] = CreateWindowW(L"BUTTON", L"Randomize", WS_CHILD | BS_OWNERDRAW, 32, 274,
                                      548, 30, h, (HMENU)375, nullptr, nullptr);
    g_weatherControls[0] =
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL, 32, 154, 430, 30,
                        h, (HMENU)380, nullptr, nullptr);
    SendMessageW(g_weatherControls[0], EM_SETCUEBANNER, TRUE,
                 (LPARAM)L"City name, optionally country…");
    g_weatherControls[1] = CreateWindowW(L"BUTTON", L"Search", WS_CHILD | BS_OWNERDRAW, 474, 150,
                                         106, 38, h, (HMENU)381, nullptr, nullptr);
    g_weatherControls[2] = combo(382, 32, 194, 548, {}, -1);
    auto location = weatherLocation();
    if (location.valid) {
      g_weatherResults.push_back(location);
      SendMessageW(g_weatherControls[2], CB_ADDSTRING, 0, (LPARAM)location.label.c_str());
      SendMessageW(g_weatherControls[2], CB_SETCURSEL, 0, 0);
    }
    g_weatherControls[3] =
        combo(383, 32, 234, 264, {L"Temperature: Celsius (°C)", L"Temperature: Fahrenheit (°F)"},
              g_weatherFahrenheit ? 1 : 0);
    g_weatherControls[4] = combo(
        384, 308, 234, 272,
        {L"Refresh every 15 minutes", L"Refresh every 30 minutes", L"Refresh every 60 minutes"},
        g_weatherRefresh == 60   ? 2
        : g_weatherRefresh == 30 ? 1
                                 : 0);
    g_weatherControls[5] =
        CreateWindowW(L"BUTTON", L"Show next 8 hours", WS_CHILD | BS_AUTOCHECKBOX, 32, 274, 264, 30,
                      h, (HMENU)385, nullptr, nullptr);
    SendMessageW(g_weatherControls[5], BM_SETCHECK, g_weatherHourly ? BST_CHECKED : BST_UNCHECKED,
                 0);
    g_weatherControls[6] =
        CreateWindowW(L"BUTTON", L"Show 8-day outlook", WS_CHILD | BS_AUTOCHECKBOX, 308, 274, 272,
                      30, h, (HMENU)386, nullptr, nullptr);
    SendMessageW(g_weatherControls[6], BM_SETCHECK, g_weatherDaily ? BST_CHECKED : BST_UNCHECKED,
                 0);
    for (auto c : {g_weatherControls[0], g_weatherControls[5], g_weatherControls[6]})
      SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    g_design =
        combo(350, 32, 154, 548,
              {L"Chronograph", L"Mission Control", L"Calendar Clock", L"Circles"}, g_clockDesign);
    g_accent =
        combo(351, 32, 194, 174,
              {L"Cobalt accent", L"Magenta accent", L"Amber accent", L"Mint accent", L"Custom…"},
              g_clockAccent);
    g_formatClock =
        combo(352, 308, 194, 272, {L"12-hour clock", L"24-hour clock"}, g_clock24 ? 1 : 0);
    g_customColorButton = CreateWindowW(L"BUTTON", L"Color…", WS_CHILD | BS_OWNERDRAW, 214, 190, 82,
                                        32, h, (HMENU)359, nullptr, nullptr);
    g_seconds = CreateWindowW(L"BUTTON", L"Show seconds", WS_CHILD | BS_AUTOCHECKBOX, 32, 234, 264,
                              30, h, (HMENU)353, nullptr, nullptr);
    g_date = CreateWindowW(L"BUTTON", L"Show date", WS_CHILD | BS_AUTOCHECKBOX, 308, 234, 264, 30,
                           h, (HMENU)354, nullptr, nullptr);
    SendMessageW(g_seconds, BM_SETCHECK, g_clockSeconds ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_date, BM_SETCHECK, g_clockDate ? BST_CHECKED : BST_UNCHECKED, 0);
    g_clockSensorsControl =
        CreateWindowW(L"BUTTON", L"CPU / GPU sensors (Mission)", WS_CHILD | BS_AUTOCHECKBOX, 32,
                      274, 264, 30, h, (HMENU)357, nullptr, nullptr);
    SendMessageW(g_clockSensorsControl, BM_SETCHECK, g_clockSensors ? BST_CHECKED : BST_UNCHECKED,
                 0);
    SendMessageW(g_clockSensorsControl, WM_SETFONT, (WPARAM)g_font, TRUE);
    g_clockZoneControl = combo(358, 308, 274, 272, {}, g_clockZone + 12);
    for (int offset = -12; offset <= 14; offset++) {
      auto label =
          L"Second time: UTC" + std::wstring(offset > 0 ? L"+" : L"") + std::to_wstring(offset);
      SendMessageW(g_clockZoneControl, CB_ADDSTRING, 0, (LPARAM)label.c_str());
    }
    SendMessageW(g_clockZoneControl, CB_SETCURSEL, g_clockZone + 12, 0);
    g_overlay = CreateWindowW(L"BUTTON", L"Show clock and date", WS_CHILD | BS_AUTOCHECKBOX, 32,
                              220, 300, 30, h, (HMENU)355, nullptr, nullptr);
    SendMessageW(g_overlay, BM_SETCHECK, g_wallpaperClock ? BST_CHECKED : BST_UNCHECKED, 0);
    g_overlaySelect = combo(356, 350, 220, 230, {L"Auto text color", L"White text", L"Black text"},
                            g_overlayColor);
    for (auto c : {g_seconds, g_date, g_overlay})
      SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    g_path =
        CreateWindowExW(0, L"EDIT", g_imagePath.empty() ? L"Choose an image…" : g_imagePath.c_str(),
                        WS_CHILD | WS_VISIBLE | ES_READONLY | ES_AUTOHSCROLL, 90, 166, 374, 32, h,
                        (HMENU)101, nullptr, nullptr);
    SendMessageW(g_path, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_path, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(5, 5));
    g_browse = CreateWindowW(L"BUTTON", L"Browse", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 476, 162,
                             104, 40, h, (HMENU)102, nullptr, nullptr);
    CreateWindowW(L"BUTTON", L"Options", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 476, 28, 104, 38, h,
                  (HMENU)106, nullptr, nullptr);
    const wchar_t *modes[] = {L"Fill", L"Fit", L"Center", L"Stretch"};
    for (int i = 0; i < 4; i++)
      CreateWindowW(L"BUTTON", modes[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 32 + i * 137, 256,
                    125, 40, h, (HMENU)(INT_PTR)(201 + i), nullptr, nullptr);
    const wchar_t *cards[] = {L"CPU", L"GPU", L"Memory", L"Power", L"Network", L"Cooling"};
    for (int i = 0; i < 6; i++) {
      int slot = i > 3 ? i - 1 : i;
      int x = 32 + (slot % 3) * 184, y = 148 + (slot / 3) * 64;
      g_cardToggles[i] = CreateWindowW(L"BUTTON", cards[i], WS_CHILD | BS_OWNERDRAW, x, y, 172, 50,
                                       h, (HMENU)(INT_PTR)(ID_CARD_CPU + i), nullptr, nullptr);
      SetWindowLongPtrW(g_cardToggles[i], GWLP_USERDATA, (g_visibleCards.load() & (1u << i)) != 0);
    }
    g_apply = CreateWindowW(L"BUTTON", L"Apply to screen", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 32,
                            316, 548, 48, h, (HMENU)104, nullptr, nullptr);
    g_status = CreateWindowW(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_OWNERDRAW, 32, 384, 548, 54,
                             h, (HMENU)105, nullptr, nullptr);
    g_screenshot = CreateWindowW(L"BUTTON", L"Screenshot", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                 364, 28, 104, 38, h, (HMENU)109, nullptr, nullptr);
    SetTimer(h, ID_TIMER_RECONNECT, 5000, nullptr);
    PostMessageW(h, WM_TIMER, ID_TIMER_RECONNECT, 0);
    updateOperatingModeUi();
    return 0;
  }
  case WM_WEATHER_SEARCH: {
    std::unique_ptr<WeatherSearchResult> result(reinterpret_cast<WeatherSearchResult *>(l));
    g_weatherSearching = false;
    EnableWindow(g_weatherControls[1], TRUE);
    g_weatherResults = std::move(result->locations);
    SendMessageW(g_weatherControls[2], CB_RESETCONTENT, 0, 0);
    for (const auto &city : g_weatherResults)
      SendMessageW(g_weatherControls[2], CB_ADDSTRING, 0, (LPARAM)city.label.c_str());
    postStatus(result->message);
    if (g_operationMode == 4 && !g_weatherResults.empty())
      SendMessageW(g_weatherControls[2], CB_SHOWDROPDOWN, TRUE, 0);
    return 0;
  }
  case WM_COMMAND:
    if (LOWORD(w) == 381) {
      searchWeatherCity();
      return 0;
    }
    if (LOWORD(w) >= 382 && LOWORD(w) <= 386) {
      int id = LOWORD(w);
      if (id <= 384 && HIWORD(w) != CBN_SELCHANGE)
        return 0;
      if (id == 382) {
        int selected = (int)SendMessageW(g_weatherControls[2], CB_GETCURSEL, 0, 0);
        if (selected < 0 || selected >= (int)g_weatherResults.size())
          return 0;
        {
          std::lock_guard<std::mutex> guard(g_weatherMutex);
          g_weatherLocation = g_weatherResults[selected];
        }
        postStatus(L"Selected " + g_weatherResults[selected].label);
      }
      if (id == 383)
        g_weatherFahrenheit = SendMessageW(g_weatherControls[3], CB_GETCURSEL, 0, 0) == 1;
      if (id == 384) {
        int selected = (int)SendMessageW(g_weatherControls[4], CB_GETCURSEL, 0, 0);
        g_weatherRefresh = selected == 2 ? 60 : selected == 1 ? 30 : 15;
      }
      if (id == 385)
        g_weatherHourly = SendMessageW(g_weatherControls[5], BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (id == 386)
        g_weatherDaily = SendMessageW(g_weatherControls[6], BM_GETCHECK, 0, 0) == BST_CHECKED;
      saveSettings();
      g_dashboardRevision++;
      return 0;
    }
    if (LOWORD(w) == 359) {
      if (chooseClockColor(h)) {
        SendMessageW(g_accent, CB_SETCURSEL, 4, 0);
        saveSettings();
        g_dashboardRevision++;
      }
      return 0;
    }
    if (LOWORD(w) == 376 && HIWORD(w) == CBN_SELCHANGE) {
      g_flowDesign = (int)SendMessageW(g_flowControls[6], CB_GETCURSEL, 0, 0);
      saveSettings();
      return 0;
    }
    if (LOWORD(w) >= 370 && LOWORD(w) <= 375) {
      int id = LOWORD(w);
      if (id == 375) {
        g_flowSeed = g_flowSeed.load() + 0x9E3779B9u;
      } else if (HIWORD(w) == CBN_SELCHANGE) {
        int selected = (int)SendMessageW(g_flowControls[id - 370], CB_GETCURSEL, 0, 0);
        if (selected < 0)
          return 0;
        if (id == 370)
          g_flowPalette = selected;
        if (id == 371) {
          const int values[] = {50, 100, 170};
          g_flowSpeed = values[std::clamp(selected, 0, 2)];
        }
        if (id == 372) {
          const int values[] = {450, 900, 1500};
          g_flowDensity = values[std::clamp(selected, 0, 2)];
        }
        if (id == 373)
          g_flowGlow = selected;
        if (id == 374) {
          const int values[] = {5, 10, 15, 20, 30};
          g_flowFps = values[std::clamp(selected, 0, 4)];
        }
      } else
        return 0;
      saveSettings();
      return 0;
    }
    if (LOWORD(w) >= 350 && LOWORD(w) <= 358) {
      int id = LOWORD(w);
      if ((id == 350 || id == 351 || id == 352 || id == 356 || id == 358) &&
          HIWORD(w) != CBN_SELCHANGE)
        return 0;
      if (id == 357)
        g_clockSensors = SendMessageW(g_clockSensorsControl, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (id == 358)
        g_clockZone = (int)SendMessageW(g_clockZoneControl, CB_GETCURSEL, 0, 0) - 12;
      if (id == 350)
        g_clockDesign = (int)SendMessageW(g_design, CB_GETCURSEL, 0, 0);
      if (id == 351) {
        int selected = (int)SendMessageW(g_accent, CB_GETCURSEL, 0, 0);
        if (selected == 4) {
          if (!chooseClockColor(h)) {
            SendMessageW(g_accent, CB_SETCURSEL, g_clockAccent, 0);
            return 0;
          }
        } else
          g_clockAccent = selected;
      }
      if (id == 352)
        g_clock24 = SendMessageW(g_formatClock, CB_GETCURSEL, 0, 0) == 1;
      if (id == 353)
        g_clockSeconds = SendMessageW(g_seconds, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (id == 354)
        g_clockDate = SendMessageW(g_date, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (id == 355)
        g_wallpaperClock = SendMessageW(g_overlay, BM_GETCHECK, 0, 0) == BST_CHECKED;
      if (id == 356)
        g_overlayColor = (int)SendMessageW(g_overlaySelect, CB_GETCURSEL, 0, 0);
      saveSettings();
      g_dashboardRevision++;
      return 0;
    }
    if (LOWORD(w) == 102)
      chooseImage();
    if (LOWORD(w) == 104) {
      requestSelectedMode(h);
    }
    if (LOWORD(w) == 106)
      showOptions();
    if (LOWORD(w) == 109)
      saveCurrentDisplayImage();
    if (LOWORD(w) == ID_WALLPAPER_MODE || LOWORD(w) == ID_TELEMETRY_MODE ||
        LOWORD(w) == ID_CLOCK_MODE || LOWORD(w) == ID_FLOW_MODE || LOWORD(w) == ID_WEATHER_MODE) {
      g_operationMode = LOWORD(w) == ID_WEATHER_MODE     ? 4
                        : LOWORD(w) == ID_FLOW_MODE      ? 3
                        : LOWORD(w) == ID_CLOCK_MODE     ? 2
                        : LOWORD(w) == ID_TELEMETRY_MODE ? 1
                                                         : 0;
      saveSettings();
      updateOperatingModeUi();
    }
    if (LOWORD(w) >= 201 && LOWORD(w) <= 204) {
      g_displayMode = LOWORD(w) - 201;
      saveSettings();
      for (int i = 201; i <= 204; i++)
        InvalidateRect(GetDlgItem(h, i), nullptr, TRUE);
    }
    if (LOWORD(w) >= ID_CARD_CPU && LOWORD(w) <= ID_CARD_COOLING) {
      int index = LOWORD(w) - ID_CARD_CPU;
      uint32_t bit = 1u << index;
      uint32_t cards = g_visibleCards.load();
      cards ^= bit;
      g_visibleCards = cards;
      SetWindowLongPtrW(g_cardToggles[index], GWLP_USERDATA, (cards & bit) != 0);
      InvalidateRect(g_cardToggles[index], nullptr, TRUE);
      saveSettings();
      g_dashboardRevision++;
      return 0;
    }
    return 0;
  case WM_STATUS: {
    std::unique_ptr<std::wstring> s(reinterpret_cast<std::wstring *>(l));
    g_statusText = *s;
    InvalidateRect(g_status, nullptr, TRUE);
    return 0;
  }
  case WM_DRAWITEM: {
    auto *d = (DRAWITEMSTRUCT *)l;
    if (d->CtlID == 105) {
      const std::wstring text = g_displayPresent ? g_statusText : L"Current Mode: None";
      bool success = text.rfind(L"Current Mode: ", 0) == 0 && text != L"Current Mode: None";
      fillRound(d->hDC, d->rcItem, 14, success ? C_SUCCESS_BG : RGB(238, 242, 249));
      HBRUSH dot = CreateSolidBrush(success ? C_SUCCESS : C_ACCENT);
      auto old = SelectObject(d->hDC, dot);
      Ellipse(d->hDC, 18, 20, 30, 32);
      SelectObject(d->hDC, old);
      DeleteObject(dot);
      RECT tr{42, 0, d->rcItem.right - 16, d->rcItem.bottom};
      HFONT statusFont = g_font;
      HFONT smaller{};
      auto oldFont = SelectObject(d->hDC, statusFont);
      SIZE measured{};
      GetTextExtentPoint32W(d->hDC, text.c_str(), (int)text.size(), &measured);
      if (measured.cx > tr.right - tr.left) {
        smaller = makeFont(13);
        statusFont = smaller;
      }
      SelectObject(d->hDC, oldFont);
      drawTextAt(d->hDC, text.c_str(), tr, statusFont, success ? C_SUCCESS : C_MUTED,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      if (smaller)
        DeleteObject(smaller);
      return TRUE;
    }
    drawButton(d);
    return TRUE;
  }
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT c;
    GetClientRect(h, &c);
    HBRUSH bg = CreateSolidBrush(C_BG);
    FillRect(dc, &c, bg);
    DeleteObject(bg);
    DrawIconEx(dc, 32, 24, g_icon, 44, 44, 0, nullptr, DI_NORMAL);
    RECT title{90, 22, 354, 50};
    HFONT header = makeFont(22, FW_SEMIBOLD);
    drawTextAt(dc, L"Neutron Screen Magic", title, header, C_TEXT);
    DeleteObject(header);
    RECT sub{90, 49, 354, 72};
    drawTextAt(dc, L"XYZ Neutron X Pro Display Control", sub, g_fontSmall, C_MUTED);
    if (g_operationMode == 0) {
      RECT card{24, 142, 588, 218};
      fillRound(dc, card, 18, C_CARD, C_BORDER);
      RECT il{42, 157, 78, 202};
      drawTextAt(dc, L"✦", il, g_fontTitle, C_ACCENT, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    EndPaint(h, &ps);
    return 0;
  }
  case WM_CTLCOLOREDIT: {
    SetBkColor((HDC)w, C_CARD);
    SetTextColor((HDC)w, C_TEXT);
    return (LRESULT)GetStockObject(WHITE_BRUSH);
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_APPLIED:
    if (g_exitAfterApply) {
      requestAction(h, PendingAction::Exit);
    }
    return 0;
  case WM_TELEMETRY_STOPPED:
    g_telemetryPaused = false;
    updateOperatingModeUi();
    return 0;
  case WM_TIMER:
    if (w == transitionTimer) {
      runPendingAction(h);
      return 0;
    }
    if (pendingAction != PendingAction::None)
      return 0;
    if (w == ID_TIMER_RECONNECT)
      refreshDisplayPresence();
    if (w == ID_TIMER_RECONNECT && g_autoReconnect && g_shouldMaintain && !g_busy) {
      bool lost = !g_dev;
      if (g_dev) {
        int cfg = 0;
        lost = libusb_get_configuration(g_dev, &cfg) == LIBUSB_ERROR_NO_DEVICE;
      }
      if (lost) {
        if (g_worker.joinable())
          g_worker.join();
        g_busy = true;
        g_worker = std::thread([] {
          std::vector<uint8_t> frame;
          {
            std::lock_guard<std::mutex> guard(g_frameMutex);
            frame = g_lastFrameJpeg;
          }
          closeDisplay();
          g_shouldMaintain = deliverFrame(frame);
          g_busy = false;
        });
      }
    }
    return 0;
  case WM_SIZE:
    if (w == SIZE_MINIMIZED && g_closeToTray) {
      addTrayIcon();
      ShowWindow(h, SW_HIDE);
    }
    return 0;
  case WM_TRAY:
    if (l == WM_LBUTTONUP || l == WM_LBUTTONDBLCLK) {
      showMain();
      return 0;
    }
    if (l == WM_RBUTTONUP) {
      POINT p;
      GetCursorPos(&p);
      HMENU menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING, 401, L"Open Neutron Screen Magic");
      AppendMenuW(menu, MF_STRING, 402,
                  g_operationMode == 4   ? (g_weatherRunning ? L"Stop weather" : L"Start weather")
                  : g_operationMode == 3 ? (g_flowRunning ? L"Stop animation" : L"Start animation")
                  : g_operationMode == 2 ? L"Apply clock"
                  : g_operationMode == 0
                      ? L"Apply wallpaper"
                      : (g_telemetryRunning ? L"Stop telemetry" : L"Start telemetry"));
      if (g_telemetryRunning)
        AppendMenuW(menu, MF_STRING, 405,
                    g_telemetryPaused ? L"Resume telemetry" : L"Pause telemetry");
      AppendMenuW(menu, MF_STRING, 406, L"Save current display image…");
      AppendMenuW(menu, MF_STRING, 403, L"Options…");
      AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
      AppendMenuW(menu, MF_STRING, 404, L"Exit");
      SetForegroundWindow(h);
      int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, h, nullptr);
      DestroyMenu(menu);
      if (cmd == 401)
        showMain();
      else if (cmd == 402) {
        requestSelectedMode(h);
      } else if (cmd == 403)
        showOptions();
      else if (cmd == 405)
        toggleTelemetryPause();
      else if (cmd == 406)
        saveCurrentDisplayImage();
      else if (cmd == 404) {
        requestAction(h, PendingAction::Exit);
      }
      return 0;
    }
    break;
  case WM_SYSCOMMAND:
    if ((w & 0xFFF0) == ID_SYSTEM_EXIT) {
      requestAction(h, PendingAction::Exit);
      return 0;
    }
    break;
  case WM_CLOSE:
    if (g_xMinimizes) {
      ShowWindow(h, SW_MINIMIZE);
    } else {
      requestAction(h, PendingAction::Exit);
    }
    return 0;
  case WM_DESTROY:
    KillTimer(h, ID_TIMER_RECONNECT);
    removeTrayIcon();
    g_weatherSearchStop = true;
    cancelWeatherHttp(g_weatherSearchHttp);
    if (g_weatherSearchThread.joinable())
      g_weatherSearchThread.join();
    MSG pending;
    while (PeekMessageW(&pending, h, WM_WEATHER_SEARCH, WM_WEATHER_SEARCH, PM_REMOVE))
      delete reinterpret_cast<WeatherSearchResult *>(pending.lParam);
    g_stopTelemetry = true;
    cancelWeatherHttp(g_weatherForecastHttp);
    if (g_worker.joinable())
      g_worker.join();
    stopTelemetryHelper();
    closeDisplay();
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
} // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int show) {
  HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\NeutronScreenMagic.Instance");
  if (!instance)
    return 1;
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    for (int retry = 0; retry < 40; ++retry) {
      if (HWND window = FindWindowW(L"NeutronScreenMagicWindow", nullptr)) {
        ShowWindowAsync(window, SW_RESTORE);
        SetForegroundWindow(window);
        break;
      }
      Sleep(50);
    }
    CloseHandle(instance);
    return 0;
  }
  loadSettings();
  g_font = makeFont(16);
  g_fontMedium = makeFont(16, FW_SEMIBOLD);
  g_fontTitle = makeFont(25, FW_SEMIBOLD);
  g_fontSmall = makeFont(13, FW_SEMIBOLD);
  INITCOMMONCONTROLSEX ic{sizeof(ic), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&ic);
  g_icon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_NEUTRON), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
  WNDCLASSEXW wc{sizeof(wc)};
  wc.lpfnWndProc = wndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = nullptr;
  wc.lpszClassName = L"NeutronScreenMagicWindow";
  wc.hIcon = g_icon;
  wc.hIconSm = g_icon;
  RegisterClassExW(&wc);
  bool startup = wcsstr(GetCommandLineW(), L"--startup") != nullptr;
  bool restore = g_restoreLastState && g_lastActiveState != 0 &&
                 (g_lastActiveState >= 2 || !g_imagePath.empty());
  if (restore)
    g_operationMode = g_lastActiveState - 1;
  g_main = CreateWindowExW(0, wc.lpszClassName, MAGIC_WINDOW_TITLE,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT,
                           CW_USEDEFAULT, 628, 530, nullptr, nullptr, inst, nullptr);
  if (startup && (g_startMinimized || (restore && g_lastActiveState == 1 && g_exitAfterApply))) {
    ShowWindow(g_main, SW_SHOWMINIMIZED);
  } else
    ShowWindow(g_main, show);
  UpdateWindow(g_main);
  if (restore)
    PostMessageW(g_main, WM_COMMAND, MAKEWPARAM(104, BN_CLICKED), 0);
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  DeleteObject(g_font);
  DeleteObject(g_fontMedium);
  DeleteObject(g_fontTitle);
  DeleteObject(g_fontSmall);
  CloseHandle(instance);
  return 0;
}
