#pragma once
#include <string>
#include <ctime>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace display_locale {
enum TimeMode { System, Twelve, TwentyFour };
struct Date {
  int year, month, day;
#ifdef _WIN32
  std::wstring format(const wchar_t *pattern = nullptr, DWORD flags = 0,
                      const wchar_t *locale = LOCALE_NAME_USER_DEFAULT) const {
    SYSTEMTIME t{};
    t.wYear = year;
    t.wMonth = month;
    t.wDay = day;
    wchar_t out[512]{};
    GetDateFormatEx(locale, flags, &t, pattern, out, 512, nullptr);
    return out;
  }
  std::wstring weekday(bool abbreviated = false) const {
    return format(abbreviated ? L"ddd" : L"dddd");
  }
  std::wstring monthTitle() const { return format(nullptr, DATE_YEARMONTH); }
  std::wstring full(const wchar_t *locale = LOCALE_NAME_USER_DEFAULT) const {
    return format(nullptr, DATE_LONGDATE, locale);
  }
  std::wstring line(const wchar_t *locale = LOCALE_NAME_USER_DEFAULT) const {
    // Windows long dates may already include the weekday displayed above this line.
    auto value = full(locale);
    for (auto pattern : {L"dddd", L"ddd"}) {
      auto name = format(pattern, 0, locale);
      if (name.empty())
        continue;
      const wchar_t *padding = L" ,.-/،、\u00a0\u202f";
      if (value.compare(0, name.size(), name) == 0) {
        auto start = value.find_first_not_of(padding, name.size());
        if (start != std::wstring::npos)
          return value.substr(start);
      }
      if (value.size() > name.size() &&
          value.compare(value.size() - name.size(), name.size(), name) == 0) {
        value.resize(value.size() - name.size());
        value.erase(value.find_last_not_of(padding) + 1);
        break;
      }
    }
    return value;
  }
#else
  // Portable layout tests run without Windows regional settings.
  std::wstring line() const {
    return std::to_wstring(year) + L"-" + std::to_wstring(month) + L"-" + std::to_wstring(day);
  }
  std::wstring monthTitle() const { return std::to_wstring(month); }
  std::wstring weekday(bool = false) const {
    std::tm t{};
    t.tm_year = year - 1900;
    t.tm_mon = month - 1;
    t.tm_mday = day;
    t.tm_hour = 12;
    std::mktime(&t);
    wchar_t b[64]{};
    std::wcsftime(b, 64, L"%A", &t);
    return b;
  }
#endif
};
inline std::wstring info(unsigned key) {
#ifdef _WIN32
  wchar_t out[128]{};
  GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, key, out, 128);
  return out;
#else
  return {};
#endif
}
inline bool is24(int mode) {
#ifdef _WIN32
  if (mode == System)
    return info(LOCALE_ITIME) == L"1";
#endif
  return mode == TwentyFour;
}
inline int firstDay() {
#ifdef _WIN32
  auto d = info(LOCALE_IFIRSTDAYOFWEEK);
  if (!d.empty())
    return (d.front() - L'0' + 1) % 7;
#endif
  return 1;
}
inline std::wstring dayLabel(int sundayBased) {
#ifdef _WIN32
  return info(LOCALE_SSHORTESTDAYNAME1 + (sundayBased + 6) % 7);
#else
  return Date{2023, 1, sundayBased + 1}.weekday().substr(0, 1);
#endif
}
inline std::wstring period(int hour) {
#ifdef _WIN32
  auto p = info(hour < 12 ? LOCALE_S1159 : LOCALE_S2359);
  if (!p.empty())
    return p;
#endif
  return hour < 12 ? L"AM" : L"PM";
}
inline std::wstring timeText(int h, int m, int mode, int seconds = -1, bool split = false,
                             const wchar_t *locale = nullptr) {
#ifdef _WIN32
  SYSTEMTIME t{};
  t.wHour = h;
  t.wMinute = m;
  t.wSecond = seconds < 0 ? 0 : seconds;
  wchar_t out[256]{};
  if (mode == System &&
      GetTimeFormatEx(locale, (seconds < 0 ? TIME_NOSECONDS : 0) | (split ? TIME_NOTIMEMARKER : 0),
                      &t, nullptr, out, 256))
    return out;
  auto sep = info(LOCALE_STIME);
#else
  std::wstring sep;
#endif
  if (sep.empty())
    sep = L":";
  auto two = [](int n) { return (n < 10 ? L"0" : L"") + std::to_wstring(n); };
  bool military = is24(mode);
  auto result = (military ? two(h) : std::to_wstring((h + 11) % 12 + 1)) + sep + two(m);
  if (seconds >= 0)
    result += sep + two(seconds);
  if (!military && !split)
    result += L" " + period(h);
  return result;
}
} // namespace display_locale
