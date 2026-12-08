#include "../weather_zone.h"
#include <cassert>
#include "../display_locale.h"

int main() {
  using namespace display_locale;
  Date date{2026, 12, 7};
  assert(date.line(L"en-US") == L"December 7, 2026");
  const auto uk = date.line(L"en-GB");
  assert(uk == L"7 December 2026" || uk == L"07 December 2026");
  assert(timeText(18, 5, System, -1, false, L"en-GB") == L"18:05");
  assert(timeText(18, 5, System, -1, false, L"en-US").find(L"6:05") == 0);
  assert(timeText(0, 5, Twelve, -1, true).find(L"12") == 0);
  assert(timeText(0, 5, TwentyFour).find(L"00") == 0);
  using neutron_weather::cityOffset;
  // New York spring forward and fall back, UTC instants one second apart.
  assert(cityOffset("America/New_York", 1772953199, 0) == -18000);
  assert(cityOffset("America/New_York", 1772953200, 0) == -14400);
  assert(cityOffset("America/New_York", 1793512799, 0) == -14400);
  assert(cityOffset("America/New_York", 1793512800, 0) == -18000);
  assert(cityOffset("Asia/Kathmandu", 1793512800, 0) == 20700);
}
