void updateOperatingModeUi();

// Only the UI thread changes the pending action. Workers own the USB device
// until they finish cleanup and clear g_busy.
enum class PendingAction { None, Stop, Wallpaper, Telemetry, Clock, Generative, Weather, Exit };
PendingAction pendingAction = PendingAction::None;
constexpr UINT_PTR transitionTimer = 2;

void runPendingAction(HWND window) {
  if (g_busy || (pendingAction == PendingAction::Exit && g_weatherSearching))
    return;
  KillTimer(window, transitionTimer);
  auto action = pendingAction;
  pendingAction = PendingAction::None;
  if (action == PendingAction::None)
    return;
  if (g_worker.joinable())
    g_worker.join(); // Cleanup completed before g_busy cleared.
  g_stopRequested = false;
  g_telemetryPaused = false;
  g_shouldMaintain = false;
  if (action == PendingAction::Exit) {
    DestroyWindow(window);
    return;
  }
  if (action == PendingAction::Stop) {
    updateOperatingModeUi();
    return;
  }

  closeDisplay();
  g_busy = true;
  switch (action) {
  case PendingAction::Wallpaper:
    saveSettings();
    if (g_wallpaperClock)
      g_worker = std::thread(clockWorker, true, g_imagePath, g_displayMode);
    else
      g_worker = std::thread(applyWorker, g_imagePath, g_displayMode);
    break;
  case PendingAction::Telemetry:
    g_telemetryRunning = true;
    g_worker = std::thread(telemetryWorker);
    break;
  case PendingAction::Clock:
    g_worker = std::thread(clockWorker, false, std::wstring(), 0);
    break;
  case PendingAction::Generative:
    g_flowRunning = true;
    g_worker = std::thread(flowWorker);
    break;
  case PendingAction::Weather:
    g_weatherRunning = true;
    g_worker = std::thread(weatherWorker);
    break;
  default:
    break;
  }
  updateOperatingModeUi();
}

void requestAction(HWND window, PendingAction action) {
  if (pendingAction == PendingAction::Exit)
    return;
  pendingAction = action;
  if (action == PendingAction::Exit) {
    ShowWindow(window, SW_HIDE);
    g_weatherSearchStop = true;
    cancelWeatherHttp(g_weatherSearchHttp);
  }
  g_stopRequested = true;
  cancelWeatherHttp(g_weatherForecastHttp);
  SetTimer(window, transitionTimer, 50, nullptr);
  runPendingAction(window);
}

void requestSelectedMode(HWND window) {
  if (g_operationMode == 0 && g_imagePath.empty()) {
    chooseImage();
    if (g_imagePath.empty())
      return;
  }
  if (g_operationMode == 4 && !weatherLocation().valid) {
    postStatus(L"Select a city first.");
    return;
  }
  if (g_operationMode == 1 && g_telemetryPaused) {
    g_telemetryPaused = false;
    updateOperatingModeUi();
    return;
  }
  if (g_operationMode == 1 && !g_telemetryRunning && !pawnIoInstalled()) {
    openPawnIoDownload();
    return;
  }
  const PendingAction modes[] = {PendingAction::Wallpaper, PendingAction::Telemetry,
                                 PendingAction::Clock, PendingAction::Generative,
                                 PendingAction::Weather};
  const bool stopping = (g_operationMode == 1 && g_telemetryRunning) ||
                        (g_operationMode == 3 && g_flowRunning) ||
                        (g_operationMode == 4 && g_weatherRunning);
  requestAction(window, stopping ? PendingAction::Stop : modes[g_operationMode]);
}
