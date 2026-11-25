bool freshTelemetry(const std::wstring &path) {
  if (!g_helperProcess || WaitForSingleObject(g_helperProcess, 0) != WAIT_TIMEOUT)
    return false;
  wchar_t stamp[32]{};
  GetPrivateProfileStringW(L"Telemetry", L"Updated", L"", stamp, 32, path.c_str());
  auto age = std::time(nullptr) - _wtoi64(stamp);
  return age >= 0 && age <= 10;
}
std::map<std::wstring, double> readTelemetry(const std::wstring &path) {
  const wchar_t *keys[] = {L"CpuTemperature", L"CpuLoad",    L"CpuPower",    L"CpuFan",
                           L"GpuTemperature", L"GpuLoad",    L"GpuPower",    L"GpuFan",
                           L"MemoryLoad",     L"MemoryUsed", L"StorageLoad", L"NetworkDownload",
                           L"NetworkUpload"};
  std::map<std::wstring, double> values;
  if (!freshTelemetry(path))
    return values;
  for (const auto *key : keys) {
    wchar_t value[64]{};
    GetPrivateProfileStringW(L"Telemetry", key, L"", value, 64, path.c_str());
    if (*value) {
      wchar_t *end{};
      double parsed = wcstod(value, &end);
      if (end != value && !*end && std::isfinite(parsed))
        values[key] = parsed;
    }
  }
  return values;
}

struct TelemetryFan {
  std::wstring name;
  double rpm{};
};

std::vector<TelemetryFan> readTelemetryFans(const std::wstring &path) {
  int count =
          std::clamp((int)GetPrivateProfileIntW(L"Telemetry", L"FanCount", 0, path.c_str()), 0, 64),
      active = 0;
  std::vector<TelemetryFan> fans;
  for (int i = 1; i <= count; i++) {
    auto number = std::to_wstring(i);
    auto nameKey = L"Fan" + number + L"Name", rpmKey = L"Fan" + number + L"Rpm";
    wchar_t name[256]{}, rpm[64]{};
    GetPrivateProfileStringW(L"Telemetry", nameKey.c_str(), L"", name, 256, path.c_str());
    GetPrivateProfileStringW(L"Telemetry", rpmKey.c_str(), L"", rpm, 64, path.c_str());
    if (*name) {
      wchar_t *end{};
      double value = wcstod(rpm, &end);
      value = end != rpm ? value : 0.0;
      if (value > 0.5)
        active++;
      if (g_showZeroRpm || value > 0.5)
        fans.push_back({name, value});
    }
  }
  g_detectedFanCount = count;
  g_activeFanCount = active;
  return fans;
}

std::wstring metric(const std::map<std::wstring, double> &values, const wchar_t *key,
                    const wchar_t *suffix, int decimals = 0) {
  auto it = values.find(key);
  if (it == values.end())
    return L"—";
  wchar_t out[80]{};
  if (decimals)
    swprintf_s(out, L"%.*f%s", decimals, it->second, suffix);
  else
    swprintf_s(out, L"%.0f%s", it->second, suffix);
  return out;
}

std::wstring rateMetric(const std::map<std::wstring, double> &values, const wchar_t *key) {
  auto it = values.find(key);
  if (it == values.end())
    return L"—";
  double v = it->second;
  const wchar_t *unit = L"B/s";
  if (v >= 1048576) {
    v /= 1048576;
    unit = L"MB/s";
  } else if (v >= 1024) {
    v /= 1024;
    unit = L"KB/s";
  }
  wchar_t out[80]{};
  swprintf_s(out, L"%.1f %s", v, unit);
  return out;
}

void dashboardText(HDC dc, const std::wstring &text, RECT r, HFONT font, COLORREF color,
                   UINT flags = DT_LEFT | DT_VCENTER | DT_SINGLELINE) {
  auto old = SelectObject(dc, font);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, color);
  DrawTextW(dc, text.c_str(), -1, &r, flags);
  SelectObject(dc, old);
}

std::vector<uint8_t> composeTelemetryJpeg(const std::map<std::wstring, double> &values,
                                          const std::vector<TelemetryFan> &fans, bool fresh) {
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = g_width;
  bi.bmiHeader.biHeight = -g_height;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  void *pixels{};
  HDC dc = CreateCompatibleDC(nullptr);
  HBITMAP bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pixels, nullptr, 0);
  if (!dc || !bitmap || !pixels) {
    if (bitmap)
      DeleteObject(bitmap);
    if (dc)
      DeleteDC(dc);
    return {};
  }
  auto oldBitmap = SelectObject(dc, bitmap);
  RECT full{0, 0, g_width, g_height};
  HBRUSH black = CreateSolidBrush(RGB(0, 0, 0));
  FillRect(dc, &full, black);
  DeleteObject(black);
  HFONT fanPowerFont = makeFont(42, FW_SEMIBOLD);
  HFONT brand = makeFont(38, FW_SEMIBOLD), clockFont = makeFont(72, FW_SEMIBOLD),
        dateFont = makeFont(34, FW_SEMIBOLD), labelFont = makeFont(23, FW_SEMIBOLD),
        valueFont = makeFont(42, FW_SEMIBOLD), smallFont = makeFont(20, FW_NORMAL);
  const COLORREF white = RGB(245, 247, 252), muted = RGB(145, 154, 172), blue = RGB(72, 132, 255),
                 pink = RGB(255, 64, 137), orange = RGB(255, 171, 64), card = RGB(17, 20, 27),
                 line = RGB(43, 49, 61);
  SYSTEMTIME now{};
  GetLocalTime(&now);
  wchar_t time[32]{}, date[96]{}, day[64]{};
  GetTimeFormatW(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &now, nullptr, time, 32);
  GetDateFormatW(LOCALE_USER_DEFAULT, 0, &now, L"dddd", day, 64);
  CharUpperBuffW(day, (DWORD)wcslen(day));
  GetDateFormatW(LOCALE_USER_DEFAULT, 0, &now, L"d MMMM yyyy", date, 96);
  CharUpperBuffW(date, (DWORD)wcslen(date));
  RECT dayRect{24, 34, g_width - 24, 90};
  dashboardText(dc, day, dayRect, brand, blue, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  RECT dateRect{24, 94, g_width - 24, 152};
  dashboardText(dc, date, dateRect, dateFont, white, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  RECT timeRect{24, 154, g_width - 24, 240};
  dashboardText(dc, time, timeRect, clockFont, white, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
  auto cardBlock = [&](int y, const wchar_t *title, COLORREF accent, const std::wstring &a,
                       const wchar_t *al, const std::wstring &b, const wchar_t *bl,
                       const std::wstring &c = L"", const wchar_t *cl = L"",
                       const std::wstring &power = L"") {
    int height = power.empty() ? 225 : 275;
    RECT box{20, y, g_width - 20, y + height};
    fillRound(dc, box, 22, card, line);
    RECT bar{20, y, 28, y + height};
    HBRUSH brush = CreateSolidBrush(accent);
    FillRect(dc, &bar, brush);
    DeleteObject(brush);
    RECT titleRect{48, y + 18, g_width - 42, y + 54};
    dashboardText(dc, title, titleRect, labelFont, accent);
    RECT aVal{48, y + 62, 210, y + 126};
    dashboardText(dc, a, aVal, valueFont, white);
    RECT aLab{50, y + 120, 210, y + 154};
    dashboardText(dc, al, aLab, smallFont, muted);
    RECT bVal{232, y + 62, g_width - 42, y + 126};
    dashboardText(dc, b, bVal, valueFont, white, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    RECT bLab{232, y + 120, g_width - 42, y + 154};
    dashboardText(dc, bl, bLab, smallFont, muted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    if (!c.empty()) {
      RECT divider{48, y + 171, g_width - 42, y + 172};
      HBRUSH lb = CreateSolidBrush(line);
      FillRect(dc, &divider, lb);
      DeleteObject(lb);
      if (!power.empty()) {
        RECT fl{48, y + 237, 235, y + 263}, fv{48, y + 178, 245, y + 237},
            pl{240, y + 237, g_width - 42, y + 263}, pv{240, y + 178, g_width - 42, y + 237};
        dashboardText(dc, L"FAN", fl, smallFont, muted);
        dashboardText(dc, c, fv, fanPowerFont, white);
        dashboardText(dc, L"POWER", pl, smallFont, muted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        dashboardText(dc, power, pv, fanPowerFont, white, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        return;
      }
      RECT cLab{50, y + 181, 220, y + 220};
      dashboardText(dc, cl, cLab, smallFont, muted);
      RECT cVal{220, y + 178, g_width - 42, y + 222};
      dashboardText(dc, c, cVal, labelFont, white, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
  };
  auto compactBlock = [&](int y, const wchar_t *title, COLORREF accent, const std::wstring &a,
                          const wchar_t *al, const std::wstring &b, const wchar_t *bl) {
    RECT box{20, y, g_width - 20, y + 190};
    fillRound(dc, box, 22, card, line);
    RECT bar{20, y, 28, y + 190};
    HBRUSH brush = CreateSolidBrush(accent);
    FillRect(dc, &bar, brush);
    DeleteObject(brush);
    RECT titleRect{48, y + 18, g_width - 42, y + 54};
    dashboardText(dc, title, titleRect, labelFont, accent);
    auto rate = [&](const std::wstring &text, int left, int right) {
      auto space = text.find(L' ');
      auto number = text.substr(0, space),
           unit = space == std::wstring::npos ? std::wstring() : text.substr(space + 1);
      RECT nr{left, y + 62, right, y + 119};
      dashboardText(dc, number, nr, valueFont, white);
      RECT ur{left, y + 115, right, y + 140};
      dashboardText(dc, unit, ur, smallFont, white);
    };
    rate(a, 48, 220);
    RECT aLab{50, y + 145, 220, y + 180};
    dashboardText(dc, al, aLab, smallFont, muted);
    rate(b, 240, g_width - 42);
    RECT bLab{240, y + 145, g_width - 42, y + 180};
    dashboardText(dc, bl, bLab, smallFont, muted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
  };
  uint32_t visible = g_visibleCards.load();
  int y = 250;
  auto advance = [&](int height) { y += height + 20; };
  if (visible & CARD_CPU) {
    cardBlock(y, L"CPU", blue, metric(values, L"CpuTemperature", L" °C"), L"TEMPERATURE",
              metric(values, L"CpuLoad", L"%"), L"LOAD", metric(values, L"CpuFan", L" RPM"), L"FAN",
              metric(values, L"CpuPower", L" W", 1));
    advance(275);
  }
  if (visible & CARD_GPU) {
    cardBlock(y, L"GPU", pink, metric(values, L"GpuTemperature", L" °C"), L"TEMPERATURE",
              metric(values, L"GpuLoad", L"%"), L"LOAD", metric(values, L"GpuFan", L" RPM"), L"FAN",
              metric(values, L"GpuPower", L" W", 1));
    advance(275);
  }
  if (visible & CARD_MEMORY) {
    cardBlock(y, L"MEMORY", orange, metric(values, L"MemoryLoad", L"%"), L"USED",
              metric(values, L"MemoryUsed", L" GB", 1), L"ALLOCATED",
              metric(values, L"StorageLoad", L"%"), L"DISK ACTIVITY");
    advance(225);
  }
  if (visible & CARD_NETWORK) {
    compactBlock(y, L"NETWORK", pink, rateMetric(values, L"NetworkDownload"), L"DOWNLOAD",
                 rateMetric(values, L"NetworkUpload"), L"UPLOAD");
    advance(190);
  }
  if (visible & CARD_COOLING) {
    int bottom = 1900;
    RECT cooling{20, y, g_width - 20, bottom};
    fillRound(dc, cooling, 22, card, line);
    RECT coolingBar{20, y, 28, bottom};
    HBRUSH coolingBrush = CreateSolidBrush(orange);
    FillRect(dc, &coolingBar, coolingBrush);
    DeleteObject(coolingBrush);
    RECT coolingTitle{48, y + 16, 300, y + 60};
    dashboardText(dc, L"COOLING", coolingTitle, labelFont, orange);
    size_t fanRows = (size_t)std::clamp((bottom - y - 90) / 128, 1, 4);
    size_t pages = std::max<size_t>(1, (fans.size() + fanRows - 1) / fanRows);
    size_t page = pages > 1 ? (GetTickCount64() / 1000 / g_fanPageSeconds) % pages : 0;
    if (pages > 1) {
      std::wstring pageText = std::to_wstring(page + 1) + L" / " + std::to_wstring(pages);
      RECT pageRect{300, y + 16, g_width - 42, y + 60};
      dashboardText(dc, pageText, pageRect, smallFont, muted,
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
    if (fans.empty()) {
      RECT empty{48, y + 100, g_width - 42, std::min(bottom - 30, y + 240)};
      dashboardText(dc,
                    !fresh          ? L"Fan readings unavailable"
                    : g_showZeroRpm ? L"No additional cooling fans detected"
                                    : L"No active additional fans",
                    empty, labelFont, muted, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
    } else
      for (size_t row = 0; row < fanRows; row++) {
        size_t index = page * fanRows + row;
        if (index >= fans.size())
          break;
        int top = y + 80 + (int)row * 128;
        if (row) {
          RECT divider{48, top - 8, g_width - 42, top - 7};
          HBRUSH lb = CreateSolidBrush(line);
          FillRect(dc, &divider, lb);
          DeleteObject(lb);
        }
        auto fullName = fans[index].name;
        auto separator = fullName.rfind(L" — ");
        std::wstring fanLabel = separator == std::wstring::npos
                                    ? L"Fan " + std::to_wstring(index + 1)
                                    : fullName.substr(separator + 3);
        std::wstring hardware =
            separator == std::wstring::npos ? fullName : fullName.substr(0, separator);
        RECT label{48, top, 235, top + 34}, name{48, top + 36, 235, top + 108};
        dashboardText(dc, fanLabel, label, labelFont, white,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        dashboardText(dc, hardware, name, smallFont, muted,
                      DT_LEFT | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
        wchar_t rpm[48]{};
        swprintf_s(rpm, L"%.0f", fans[index].rpm);
        RECT value{240, top - 9, g_width - 42, top + 43},
            unit{240, top + 43, g_width - 42, top + 69};
        dashboardText(dc, rpm, value, valueFont, white, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        dashboardText(dc, L"RPM", unit, smallFont, muted, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
      }
  }
  std::vector<uint8_t> rgb(size_t(g_width) * g_height * 3);
  auto *bgra = (uint8_t *)pixels;
  for (size_t i = 0; i < size_t(g_width) * g_height; i++) {
    rgb[i * 3] = bgra[i * 4 + 2];
    rgb[i * 3 + 1] = bgra[i * 4 + 1];
    rgb[i * 3 + 2] = bgra[i * 4];
  }
  std::vector<uint8_t> jpg;
  auto cb = [](void *c, void *d, int n) {
    auto *v = (std::vector<uint8_t> *)c;
    auto *b = (uint8_t *)d;
    v->insert(v->end(), b, b + n);
  };
  stbi_write_jpg_to_func(cb, &jpg, g_width, g_height, 3, rgb.data(), 90);
  DeleteObject(fanPowerFont);
  DeleteObject(brand);
  DeleteObject(clockFont);
  DeleteObject(dateFont);
  DeleteObject(labelFont);
  DeleteObject(valueFont);
  DeleteObject(smallFont);
  SelectObject(dc, oldBitmap);
  DeleteObject(bitmap);
  DeleteDC(dc);
  return jpg;
}

std::wstring telemetryFilePath() {
  wchar_t temp[MAX_PATH]{};
  GetTempPathW(MAX_PATH, temp);
  return (std::filesystem::path(temp) /
          (L"NeutronScreenMagic-" + std::to_wstring(GetCurrentProcessId()) + L".ini"))
      .wstring();
}

bool pawnIoInstalled() {
  const wchar_t *path = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\PawnIO";
  HKEY key{};
  if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WOW64_64KEY, &key) ==
      ERROR_SUCCESS) {
    RegCloseKey(key);
    return true;
  }
  if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ | KEY_WOW64_32KEY, &key) ==
      ERROR_SUCCESS) {
    RegCloseKey(key);
    return true;
  }
  return false;
}

void openPawnIoDownload() {
  ShellExecuteW(g_main, L"open", L"https://pawnio.eu/", nullptr, nullptr, SW_SHOWNORMAL);
  postStatus(L"PawnIO download page opened. Install it, then return here to start telemetry.");
}

bool startTelemetryHelper(const std::wstring &output, std::wstring &error) {
  auto helper = (std::filesystem::path(directoryOfExe()) / L"NeutronTelemetryHelper.exe").wstring();
  if (!std::filesystem::exists(helper)) {
    error = L"NeutronTelemetryHelper.exe is missing beside the main application.";
    return false;
  }
  DeleteFileW((output + L".stop").c_str());
  std::wstring parameters = L"\"" + output + L"\" " + std::to_wstring(GetCurrentProcessId()),
               directory = directoryOfExe();
  SHELLEXECUTEINFOW shell{sizeof(shell)};
  shell.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
  shell.hwnd = g_main;
  shell.lpVerb = L"runas";
  shell.lpFile = helper.c_str();
  shell.lpParameters = parameters.c_str();
  shell.lpDirectory = directory.c_str();
  shell.nShow = SW_HIDE;
  if (!ShellExecuteExW(&shell) || !shell.hProcess) {
    error = GetLastError() == ERROR_CANCELLED
                ? L"Telemetry requires administrator permission to read hardware sensors."
                : L"Could not start the LibreHardwareMonitor sensor helper.";
    return false;
  }
  g_helperProcess = shell.hProcess;
  return true;
}

void stopTelemetryHelper() {
  auto output = telemetryFilePath(), stop = output + L".stop";
  if (g_helperProcess) {
    HANDLE signal = CreateFileW(stop.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (signal != INVALID_HANDLE_VALUE)
      CloseHandle(signal);
    if (WaitForSingleObject(g_helperProcess, 10000) == WAIT_TIMEOUT) {
      TerminateProcess(g_helperProcess, 0);
      WaitForSingleObject(g_helperProcess, 2000);
    }
    CloseHandle(g_helperProcess);
    g_helperProcess = nullptr;
  }
  DeleteFileW(output.c_str());
  DeleteFileW((output + L".error").c_str());
  DeleteFileW(stop.c_str());
  DeleteFileW((output + L".tmp").c_str());
}

void closeDisplay();

void telemetryWorker() {
  g_telemetryRunning = true;
  std::wstring error, output = telemetryFilePath();
  DeleteFileW(output.c_str());
  postStatus(L"Starting LibreHardwareMonitor sensors…");
  if (!startTelemetryHelper(output, error)) {
    postStatus(error);
    g_telemetryRunning = false;
    g_busy = false;
    PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
    return;
  }
  for (int i = 0; i < 20 && !g_stopTelemetry && !std::filesystem::exists(output); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
  if (g_stopTelemetry) {
    stopTelemetryHelper();
    g_telemetryRunning = false;
    g_busy = false;
    PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
    return;
  }
  postStatus(L"Opening display for live telemetry…");
  if (!awaitDisplay(error)) {
    postStatus(error);
    stopTelemetryHelper();
    g_telemetryRunning = false;
    g_busy = false;
    PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
    return;
  }
  rememberMode(2);
  while (!g_stopTelemetry) {
    if (g_telemetryPaused) {
      postStatus(L"Telemetry paused. The final dashboard frame remains on screen.");
      while (g_telemetryPaused && !g_stopTelemetry)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      if (g_stopTelemetry)
        break;
    }
    auto revision = g_dashboardRevision.load();
    bool fresh = freshTelemetry(output);
    auto values = readTelemetry(output);
    auto fans = fresh ? readTelemetryFans(output) : std::vector<TelemetryFan>{};
    if (!deliverFrame(composeTelemetryJpeg(values, fans, fresh)))
      break;
    postStatus(fresh ? L"Current Mode: Telemetry"
                     : L"Current Mode: Telemetry (sensors unavailable)");
    for (int i = 0;
         i < g_refreshSeconds * 10 && !g_stopTelemetry && g_dashboardRevision.load() == revision;
         i++)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  closeDisplay();
  stopTelemetryHelper();
  g_telemetryRunning = false;
  g_busy = false;
  postStatus(L"Telemetry stopped. The final dashboard frame remains on screen.");
  PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
}
