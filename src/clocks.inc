// Clock rendering uses Windows GDI and the existing JPEG encoder.
std::vector<uint8_t> composeClockFrame(const std::vector<uint8_t> &wallpaper, int design,
                                       bool overlay) {
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = g_width;
  bi.bmiHeader.biHeight = -g_height;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC dc = CreateCompatibleDC(nullptr);
  void *bits{};
  HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dc || !bm || !bits) {
    if (bm)
      DeleteObject(bm);
    if (dc)
      DeleteDC(dc);
    return {};
  }
  auto previous = SelectObject(dc, bm);
  memset(bits, 0, size_t(g_width) * g_height * 4);
  if (overlay) {
    int w{}, h{}, c{};
    auto *image = stbi_load_from_memory(wallpaper.data(), (int)wallpaper.size(), &w, &h, &c, 3);
    if (image) {
      auto *p = (uint8_t *)bits;
      for (int y = 0; y < std::min(h, g_height); y++)
        for (int x = 0; x < std::min(w, g_width); x++) {
          size_t i = size_t(y) * w + x, j = size_t(y) * g_width + x;
          p[j * 4] = image[i * 3 + 2];
          p[j * 4 + 1] = image[i * 3 + 1];
          p[j * 4 + 2] = image[i * 3];
        }
      stbi_image_free(image);
    }
  }
  SYSTEMTIME t{};
  GetLocalTime(&t);
  wchar_t date[128]{}, time[64]{}, hour[16]{}, minute[16]{};
  GetDateFormatW(LOCALE_USER_DEFAULT, DATE_LONGDATE, &t, nullptr, date, 128);
  int hr = g_clock24 ? t.wHour : (t.wHour % 12 ? t.wHour % 12 : 12);
  swprintf_s(hour, L"%02d", hr);
  swprintf_s(minute, L"%02d", t.wMinute);
  swprintf_s(time, g_clockSeconds ? L"%02d:%02d:%02d" : L"%02d:%02d", hr, t.wMinute, t.wSecond);
  std::wstring timeText = time;
  if (!g_clock24)
    timeText += t.wHour < 12 ? L" AM" : L" PM";
  const COLORREF accents[] = {RGB(72, 132, 255), RGB(255, 64, 137), RGB(255, 171, 64),
                              RGB(76, 220, 180)};
  COLORREF accent = g_clockAccent == 4 ? g_clockCustomColor.load()
                                       : accents[std::clamp(g_clockAccent.load(), 0, 3)],
           fg = RGB(245, 247, 252);
  if (overlay) {
    double light = 0;
    size_t count = 0;
    auto *p = (uint8_t *)bits;
    for (int y = 82; y < 222 && y < g_height; y += 4)
      for (int x = 24; x < g_width - 24; x += 4) {
        size_t i = (size_t(y) * g_width + x) * 4;
        light += .2126 * p[i + 2] + .7152 * p[i + 1] + .0722 * p[i];
        count++;
      }
    fg = g_overlayColor == 1   ? RGB(255, 255, 255)
         : g_overlayColor == 2 ? RGB(0, 0, 0)
                               : (count && light / count > 145 ? RGB(0, 0, 0) : RGB(255, 255, 255));
  }
  auto text = [&](const std::wstring &value, int top, int bottom, int size, COLORREF color,
                  int weight = FW_SEMIBOLD) {
    HFONT f = makeFont(size, weight);
    RECT r{24, top, g_width - 24, bottom};
    if (overlay) {
      RECT shadow = r;
      OffsetRect(&shadow, 2, 2);
      dashboardText(dc, value, shadow, f, color == RGB(0, 0, 0) ? RGB(255, 255, 255) : RGB(0, 0, 0),
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    dashboardText(dc, value, r, f, color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(f);
  };
  if (overlay) {
    text(timeText, 82, 176, g_clockSeconds ? 58 : 72, fg);
    if (g_clockDate)
      text(date, 172, 222, 23, fg, FW_NORMAL);
  } else {
    neutron_clock::Snapshot snap;
    snap.year = t.wYear;
    snap.month = t.wMonth;
    snap.day = t.wDay;
    snap.hour = t.wHour;
    snap.minute = t.wMinute;
    snap.second = t.wSecond;
    snap.uptime = GetTickCount64() / 1000;
    SYSTEMTIME utc{};
    GetSystemTime(&utc);
    snap.utcHour = utc.wHour;
    snap.utcMinute = utc.wMinute;
    MEMORYSTATUSEX memory{sizeof(memory)};
    if (GlobalMemoryStatusEx(&memory))
      snap.memory = memory.dwMemoryLoad;
    if (g_clockSensors && design == 1) {
      auto values = readTelemetry(telemetryFilePath());
      if (values.count(L"CpuTemperature"))
        snap.cpu = values[L"CpuTemperature"];
      if (values.count(L"GpuTemperature"))
        snap.gpu = values[L"GpuTemperature"];
    }
    neutron_clock::Config config;
    config.design = design;
    config.accent = (GetRValue(accent) << 16) | (GetGValue(accent) << 8) | GetBValue(accent);
    config.format24 = g_clock24;
    config.seconds = g_clockSeconds;
    config.date = g_clockDate;
    config.sensors = g_clockSensors;
    config.zoneOffset = g_clockZone;
    auto scene = neutron_clock::layout(snap, config);
    SetBkMode(dc, TRANSPARENT);
    for (const auto &item : scene) {
      COLORREF c = RGB((item.color >> 16) & 255, (item.color >> 8) & 255, item.color & 255);
      float sx = g_width / 462.f, sy = g_height / 1920.f;
      if (item.type == 0) {
        RECT rect{int(item.x * sx), int(item.y * sy), int((item.x + item.w) * sx),
                  int((item.y + item.h) * sy)};
        int size = int(item.size * sx);
        HFONT font{};
        auto oldFont = GetCurrentObject(dc, OBJ_FONT);
        while (size > 12) {
          font = makeFont(size, FW_SEMIBOLD);
          SelectObject(dc, font);
          SIZE measured{};
          GetTextExtentPoint32W(dc, item.text.c_str(), (int)item.text.size(), &measured);
          if (measured.cx <= rect.right - rect.left)
            break;
          SelectObject(dc, oldFont);
          DeleteObject(font);
          font = nullptr;
          size--;
        }
        if (!font) {
          font = makeFont(size, FW_SEMIBOLD);
          SelectObject(dc, font);
        }
        dashboardText(dc, item.text, rect, font, c, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, oldFont);
        DeleteObject(font);
      } else if (item.type == 1) {
        HPEN pen = CreatePen(PS_SOLID, std::max(1, int(item.size * sx)), c);
        auto old = SelectObject(dc, pen);
        MoveToEx(dc, int(item.x * sx), int(item.y * sy), nullptr);
        LineTo(dc, int(item.w * sx), int(item.h * sy));
        SelectObject(dc, old);
        DeleteObject(pen);
      } else {
        RECT rect{int(item.x * sx), int(item.y * sy), int((item.x + item.w) * sx),
                  int((item.y + item.h) * sy)};
        HBRUSH brush = CreateSolidBrush(c);
        FillRect(dc, &rect, brush);
        DeleteObject(brush);
      }
    }
  }
  std::vector<uint8_t> rgb(size_t(g_width) * g_height * 3);
  auto *p = (uint8_t *)bits;
  for (size_t i = 0; i < size_t(g_width) * g_height; i++) {
    rgb[i * 3] = p[i * 4 + 2];
    rgb[i * 3 + 1] = p[i * 4 + 1];
    rgb[i * 3 + 2] = p[i * 4];
  }
  std::vector<uint8_t> jpg;
  auto cb = [](void *c, void *d, int n) {
    auto *v = (std::vector<uint8_t> *)c;
    auto *b = (uint8_t *)d;
    v->insert(v->end(), b, b + n);
  };
  stbi_write_jpg_to_func(cb, &jpg, g_width, g_height, 3, rgb.data(), 90);
  SelectObject(dc, previous);
  DeleteObject(bm);
  DeleteDC(dc);
  return jpg;
}

void clockWorker(bool overlay, std::wstring image, int imageMode) {
  auto base = overlay ? composeJpeg(image, imageMode) : std::vector<uint8_t>{};
  if (overlay && base.empty()) {
    postStatus(L"Could not load the wallpaper.");
    g_busy = false;
    return;
  }
  std::wstring error;
  closeDisplay();
  if (!awaitDisplay(error)) {
    postStatus(error);
    g_busy = false;
    return;
  }
  g_clockRunning = true;
  rememberMode(overlay ? 1 : 3);
  long long previous = -1;
  uint64_t revision = ~0ull, sensorTick = ~0ull;
  bool sensorAttempted = false;
  while (!g_stopTelemetry) {
    bool wantsSensors = !overlay && g_clockDesign == 1 && g_clockSensors;
    if (!wantsSensors && g_helperProcess) {
      stopTelemetryHelper();
      sensorAttempted = false;
    }
    if (!wantsSensors)
      sensorAttempted = false;
    if (wantsSensors && !g_helperProcess && !sensorAttempted) {
      sensorAttempted = true;
      DeleteFileW(telemetryFilePath().c_str());
      if (!pawnIoInstalled())
        postStatus(L"Clock sensors need PawnIO. Download it from Telemetry mode.");
      else if (!startTelemetryHelper(telemetryFilePath(), error))
        postStatus(error);
    }
    SYSTEMTIME t{};
    GetLocalTime(&t);
    long long key =
        (t.wDay * 86400 + t.wHour * 3600 + t.wMinute * 60 + (g_clockSeconds ? t.wSecond : 0));
    auto current = g_dashboardRevision.load();
    if (key != previous || current != revision ||
        (!overlay && g_clockDesign == 1 && GetTickCount64() / 3000 != sensorTick)) {
      auto jpg = composeClockFrame(base, g_clockDesign, overlay);
      if (!deliverFrame(jpg))
        break;
      previous = key;
      revision = current;
      sensorTick = GetTickCount64() / 3000;
      const wchar_t *designs[] = {L"Chronograph", L"Mission Control", L"Calendar Clock",
                                  L"Circles"};
      postStatus(overlay ? L"Current Mode: Wallpaper"
                         : std::wstring(L"Current Mode: Clock (") +
                               designs[std::clamp(g_clockDesign.load(), 0, 3)] + L")");
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  closeDisplay();
  stopTelemetryHelper();
  g_clockRunning = false;
  g_busy = false;
  PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
}
