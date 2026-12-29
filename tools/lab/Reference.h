// The reed's equations in double precision, for checking the real-time bank and
// for designing reeds. rk4(): fourth-order Runge-Kutta, the reference.
// step(): the bank's own scheme in double precision.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../../src/reed/ReedSpec.h"

namespace reed {

struct Trace { double fs = 0; std::vector<double> x, v, U; };   // tip height, speed, flow

inline double gapAt(const ReedSpec& r, double x) {
  const double g = x > 0 ? x : (x >= -r.plate ? 0 : x + r.plate);
  return std::sqrt(g * g + r.clearance * r.clearance + r.twist * r.twist);
}
// A curved tongue: two-point Gauss average over the range it crosses the plate in.
inline double area(const ReedSpec& r, double x) {
  const double lo = 0.21132486540518712 * r.curve, hi = 0.78867513459481288 * r.curve;
  return (r.L + r.W) * 0.5 * (gapAt(r, x - lo) + gapAt(r, x - hi));
}
inline double jet(const ReedSpec& r, double S) { return r.jetScale * 0.5 * std::sqrt(S / kPi) + r.jetPlate; }

struct Blow { double p = 600, open = 0.005, close = 1e9, seconds = 1; };   // wind (Pa), pallet opening time, when it shuts
inline double pallet(const Blow& b, double t) {   // opening against time: the travel cubed (ReedBank::setOpening)
  double x = std::min(1.0, std::max(0.0, t / b.open));
  if (t > b.close) x = std::max(0.0, x - (t - b.close) / b.open);
  return std::max(0.01, x * x * x);
}

inline Trace rk4(const ReedSpec& r, const Blow& b, double fs, int keepEvery) {
  const double w = 2 * kPi * r.f1, dt = 1 / fs, Sr = r.L * r.W;
  double s[3] = {0, 0, 0};
  auto f = [&](double t, const double* s, double* d) {
    const double S = area(r, r.set + s[0]), o = pallet(b, t), q = 0.5 * kRho * s[2] * std::fabs(s[2]);
    const double pr = r.Kr * q / (S * S);
    d[0] = s[1];
    d[1] = -w * w * s[0] - 2 * r.zeta * w * s[1] - (pr * Sr + 0.5 * kRho * r.drag * Sr * std::fabs(s[1]) * s[1]) / r.M;
    d[2] = (b.p - r.Kp * q / (o * o * r.hole * r.hole) - pr) * S / (kRho * jet(r, S));
  };
  Trace out; out.fs = fs / keepEvery;
  const long n = std::lround(b.seconds * fs);
  for (long i = 0; i < n; ++i) {
    if (i % keepEvery == 0) { out.x.push_back(r.set + s[0]); out.v.push_back(s[1]); out.U.push_back(s[2]); }
    const double t = i * dt; double a[3], c[3], d[3], e[3], q[3];
    f(t, s, a); for (int j = 0; j < 3; ++j) q[j] = s[j] + dt / 2 * a[j];
    f(t + dt / 2, q, c); for (int j = 0; j < 3; ++j) q[j] = s[j] + dt / 2 * c[j];
    f(t + dt / 2, q, d); for (int j = 0; j < 3; ++j) q[j] = s[j] + dt * d[j];
    f(t + dt, q, e); for (int j = 0; j < 3; ++j) s[j] += dt / 6 * (a[j] + 2 * c[j] + 2 * d[j] + e[j]);
  }
  return out;
}

inline Trace step(const ReedSpec& r, const Blow& b, double fs) {
  const double w = 2 * kPi * r.f1, dt = 1 / fs, Sr = r.L * r.W, wd = w * std::sqrt(1 - r.zeta * r.zeta);
  const double E = std::exp(-r.zeta * w * dt), c = std::cos(wd * dt), s = std::sin(wd * dt), z = r.zeta * w / wd;
  const double a11 = E * (c + z * s), a12 = E * s / wd, a21 = -E * w * w / wd * s, a22 = E * (c - z * s);
  double x = 0, v = 0, U = 0; Trace out; out.fs = fs;
  const long n = std::lround(b.seconds * fs); out.x.reserve(n); out.v.reserve(n); out.U.reserve(n);
  for (long i = 0; i < n; ++i) {
    out.x.push_back(r.set + x); out.v.push_back(v); out.U.push_back(U);
    const double S = area(r, r.set + x + 0.5 * dt * v), o = pallet(b, (i + 0.5) * dt);
    const double A = 2 * kRho * jet(r, S) / (S * dt), B = 0.5 * kRho * (r.Kr / (S * S) + r.Kp / (o * o * r.hole * r.hole));
    const double Um = 2 * (b.p + A * U) / (A + std::sqrt(A * A + 4 * B * (b.p + A * U)));   // the flow half a step on
    const double acc = -(r.Kr * 0.5 * kRho * Um * Um / (S * S) + 0.5 * kRho * r.drag * std::fabs(v) * v) * Sr / r.M;
    v += 0.5 * dt * acc;
    const double nx = a11 * x + a12 * v, nv = a21 * x + a22 * v;
    x = nx; v = nv + 0.5 * dt * acc; U = std::max(0.0, 2 * Um - U);
  }
  return out;
}

struct Tone {
  bool sounds = false;
  double f = 0, cents = 0, swing = 0, level = 0, bright = 0, attack = 0, puff = 0;   // swing: half peak to peak, m; attack: s to -5 dB
  double h[17] = {};
};

inline Tone measure(const ReedSpec& r, const Trace& t) {
  Tone o; const size_t n = t.x.size(), n0 = n * 3 / 4; double mean = 0, hi = -1e9, lo = 1e9;
  for (size_t i = n0; i < n; ++i) { mean += t.x[i]; hi = std::max(hi, t.x[i]); lo = std::min(lo, t.x[i]); }
  mean /= double(n - n0); o.swing = (hi - lo) / 2;
  if (!(o.swing > 2e-3 * r.L) || !(o.swing < 1)) return o;
  double t0 = -1, t1 = -1; int c = 0;
  for (size_t i = n0 + 1; i < n; ++i) if (t.x[i - 1] < mean && t.x[i] >= mean) {
    const double z = double(i - 1) + (mean - t.x[i - 1]) / (t.x[i] - t.x[i - 1]);
    if (t0 < 0) t0 = z; else ++c; t1 = z; }
  if (c < 3) return o;
  o.f = c * t.fs / (t1 - t0); o.cents = 1200 * std::log2(o.f / r.f1);
  auto q = [&](size_t i) { return t.U[i] - kSwept * r.L * r.W * t.v[i]; };
  const size_t a = size_t(std::ceil(t0)), b = size_t(t1); double e = 0, eh = 0;
  for (int k = 1; k <= 16 && k * o.f < 0.45 * t.fs; ++k) {
    double re = 0, im = 0; for (size_t i = a; i < b; ++i) { const double ph = 2 * kPi * k * o.f * double(i) / t.fs; re += q(i) * std::cos(ph); im += q(i) * std::sin(ph); }
    o.h[k] = 2 * std::hypot(re, im) / double(b - a) * 2 * kPi * k * o.f * kRho; e += o.h[k] * o.h[k]; eh += k * o.h[k] * o.h[k]; }
  o.level = 10 * std::log10(e); o.bright = eh / e;
  double up = 0, below = 0; for (size_t i = a; i < b; ++i) { up = std::max(up, t.U[i]); if (t.x[i] < -r.plate) below = std::max(below, t.U[i]); }
  o.puff = below / up;
  const size_t per = size_t(std::lround(t.fs / o.f));
  for (size_t j = 0; (j + 1) * per < n; ++j) { double re = 0, im = 0;
    for (size_t i = j * per; i < (j + 1) * per; ++i) { const double ph = 2 * kPi * o.f * double(i) / t.fs; re += q(i) * std::cos(ph); im += q(i) * std::sin(ph); }
    if (2 * std::hypot(re, im) / double(per) * 2 * kPi * o.f * kRho >= o.h[1] * 0.5623) { o.attack = double(j + 1) * per / t.fs; break; } }
  o.sounds = true; return o;
}

}  // namespace reed
