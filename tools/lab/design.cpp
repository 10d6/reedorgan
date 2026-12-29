// Searches for a voicing at each pitch that speaks at 400, 600 and 900 Pa in a
// realistic time, staying near Milne's sizes. Prints one line per pitch; the laws
// in src/reed/Scale.h are smooth curves through these.
#include <cstdio>
#include <random>
#include <thread>
#include "Reference.h"
using namespace reed;

static ReedSpec make(double f, const double* q) {   // q: logs of L, load, set, clearance, plate
  ReedSpec r; r.f1 = f; r.L = std::exp(q[0]); r.W = std::min(0.25 * r.L, 12.7e-3);
  const double t = f * r.L * r.L / 565; r.M = kBlock * kBrass * r.L * r.W * t * std::exp(q[1]);
  r.set = std::exp(q[2]); r.clearance = std::exp(q[3]); r.plate = std::exp(q[4]); r.curve = 0.2 * r.set; return r;
}
static double sq(double x) { return x * x; }
static double cost(double f, const double* q, const double* prior, const double* sd, bool say) {
  double c = 0; for (int i = 0; i < 5; ++i) c += sq((q[i] - prior[i]) / sd[i]);
  const ReedSpec r = make(f, q); const double target = std::min(15 / f + 0.006, 0.22); double pit[3];
  int k = 0; for (double p : {400., 600., 900.}) {
    Blow b; b.p = p; b.open = 0.012; b.seconds = std::max(0.6, std::min(3.0, 70 / f));
    const double fs = f > 900 ? 192e3 : f > 200 ? 96e3 : 48e3; const Tone t = measure(r, step(r, b, fs));
    if (say) std::printf(" | %4.0f: %5.1fc %4.1f%% %3.0fms", p, t.cents, 100 * t.swing / r.L, t.attack * 1e3);
    if (!t.sounds) return c + 300 - 0; pit[k++] = t.cents;
    c += sq(std::log(std::max(t.attack, 1.5 / f) / target) / 0.35);
    c += sq(std::max(0.0, std::log(0.035 / (t.swing / r.L))) / 0.2) + sq(std::max(0.0, std::log((t.swing / r.L) / 0.12)) / 0.2);
  }
  return c + sq((pit[2] - pit[0]) / 12) + sq(pit[1] / 40);
}
int main(int argc, char** argv) {
  std::vector<int> notes; for (int m = 17; m <= 101; m += 3) notes.push_back(m);
  const int tries = argc > 1 ? std::atoi(argv[1]) : 1500; std::vector<std::vector<double>> best(notes.size());
  auto work = [&](int part) { for (size_t n = part; n < notes.size(); n += 2) {
    const double f = 440 * std::exp2((notes[n] - 69) / 12.0); std::mt19937 g(notes[n]); std::normal_distribution<double> N;
    const double L = std::min(0.100, 0.0250 * std::pow(f / 261.6, f > 261.6 ? -0.70 : -0.72));
    const double prior[5] = {std::log(L), f < 90 ? std::log(std::pow(90 / f, 1.0)) : 0, std::log(0.012 * L * (f < 90 ? 90 / f : 1)), std::log(0.045e-3 * std::pow(261.6 / f, 0.4)), std::log(1.0e-3)};
    const double sd[5] = {0.2, 0.35, 0.6, 0.45, 0.4}; double q[5], b[5], cb = 1e9;
    for (int i = 0; i < 5; ++i) b[i] = prior[i];
    for (int k = 0; k < tries; ++k) { const double s = k < tries / 2 ? 1.0 : 0.25; const double* ctr = k < tries / 2 ? prior : b;
      for (int i = 0; i < 5; ++i) q[i] = ctr[i] + s * sd[i] * N(g);
      if (q[1] < 0) q[1] = 0; const double c = cost(f, q, prior, sd, false); if (c < cb) { cb = c; std::copy(q, q + 5, b); } }
    best[n] = {b[0], b[1], b[2], b[3], b[4], cb}; } };
  std::thread a(work, 0), b(work, 1); a.join(); b.join();
  for (size_t n = 0; n < notes.size(); ++n) { const double f = 440 * std::exp2((notes[n] - 69) / 12.0); const auto& q = best[n]; const double z[5] = {0, 0, 0, 0, 0}, o[5] = {1, 1, 1, 1, 1};
    std::printf("m%-3d %7.1f cost %5.1f L %5.1f load %.2f set %.3f fit %.3f plate %.2f", notes[n], f, q[5], 1e3 * std::exp(q[0]), std::exp(q[1]), 1e3 * std::exp(q[2]), 1e3 * std::exp(q[3]), 1e3 * std::exp(q[4]));
    cost(f, q.data(), z, o, true); std::puts(""); }
}
