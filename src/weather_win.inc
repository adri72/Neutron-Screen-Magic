std::wstring weatherWide(const std::string &s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring out(n, 0);
  if (n)
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
  return out;
}
std::string weatherUtf8(const std::wstring &s) {
  int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
  std::string out(n, 0);
  if (n)
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
  return out;
}
WeatherLocation weatherLocation() {
  std::lock_guard<std::mutex> guard(g_weatherMutex);
  return g_weatherLocation;
}
void loadWeatherSettings() {
  wchar_t label[512]{}, lat[64]{}, lon[64]{};
  GetPrivateProfileStringW(L"Weather", L"City", L"", label, 512, g_settingsPath.c_str());
  GetPrivateProfileStringW(L"Weather", L"Latitude", L"", lat, 64, g_settingsPath.c_str());
  GetPrivateProfileStringW(L"Weather", L"Longitude", L"", lon, 64, g_settingsPath.c_str());
  wchar_t *endLat{}, *endLon{};
  double latitude = wcstod(lat, &endLat), longitude = wcstod(lon, &endLon);
  if (*label && endLat != lat && !*endLat && endLon != lon && !*endLon && std::isfinite(latitude) &&
      std::isfinite(longitude) && fabs(latitude) <= 90 && fabs(longitude) <= 180)
    g_weatherLocation = {label, latitude, longitude, true};
  g_weatherFahrenheit =
      GetPrivateProfileIntW(L"Weather", L"Fahrenheit", 0, g_settingsPath.c_str()) != 0;
  g_weatherHourly = GetPrivateProfileIntW(L"Weather", L"Hourly", 1, g_settingsPath.c_str()) != 0;
  g_weatherDaily = GetPrivateProfileIntW(L"Weather", L"Daily", 1, g_settingsPath.c_str()) != 0;
  int interval = GetPrivateProfileIntW(L"Weather", L"RefreshMinutes", 15, g_settingsPath.c_str());
  g_weatherRefresh = interval == 30 || interval == 60 ? interval : 15;
}
void saveWeatherSettings() {
  auto location = weatherLocation();
  if (location.valid) {
    WritePrivateProfileStringW(L"Weather", L"City", location.label.c_str(), g_settingsPath.c_str());
    auto lat = std::to_wstring(location.latitude), lon = std::to_wstring(location.longitude);
    WritePrivateProfileStringW(L"Weather", L"Latitude", lat.c_str(), g_settingsPath.c_str());
    WritePrivateProfileStringW(L"Weather", L"Longitude", lon.c_str(), g_settingsPath.c_str());
  }
  auto refresh = std::to_wstring(g_weatherRefresh.load());
  WritePrivateProfileStringW(L"Weather", L"RefreshMinutes", refresh.c_str(),
                             g_settingsPath.c_str());
  for (auto setting :
       {std::pair{L"Fahrenheit", g_weatherFahrenheit.load()},
        std::pair{L"Hourly", g_weatherHourly.load()}, std::pair{L"Daily", g_weatherDaily.load()}})
    WritePrivateProfileStringW(L"Weather", setting.first, setting.second ? L"1" : L"0",
                               g_settingsPath.c_str());
}
void cancelWeatherHttp(WeatherHttpSlot &slot) {
  std::lock_guard<std::mutex> guard(slot.mutex);
  if (slot.request) {
    WinHttpCloseHandle(slot.request);
    slot.request = nullptr;
  }
}
struct WeatherInternetHandle {
  HINTERNET handle;
  ~WeatherInternetHandle() {
    if (handle)
      WinHttpCloseHandle(handle);
  }
};
neutron_weather::Json weatherGet(const wchar_t *host, const std::wstring &path,
                                 WeatherHttpSlot &slot, const std::atomic<bool> &stop) {
  if (stop)
    throw std::runtime_error("Cancelled");
  WeatherInternetHandle session{WinHttpOpen(L"NeutronScreenMagic/1.4.8",
                                            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0)};
  if (!session.handle)
    throw std::runtime_error("Cannot initialize HTTPS");
  WinHttpSetTimeouts(session.handle, 3000, 4000, 4000, 4000);
  WeatherInternetHandle connection{
      WinHttpConnect(session.handle, host, INTERNET_DEFAULT_HTTPS_PORT, 0)};
  if (!connection.handle)
    throw std::runtime_error("Cannot connect");
  HINTERNET request =
      WinHttpOpenRequest(connection.handle, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                         WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
  if (!request)
    throw std::runtime_error("Cannot open HTTPS request");
  {
    std::lock_guard<std::mutex> guard(slot.mutex);
    if (stop) {
      WinHttpCloseHandle(request);
      throw std::runtime_error("Cancelled");
    }
    slot.request = request;
  }
  struct Cleanup {
    WeatherHttpSlot &slot;
    HINTERNET handle;
    ~Cleanup() {
      std::lock_guard<std::mutex> guard(slot.mutex);
      if (slot.request == handle) {
        WinHttpCloseHandle(handle);
        slot.request = nullptr;
      }
    }
  } cleanup{slot, request};
  if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0,
                          0) ||
      !WinHttpReceiveResponse(request, nullptr))
    throw std::runtime_error("HTTPS request failed");
  DWORD status{}, size = sizeof(status);
  if (!WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                           WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) ||
      status != 200)
    throw std::runtime_error("Weather service unavailable");
  std::string body;
  char buffer[8192];
  DWORD read{};
  while (!stop) {
    if (!WinHttpReadData(request, buffer, sizeof(buffer), &read))
      throw std::runtime_error("Download interrupted");
    if (!read)
      break;
    body.append(buffer, read);
    if (body.size() > 2 * 1024 * 1024)
      throw std::runtime_error("Response too large");
  }
  if (stop)
    throw std::runtime_error("Cancelled");
  return neutron_weather::Json::parse(body);
}
std::wstring weatherEncode(const std::wstring &query) {
  auto bytes = weatherUtf8(query);
  std::wstring out;
  const wchar_t *hex = L"0123456789ABCDEF";
  for (unsigned char c : bytes) {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
        c == '_' || c == '.' || c == '~')
      out += (wchar_t)c;
    else {
      out += L'%';
      out += hex[c >> 4];
      out += hex[c & 15];
    }
  }
  return out;
}
void searchWeatherCity() {
  if (g_weatherSearching)
    return;
  wchar_t query[256]{};
  GetWindowTextW(g_weatherControls[0], query, 256);
  if (wcslen(query) < 2) {
    postStatus(L"Enter at least two letters of a city name.");
    return;
  }
  if (g_weatherSearchThread.joinable())
    g_weatherSearchThread.join();
  g_weatherSearchStop = false;
  g_weatherSearching = true;
  EnableWindow(g_weatherControls[1], FALSE);
  postStatus(L"Searching for cities…");
  g_weatherSearchThread = std::thread([query = std::wstring(query)]() {
    auto result = std::make_unique<WeatherSearchResult>();
    try {
      auto json = weatherGet(L"geocoding-api.open-meteo.com",
                             L"/v1/search?name=" + weatherEncode(query) +
                                 L"&count=10&language=en&format=json",
                             g_weatherSearchHttp, g_weatherSearchStop);
      if (json.contains("results"))
        for (const auto &city : json.at("results")) {
          double lat = neutron_weather::number(city, "latitude"),
                 lon = neutron_weather::number(city, "longitude");
          if (!std::isfinite(lat) || !std::isfinite(lon) || fabs(lat) > 90 || fabs(lon) > 180)
            continue;
          std::string name = city.value("name", "");
          if (name.empty())
            continue;
          std::string admin = city.value("admin1", ""), country = city.value("country", "");
          auto label = weatherWide(name + (admin.empty() ? "" : ", " + admin) +
                                   (country.empty() ? "" : ", " + country));
          result->locations.push_back({label, lat, lon, true});
        }
      result->message = result->locations.empty()
                            ? L"No matching cities. Try a nearby city or add a country."
                            : L"Choose your city from the search results.";
    } catch (...) {
      result->message = L"City search unavailable. Check your connection and try again.";
    }
    if (!g_weatherSearchStop) {
      auto raw = result.release();
      if (!PostMessageW(g_main, WM_WEATHER_SEARCH, 0, (LPARAM)raw))
        delete raw;
    }
  });
}
std::vector<uint8_t> weatherJpeg(const neutron_clock::Scene &scene) {
  BITMAPINFO bi{};
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = g_width;
  bi.bmiHeader.biHeight = -g_height;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC dc = CreateCompatibleDC(nullptr);
  void *bits{};
  HBITMAP bitmap = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  if (!dc || !bitmap || !bits) {
    if (dc)
      DeleteDC(dc);
    if (bitmap)
      DeleteObject(bitmap);
    return {};
  }
  auto previous = SelectObject(dc, bitmap);
  memset(bits, 0, size_t(g_width) * g_height * 4);
  float sx = g_width / 462.f, sy = g_height / 1920.f;
  for (const auto &item : scene) {
    COLORREF color = RGB(item.color >> 16 & 255, item.color >> 8 & 255, item.color & 255);
    if (item.type == 0) {
      RECT r{int(item.x * sx), int(item.y * sy), int((item.x + item.w) * sx),
             int((item.y + item.h) * sy)};
      int size = std::max(12, int(item.size * sx));
      HFONT font{};
      auto old = GetCurrentObject(dc, OBJ_FONT);
      while (true) {
        font = makeFont(size, FW_SEMIBOLD);
        SelectObject(dc, font);
        SIZE measured{};
        GetTextExtentPoint32W(dc, item.text.c_str(), (int)item.text.size(), &measured);
        if (measured.cx <= r.right - r.left || size <= 12)
          break;
        SelectObject(dc, old);
        DeleteObject(font);
        size--;
      }
      dashboardText(dc, item.text, r, font, color,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
      SelectObject(dc, old);
      DeleteObject(font);
    } else if (item.type == 1) {
      HPEN pen = CreatePen(PS_SOLID, std::max(1, int(item.size * sx)), color);
      auto old = SelectObject(dc, pen);
      MoveToEx(dc, int(item.x * sx), int(item.y * sy), nullptr);
      LineTo(dc, int(item.w * sx), int(item.h * sy));
      SelectObject(dc, old);
      DeleteObject(pen);
    } else {
      RECT r{int(item.x * sx), int(item.y * sy), int((item.x + item.w) * sx),
             int((item.y + item.h) * sy)};
      fillRound(dc, r, 16, color);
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
  auto callback = [](void *c, void *d, int n) {
    auto *out = (std::vector<uint8_t> *)c;
    auto *b = (uint8_t *)d;
    out->insert(out->end(), b, b + n);
  };
  stbi_write_jpg_to_func(callback, &jpg, g_width, g_height, 3, rgb.data(), 90);
  SelectObject(dc, previous);
  DeleteObject(bitmap);
  DeleteDC(dc);
  return jpg;
}
void weatherWorker() {
  std::wstring error;
  closeDisplay();
  if (!awaitDisplay(error)) {
    postStatus(error);
    g_weatherRunning = false;
    g_busy = false;
    PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
    return;
  }
  rememberMode(5);
  WeatherLocation selected;
  neutron_weather::Forecast forecast;
  bool have = false, offline = false;
  long long fetched = 0, nextFetch = 0, minute = -1;
  uint64_t revision = ~0ull;
  auto cache = std::filesystem::path(directoryOfExe()) / L"weather-cache.json";
  while (!g_stopRequested) {
    auto location = weatherLocation();
    auto now = (long long)std::time(nullptr);
    bool changed = selected.label != location.label || selected.latitude != location.latitude ||
                   selected.longitude != location.longitude;
    if (changed) {
      selected = location;
      have = false;
      offline = false;
      fetched = 0;
      nextFetch = 0;
      try {
        if (std::filesystem::exists(cache) && std::filesystem::file_size(cache) < 2 * 1024 * 1024) {
          std::ifstream file(cache);
          auto saved = neutron_weather::Json::parse(file);
          if (fabs(saved.at("latitude").get<double>() - location.latitude) < .00001 &&
              fabs(saved.at("longitude").get<double>() - location.longitude) < .00001) {
            forecast = neutron_weather::parse(saved.at("forecast"));
            fetched = saved.at("fetched").get<long long>();
            have = true;
            offline = true;
          }
        }
      } catch (...) {
      }
      minute = -1;
    }
    if (have && !offline)
      nextFetch = std::min(nextFetch, fetched + g_weatherRefresh.load() * 60);
    if (now >= nextFetch) {
      if (!have)
        postStatus(L"Updating weather for " + location.label + L"…");
      try {
        auto path =
            L"/v1/forecast?latitude=" + std::to_wstring(location.latitude) + L"&longitude=" +
            std::to_wstring(location.longitude) +
            L"&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,is_"
            L"day,wind_speed_10m&hourly=temperature_2m,precipitation_probability,weather_code,is_"
            L"day&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,"
            L"weather_code&forecast_days=8&timezone=auto&timeformat=unixtime";
        auto json = weatherGet(L"api.open-meteo.com", path, g_weatherForecastHttp, g_stopRequested);
        auto parsed = neutron_weather::parse(json);
        forecast = std::move(parsed);
        have = true;
        offline = false;
        fetched = (long long)std::time(nullptr);
        nextFetch = fetched + g_weatherRefresh.load() * 60;
        try {
          neutron_weather::Json saved = {{"latitude", location.latitude},
                                         {"longitude", location.longitude},
                                         {"fetched", fetched},
                                         {"forecast", json}};
          auto temp = cache;
          temp += L".tmp";
          {
            std::ofstream file(temp);
            file << saved.dump();
            if (!file)
              throw std::runtime_error("Cache write failed");
          }
          MoveFileExW(temp.c_str(), cache.c_str(), MOVEFILE_REPLACE_EXISTING);
        } catch (...) {
        }
        postStatus(L"Current Mode: Weather (" + location.label + L")");
      } catch (...) {
        if (g_stopRequested)
          break;
        offline = true;
        nextFetch = now + 60;
        postStatus(have ? L"Weather offline • showing the last saved forecast."
                        : L"Weather unavailable • retrying in one minute.");
      }
      minute = -1;
    }
    if (g_stopRequested)
      break;
    auto current = g_dashboardRevision.load();
    if (minute != now / 60 || revision != current) {
      neutron_clock::Scene scene;
      if (have)
        scene = neutron_weather::layout(forecast, location.label, now, fetched, g_weatherFahrenheit,
                                        g_weatherHourly, g_weatherDaily, g_timeMode, offline);
      else
        scene = {{0, 24, 40, 414, 70, 36, 0x66c8ff, L"WEATHER UNAVAILABLE"},
                 {0, 24, 300, 414, 80, 30, 0xf5f7fc, location.label},
                 {0, 24, 700, 414, 80, 27, 0xf5f7fc, L"Forecast unavailable"},
                 {0, 24, 800, 414, 60, 22, 0x929baa, L"Waiting for a connection…"},
                 {0, 24, 1870, 414, 35, 18, 0x929baa, L"Weather: Open-Meteo.com"}};
      auto jpg = weatherJpeg(scene);
      if (jpg.empty())
        break;
      if (!deliverFrame(jpg))
        break;
      minute = now / 60;
      revision = current;
    }
    for (int i = 0; i < 5 && !g_stopRequested; i++)
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }
  closeDisplay();
  g_weatherRunning = false;
  g_busy = false;
  PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
}
