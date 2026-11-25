void flowWorker() {
  std::wstring error;
  closeDisplay();
  if (!awaitDisplay(error)) {
    postStatus(error);
    g_flowRunning = false;
    g_busy = false;
    PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
    return;
  }
  neutron_flow::Field field(std::max(1, g_width / 2), std::max(1, g_height / 2));
  rememberMode(4);
  auto previous = std::chrono::steady_clock::now(), report = previous;
  while (!g_stopTelemetry) {
    auto frameStart = std::chrono::steady_clock::now();
    neutron_flow::Settings config;
    config.design = g_flowDesign.load();
    config.palette = g_flowPalette.load();
    config.speed = g_flowSpeed.load() / 100.f;
    config.density = g_flowDensity.load();
    config.glow = g_flowGlow.load();
    config.seed = g_flowSeed.load();
    float dt = std::chrono::duration<float>(frameStart - previous).count();
    previous = frameStart;
    field.step(config, dt);
    auto pixels = field.rgb(g_width, g_height);
    std::vector<uint8_t> jpg;
    auto cb = [](void *context, void *data, int size) {
      auto *output = (std::vector<uint8_t> *)context;
      auto *begin = (uint8_t *)data;
      output->insert(output->end(), begin, begin + size);
    };
    stbi_write_jpg_to_func(cb, &jpg, g_width, g_height, 3, pixels.data(), 80);
    if (!deliverFrame(jpg))
      break;
    auto now = std::chrono::steady_clock::now();
    double seconds = std::chrono::duration<double>(now - report).count();
    if (seconds >= 2) {
      wchar_t status[180]{};
      const wchar_t *names[] = {L"Flow Field", L"Liquid Waves", L"Star Tunnel",
                                L"Orbital Geometry"};
      swprintf_s(status, L"Current Mode: Generative (%ls)", names[std::clamp(config.design, 0, 3)]);
      postStatus(status);
      report = now;
    }
    auto deadline =
        frameStart + std::chrono::microseconds(1000000 / std::clamp(g_flowFps.load(), 5, 30));
    while (!g_stopTelemetry && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  closeDisplay();
  g_flowRunning = false;
  g_busy = false;
  PostMessageW(g_main, WM_TELEMETRY_STOPPED, 0, 0);
}
