// Many free reeds on one wind supply, four at a time (docs/MODEL.md §3).
//
// Runs at a multiple of the output rate (the gap's edges alias otherwise).
// Each step moves every tongue exactly as a damped oscillator, half-kicked on
// either side by the pressure on it, and solves the flow through the gap
// implicitly: a quadratic, so no iteration, and stable however small the gap.
//
// Units inside, to keep floats near 1: tip height mm, speed m/s, area mm2,
// flow m/s x mm2 (= mL/s), pressure Pa.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "F4.h"
#include "ReedSpec.h"

namespace reed {

constexpr int kMaxBuses = 4;

class ReedBank {
 public:
  // Allocates. busOf[i] is which output reed i sounds in.
  void prepare(const std::vector<ReedSpec>& specs, const std::vector<int>& busOf, double baseRate, int oversample) {
    os_ = oversample; dt_ = 1.0 / (baseRate * oversample); base_ = baseRate;
    lanes_.assign((specs.size() + 3) / 4, Lane{}); reeds_.assign(specs.size(), Reed{});
    for (Lane& l : lanes_) for (int k = 0; k < 4; ++k) clear(l, k);
    used_ = 0; total_ = 0; ease_ = float(1 - std::exp(-1 / (0.002 * base_)));
    for (std::size_t i = 0; i < specs.size(); ++i) {
      const ReedSpec& r = specs[i]; Coefs& c = reeds_[i].c; const double Sr = r.L * r.W;
      reeds_[i].spec = r; reeds_[i].bus = busOf[i];
      c.x0lo = float((r.set - 0.21132486540518712 * r.curve) * 1e3); c.x0hi = float((r.set - 0.78867513459481288 * r.curve) * 1e3);
      c.per = float(0.5 * (r.L + r.W) * 1e3); c.fit2 = float((r.clearance * r.clearance + r.twist * r.twist) * 1e6); c.plate = float(r.plate * 1e3);
      c.jetS = float(2 * kRho / dt_ * r.jetScale * 0.5 / std::sqrt(kPi) * 1e-3); c.jetP = float(2 * kRho / dt_ * r.jetPlate);
      c.loss = float(0.5 * kRho * r.Kr); c.hole = float(0.5 * kRho * r.Kp / (r.hole * r.hole * 1e12));
      c.push = float(0.5 * dt_ * Sr / r.M); c.drag = float(0.5 * kRho * r.drag); c.swept = float(kSwept * Sr * 1e6);
      if (r.cellHz > 0) { const double g = std::tan(kPi * r.cellHz * dt_), k = 1 / kCellQ; c.cg = float(g); c.cn = float(1 / (1 + g * (g + k))); c.ck = float(k * kCellGain); }
      if (r.tubeHz > 0) { const double g = std::tan(kPi * r.tubeHz * dt_), k = 1 / kTubeQ; c.cg = float(g); c.cn = float(1 / (1 + g * (g + k))); c.ck = float(r.tubeEdge); c.cl = 1; c.cd = 0; }
      setFrequency(int(i), r.f1);
    }
  }
  int size() const { return int(reeds_.size()); }

  // The tongue's own frequency. Safe while it sounds.
  void setFrequency(int i, double f1) {
    Reed& r = reeds_[std::size_t(i)]; if (r.f == f1) return; r.f = f1;
    // Stiffness follows, at the same mass: near enough what a tuner's scraping does.
    const double w = 2 * kPi * f1, z = r.spec.zeta, wd = w * std::sqrt(1 - z * z), th = wd * dt_, s = std::sin(th), hs = std::sin(th / 2);
    const double E = std::exp(-z * w * dt_), Em1 = std::expm1(-z * w * dt_), cm1 = -2 * hs * hs, q = z * w / wd;
    // Stored as differences from 1: a slow reed turns by under 0.001 rad a step.
    r.c.a11 = float(Em1 + E * (cm1 + q * s)); r.c.a12 = float(E * s / wd * 1e3);
    r.c.still = float(std::exp(-2 * std::max(0.008 * w, 10.0) * dt_));   // with the pallet shut
    r.c.a21 = float(-E * w * w / wd * s * 1e-3); r.c.a22 = float(Em1 + E * (cm1 - q * s));
    if (r.slot >= 0) turn(lanes_[std::size_t(r.slot / 4)], r.slot % 4, r.c);
  }
  // Lifts reed i's pallet to `amount` of its travel (0 shut, 1 fully open), the whole travel
  // taking `seconds`. A stop's mute is the same thing: a half-drawn stop lifts part way.
  // The opening goes as the travel cubed: soft leather lifts off its seat bit by bit, and the
  // reed's gap is so much smaller than the hole that only the last of the travel throttles it.
  void setOpening(int i, float amount, double seconds) {
    Reed& r = reeds_[std::size_t(i)]; if (r.slot < 0) { if (amount <= kShut) return; seat(r, i); }
    Lane& l = lanes_[std::size_t(r.slot / 4)]; const int k = r.slot % 4;
    l.target[k] = std::max(amount, kShut); l.rate[k] = float(1.0 / std::max(1.0, seconds * base_));
  }
  // Heard at once by a silent reed, over a few ms by a sounding one.
  void setLevel(int i, float gain) { Reed& r = reeds_[std::size_t(i)]; r.level = gain; if (r.slot >= 0) lanes_[std::size_t(r.slot / 4)].goal[r.slot % 4] = gain; }
  void silence() { for (Reed& r : reeds_) if (r.slot >= 0) unseat(r); used_ = 0; total_ = 0; }
  int sounding() const { int n = 0; for (const Reed& r : reeds_) n += r.slot >= 0; return n; }
  // For tests and meters: reed i's tip height (mm) and flow (mL/s).
  float tip(int i) const { const Reed& r = reeds_[std::size_t(i)]; return float(r.spec.set * 1e3) + (r.slot < 0 ? 0 : lanes_[std::size_t(r.slot / 4)].x[r.slot % 4]); }
  float flow(int i) const { const Reed& r = reeds_[std::size_t(i)]; return r.slot < 0 ? 0 : lanes_[std::size_t(r.slot / 4)].U[r.slot % 4]; }

  // One output-rate sample: `os` steps. wind(flow) is called before each step with
  // the bank's total flow (mL/s) and returns the pressure (Pa). air[bus][step] gets
  // each step's volume flow through the cells (mL/s); its rate of change is the sound.
  template <class Wind> void tick(Wind&& wind, float air[kMaxBuses][8]) {
    for (int n = 0; n < used_; ++n) pallets(lanes_[std::size_t(n)]);
    while (used_ > 0 && lanes_[std::size_t(used_ - 1)].reeds == 0) --used_;
    const F4 zero = set1(0), half = set1(0.5f), one = set1(1), two = set1(2), four = set1(4);
    for (int s = 0; s < os_; ++s) {
      const F4 p = set1(wind(total_)); float busSum[kMaxBuses] = {}; F4 tot = zero;
      for (int n = 0; n < used_; ++n) {
        Lane& l = lanes_[std::size_t(n)];
        const F4 x = load(l.x), v0 = load(l.v), U0 = load(l.U), a12 = load(l.a12), fit = load(l.fit2), e = load(l.plate), loss = load(l.loss);
        const F4 mid = x + half * a12 * v0, lo = load(l.x0lo) + mid, hi = load(l.x0hi) + mid;
        const F4 gl = max(lo, zero) + max(zero - lo - e, zero), gh = max(hi, zero) + max(zero - hi - e, zero);
        const F4 S = load(l.per) * (sqrt(gl * gl + fit) + sqrt(gh * gh + fit));   // the gap's area
        const F4 inv = one / S, A = (load(l.jetS) * sqrt(S) + load(l.jetP)) * inv;
        const F4 B = loss * inv * inv + load(l.B), rhs = p + A * U0;
        const F4 Um = two * rhs / (A + sqrt(A * A + four * B * rhs)), jet = Um * inv;
        const F4 kick = zero - load(l.push) * (loss * jet * jet + load(l.drag) * abs(v0) * v0), v = v0 + kick;
        const F4 nx = x + (load(l.a11) * x + a12 * v), nv = (v + (load(l.a21) * x + load(l.a22) * v) + kick) * load(l.hold), U = max(two * Um - U0, zero);
        store(l.x, nx); store(l.v, nv); store(l.U, U);
        tot = tot + U;
        // What leaves the cell: the jet less the air the tongue sweeps, which a shut pallet holds in.
        F4 q = U * load(l.heard) - load(l.sweptNow) * nv;
        // The cell it sits in rings a little at its own pitch; a tube passes the low part and some edge.
        const F4 cg = load(l.cg), cb = load(l.cb), ca = load(l.ca), cv = (ca + cg * (q - cb)) * load(l.cn), cw = cb + cg * cv;
        store(l.ca, two * cv - ca); store(l.cb, two * cw - cb); q = q * load(l.cd) + cv * load(l.ck) + cw * load(l.cl);
        if (l.oneBus) busSum[l.bus[0]] += sum(q);
        else { float t[4]; store(t, q); for (int k = 0; k < 4; ++k) busSum[l.bus[k]] += t[k]; }
      }
      total_ = sum(tot);
      for (int b = 0; b < kMaxBuses; ++b) air[b][s] = busSum[b];
    }
  }

 private:
  static constexpr double kCellQ = 3.5, kCellGain = 1.0, kTubeQ = 1.1;   // felt, leather and a wide mouth damp it: 6 dB at its peak
  static constexpr float kShut = 0, kLeak = 0.0005f, kRing = 0.10f;   // a shut pallet still counts as this open to the flow, which is not heard; and how much of the shut-in tongue is
  struct Coefs { float a11 = 0, a12 = 0, a21 = 0, a22 = 0, x0lo = 0, x0hi = 0, per = 1, fit2 = 1, plate = 1, jetS = 0, jetP = 1, loss = 0, hole = 0, push = 0, drag = 0, swept = 0, cg = 0, cn = 0, ck = 0, cd = 1, cl = 0, still = 1; };
  struct Reed { ReedSpec spec; Coefs c; double f = 0; float level = 1; int bus = 0, slot = -1; };
  // Four slots. Reeds take one while they sound, the first free: the cost follows what's played.
  struct Lane {
    float x[4], v[4], U[4], a11[4], a12[4], a21[4], a22[4], x0lo[4], x0hi[4], per[4], fit2[4], plate[4], jetS[4], jetP[4], loss[4], B[4], push[4], drag[4], swept[4], sweptNow[4], level[4], goal[4], heard[4], hole[4], ca[4], cb[4], cg[4], cn[4], ck[4], cd[4], cl[4], hold[4], still_[4];
    float open[4], rate[4], target[4]; int bus[4], reed[4], still[4]; bool oneBus = true; int reeds = 0;
  };
  static void turn(Lane& l, int k, const Coefs& c) { l.a11[k] = c.a11; l.a12[k] = c.a12; l.a21[k] = c.a21; l.a22[k] = c.a22; l.still_[k] = c.still; }
  static void fill(Lane& l, int k, const Coefs& c) {
    turn(l, k, c); l.x[k] = l.v[k] = l.U[k] = 0; l.x0lo[k] = c.x0lo; l.x0hi[k] = c.x0hi; l.per[k] = c.per; l.fit2[k] = c.fit2; l.plate[k] = c.plate; l.jetS[k] = c.jetS; l.jetP[k] = c.jetP;
    l.loss[k] = c.loss; l.push[k] = c.push; l.drag[k] = c.drag; l.swept[k] = c.swept; l.sweptNow[k] = 0; l.heard[k] = 0; l.ca[k] = l.cb[k] = 0; l.cg[k] = c.cg; l.cn[k] = c.cn; l.ck[k] = c.ck; l.cd[k] = c.cd; l.cl[k] = c.cl; l.hold[k] = 1; l.hole[k] = c.hole; l.B[k] = 1e12f; l.open[k] = kShut; l.rate[k] = 1; l.target[k] = kShut; l.still[k] = 0;
  }
  static void clear(Lane& l, int k) { fill(l, k, Coefs{}); l.reed[k] = -1; l.level[k] = l.goal[k] = 0; l.bus[k] = 0; }
  static void buses(Lane& l) {   // an empty slot adds nothing, so it can count as its neighbours' bus
    int b = -1; l.oneBus = true; for (int k = 0; k < 4; ++k) if (l.reed[k] >= 0) { if (b >= 0 && l.bus[k] != b) l.oneBus = false; b = l.bus[k]; }
    if (b >= 0) for (int k = 0; k < 4; ++k) if (l.reed[k] < 0) l.bus[k] = b;
  }
  void seat(Reed& r, int i) {
    int n = 0; while (lanes_[std::size_t(n)].reeds == 4) ++n;   // there's a slot for every reed
    Lane& l = lanes_[std::size_t(n)]; int k = 0; while (l.reed[k] >= 0) ++k;
    fill(l, k, r.c); l.reed[k] = i; l.level[k] = l.goal[k] = r.level; l.bus[k] = r.bus; ++l.reeds; r.slot = 4 * n + k; buses(l); used_ = std::max(used_, n + 1);
  }
  void unseat(Reed& r) { Lane& l = lanes_[std::size_t(r.slot / 4)]; clear(l, r.slot % 4); --l.reeds; r.slot = -1; buses(l); }

  void pallets(Lane& l) {
    for (int k = 0; k < 4; ++k) {
      if (l.reed[k] < 0) continue;
      l.open[k] = l.open[k] < l.target[k] ? std::min(l.target[k], l.open[k] + l.rate[k]) : std::max(l.target[k], l.open[k] - l.rate[k]);
      l.level[k] += ease_ * (l.goal[k] - l.level[k]);
      const float area = std::max(l.open[k] * l.open[k] * l.open[k], kLeak);
      l.B[k] = l.hole[k] / (area * area);
      // A shut pallet traps the air the tongue sweeps, but a little still sounds through the cell's
      // mouth: the reed rings on, faint and pure, while that air brings it to rest.
      l.sweptNow[k] = l.swept[k] * l.level[k] * std::max(area, kRing); l.hold[k] = l.open[k] > 0.3f ? 1.f : l.still_[k];
      l.heard[k] = l.level[k] * std::min(1.f, l.open[k] * 12);   // the last of the leak closes without a step
      // Shut: the tongue rings down in its cell. Forget it after a second.
      if (l.target[k] > kShut || l.open[k] > kShut) l.still[k] = 0;
      else if (++l.still[k] > int(base_)) unseat(reeds_[std::size_t(l.reed[k])]);
    }
  }

  std::vector<Lane> lanes_; std::vector<Reed> reeds_;
  double dt_ = 1, base_ = 48000; int os_ = 4, used_ = 0; float total_ = 0, ease_ = 1;
};

// The bank's output for one bus: rate of change of the flow, brought down to the
// output rate through a linear-phase low-pass (flat to 0.42, -80 dB from 0.58 of it).
class Decimator {
 public:
  void prepare(int oversample) {
    os_ = oversample; n_ = 32 * os_; taps_.assign(std::size_t(n_), 0); hist_.assign(std::size_t(2 * n_), 0); pos_ = 0; last_ = 0;
    double sum = 0; const double fc = 0.5 / os_, beta = 8.0;
    auto i0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= x / (2 * k); s += t * t; } return s; };
    std::vector<double> h(std::size_t(n_), 0.0);
    for (int i = 0; i < n_; ++i) { const double t = i - (n_ - 1) / 2.0, u = 2.0 * i / (n_ - 1) - 1;
      h[std::size_t(i)] = std::sin(2 * kPi * fc * t) / (kPi * t) * i0(beta * std::sqrt(std::max(0.0, 1 - u * u))) / i0(beta); sum += h[std::size_t(i)]; }
    for (int i = 0; i < n_; ++i) taps_[std::size_t(i)] = float(h[std::size_t(i)] / sum);
  }
  float process(const float* flow, float scale) {
    for (int s = 0; s < os_; ++s) { const float d = (flow[s] - last_) * scale; last_ = flow[s]; hist_[std::size_t(pos_)] = hist_[std::size_t(pos_ + n_)] = d; if (++pos_ == n_) pos_ = 0; }
    const float* h = hist_.data() + pos_; F4 a = set1(0); for (int i = 0; i < n_; i += 4) a = a + load(h + i) * load(taps_.data() + i);
    return sum(a);
  }
 private:
  std::vector<float> taps_, hist_; int os_ = 4, n_ = 128, pos_ = 0; float last_ = 0;
};

}  // namespace reed
