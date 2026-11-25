#pragma once

// Windows ships ICU with the supported Windows 10/11 releases. Use the
// forecast's IANA zone directly so a DST boundary can occur between rows.
#include <cstdint>
#include <string>
#ifdef _WIN32
extern "C" {
__declspec(dllimport) void *ucal_open(const char16_t *, int32_t, const char *, int32_t, int32_t *);
__declspec(dllimport) void ucal_setMillis(void *, double, int32_t *);
__declspec(dllimport) int32_t ucal_get(const void *, int32_t, int32_t *);
__declspec(dllimport) void ucal_close(void *);
}
#endif

namespace neutron_weather {
inline int cityOffset(const std::string &zone, long long timestamp, int fallback) {
#ifdef _WIN32
  if (zone.empty())
    return fallback;
  const std::u16string id(zone.begin(), zone.end());
  int32_t status = 0;
  void *calendar = ucal_open(id.data(), static_cast<int32_t>(id.size()), "en", 1, &status);
  if (!calendar)
    return fallback;
  ucal_setMillis(calendar, static_cast<double>(timestamp) * 1000, &status);
  constexpr int zoneOffset = 15, daylightOffset = 16;
  const int standard = ucal_get(calendar, zoneOffset, &status);
  const int daylight = ucal_get(calendar, daylightOffset, &status);
  ucal_close(calendar);
  if (status <= 0)
    return (standard + daylight) / 1000;
#endif
  return fallback;
}
} // namespace neutron_weather
