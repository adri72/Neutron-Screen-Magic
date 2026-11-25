#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

// Platform-independent native particle renderer. No browser, GPU API, or runtime.
namespace neutron_flow {
struct Settings {
  int design = 0, palette = 0, density = 900, glow = 2;
  float speed = 1.f;
  uint32_t seed = 1741;
};
class Field {
  struct Particle {
    float x, y, age, life, tint;
  };
  int width, height;
  std::vector<float> light;
  std::vector<Particle> particles;
  std::mt19937 rng;
  uint32_t seed = 0;
  float phase = 0;
  int design = -1;
  std::array<float, 4> offsets{};
  float random() { return std::generate_canonical<float, 24>(rng); }
  void spawn(Particle &p, bool stagger) {
    p = {random() * width, random() * height, 0, 4 + random() * 12, random()};
    if (stagger)
      p.age = random() * p.life;
  }
  static std::array<float, 3> color(float t, int palette) {
    static const float colors[4][3][3] = {{{25, 105, 255}, {240, 45, 180}, {35, 225, 255}},
                                          {{15, 170, 160}, {80, 245, 220}, {70, 105, 240}},
                                          {{245, 80, 25}, {255, 190, 55}, {240, 45, 100}},
                                          {{115, 130, 160}, {225, 235, 255}, {255, 255, 255}}};
    auto &c = colors[std::clamp(palette, 0, 3)];
    float x = t * 2;
    int a = std::min(1, (int)x);
    float f = x - a;
    return {c[a][0] * (1 - f) + c[a + 1][0] * f, c[a][1] * (1 - f) + c[a + 1][1] * f,
            c[a][2] * (1 - f) + c[a + 1][2] * f};
  }
  void plot(float x, float y, const std::array<float, 3> &c, float strength, int glow) {
    int radius = glow + 1;
    for (int oy = -radius; oy <= radius; oy++)
      for (int ox = -radius; ox <= radius; ox++) {
        int px = (int)x + ox, py = (int)y + oy;
        if (px < 0 || py < 0 || px >= width || py >= height)
          continue;
        float d = ox * ox + oy * oy;
        float a = strength * std::exp(-d / (.7f + glow * .65f));
        size_t i = (size_t(py) * width + px) * 3;
        for (int k = 0; k < 3; k++)
          light[i + k] += c[k] * a;
      }
  }
  void line(float x, float y, float xx, float yy, const std::array<float, 3> &c, float strength,
            int glow) {
    int n = std::clamp((int)std::ceil(std::max(std::abs(xx - x), std::abs(yy - y))), 1, 2048);
    for (int i = 0; i <= n; i++)
      plot(x + (xx - x) * i / n, y + (yy - y) * i / n, c, strength, glow);
  }
  void waves(const Settings &s) {
    float complexity = 2.f + s.density / 600.f;
    for (int y = 0; y < height; y++)
      for (int x = 0; x < width; x++) {
        float nx = float(x) / width, ny = float(y) / height;
        float v = ny * complexity + std::sin(nx * 4 + phase * 3 + offsets[0]) * .35f +
                  std::sin(nx * 8 - ny * 3 - phase * 2 + offsets[1]) * .15f;
        float band = .5f + .5f * std::sin(v * 6.2831853f + phase * 4);
        float shine = std::pow(band, 12.f - s.glow * 2.f), body = std::pow(band, 2.f) * .12f;
        auto c = color(.5f + .5f * std::sin(v * 2 + phase), s.palette);
        size_t i = (size_t(y) * width + x) * 3;
        for (int k = 0; k < 3; k++)
          light[i + k] = c[k] * (shine * .8f + body);
      }
  }
  void stars(const Settings &s, float dt) {
    float cx = width * (.5f + .09f * std::sin(phase)),
          cy = height * (.5f + .07f * std::cos(phase * .8f));
    for (auto &p : particles) {
      if (p.life != 1000) {
        p.x = (random() * 2 - 1) * width * 1.5f;
        p.y = (random() * 2 - 1) * height * 1.5f;
        p.age = .15f + random() * 3;
        p.life = 1000;
      }
      float old = p.age;
      p.age -= dt * s.speed * .6f;
      if (p.age < .12f) {
        p.x = (random() * 2 - 1) * width * 1.5f;
        p.y = (random() * 2 - 1) * height * 1.5f;
        p.age = 3;
        continue;
      }
      float x = cx + p.x / old, y = cy + p.y / old, xx = cx + p.x / p.age, yy = cy + p.y / p.age;
      if (std::max(x, xx) < -8 || std::min(x, xx) > width + 8 || std::max(y, yy) < -8 ||
          std::min(y, yy) > height + 8)
        continue;
      line(x, y, xx, yy, color(p.tint, s.palette), .12f + .16f / (p.age + .3f),
           std::clamp(s.glow, 0, 3));
    }
  }
  void orbits(const Settings &s) {
    int rings = 3 + std::clamp(s.density, 150, 2400) / 300;
    float cx = width * .5f, cy = height * .5f;
    for (int r = 0; r < rings; r++) {
      float radius = width * (.24f + r * .055f), tilt = .35f + r * .31f + offsets[0],
            angle = phase * (1 + r * .11f) + offsets[1];
      float px = 0, py = 0;
      auto c = color(float(r) / std::max(1, rings - 1), s.palette);
      for (int j = 0; j <= 180; j++) {
        float a = j * 6.2831853f / 180, xx = std::cos(a) * radius, yy = std::sin(a) * radius;
        float u = xx * std::cos(angle) - yy * std::cos(tilt) * std::sin(angle),
              v = xx * std::sin(angle) + yy * std::cos(tilt) * std::cos(angle);
        float x = cx + u, y = cy + v * 2.7f;
        if (j)
          line(px, py, x, y, c, .05f, std::clamp(s.glow, 0, 3));
        px = x;
        py = y;
      }
      float a = phase * (3 + r * .23f) + r, xx = std::cos(a) * radius, yy = std::sin(a) * radius;
      plot(cx + xx * std::cos(angle) - yy * std::cos(tilt) * std::sin(angle),
           cy + (xx * std::sin(angle) + yy * std::cos(tilt) * std::cos(angle)) * 2.7f, c, 1.3f,
           std::clamp(s.glow + 1, 0, 4));
    }
  }

public:
  Field(int w, int h) : width(w), height(h), light(size_t(w) * h * 3, 0) {}
  void step(const Settings &s, float dt) {
    dt = std::clamp(dt, .001f, .2f);
    if (seed != s.seed || design != s.design || particles.empty()) {
      design = s.design;
      seed = s.seed;
      rng.seed(seed);
      phase = 0;
      for (auto &x : offsets)
        x = random() * 6.2831853f;
      std::fill(light.begin(), light.end(), 0);
      particles.clear();
    }
    size_t count = (size_t)std::clamp(s.density, 150, 2400), old = particles.size();
    particles.resize(count);
    for (size_t i = old; i < count; i++)
      spawn(particles[i], true);
    float fade = std::exp(-dt * .85f);
    for (auto &x : light)
      x *= fade;
    phase += dt * .12f * std::clamp(s.speed, .25f, 2.f);
    if (s.design == 1) {
      waves(s);
      return;
    }
    if (s.design == 2) {
      stars(s, dt);
      return;
    }
    if (s.design == 3) {
      orbits(s);
      return;
    }
    for (auto &p : particles) {
      p.age += dt;
      float nx = p.x / width, ny = p.y / width;
      // Curl-like harmonic field: broad rivers, eddies and slowly changing paths.
      float a = std::sin(nx * 5.2f + offsets[0] + phase) * 1.5f +
                std::cos(ny * 3.1f + offsets[1] - phase * .7f) * 1.3f +
                std::sin((nx + ny) * 2.4f + offsets[2] + phase * .4f);
      float vx = std::cos(a) * 24 * s.speed, vy = std::sin(a) * 24 * s.speed;
      float dx = vx * dt, dy = vy * dt;
      int steps = std::max(1, (int)std::ceil(std::max(std::abs(dx), std::abs(dy))));
      auto c = color(p.tint, s.palette);
      float envelope = std::min(1.f, std::min(p.age, p.life - p.age) * 1.5f);
      float intensity = .22f * dt * 10 / steps * std::max(0.f, envelope);
      for (int j = 1; j <= steps; j++)
        plot(p.x + dx * j / steps, p.y + dy * j / steps, c, intensity, std::clamp(s.glow, 0, 3));
      p.x += dx;
      p.y += dy;
      if (p.age >= p.life || p.x < 0 || p.y < 0 || p.x >= width || p.y >= height)
        spawn(p, false);
    }
  }
  std::vector<uint8_t> rgb(int outWidth, int outHeight) const {
    std::vector<uint8_t> out(size_t(outWidth) * outHeight * 3);
    for (int y = 0; y < outHeight; y++)
      for (int x = 0; x < outWidth; x++) {
        float sx = x * (width - 1.f) / std::max(1, outWidth - 1),
              sy = y * (height - 1.f) / std::max(1, outHeight - 1);
        int ix = (int)sx, iy = (int)sy;
        float fx = sx - ix, fy = sy - iy;
        for (int k = 0; k < 3; k++) {
          auto at = [&](int xx, int yy) {
            return light[(size_t(std::min(yy, height - 1)) * width + std::min(xx, width - 1)) * 3 +
                         k];
          };
          float v = (at(ix, iy) * (1 - fx) + at(ix + 1, iy) * fx) * (1 - fy) +
                    (at(ix, iy + 1) * (1 - fx) + at(ix + 1, iy + 1) * fx) * fy;
          out[(size_t(y) * outWidth + x) * 3 + k] = (uint8_t)std::clamp(v, 0.f, 255.f);
        }
      }
    return out;
  }
};
} // namespace neutron_flow
