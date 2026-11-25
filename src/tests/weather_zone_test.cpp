#include "../weather_zone.h"
#include <cassert>

int main() {
  using neutron_weather::cityOffset;
  // New York spring forward and fall back, UTC instants one second apart.
  assert(cityOffset("America/New_York", 1772953199, 0) == -18000);
  assert(cityOffset("America/New_York", 1772953200, 0) == -14400);
  assert(cityOffset("America/New_York", 1793512799, 0) == -14400);
  assert(cityOffset("America/New_York", 1793512800, 0) == -18000);
  assert(cityOffset("Asia/Kathmandu", 1793512800, 0) == 20700);
}
