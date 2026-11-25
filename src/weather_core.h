#pragma once
#include "vendor/json.hpp"
#include "clock_layout.h"
#include <ctime>
#include "weather_zone.h"
#include <cwctype>
#include <limits>
namespace neutron_weather {
using Json = nlohmann::json;
constexpr double missing = std::numeric_limits<double>::quiet_NaN();
struct Period {
  long long time = 0;
  double temperature = missing, low = missing, high = missing, rain = missing;
  int code = -1;
  bool day = true;
};
struct Forecast {
  std::string zone;
  double temperature = missing, feels = missing, humidity = missing, wind = missing;
  int code = -1, offset = 0;
  bool day = true;
  long long currentTime = 0;
  std::vector<Period> hours, days;
};
inline double number(const Json &j, const char *k) {
  auto it = j.find(k);
  return it != j.end() && it->is_number() ? it->get<double>() : missing;
}
inline double at(const Json &j, const char *k, size_t i) {
  auto it = j.find(k);
  return it != j.end() && it->is_array() && i < it->size() && (*it)[i].is_number()
             ? (*it)[i].get<double>()
             : missing;
}
inline Forecast parse(const Json &j) {
  Forecast f;
  f.zone = j.value("timezone", std::string{});
  const auto &c = j.at("current");
  f.temperature = number(c, "temperature_2m");
  if (!std::isfinite(f.temperature))
    throw std::runtime_error("Missing current temperature");
  f.feels = number(c, "apparent_temperature");
  f.humidity = number(c, "relative_humidity_2m");
  f.wind = number(c, "wind_speed_10m");
  double code = number(c, "weather_code"), time = number(c, "time");
  if (std::isfinite(code))
    f.code = (int)code;
  if (!std::isfinite(time))
    throw std::runtime_error("Missing current time");
  f.currentTime = (long long)time;
  f.day = c.value("is_day", 1) == 1;
  f.offset = j.value("utc_offset_seconds", 0);
  for (auto key : {"hourly", "daily"}) {
    auto it = j.find(key);
    if (it == j.end() || !it->is_object())
      continue;
    auto times = it->find("time");
    if (times == it->end() || !times->is_array())
      continue;
    bool hourly = std::string(key) == "hourly";
    for (size_t i = 0; i < times->size(); i++) {
      double t = at(*it, "time", i);
      if (!std::isfinite(t))
        continue;
      Period p;
      p.time = (long long)t;
      if (hourly && p.time <= f.currentTime)
        continue;
      p.temperature = at(*it, "temperature_2m", i);
      p.low = at(*it, "temperature_2m_min", i);
      p.high = at(*it, "temperature_2m_max", i);
      p.rain = at(*it, hourly ? "precipitation_probability" : "precipitation_probability_max", i);
      double co = at(*it, "weather_code", i);
      if (std::isfinite(co))
        p.code = (int)co;
      double day = at(*it, "is_day", i);
      p.day = !std::isfinite(day) || day == 1;
      auto &list = hourly ? f.hours : f.days;
      list.push_back(p);
      if (list.size() == (hourly ? 400u : 16u))
        break;
    }
  }
  return f;
}
inline std::wstring value(double v, const wchar_t *suffix = L"", bool fahrenheit = false) {
  if (!std::isfinite(v))
    return L"—";
  if (fahrenheit)
    v = v * 1.8 + 32;
  return std::to_wstring((int)std::lround(v)) + suffix;
}
inline std::wstring description(int c) {
  if (c == 0)
    return L"Clear skies";
  if (c == 1)
    return L"Mostly clear";
  if (c == 2)
    return L"Partly cloudy";
  if (c == 3)
    return L"Overcast";
  if (c == 45 || c == 48)
    return L"Fog";
  if (c >= 51 && c <= 57)
    return L"Drizzle";
  if (c >= 61 && c <= 67)
    return L"Rain";
  if (c >= 71 && c <= 77)
    return L"Snow";
  if (c >= 80 && c <= 82)
    return L"Rain showers";
  if (c == 85 || c == 86)
    return L"Snow showers";
  if (c >= 95 && c <= 99)
    return L"Thunderstorms";
  return L"Conditions unavailable";
}
inline std::tm local(long long epoch, int offset) {
  std::time_t t = (std::time_t)(epoch + offset);
  return *std::gmtime(&t);
}
inline std::wstring clock(long long epoch, int offset, bool format24) {
  auto t = local(epoch, offset);
  int h = format24 ? t.tm_hour : (t.tm_hour % 12 ? t.tm_hour % 12 : 12);
  wchar_t b[32];
  swprintf(b, 32, format24 ? L"%02d:%02d" : L"%d:%02d", h, t.tm_min);
  return std::wstring(b) + (format24 ? L"" : t.tm_hour < 12 ? L" AM" : L" PM");
}
inline neutron_clock::Scene layout(const Forecast &f, const std::wstring &city, long long now,
                                   long long fetched, bool fahrenheit, bool hourly, bool daily,
                                   bool format24, bool offline) {
  using namespace neutron_clock;
  Scene out;
  unsigned accent = 0x66c8ff;
  std::vector<Period> hours, days;
  for (const auto &p : f.hours)
    if (p.time > now && hours.size() < 8)
      hours.push_back(p);
  auto currentDay = local(now, cityOffset(f.zone, now, f.offset));
  for (const auto &p : f.days) {
    auto day = local(p.time, cityOffset(f.zone, p.time, f.offset));
    if ((day.tm_year > currentDay.tm_year ||
         (day.tm_year == currentDay.tm_year && day.tm_yday >= currentDay.tm_yday)) &&
        days.size() < 8)
      days.push_back(p);
  }
  auto text = [&](std::wstring v, float x, float y, float w, float h, float size,
                  unsigned c = white) { out.push_back({0, x, y, w, h, size, c, v}); };
  auto line = [&](float x, float y, float xx, float yy, float width, unsigned c) {
    out.push_back({1, x, y, xx, yy, width, c, {}});
  };
  auto box = [&](float x, float y, float w, float h, unsigned c) {
    out.push_back({2, x, y, w, h, 0, c, {}});
  };
  auto icon = [&](float x, float y, float scale, int code, bool day) {
    auto seg = [&](float a, float b, float c, float d, unsigned col, float thick = 3) {
      line(x + a * scale, y + b * scale, x + c * scale, y + d * scale, thick * scale, col);
    };
    auto circle = [&](float cx, float cy, float r, unsigned col) {
      for (int i = 0; i < 48; i++) {
        double a = i * 6.283185307 / 48, b = (i + 1) * 6.283185307 / 48;
        seg(cx + cos(a) * r, cy + sin(a) * r, cx + cos(b) * r, cy + sin(b) * r, col);
      }
    };
    if (code < 0) {
      text(L"?", x, y, 64 * scale, 64 * scale, 44 * scale, muted);
      return;
    }
    if (code <= 2) {
      circle(24, 24, 12, day ? 0xffbf56 : 0xa6b8ff);
      if (day)
        for (int i = 0; i < 8; i++) {
          double a = i * 6.283185307 / 8;
          seg(24 + cos(a) * 18, 24 + sin(a) * 18, 24 + cos(a) * 23, 24 + sin(a) * 23, 0xffbf56, 2);
        }
    }
    if (code != 0) {
      unsigned cloud = 0xc6d6e6;
      seg(8, 39, 8, 32, cloud);
      seg(8, 32, 17, 26, cloud);
      seg(17, 26, 27, 29, cloud);
      seg(27, 29, 32, 19, cloud);
      seg(32, 19, 42, 19, cloud);
      seg(42, 19, 50, 30, cloud);
      seg(50, 30, 57, 31, cloud);
      seg(57, 31, 60, 39, cloud);
      seg(60, 39, 8, 39, cloud);
    }
    if (code >= 51 && code <= 86)
      for (int i = 0; i < 3; i++)
        seg(19 + i * 13, 47, 15 + i * 13, 55,
            (code >= 71 && code <= 77) || code >= 85 ? white : accent, 3);
    if (code == 45 || code == 48) {
      seg(8, 48, 57, 48, muted, 2);
      seg(15, 55, 50, 55, muted, 2);
    }
    if (code >= 95) {
      seg(33, 42, 26, 51, 0xffbf56);
      seg(26, 51, 35, 51, 0xffbf56);
      seg(35, 51, 28, 61, 0xffbf56);
    }
  };
  auto today = local(now, cityOffset(f.zone, now, f.offset));
  const wchar_t *weekdays[] = {L"Sunday",   L"Monday", L"Tuesday", L"Wednesday",
                               L"Thursday", L"Friday", L"Saturday"};
  const wchar_t *months[] = {L"January",   L"February", L"March",    L"April",
                             L"May",       L"June",     L"July",     L"August",
                             L"September", L"October",  L"November", L"December"};
  std::wstring dayName = weekdays[today.tm_wday], dateLine = std::to_wstring(today.tm_mday) + L" " +
                                                             months[today.tm_mon] + L" " +
                                                             std::to_wstring(today.tm_year + 1900);
  std::transform(dayName.begin(), dayName.end(), dayName.begin(),
                 [](wchar_t c) { return std::towupper(c); });
  std::transform(dateLine.begin(), dateLine.end(), dateLine.begin(),
                 [](wchar_t c) { return std::towupper(c); });
  text(dayName, 24, 34, 414, 56, 38, accent);
  text(dateLine, 24, 94, 414, 58, 34);
  text(clock(now, cityOffset(f.zone, now, f.offset), format24), 24, 154, 414, 86, 70);
  text(city, 24, 244, 414, 36, 28, accent);
  int currentHeight = hourly && daily ? 350 : hourly || daily ? 540 : 1500;
  box(20, 285, 422, currentHeight, 0x10141c);
  int cy = hourly || daily ? 305 : 480;
  icon(42, cy + 5, 2.0f, f.code, f.day);
  text(value(f.temperature, fahrenheit ? L"°F" : L"°C", fahrenheit), 180, cy, 238, 110, 86);
  text(description(f.code), 32, cy + 130, 398, 56, 34);
  text(L"Feels like " + value(f.feels, L"°", fahrenheit), 32, cy + 192, 398, 38, 26, muted);
  if (!days.empty())
    text(L"High " + value(days[0].high, L"°", fahrenheit) + L"    Low " +
             value(days[0].low, L"°", fahrenheit),
         32, cy + 237, 398, 38, 26);
  text(L"Humidity " + value(f.humidity, L"%") + L"   Wind " + value(f.wind, L" km/h"), 32, cy + 282,
       398, 32, 21, muted);
  int y = 285 + currentHeight + 20;
  if (hourly) {
    text(L"NEXT 8 HOURS", 24, y, 414, 42, 24, accent);
    y += 52;
    for (int i = 0; i < 8; i++) {
      int x = 24 + (i % 2) * 212, top = y + (i / 2) * 88;
      box(x, top, 202, 80, 0x10141c);
      if (i >= (int)hours.size()) {
        text(L"Unavailable", x, top, 202, 80, 21, muted);
        continue;
      }
      const auto &p = hours[i];
      text(clock(p.time, cityOffset(f.zone, p.time, f.offset), format24), x + 5, top + 3, 90, 26,
           21);
      icon(x + 7, top + 28, .62f, p.code, p.day);
      text(value(p.temperature, L"°", fahrenheit), x + 92, top + 1, 101, 41, 32);
      text(value(p.rain, L"% rain"), x + 75, top + 44, 120, 28, 19, accent);
    }
    y += 352 + 16;
  }
  if (daily) {
    text(L"8-DAY OUTLOOK", 24, y, 414, 42, 24, accent);
    y += 50;
    int row = std::min(96, (1824 - y) / 8);
    for (int i = 0; i < 8; i++) {
      int top = y + i * row;
      if (i >= (int)days.size()) {
        text(L"Unavailable", 24, top, 414, row, 22, muted);
        continue;
      }
      const auto &p = days[i];
      auto day = local(p.time, cityOffset(f.zone, p.time, f.offset));
      line(24, top + row - 1, 438, top + row - 1, 1, track);
      text((day.tm_year == today.tm_year && day.tm_yday == today.tm_yday)
               ? L"Today"
               : std::wstring(weekdays[day.tm_wday]).substr(0, 3) + L" " +
                     std::to_wstring(day.tm_mday),
           24, top + 4, 100, row - 8, 23);
      icon(130, top + (row - 52) / 2, .8f, p.code, true);
      text(value(p.low, L"°", fahrenheit) + L" / " + value(p.high, L"°", fahrenheit), 200, top + 2,
           224, row / 2 + 8, 29);
      text(value(p.rain, L"% rain"), 225, top + row / 2 + 4, 180, row / 2 - 6, 19, accent);
    }
  }
  bool stale = offline || now - fetched > 3600;
  text((stale ? L"OFFLINE / SAVED • " : L"Updated ") +
           clock(fetched, cityOffset(f.zone, fetched, f.offset), true),
       24, 1845, 414, 28, 18, stale ? 0xffbf56 : muted);
  text(L"Weather: Open-Meteo.com • CC BY 4.0", 24, 1881, 414, 24, 16, muted);
  return out;
}
} // namespace neutron_weather
