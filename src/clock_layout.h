#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include <cstdio>
namespace neutron_clock {
struct Item {
  int type;
  float x, y, w, h, size;
  unsigned color;
  std::wstring text;
};
using Scene = std::vector<Item>;
constexpr unsigned white = 0xf5f7fc, muted = 0x929baa, track = 0x262c3a;
inline bool leap(int y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
inline int days(int y, int m) {
  const int n[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return n[m - 1] + (m == 2 && leap(y));
}
inline int ordinal(int y, int m, int d) {
  for (int i = 1; i < m; i++)
    d += days(y, i);
  return d;
}
inline int weekday(int y, int m, int d) {
  const int a[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3)
    y--;
  return (y + y / 4 - y / 100 + y / 400 + a[m - 1] + d) % 7;
}
inline int isoWeeks(int y) {
  int d = weekday(y, 1, 1);
  return d == 4 || (d == 3 && leap(y)) ? 53 : 52;
}
inline int isoWeek(int y, int m, int d) {
  int wd = (weekday(y, m, d) + 6) % 7 + 1;
  int w = (ordinal(y, m, d) - wd + 10) / 7;
  if (w < 1)
    return isoWeeks(y - 1);
  if (w > isoWeeks(y))
    return 1;
  return w;
}
inline std::wstring num(int n, bool pad = false) {
  auto v = std::to_wstring(n);
  return pad && n < 10 ? L"0" + v : v;
}
struct Snapshot {
  int year = 2026, month = 11, day = 22, hour = 10, minute = 8, second = 35;
  unsigned long long uptime = 0;
  double memory = 0, cpu = -1, gpu = -1;
  int utcHour = 15, utcMinute = 8;
};
struct Config {
  int design = 0;
  unsigned accent = 0xffab40;
  bool format24 = false, seconds = false, date = true, sensors = false;
  int zoneOffset = 0;
};
inline Scene layout(const Snapshot &t, const Config &s) {
  Scene out;
  const double pi = 3.141592653589793;
  unsigned ac = s.accent;
  auto text = [&](std::wstring v, float x, float y, float w, float h, float size,
                  unsigned c = white) { out.push_back({0, x, y, w, h, size, c, v}); };
  auto line = [&](float x, float y, float xx, float yy, float width, unsigned c) {
    out.push_back({1, x, y, xx, yy, width, c, {}});
  };
  auto box = [&](float x, float y, float w, float h, unsigned c) {
    out.push_back({2, x, y, w, h, 0, c, {}});
  };
  auto ring = [&](float cx, float cy, float r, double p, float thick) {
    for (int i = 0; i < 360; i++) {
      double a = i * pi / 180, b = (i + 1) * pi / 180;
      line(cx + sin(a) * r, cy - cos(a) * r, cx + sin(b) * r, cy - cos(b) * r, thick,
           i < 360 * std::clamp(p, 0., 1.) ? ac : track);
    }
  };
  auto bar = [&](int y, std::wstring label, double v) {
    text(label, 30, y, 402, 35, 22, muted);
    box(30, y + 48, 402, 12, track);
    box(30, y + 48, 402 * std::clamp(v, 0., 1.), 12, ac);
  };
  auto sep = [&](int y) { line(30, y, 432, y, 1, track); };
  const wchar_t *months[] = {L"JANUARY",   L"FEBRUARY", L"MARCH",    L"APRIL",
                             L"MAY",       L"JUNE",     L"JULY",     L"AUGUST",
                             L"SEPTEMBER", L"OCTOBER",  L"NOVEMBER", L"DECEMBER"};
  const wchar_t *weekdays[] = {L"SUNDAY",   L"MONDAY", L"TUESDAY", L"WEDNESDAY",
                               L"THURSDAY", L"FRIDAY", L"SATURDAY"};
  int hr = s.format24 ? t.hour : (t.hour % 12 ? t.hour % 12 : 12);
  std::wstring clock = num(hr, true) + L":" + num(t.minute, true);
  std::wstring suffix = s.format24 ? L"24 HOUR" : t.hour < 12 ? L"AM" : L"PM";
  auto date = [&]() {
    if (!s.date)
      return;
    text(weekdays[weekday(t.year, t.month, t.day)], 24, 34, 414, 56, 38, ac);
    text(num(t.day) + L" " + months[t.month - 1] + L" " + num(t.year), 24, 94, 414, 58, 34);
  };
  auto calendar = [&](int top) {
    text(std::wstring(months[t.month - 1]) + L" " + num(t.year), 30, top, 402, 48, 30, ac);
    const wchar_t *names[] = {L"M", L"T", L"W", L"T", L"F", L"S", L"S"};
    int first = (weekday(t.year, t.month, 1) + 6) % 7;
    for (int i = 0; i < 7; i++)
      text(names[i], 28 + i * 58, top + 62, 58, 36, 23, muted);
    for (int d = 1; d <= days(t.year, t.month); d++) {
      int cell = first + d - 1, x = 28 + (cell % 7) * 58, y = top + 110 + (cell / 7) * 57;
      if (d == t.day)
        box(x + 5, y + 3, 48, 48, ac);
      text(num(d), x, y, 58, 54, 27, d == t.day ? 0x080b10 : white);
    }
  };
  date();
  if (s.design == 3) {
    int centers[] = {450, 1000, 1550};
    int nums[] = {hr, t.minute, s.seconds ? t.second : t.day};
    const wchar_t *labels[] = {L"HOURS", L"MINUTES", s.seconds ? L"SECONDS" : L"DAY OF MONTH"};
    double progress[] = {(t.hour % (s.format24 ? 24 : 12) + t.minute / 60.) /
                             (s.format24 ? 24. : 12.),
                         (t.minute + (s.seconds ? t.second / 60. : 0)) / 60.,
                         s.seconds ? t.second / 60. : double(t.day) / days(t.year, t.month)};
    for (int i = 0; i < 3; i++) {
      ring(231, centers[i], 190, progress[i], 15);
      text(num(nums[i], i < 2 || s.seconds), 48, centers[i] - 118, 366, 205, 186);
      text(labels[i], 60, centers[i] + 94, 342, 48, 26, ac);
    }
    text(suffix, 30, 1796, 402, 58, 30, muted);
  } else if (s.design == 0) {
    int cy = 450;
    ring(231, cy, 197, 1, 5);
    for (int i = 0; i < 60; i++) {
      double a = i * pi / 30;
      int r = i % 5 ? 178 : 160;
      line(231 + sin(a) * r, cy - cos(a) * r, 231 + sin(a) * 188, cy - cos(a) * 188, i % 5 ? 2 : 6,
           i % 5 ? muted : ac);
    }
    for (int i = 1; i <= 12; i++) {
      double a = i * pi / 6;
      text(num(i), 231 + sin(a) * 133 - 24, cy - cos(a) * 133 - 22, 48, 44, 30);
    }
    auto hand = [&](double a, int len, int thick, unsigned c) {
      line(231, cy, 231 + sin(a) * len, cy - cos(a) * len, thick, c);
    };
    hand((t.hour % 12 + t.minute / 60.) * pi / 6, 100, 10, white);
    hand((t.minute + (s.seconds ? t.second / 60. : 0)) * pi / 30, 147, 6, white);
    if (s.seconds)
      hand(t.second * pi / 30, 166, 3, ac);
    ring(231, cy, 7, 1, 6);
    text(clock, 24, 704, 414, 130, 100);
    text(suffix + (s.seconds ? L"  /  " + num(t.second, true) + L" SEC" : L"  /  LOCAL TIME"), 30,
         840, 402, 48, 25, ac);
    sep(920);
    calendar(976);
    bar(1540, L"DAY PROGRESS", (t.hour * 60 + t.minute) / 1440.);
    text(L"WEEK " + num(isoWeek(t.year, t.month, t.day)), 30, 1670, 402, 60, 38);
    text(L"DAY " + num(ordinal(t.year, t.month, t.day)) + L" OF " + num(leap(t.year) ? 366 : 365),
         30, 1750, 402, 50, 25, muted);
  } else if (s.design == 1) {
    text(L"LOCAL TIME", 30, 218, 402, 40, 25, ac);
    text(clock, 24, 268, 414, 152, 112);
    text(suffix + (s.seconds ? L"  •  " + num(t.second, true) + L" SECONDS" : L""), 30, 438, 402,
         48, 27, muted);
    sep(530);
    int total = (t.utcHour * 60 + t.utcMinute + s.zoneOffset * 60 + 1440) % 1440;
    std::wstring zone =
        L"UTC" +
        (s.zoneOffset ? std::wstring(s.zoneOffset > 0 ? L"+" : L"") + num(s.zoneOffset) : L"");
    text(zone + L" / SECOND TIME", 30, 574, 402, 42, 24, ac);
    text(num(total / 60, true) + L":" + num(total % 60, true), 30, 628, 402, 106, 80);
    sep(788);
    text(L"SYSTEM UPTIME", 30, 836, 402, 44, 24, ac);
    auto h = t.uptime / 3600;
    text(num(int(h / 24)) + L"d " + num(int(h % 24), true) + L"h " +
             num(int(t.uptime / 60 % 60), true) + L"m",
         30, 894, 402, 80, 48);
    sep(1020);
    bar(1070, L"MEMORY USED  " + num(int(t.memory)) + L"%", t.memory / 100.);
    if (s.sensors) {
      auto temp = [&](double v) {
        return v < 0 ? std::wstring(L"—") : num(int(std::round(v))) + L" °C";
      };
      text(L"CPU", 30, 1215, 190, 44, 25, ac);
      text(L"GPU", 242, 1215, 190, 44, 25, ac);
      text(temp(t.cpu), 30, 1270, 190, 100, 54);
      text(temp(t.gpu), 242, 1270, 190, 100, 54);
    } else {
      text(L"WEEK " + num(isoWeek(t.year, t.month, t.day)), 30, 1230, 402, 75, 44);
      text(L"DAY " + num(ordinal(t.year, t.month, t.day)) + L" OF THE YEAR", 30, 1320, 402, 48, 25,
           muted);
    }
    sep(1440);
    bar(1510, L"DAY PROGRESS", (t.hour * 60 + t.minute) / 1440.);
    bar(1650, L"YEAR PROGRESS",
        double(ordinal(t.year, t.month, t.day) - 1 + (t.hour * 60 + t.minute) / 1440.) /
            (leap(t.year) ? 366 : 365));
    text(L"NEUTRON / MISSION CONTROL", 30, 1810, 402, 46, 22, muted);
  } else {
    text(clock, 24, 230, 414, 145, 108);
    text(suffix + (s.seconds ? L"  /  " + num(t.second, true) + L" SEC" : L""), 30, 395, 402, 48,
         28, ac);
    sep(502);
    calendar(570);
    sep(1070);
    text(L"WEEK", 30, 1120, 190, 42, 24, muted);
    text(L"DAY OF YEAR", 242, 1120, 190, 42, 24, muted);
    text(num(isoWeek(t.year, t.month, t.day)), 30, 1170, 190, 100, 76);
    text(num(ordinal(t.year, t.month, t.day)), 242, 1170, 190, 100, 76);
    bar(1370, L"MONTH PROGRESS",
        double(t.day - 1 + (t.hour * 60 + t.minute) / 1440.) / days(t.year, t.month));
    bar(1520, L"YEAR PROGRESS",
        double(ordinal(t.year, t.month, t.day) - 1) / (leap(t.year) ? 366 : 365));
    text(num(days(t.year, t.month) - t.day) + L" DAYS LEFT THIS MONTH", 30, 1690, 402, 62, 28, ac);
    text(L"NEUTRON / CALENDAR", 30, 1810, 402, 46, 22, muted);
  }
  return out;
}
} // namespace neutron_clock
