#include "../weather_core.h"
#include <cassert>
#include <fstream>
#include <iostream>
int main(int argc, char **argv) {
  using namespace neutron_weather;
  std::ifstream input(argc > 1 ? argv[1] : "src/tests/fixtures/weather.json");
  assert(input);
  auto raw = Json::parse(input);
  auto f = parse(raw);
  assert(f.hours.size() >= 8 && f.days.size() == 8);
  assert(f.hours.front().time > f.currentTime);
  assert(f.offset == -18000);
  assert(value(0, L"°F", true) == L"32°F");
  assert(value(missing) == L"—");
  for (bool hourly : {false, true})
    for (bool daily : {false, true})
      for (bool fahrenheit : {false, true})
        for (bool offline : {false, true}) {
          auto scene = layout(f, L"Panamá City, Panamá", f.currentTime, f.currentTime - 60,
                              fahrenheit, hourly, daily, false, offline);
          assert(!scene.empty());
          for (const auto &item : scene) {
            assert(std::isfinite(item.x) && std::isfinite(item.y));
            if (item.type == 1) {
              assert(item.x >= 0 && item.w <= 462 && item.y >= 0 && item.h <= 1920);
            } else
              assert(item.x >= 0 && item.y >= 0 && item.x + item.w <= 462 &&
                     item.y + item.h <= 1920 && item.w > 0 && item.h > 0);
          }
        }
  auto partial = raw;
  partial["current"]["apparent_temperature"] = nullptr;
  partial["hourly"]["temperature_2m"] = Json::array({nullptr});
  partial["hourly"]["weather_code"] = Json::array();
  partial["daily"] = Json::object();
  auto p = parse(partial);
  assert(std::isnan(p.feels) && std::isnan(p.hours[0].temperature) && p.days.empty());
  assert(p.hours[0].code == -1);
  bool rejected = false;
  try {
    auto bad = raw;
    bad["current"]["temperature_2m"] = nullptr;
    parse(bad);
  } catch (...) {
    rejected = true;
  }
  assert(rejected);
  auto shortData = raw;
  shortData["hourly"]["time"] = Json::array();
  assert(parse(shortData).hours.empty());
  assert(clock(f.currentTime, 0, true) != clock(f.currentTime, f.offset, true));
  std::cout << "Forecast schema, missing values, timezone, unit conversion and all weather layouts "
               "passed\n";
}
