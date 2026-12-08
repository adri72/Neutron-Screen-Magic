bool readBool(const wchar_t *key, bool fallback) {
  return GetPrivateProfileIntW(L"Options", key, fallback ? 1 : 0, g_settingsPath.c_str()) != 0;
}

void loadSettings() {
  g_settingsPath = (std::filesystem::path(exePath()).parent_path() / L"settings.ini").wstring();
  wchar_t p[32768]{};
  GetPrivateProfileStringW(L"Wallpaper", L"Image", L"", p, 32768, g_settingsPath.c_str());
  g_imagePath = p;
  g_displayMode = std::clamp(
      (int)GetPrivateProfileIntW(L"Wallpaper", L"Mode", 0, g_settingsPath.c_str()), 0, 3);
  g_operationMode = std::clamp(
      (int)GetPrivateProfileIntW(L"Options", L"OperatingMode", 0, g_settingsPath.c_str()), 0, 4);
  g_refreshSeconds = std::clamp(
      (int)GetPrivateProfileIntW(L"Telemetry", L"RefreshSeconds", 3, g_settingsPath.c_str()), 1,
      30);
  g_fanPageSeconds = std::clamp(
      (int)GetPrivateProfileIntW(L"Telemetry", L"FanPageSeconds", 6, g_settingsPath.c_str()), 3,
      60);
  g_lastActiveState = std::clamp(
      (int)GetPrivateProfileIntW(L"Options", L"LastActiveState", 0, g_settingsPath.c_str()), 0, 5);
  g_wallpaperClock = readBool(L"WallpaperClock", false);
  g_timeMode = std::clamp(
      (int)GetPrivateProfileIntW(L"Options", L"TimeMode", 0, g_settingsPath.c_str()), 0, 2);
  g_clockSeconds = readBool(L"ClockSeconds", false);
  g_clockDate = readBool(L"ClockDate", true);
  g_clockSensors = readBool(L"ClockSensors", false);
  g_clockZone = std::clamp(
      (int)GetPrivateProfileIntW(L"Clock", L"ZoneOffset", 0, g_settingsPath.c_str()), -12, 14);
  g_clockDesign =
      std::clamp((int)GetPrivateProfileIntW(L"Clock", L"Design", 0, g_settingsPath.c_str()), 0, 3);
  g_clockAccent =
      std::clamp((int)GetPrivateProfileIntW(L"Clock", L"Accent", 0, g_settingsPath.c_str()), 0, 4);
  g_overlayColor = std::clamp(
      (int)GetPrivateProfileIntW(L"Clock", L"OverlayColor", 0, g_settingsPath.c_str()), 0, 2);
  auto flowSetting = [&](const wchar_t *key, int fallback, int minimum, int maximum) {
    return std::clamp(
        (int)GetPrivateProfileIntW(L"Generative", key, fallback, g_settingsPath.c_str()), minimum,
        maximum);
  };
  g_flowDesign = flowSetting(L"Design", 0, 0, 3);
  g_flowPalette = flowSetting(L"Palette", 0, 0, 3);
  g_flowSpeed = flowSetting(L"Speed", 100, 25, 200);
  g_flowDensity = flowSetting(L"Density", 900, 150, 2400);
  g_flowGlow = flowSetting(L"Glow", 2, 0, 3);
  g_flowFps = flowSetting(L"FPS", 10, 5, 30);
  g_flowSeed =
      (uint32_t)GetPrivateProfileIntW(L"Generative", L"Seed", 1741, g_settingsPath.c_str());
  g_clockCustomColor = (COLORREF)GetPrivateProfileIntW(L"Clock", L"CustomColor", RGB(72, 132, 255),
                                                       g_settingsPath.c_str()) &
                       0xFFFFFF;
  g_xMinimizes = readBool(L"XMinimizes", true);
  g_startWithWindows = readBool(L"StartWithWindows", false);
  g_startMinimized = readBool(L"StartMinimized", false);
  g_closeToTray = readBool(L"CloseToTray", true);
  g_restoreLastState = readBool(L"RestoreLastState", readBool(L"AutoApply", true));
  g_autoReconnect = readBool(L"AutoReconnect", true);
  g_exitAfterApply = readBool(L"ExitAfterApply", false);
  g_showZeroRpm =
      GetPrivateProfileIntW(L"Telemetry", L"ShowZeroRpm", 0, g_settingsPath.c_str()) != 0;
  g_visibleCards =
      (uint32_t)std::clamp((int)GetPrivateProfileIntW(L"Telemetry", L"VisibleCards", (int)CARD_ALL,
                                                      g_settingsPath.c_str()),
                           0, (int)CARD_ALL);
  GetPrivateProfileStringW(L"Screenshots", L"Folder", L"", p, 32768, g_settingsPath.c_str());
  g_screenshotFolder = p;
  loadWeatherSettings();
}

void writeBool(const wchar_t *key, bool value) {
  WritePrivateProfileStringW(L"Options", key, value ? L"1" : L"0", g_settingsPath.c_str());
}

void saveSettings() {
  saveWeatherSettings();
  writeBool(L"XMinimizes", g_xMinimizes);
  auto custom = std::to_wstring(g_clockCustomColor.load());
  WritePrivateProfileStringW(L"Clock", L"CustomColor", custom.c_str(), g_settingsPath.c_str());
  auto flowSave = [&](const wchar_t *key, int value) {
    auto v = std::to_wstring(value);
    WritePrivateProfileStringW(L"Generative", key, v.c_str(), g_settingsPath.c_str());
  };
  flowSave(L"Design", g_flowDesign);
  flowSave(L"Palette", g_flowPalette);
  flowSave(L"Speed", g_flowSpeed);
  flowSave(L"Density", g_flowDensity);
  flowSave(L"Glow", g_flowGlow);
  flowSave(L"FPS", g_flowFps);
  auto seed = std::to_wstring(g_flowSeed.load());
  WritePrivateProfileStringW(L"Generative", L"Seed", seed.c_str(), g_settingsPath.c_str());
  writeBool(L"ClockSensors", g_clockSensors);
  auto zone = std::to_wstring(g_clockZone);
  WritePrivateProfileStringW(L"Clock", L"ZoneOffset", zone.c_str(), g_settingsPath.c_str());
  writeBool(L"WallpaperClock", g_wallpaperClock);
  WritePrivateProfileStringW(L"Options", L"TimeMode", std::to_wstring(g_timeMode.load()).c_str(),
                             g_settingsPath.c_str());
  writeBool(L"ClockSeconds", g_clockSeconds);
  writeBool(L"ClockDate", g_clockDate);
  auto design = std::to_wstring(g_clockDesign), accent = std::to_wstring(g_clockAccent),
       color = std::to_wstring(g_overlayColor);
  WritePrivateProfileStringW(L"Clock", L"Design", design.c_str(), g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Clock", L"Accent", accent.c_str(), g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Clock", L"OverlayColor", color.c_str(), g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Wallpaper", L"Image", g_imagePath.c_str(), g_settingsPath.c_str());
  auto mode = std::to_wstring(g_displayMode);
  WritePrivateProfileStringW(L"Wallpaper", L"Mode", mode.c_str(), g_settingsPath.c_str());
  auto operatingMode = std::to_wstring(g_operationMode);
  WritePrivateProfileStringW(L"Options", L"OperatingMode", operatingMode.c_str(),
                             g_settingsPath.c_str());
  auto refresh = std::to_wstring(g_refreshSeconds);
  WritePrivateProfileStringW(L"Telemetry", L"RefreshSeconds", refresh.c_str(),
                             g_settingsPath.c_str());
  auto fanPage = std::to_wstring(g_fanPageSeconds);
  WritePrivateProfileStringW(L"Telemetry", L"FanPageSeconds", fanPage.c_str(),
                             g_settingsPath.c_str());

  writeBool(L"StartWithWindows", g_startWithWindows);
  writeBool(L"StartMinimized", g_startMinimized);
  writeBool(L"CloseToTray", g_closeToTray);
  writeBool(L"RestoreLastState", g_restoreLastState);
  writeBool(L"AutoReconnect", g_autoReconnect);
  writeBool(L"ExitAfterApply", g_exitAfterApply);
  WritePrivateProfileStringW(L"Telemetry", L"ShowZeroRpm", g_showZeroRpm ? L"1" : L"0",
                             g_settingsPath.c_str());
  auto cards = std::to_wstring(g_visibleCards.load());
  WritePrivateProfileStringW(L"Telemetry", L"VisibleCards", cards.c_str(), g_settingsPath.c_str());
  WritePrivateProfileStringW(L"Screenshots", L"Folder", g_screenshotFolder.c_str(),
                             g_settingsPath.c_str());
}

void updateStartupEntry() {
  HKEY key{};
  if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0,
                      nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS)
    return;
  if (g_startWithWindows) {
    std::wstring cmd = L"\"" + exePath() + L"\" --startup";
    RegSetValueExW(key, L"Neutron Screen Magic", 0, REG_SZ,
                   reinterpret_cast<const BYTE *>(cmd.c_str()),
                   static_cast<DWORD>((cmd.size() + 1) * sizeof(wchar_t)));
    RegDeleteValueW(key, L"Neutron Screen");
  } else {
    RegDeleteValueW(key, L"Neutron Screen Magic");
    RegDeleteValueW(key, L"Neutron Screen");
  }
  RegCloseKey(key);
}
