// What the reeds' sound passes on its way out: the swell's lids, and the wooden case
// (docs/MODEL.md, "Cells, swell and case").
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

#include "reed/F4.h"

class Case {
 public:
  static constexpr int kZones = 4;   // the keyboard in quarters, bass to treble; the lid is split in the middle

  void prepare(double rate) {
    count_ = 0; mode_ = {}; knee_ = coef(800, rate); air_ = coef(5200, rate); hum_ = coef(30, rate);
    // The space round the reeds and keys: 1.15 m wide, 28 cm high, 38 cm deep, lined with felt,
    // cloth and dust. Its standing waves, each heard by how near a node a reed sits.
    constexpr double W = 1.15, H = 0.28, D = 0.38;
    for (int n = 0; n < 12; ++n) for (int m = 0; m < 3; ++m) for (int l = 0; l < 4; ++l) {
      const double f = 171.5 * std::sqrt(n * n / (W * W) + m * m / (H * H) + l * l / (D * D));
      if (f < 60 || f > 1700 || count_ == kModes) continue;
      const double depth = std::cos(m * kPi * 0.3) * std::cos(l * kPi * 0.42) / std::sqrt(1 + f / 700);
      std::array<float, kZones> in; for (int z = 0; z < kZones; ++z) in[std::size_t(z)] = float(depth * std::cos(n * kPi * (z + 0.5) / kZones));
      add(f, 7 + f / 300, rate, in, float(std::cos(n * kPi * 0.22)), float(std::cos(n * kPi * 0.78)));
    }
    for (const double f : {92.0, 137.0, 208.0}) if (count_ < kModes) add(f, 11, rate, {0.8f, 0.8f, 0.8f, 0.8f}, 0.7f, 0.7f);   // the big panels, back and sides
    reset();
  }
  void reset() { for (Four& m : mode_) for (int k = 0; k < 4; ++k) m.a[k] = m.b[k] = 0; low_ = {}; hi_ = {}; lo_ = {}; soft_ = {}; dc_ = {}; first_ = true; ringing_ = false; }

  // Once a block. bass, treble: how open each half of the swell's lid is. body: how much of the case is heard.
  void set(float bass, float treble, float body, int frames) {
    for (int z = 0; z < kZones; ++z) {
      const float o = z < 2 ? bass : treble, hi = 0.10f + 0.90f * o, lo = 0.55f + 0.45f * o;   // shut, it's thin wood with gaps: lows get through
      const std::size_t i = std::size_t(z); if (first_) { hi_[i] = hi; lo_[i] = lo; }
      dHi_[i] = (hi - hi_[i]) / float(frames); dLo_[i] = (lo - lo_[i]) / float(frames);
    }
    if (first_) body_ = body; dBody_ = (body - body_) / float(frames); first_ = false;
  }

  // Once a block, after it. Filters left to die away end in numbers so small that a browser is many
  // times slower with them, and can't be told to drop them as a PC can. At -400 dB, call it silence.
  void rest() {
    for (float& v : low_) drop(v);
    for (float& v : soft_) drop(v);
    for (float& v : dc_) drop(v);
    if (!ringing_) return;
    ringing_ = false;
    for (Four& m : mode_) for (int k = 0; k < 4; ++k) if (std::fabs(m.a[k]) < kNothing && std::fabs(m.b[k]) < kNothing) m.a[k] = m.b[k] = 0; else ringing_ = true;
  }

  // One sample. reeds: each quarter's sound under the lid. knocks: noises of the action, outside it.
  void process(const float* reeds, const float* knocks, const float* panL, const float* panR, float& left, float& right) {
    float in[kZones], l = 0, r = 0; body_ += dBody_;
    for (int z = 0; z < kZones; ++z) { const std::size_t i = std::size_t(z);
      hi_[i] += dHi_[i]; lo_[i] += dLo_[i]; low_[i] += knee_ * (reeds[z] - low_[i]);
      in[z] = hi_[i] * reeds[z] + (lo_[i] - hi_[i]) * low_[i] + knocks[z]; l += in[z] * panL[z]; r += in[z] * panR[z]; }
    using reed::F4; using reed::load; using reed::set1;
    const F4 two = set1(2), i0 = set1(in[0]), i1 = set1(in[1]), i2 = set1(in[2]), i3 = set1(in[3]); F4 ringL = set1(0), ringR = ringL;
    ringing_ = ringing_ || in[0] != 0 || in[1] != 0 || in[2] != 0 || in[3] != 0;
    if (ringing_) for (int k = 0; 4 * k < count_; ++k) { Four& m = mode_[std::size_t(k)];
      const F4 x = (load(m.in[0]) * i0 + load(m.in[1]) * i1) + (load(m.in[2]) * i2 + load(m.in[3]) * i3);
      const F4 a = load(m.a), b = load(m.b), g = load(m.g), v = (a + g * (x - b)) * load(m.n), w = b + g * v;
      store(m.a, two * v - a); store(m.b, two * w - b);
      const F4 y = v * load(m.k); ringL = ringL + y * load(m.left); ringR = ringR + y * load(m.right); }
    l = soften(0, l + body_ * reed::sum(ringL)); r = soften(1, r + body_ * reed::sum(ringR)); left = l; right = r;
  }

 private:
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr int kModes = 64;
  static constexpr float kNothing = 1e-20f;
  static void drop(float& v) { if (std::fabs(v) < kNothing) v = 0; }
  struct Four { float a[4] = {}, b[4] = {}, g[4] = {}, k[4] = {}, n[4] = {}, in[kZones][4] = {}, left[4] = {}, right[4] = {}; };
  static float coef(double hz, double rate) { return float(1 - std::exp(-2 * kPi * hz / rate)); }
  void add(double f, double q, double rate, const std::array<float, kZones>& in, float left, float right) {
    Four& m = mode_[std::size_t(count_ / 4)]; const int i = count_++ % 4; const double g = std::tan(kPi * f / rate), k = 1 / q;
    m.g[i] = float(g); m.k[i] = float(k); m.n[i] = float(1 / (1 + g * (g + k))); m.left[i] = left; m.right[i] = right; for (int z = 0; z < kZones; ++z) m.in[z][i] = in[std::size_t(z)];
  }
  // Cloth, felt and a sound that comes out from under the player's hands: two gentle low-passes. Then no DC.
  float soften(std::size_t c, float x) { float& p = soft_[2 * c]; float& q = soft_[2 * c + 1]; p += air_ * (x - p); q += air_ * (p - q); dc_[c] += hum_ * (q - dc_[c]); return q - dc_[c]; }
  std::array<Four, kModes / 4> mode_{}; int count_ = 0;
  std::array<float, kZones> low_{}, hi_{}, lo_{}, dHi_{}, dLo_{}; std::array<float, 4> soft_{}; std::array<float, 2> dc_{};
  float knee_ = 0, air_ = 0, hum_ = 0, body_ = 0, dBody_ = 0; bool first_ = true, ringing_ = false;   // ringing: the case has something in it
};
