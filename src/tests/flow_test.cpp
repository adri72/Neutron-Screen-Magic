#include "../flow_field.h"
#include <cassert>
#include <iostream>
int main() {
  neutron_flow::Settings s;
  neutron_flow::Field live(100, 240);
  std::vector<std::vector<uint8_t>> designs;
  for (int design = 0; design < 4; design++) {
    s.design = design;
    neutron_flow::Field a(100, 240), b(100, 240);
    for (int i = 0; i < 30; i++) {
      a.step(s, .1f);
      b.step(s, .1f);
    }
    auto image = a.rgb(100, 240);
    assert(image == b.rgb(100, 240));
    a.step(s, .1f);
    assert(image != a.rgb(100, 240));
    for (auto &previous : designs)
      assert(previous != image);
    designs.push_back(image);
    s.seed++;
    b.step(s, .1f);
    assert(image != b.rgb(100, 240));
    for (int density : {150, 2400})
      for (int glow : {0, 3}) {
        s.density = density;
        s.glow = glow;
        s.palette = 3;
        s.speed = 2;
        live.step(s, .2f);
        assert(live.rgb(100, 240).size() == 100 * 240 * 3);
      }
  }
  std::cout << "Four designs: deterministic output, motion, distinct images, seed reset, live "
               "switching and setting extremes passed\n";
}
