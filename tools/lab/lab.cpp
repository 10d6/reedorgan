// Stage 1's checks and tables. Run with no arguments for everything (CTest does).
//   reed_lab bench            the published reed: pitch, slope, attack, second puff, threshold
//   reed_lab solver           the bank against Runge-Kutta
//   reed_lab scale [all]      every reed at 400, 600 and 900 Pa
//   reed_lab fan              the tremolo: speed, starting and stopping
//   reed_lab wind             the bellows: sag, recovery, treadling, direct wind
//   reed_lab tune <file.h>    each reed's tuning correction (writes src/reed/Tuning.h)
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>
#include "../../src/Fan.h"
#include "../../src/Wind.h"
#include "../../src/reed/ReedBank.h"
#include "../../src/reed/Scale.h"
#include "Reference.h"
using namespace reed;

static int failures = 0;
static void check(bool ok, const char* what) { if (!ok) { ++failures; std::printf("  FAIL: %s\n", what); } }
static ReedSpec published() { ReedSpec r; return r; }   // Adachi et al.'s accordion reed, closer fit (KB §12)

static void bench() {
  std::puts("Published reed (267.6 Hz, 2 mm plate):");
  ReedSpec exact = published(); exact.clearance = 0.14e-3; exact.plate = 1; exact.jetPlate = 0; exact.drag = 0; exact.Kp = 35; exact.hole = 14.8e-3 * 14.6e-3;
  Blow b; b.p = 1000; b.seconds = 4; const Tone a = measure(exact, rk4(exact, b, 500e3, 5));
  std::printf("  as published: %.2f Hz (paper 265.1)\n", a.f); check(std::fabs(a.f - 265.16) < 0.05, "published model's pitch");
  ReedSpec r = published(); r.Kp = 35; r.hole = exact.hole; b.seconds = 2;
  auto at = [&](double p) { Blow q = b; q.p = p; return measure(r, step(r, q, 192e3)); };
  const Tone t = at(1000), lo = at(400); const double slope = (t.f - lo.f) / 0.6, cycles = t.attack * t.f;
  std::printf("  ours: attack %.0f cycles (measured 26-40), slope %.2f Hz/kPa (-2.5), second puff %.2f (0.3-0.4), swing %.1f %% of length\n", cycles, slope, t.puff, 100 * t.swing / r.L);
  check(cycles >= 24 && cycles <= 40, "attack"); check(slope < -2 && slope > -3.1, "pitch slope");
  for (double p : {50., 100., 150., 200., 3500.}) { const Tone s = at(p); std::printf("  %4.0f Pa: %s, %.0f ms, swing %.2f mm\n", p, s.sounds ? "sounds" : "silent", s.attack * 1e3, s.swing * 1e3); if (p == 3500) check(s.sounds, "sounds at 3.5 kPa"); }
}

static Trace viaBank(const ReedSpec& r, const Blow& b, double base, int os) {
  ReedBank k; k.prepare({r}, {0}, base, os); k.setOpening(0, 1, b.open); Trace t; t.fs = base * os; float air[kMaxBuses][8];
  double x = r.set; for (long i = 0; i < std::lround(b.seconds * base); ++i) k.tick([&](float) { const double n = k.tip(0) * 1e-3; t.x.push_back(n); t.v.push_back((n - x) * t.fs); x = n; t.U.push_back(k.flow(0) * 1e-6); return float(b.p); }, air);
  return t;
}
static void solver() {
  std::puts("Bank (float, 4x) against Runge-Kutta (double, 768 kHz), 600 Pa:");
  // Reads inside a tick see the last stored step, so tip and flow are per output sample here.
  for (int m : {17, 29, 41, 60, 77, 89, 101}) { const double f = 440 * std::exp2((m - 69) / 12.0); const ReedSpec r = reedFor(m < 29 ? Set::Sub : m > 89 ? Set::C : Set::A, f); Blow b; b.seconds = std::max(1.0, 60 / f);
    const Tone a = measure(r, rk4(r, b, 768e3, 4)), c = measure(r, viaBank(r, b, 48000, 4));
    const double dc = 1200 * std::log2(c.f / a.f), dl = c.level - a.level, dh = 20 * std::log10((c.h[2] / c.h[1]) / (a.h[2] / a.h[1]));
    std::printf("  m%-3d %8.2f Hz: %+.3f cents, level %+.2f dB, 2nd harmonic %+.2f dB, attack %3.0f / %3.0f ms\n", m, a.f, dc, dl, dh, c.attack * 1e3, a.attack * 1e3);
    check(a.sounds && c.sounds && std::fabs(dc) < 0.5 && std::fabs(dl) < 0.5, "bank matches the reference"); }
}

struct Row { Tone t[3]; }; static const double kWinds[3] = {400, 600, 900};
static double rateFor(double f) { return f > 900 ? 192e3 : f > 200 ? 96e3 : 48e3; }
template <class F> static void parallel(int n, F f) { const int c = std::max(1u, std::thread::hardware_concurrency()); std::vector<std::thread> t; for (int k = 0; k < c; ++k) t.emplace_back([=] { for (int i = k; i < n; i += c) f(i); }); for (auto& x : t) x.join(); }

static void scale(bool all) {
  std::vector<Row> rows(kReeds); std::vector<std::pair<Set, int>> who;
  for (int s = 0; s < kSets; ++s) for (int k = kSetInfo[s].lo; k <= kSetInfo[s].hi; ++k) who.push_back({Set(s), k});
  parallel(kReeds, [&](int i) { const double f = soundingHz(who[i].first, 440 * std::exp2((who[i].second - 69) / 12.0)); const ReedSpec r = reedFor(who[i].first, f);
    for (int p = 0; p < 3; ++p) { Blow b; b.p = kWinds[p]; b.seconds = std::max(0.8, std::min(4.0, 90 / f)); rows[i].t[p] = measure(r, step(r, b, rateFor(f))); } });
  std::puts("Every reed at 400 / 600 / 900 Pa (cents from the tongue's own pitch, attack ms, swing % of length, level dB, brightness):");
  int silent = 0; for (int i = 0; i < kReeds; ++i) { bool ok = true; for (auto& t : rows[i].t) ok = ok && t.sounds; silent += !ok;
    const double f = soundingHz(who[i].first, 440 * std::exp2((who[i].second - 69) / 12.0)); const ReedSpec r = reedFor(who[i].first, f);
    if (!ok || all || (who[i].second - 29) % 12 == 0) { std::printf("  %-22s key %d %7.1f Hz |", kSetInfo[int(who[i].first)].name, who[i].second, f); for (auto& t : rows[i].t) if (t.sounds) std::printf(" %+6.1fc %4.0fms %4.1f%% %6.1fdB %.2f |", t.cents, t.attack * 1e3, 100 * t.swing / r.L, t.level, t.bright); else std::printf(" silent |"); std::puts(""); } }
  std::printf("  %d of %d reeds speak at all three\n", kReeds - silent, kReeds); check(silent == 0, "every reed speaks");
}

static void tune(const char* path) {
  std::vector<double> c(kReeds), sw(kReeds); std::vector<std::pair<Set, int>> who; for (int s = 0; s < kSets; ++s) for (int k = kSetInfo[s].lo; k <= kSetInfo[s].hi; ++k) who.push_back({Set(s), k});
  parallel(kReeds, [&](int i) { const double f = soundingHz(who[i].first, 440 * std::exp2((who[i].second - 69) / 12.0)); ReedSpec r = reedFor(who[i].first, f); double cents = 0;
    for (int n = 0; n < 5; ++n) { r.f1 = f * std::exp2(cents / 1200); Blow b; b.seconds = std::max(1.0, 120 / f); const Tone t = measure(r, step(r, b, rateFor(f))); if (!t.sounds) break; sw[i] = t.swing * 1e3; cents -= 1200 * std::log2(t.f / f); } c[i] = cents; });
  std::FILE* o = std::fopen(path, "w"); if (!o) { ++failures; return; }
  std::fprintf(o, "// Generated by `reed_lab tune`: how many cents sharp each tongue is filed so that it\n// sounds in tune at 600 Pa. Order: Scale.h's reedAt(). Regenerate after changing the reeds.\n#pragma once\nnamespace reed {\nconstexpr float kFiled[%d] = {", kReeds);
  for (int i = 0; i < kReeds; ++i) std::fprintf(o, "%s%.2ff", i % 12 ? ", " : i ? ",\n    " : "\n    ", c[i]);
  std::fprintf(o, "};\n// and how far its tip then swings to each side, mm\nconstexpr float kSwing[%d] = {", kReeds);
  for (int i = 0; i < kReeds; ++i) std::fprintf(o, "%s%.4gf", i % 12 ? ", " : i ? ",\n    " : "\n    ", sw[i] > 0 ? sw[i] : 1.0001);
  std::fputs("};\n}  // namespace reed\n", o); std::fclose(o); std::printf("wrote %s\n", path);
}

static void speed() {
  std::vector<ReedSpec> v; for (int s = 0; s < kSets; ++s) for (int k = kSetInfo[s].lo; k <= kSetInfo[s].hi; ++k) v.push_back(reedFor(Set(s), soundingHz(Set(s), 440 * std::exp2((k - 69) / 12.0))));
  for (int n : {24, 90, kReeds, -90}) { const bool voiced = n < 0; n = std::abs(n); ReedBank b; b.prepare(v, std::vector<int>(v.size(), 0), 48000, 4); if (voiced) b.setVoicing(1, 0.5f, 0.5f); for (int i = 0; i < n; ++i) b.setOpening(i, 1, 0.005); float air[kMaxBuses][8]; Decimator d; d.prepare(4); float a = 0, out[kMaxBuses];
    const auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 48000; ++i) { b.tick([](float) { return 600.f; }, air); d.process(air, 1, out); a += out[0]; }
    std::printf("  %3d reeds: %.1f %% of a core%s%s\n", n, 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(), voiced ? " with Bloom" : "", std::isfinite(a) ? "" : " NOT FINITE"); check(std::isfinite(a), "finite"); }
}

static void fan() {
  std::puts("Fan tremolo (a rebuilt one: 5.25 beats/s; twice the air, at most 1.41 times the speed):");
  double at[3]; int n = 0; const double dt = 32 / 48000.0;
  for (double set : {2.5, 8., 12., 20.}) {   // the slowest and faster than any real one: as quick to start and stop, and it still parks
    double up = 0, stop = 0, slowest = 0; bool parks = true; Fan f; f.reset();
    for (double t = 0; t < 10; t += dt) { f.advance(dt, 1, 600, set); if (up == 0 && f.beats() > 0.9 * set) up = t; } const double got = f.beats();
    for (int i = 0; i < 400; ++i) { for (int k = 0; k < 7; ++k) f.advance(dt, 1, 600, set); Fan g = f; stop = 0; for (double t = 0; t < 6; t += dt) { g.advance(dt, 0, 600, set); if (stop == 0 && g.still()) stop = t; } parks = parks && g.still() && g.cover(3) < 0.01f; slowest = std::max(slowest, stop); }
    std::printf("  set to %4.1f: %.2f beats/s, up to speed in %.1f s, stops within %.1f s\n", set, got, up, slowest); check(std::fabs(got - set) < 0.1 && up < 3 && slowest < 3.5 && parks, "the fan at other speeds"); }
  for (double p : {300., 600., 900.}) {
    Fan f; f.reset(); double t = 0, up = 0; for (; t < 10; t += dt) { f.advance(dt, 1, p, 5.25); if (up == 0 && f.beats() > 0.9 * 5.25 * std::pow(p / 600, 0.25)) up = t; }
    at[n++] = f.beats(); double stop = 0; for (t = 0; t < 20; t += dt) { f.advance(dt, 0, p, 5.25); if (stop == 0 && f.still()) stop = t; }
    std::printf("  %3.0f Pa: %.2f beats/s, up to speed in %.1f s, stops in %.1f s\n", p, at[n - 1], up, stop);
    check(f.still() && stop > 0.5 && stop < 3, "the fan stops"); for (int z = 0; z < Fan::kZones; ++z) check(f.cover(z) < 0.01f, "a parked fan is out of the way");
  }
  bool parks = true; for (int i = 0; i < 400; ++i) {   // let go at any moment, it must end clear of the reeds
    Fan f; f.reset(); for (int k = 0; k < 6000 + 7 * i; ++k) f.advance(dt, 1, 300 + 1.5 * i, 5.25); for (double t = 0; t < 6; t += dt) f.advance(dt, 0, 600, 5.25);
    parks = parks && f.still() && f.cover(3) < 0.01f; }
  check(parks, "parks clear of the reeds from any angle");
  check(std::fabs(at[1] - 5.25) < 0.05, "beats at normal wind"); check(at[2] / at[0] < std::sqrt(std::sqrt(3.0)) * 1.1 && at[2] > at[1] && at[1] > at[0], "speed follows the wind, gently");
}

// Reeds and bellows together, printed twice a second.
struct Organ {
  std::vector<ReedSpec> v; ReedBank bank; Wind wind; Wind::Player who; double t = 0, low = 1e9, high = 0; float air[kMaxBuses][8];
  Organ() { for (int s = 0; s < kSets; ++s) for (int k = kSetInfo[s].lo; k <= kSetInfo[s].hi; ++k) v.push_back(reedFor(Set(s), soundingHz(Set(s), 440 * std::exp2((k - 69) / 12.0)))); bank.prepare(v, std::vector<int>(v.size(), 0), 48000, 4); wind.prepare(1 / 192000.0); }
  void keys(std::initializer_list<int> ks, std::initializer_list<Set> sets, float open) { for (int k : ks) for (Set s : sets) if (hasReed(s, k)) bank.setOpening(reedAt(s, k), open, 0.01); }
  void run(double seconds, bool print = false) { low = 1e9; high = 0; const int blocks = int(seconds * 1500); for (int b = 0; b < blocks; ++b) {
      wind.advance(32 / 48000.0, who, 0); for (int i = 0; i < 32; ++i) bank.tick([this](float f) { return wind.step(f); }, air);
      low = std::min(low, wind.reservoir()); high = std::max(high, wind.reservoir()); t += 32 / 48000.0; if (print && b % 750 == 749) std::printf(" %.0f", wind.reservoir()); } if (print) std::puts(""); }
};
static void windTest() {
  std::puts("Wind (reservoir, Pa, each half second):");
  { Organ o; o.run(3); std::printf("  resting: %.0f-%.0f\n", o.low, o.high); check(o.low > 570 && o.high < 630, "rests where it's aimed");
    o.keys({53, 60, 65, 69}, {Set::A, Set::B}, 1); std::printf("  four-part chord, two sets:"); o.run(4, true); const double four = o.low; o.run(3); std::printf("    settled: %.0f-%.0f\n", o.low, o.high);
    check(four > 520 && four < 595, "a small chord sags a little"); check(o.low > 540, "and the player holds it");
    const auto all = {Set::A, Set::B, Set::C, Set::D, Set::Sub}; o.keys({29, 41, 48, 53, 57, 60, 65, 69, 72, 77}, all, 1); std::printf("  ten notes, every set:"); o.run(5, true); o.run(20); std::printf("    after 25 s: %.0f-%.0f\n", o.low, o.high);
    check(o.low < 560 && o.low > 300, "full organ sags more, and still sounds"); o.keys({29, 41, 48, 53, 57, 60, 65, 69, 72, 77}, all, 0); std::printf("  let go:"); o.run(4, true); check(o.high < 960, "the safety valve holds"); check(std::fabs(o.wind.reservoir() - 600) < 60, "and it recovers"); }
  { Organ o; o.who.automatic = false; o.run(1); check(o.high < 1, "no feet, no wind"); int strokes = 0; double at = 0; for (; strokes < 12 && at == 0; ) { o.who.foot = {strokes % 2 == 0 ? 1.0 : 0.0, strokes % 2 == 1 ? 1.0 : 0.0}; ++strokes; o.run(3); if (o.wind.reservoir() > 880) at = o.t; }
    std::printf("  by foot, nothing sounding: full after %d strokes\n", strokes); check(strokes >= 3 && strokes <= 6, "about four strokes fill it (a sound reservoir: four or fewer)");
    o.who.foot = {}; double s = 0; while (o.wind.reservoir() > Wind::kSlack && s < 600) { o.wind.advance(0.01, o.who, 0); s += 0.01; } std::printf("  left alone: slack after %.0f s\n", s); check(s > 90 && s < 400, "it takes minutes to sigh open"); }
  { Organ o; o.who.direct = true; o.run(1); o.keys({53, 60, 65, 69}, {Set::A, Set::B}, 1); std::printf("  direct wind, aim 600 then 850 then 350:"); o.run(2, true); o.who.aim = 850; o.run(0.5, true); const double up = o.wind.reservoir(); o.who.aim = 350; o.run(1, true); std::printf("    up %.0f, down %.0f\n", up, o.wind.reservoir()); check(up > 760 && o.wind.reservoir() < 430, "without the reservoir the wind follows the feet"); }
  { Organ o; o.run(1); o.keys({53, 60, 65, 69}, {Set::A, Set::B}, 1); o.run(1); std::printf("  reservoir, aim 600 then 0 then 900:"); o.who.aim = 0; o.run(2, true); check(o.wind.reservoir() < 60, "pumping can fall to nothing"); o.who.aim = 900; o.run(3, true); check(o.wind.reservoir() > 780, "and swell back"); }
}

int main(int argc, char** argv) {
  const char* c = argc > 1 ? argv[1] : ""; const bool every = !*c;
  if (every || !std::strcmp(c, "bench")) bench();
  if (every || !std::strcmp(c, "solver")) solver();
  if (every || !std::strcmp(c, "scale")) scale(argc > 2);
  if (every || !std::strcmp(c, "fan")) fan();
  if (every || !std::strcmp(c, "wind")) windTest();
  if (every || !std::strcmp(c, "speed")) { std::puts("Speed at 48 kHz, 4x:"); speed(); }
  if (!std::strcmp(c, "tune") && argc > 2) tune(argv[2]);
  std::printf(failures ? "%d FAILED\n" : "all passed\n", failures); return failures != 0;
}
