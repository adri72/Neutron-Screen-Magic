void setOptionsTab(int tab) {
  g_optionsTab = tab;
  HWND general[] = {g_opt.start,     g_opt.minimized, g_opt.xMinimizes,
                    g_opt.closeTray, g_opt.reconnect, g_opt.restore};
  HWND wallpaper[] = {g_opt.exitApply, g_opt.wallpaperInfo};
  HWND telemetry[] = {g_opt.showZero, g_opt.refreshLabel, g_opt.refreshEdit, g_opt.pageLabel,
                      g_opt.pageEdit, g_opt.fanInfo,      g_opt.folderInfo};
  for (auto control : general)
    ShowWindow(control, tab == 0 ? SW_SHOW : SW_HIDE);
  for (auto control : wallpaper)
    ShowWindow(control, tab == 1 ? SW_SHOW : SW_HIDE);
  for (auto control : telemetry)
    ShowWindow(control, tab == 2 ? SW_SHOW : SW_HIDE);
  for (auto button : g_opt.tabs)
    InvalidateRect(button, nullptr, TRUE);
}

HWND optionStatic(HWND parent, const wchar_t *text, int x, int y, int width, int height) {
  HWND control = CreateWindowW(L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, width, height, parent,
                               nullptr, nullptr, nullptr);
  SendMessageW(control, WM_SETFONT, (WPARAM)g_font, TRUE);
  return control;
}

void updateFanInfo() {
  if (!g_opt.fanInfo)
    return;
  std::wstring text = L"PawnIO: " +
                      std::wstring(pawnIoInstalled() ? L"Installed" : L"Not installed") +
                      L"  •  Cooling fans: " + std::to_wstring(g_detectedFanCount.load()) +
                      L" detected, " + std::to_wstring(g_activeFanCount.load()) + L" active";
  SetWindowTextW(g_opt.fanInfo, text.c_str());
}

bool readInterval(HWND edit, int minimum, int maximum, int &output, const wchar_t *label,
                  HWND owner) {
  wchar_t text[32]{};
  GetWindowTextW(edit, text, 32);
  wchar_t *end{};
  long value = wcstol(text, &end, 10);
  if (end == text || *end || value < minimum || value > maximum) {
    std::wstring message = std::wstring(label) + L" must be between " + std::to_wstring(minimum) +
                           L" and " + std::to_wstring(maximum) + L" seconds.";
    MessageBoxW(owner, message.c_str(), L"Check telemetry settings", MB_OK | MB_ICONWARNING);
    SetFocus(edit);
    return false;
  }
  output = (int)value;
  return true;
}

bool chooseClockColor(HWND owner) {
  static COLORREF customColors[16]{};
  CHOOSECOLORW picker{sizeof(picker)};
  picker.hwndOwner = owner;
  picker.rgbResult = g_clockCustomColor.load();
  picker.lpCustColors = customColors;
  picker.Flags = CC_FULLOPEN | CC_RGBINIT;
  if (!ChooseColorW(&picker))
    return false;
  g_clockCustomColor = picker.rgbResult;
  g_clockAccent = 4;
  return true;
}

LRESULT CALLBACK optionsProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_CREATE: {
    const wchar_t *tabs[] = {L"General", L"Wallpaper", L"Telemetry"};
    for (int i = 0; i < 3; i++)
      g_opt.tabs[i] =
          CreateWindowW(L"BUTTON", tabs[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24 + i * 178, 82,
                        166, 42, h, (HMENU)(INT_PTR)(310 + i), nullptr, nullptr);
    g_opt.start =
        CreateWindowW(L"BUTTON", L"Start with Windows", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24,
                      146, 522, 48, h, (HMENU)301, nullptr, nullptr);
    g_opt.minimized =
        CreateWindowW(L"BUTTON", L"Start minimized", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 202,
                      522, 48, h, (HMENU)302, nullptr, nullptr);
    g_opt.closeTray = CreateWindowW(L"BUTTON", L"Minimize to the notification area",
                                    WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 258, 522, 48, h,
                                    (HMENU)305, nullptr, nullptr);
    g_opt.reconnect =
        CreateWindowW(L"BUTTON", L"Reconnect automatically", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                      24, 314, 522, 48, h, (HMENU)306, nullptr, nullptr);
    g_opt.restore = CreateWindowW(L"BUTTON", L"Restore the last active display state at startup",
                                  WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 370, 522, 48, h,
                                  (HMENU)307, nullptr, nullptr);
    g_opt.xMinimizes = CreateWindowW(L"BUTTON", L"X minimizes (instead of exiting)",
                                     WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 426, 522, 48, h,
                                     (HMENU)303, nullptr, nullptr);
    g_opt.exitApply = CreateWindowW(L"BUTTON", L"Exit after applying a wallpaper",
                                    WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 146, 522, 48, h,
                                    (HMENU)304, nullptr, nullptr);
    std::wstring wallpaper = L"Remembered image: " +
                             (g_imagePath.empty() ? std::wstring(L"None") : g_imagePath) +
                             L"\r\nDisplay mode: " +
                             std::wstring(g_displayMode == 0   ? L"Fill"
                                          : g_displayMode == 1 ? L"Fit"
                                          : g_displayMode == 2 ? L"Center"
                                                               : L"Stretch");
    g_opt.wallpaperInfo = optionStatic(h, wallpaper.c_str(), 32, 216, 506, 100);
    g_opt.showZero = CreateWindowW(L"BUTTON", L"Show cooling fans reporting 0 RPM",
                                   WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 24, 146, 522, 48, h,
                                   (HMENU)308, nullptr, nullptr);
    g_opt.refreshLabel =
        optionStatic(h, L"Dashboard refresh interval (1–30 seconds)", 32, 218, 340, 28);
    g_opt.refreshEdit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(g_refreshSeconds).c_str(),
        WS_CHILD | WS_VISIBLE | ES_NUMBER, 420, 210, 118, 36, h, (HMENU)320, nullptr, nullptr);
    g_opt.pageLabel = optionStatic(h, L"Cooling page duration (3–60 seconds)", 32, 274, 340, 28);
    g_opt.pageEdit = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", std::to_wstring(g_fanPageSeconds).c_str(),
        WS_CHILD | WS_VISIBLE | ES_NUMBER, 420, 266, 118, 36, h, (HMENU)321, nullptr, nullptr);
    SendMessageW(g_opt.refreshEdit, WM_SETFONT, (WPARAM)g_font, TRUE);
    SendMessageW(g_opt.pageEdit, WM_SETFONT, (WPARAM)g_font, TRUE);
    g_opt.fanInfo = optionStatic(h, L"", 32, 330, 506, 30);
    updateFanInfo();
    std::wstring folder = L"Screenshot folder: " + (g_screenshotFolder.empty()
                                                        ? std::wstring(L"Chosen when first saved")
                                                        : g_screenshotFolder);
    g_opt.folderInfo = optionStatic(h, folder.c_str(), 32, 378, 506, 70);
    CreateWindowW(L"BUTTON", L"Save changes", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 322, 500, 142,
                  42, h, (HMENU)IDOK, nullptr, nullptr);
    CreateWindowW(L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 474, 500, 72, 42, h,
                  (HMENU)IDCANCEL, nullptr, nullptr);
    SetWindowLongPtrW(g_opt.xMinimizes, GWLP_USERDATA, g_xMinimizes);
    SetWindowLongPtrW(g_opt.start, GWLP_USERDATA, g_startWithWindows);
    SetWindowLongPtrW(g_opt.minimized, GWLP_USERDATA, g_startMinimized);
    SetWindowLongPtrW(g_opt.exitApply, GWLP_USERDATA, g_exitAfterApply);
    SetWindowLongPtrW(g_opt.closeTray, GWLP_USERDATA, g_closeToTray);
    SetWindowLongPtrW(g_opt.reconnect, GWLP_USERDATA, g_autoReconnect);
    SetWindowLongPtrW(g_opt.restore, GWLP_USERDATA, g_restoreLastState);
    SetWindowLongPtrW(g_opt.showZero, GWLP_USERDATA, g_showZeroRpm);
    setOptionsTab(0);
    SetTimer(h, 1, 1000, nullptr);
    return 0;
  }
  case WM_COMMAND:
    if (LOWORD(w) >= 301 && LOWORD(w) <= 308) {
      HWND button = GetDlgItem(h, LOWORD(w));
      SetWindowLongPtrW(button, GWLP_USERDATA, !GetWindowLongPtrW(button, GWLP_USERDATA));
      InvalidateRect(button, nullptr, TRUE);
      return 0;
    }
    if (LOWORD(w) >= 310 && LOWORD(w) <= 312) {
      setOptionsTab(LOWORD(w) - 310);
      return 0;
    }
    if (LOWORD(w) == IDOK) {
      int refresh{}, page{};
      if (!readInterval(g_opt.refreshEdit, 1, 30, refresh, L"Dashboard refresh interval", h) ||
          !readInterval(g_opt.pageEdit, 3, 60, page, L"Cooling page duration", h))
        return 0;
      g_xMinimizes = GetWindowLongPtrW(g_opt.xMinimizes, GWLP_USERDATA) != 0;
      g_startWithWindows = GetWindowLongPtrW(g_opt.start, GWLP_USERDATA) != 0;
      g_startMinimized = GetWindowLongPtrW(g_opt.minimized, GWLP_USERDATA) != 0;
      g_exitAfterApply = GetWindowLongPtrW(g_opt.exitApply, GWLP_USERDATA) != 0;
      g_closeToTray = GetWindowLongPtrW(g_opt.closeTray, GWLP_USERDATA) != 0;
      g_autoReconnect = GetWindowLongPtrW(g_opt.reconnect, GWLP_USERDATA) != 0;
      g_restoreLastState = GetWindowLongPtrW(g_opt.restore, GWLP_USERDATA) != 0;
      g_showZeroRpm = GetWindowLongPtrW(g_opt.showZero, GWLP_USERDATA) != 0;
      g_refreshSeconds = refresh;
      g_fanPageSeconds = page;
      saveSettings();
      updateStartupEntry();
      DestroyWindow(h);
      return 0;
    }
    if (LOWORD(w) == IDCANCEL) {
      DestroyWindow(h);
      return 0;
    }
    break;
  case WM_TIMER:
    updateFanInfo();
    return 0;
  case WM_DRAWITEM:
    drawButton((DRAWITEMSTRUCT *)l);
    return TRUE;
  case WM_CTLCOLORSTATIC:
    SetBkMode((HDC)w, TRANSPARENT);
    SetTextColor((HDC)w, C_TEXT);
    return (LRESULT)GetStockObject(NULL_BRUSH);
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT client;
    GetClientRect(h, &client);
    HBRUSH bg = CreateSolidBrush(C_BG);
    FillRect(dc, &client, bg);
    DeleteObject(bg);
    RECT title{24, 18, 546, 50};
    drawTextAt(dc, L"Options", title, g_fontTitle, C_TEXT);
    RECT subtitle{24, 48, 546, 70};
    drawTextAt(dc, L"General, wallpaper and telemetry preferences", subtitle, g_fontSmall, C_MUTED);
    EndPaint(h, &ps);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_CLOSE:
    KillTimer(h, 1);
    DestroyWindow(h);
    return 0;
  case WM_DESTROY:
    KillTimer(h, 1);
    g_optionsWindow = nullptr;
    g_opt = {};
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}

void showOptions() {
  if (IsWindow(g_optionsWindow)) {
    ShowWindow(g_optionsWindow, SW_RESTORE);
    BringWindowToTop(g_optionsWindow);
    SetForegroundWindow(g_optionsWindow);
    return;
  }
  static bool registered = false;
  HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(g_main, GWLP_HINSTANCE);
  if (!registered) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = optionsProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"NeutronScreenOptions";
    wc.hIcon = g_icon;
    RegisterClassExW(&wc);
    registered = true;
  }
  RECT owner{};
  GetWindowRect(g_main, &owner);
  if (IsIconic(g_main)) {
    WINDOWPLACEMENT placement{sizeof(placement)};
    if (GetWindowPlacement(g_main, &placement))
      owner = placement.rcNormalPosition;
  }
  MONITORINFO monitor{sizeof(monitor)};
  GetMonitorInfoW(MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST), &monitor);
  constexpr int width = 594, height = 600;
  int x = owner.left + ((owner.right - owner.left) - width) / 2,
      y = owner.top + ((owner.bottom - owner.top) - height) / 2;
  x = std::clamp(x, (int)monitor.rcWork.left,
                 std::max((int)monitor.rcWork.left, (int)monitor.rcWork.right - width));
  y = std::clamp(y, (int)monitor.rcWork.top,
                 std::max((int)monitor.rcWork.top, (int)monitor.rcWork.bottom - height));
  g_optionsWindow = CreateWindowExW(WS_EX_DLGMODALFRAME, L"NeutronScreenOptions",
                                    L"Neutron Screen Magic — Options", WS_CAPTION | WS_SYSMENU, x,
                                    y, width, height, g_main, nullptr, inst, nullptr);
  if (g_optionsWindow) {
    ShowWindow(g_optionsWindow, SW_SHOW);
    BringWindowToTop(g_optionsWindow);
    SetForegroundWindow(g_optionsWindow);
  }
}
