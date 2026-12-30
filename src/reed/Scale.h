// The organ's 317 reeds: seven sets and the size of every tongue in them.
//
// The laws are smooth curves through voicings that tools/lab/design.cpp found:
// at every pitch, one that speaks at 400, 600 and 900 Pa in about 15 cycles
// (at most 0.22 s) while staying near Milne's sizes. docs/MODEL.md §4.
#pragma once
#include <algorithm>
#include <cmath>
#include "ReedSpec.h"

namespace reed {

enum class Set { A, B, C, D, Sub, E, F };   // Melodia/Diapason, Dolce/Dulciana, Viola/Flute 4', Vox Jubilante, Sub-bass 16', treble Melodia, Bourdon 16'
constexpr int kSets = 7;
constexpr int kLowKey = 29, kHighKey = 89, kSplit = 60;   // F1-F6; treble stops start at C4

struct SetInfo { const char* name; int lo, hi, shift; };   // the keys it covers; semitones from key to pitch
constexpr SetInfo kSetInfo[kSets] = {
    {"Melodia / Diapason 8'", 29, 89, 0}, {"Dolce / Dulciana 8'", 29, 89, 0}, {"Viola / Flute 4'", 29, 89, 12}, {"Vox Jubilante 8'", 60, 89, 0}, {"Sub-bass 16'", 29, 41, -12},
    {"Melodia (treble) 8'", 60, 89, 0}, {"Bourdon 16'", 29, 89, -12}};

constexpr int firstReed(Set s) { int n = 0; for (int i = 0; i < int(s); ++i) n += kSetInfo[i].hi - kSetInfo[i].lo + 1; return n; }
constexpr int kReeds = firstReed(Set::F) + 61;
static_assert(kReeds == 317);
inline bool hasReed(Set s, int key) { return key >= kSetInfo[int(s)].lo && key <= kSetInfo[int(s)].hi; }
inline int reedAt(Set s, int key) { return firstReed(s) + key - kSetInfo[int(s)].lo; }

// The celeste is tuned sharp: 3 beats a second at middle C, more above (Milne).
inline double celesteHz(double f) { return 3.0 * std::sqrt(f / 261.6256); }
// The pitch reed (s, key) should sound at, given the key's own pitch in Hz.
inline double soundingHz(Set s, double keyHz) {
  const double f = keyHz * std::exp2(kSetInfo[int(s)].shift / 12.0);
  return s == Set::D ? f + celesteHz(f) : f;
}

inline ReedSpec reedFor(Set s, double hz) {
  const double u = std::log2(hz / 261.6256);
  auto law = [u](double c3, double c2, double c1, double c0) { return std::exp(((c3 * u + c2) * u + c1) * u + c0); };
  ReedSpec r; r.f1 = hz;
  r.L = 1e-3 * law(0.0162, -0.0035, -0.6583, 3.0503);
  const double load = std::max(1.0, u < 0 ? law(-0.0128, 0.1817, 0.1585, 0.0058) : 1.0);   // bass tongues are thickened or weighted
  r.set = 1e-3 * law(-0.0053, -0.0166, -0.5567, -1.2605);
  r.clearance = 1e-3 * law(0.0118, -0.0262, -0.4352, -3.2369);
  r.plate = 1e-3 * law(-0.0065, 0.0127, -0.2651, -0.2238);
  // What makes one stop differ from another: width, curve and twist (Milne's rules, KB §2.4).
  double width = 0.25, curve = 0.2, twist = 0.3, bend = 1.0;
  double cell = 1;   // taller, longer cells for the full-toned stops (KB §2.3)
  switch (s) {
    case Set::A: cell = 1.1; break;                                          // full and round
    case Set::B: width = 0.17; curve = 0.45; twist = 0.7; bend = 1.2; break;   // narrow and curved: soft
    case Set::C: width = 0.21; curve = 0.35; twist = 0.5; bend = 1.5; break;
    case Set::D: width = 0.16; curve = 0.10; twist = 0.0; bend = 0.7; cell = 0.85; break;   // narrow and flat: keen
    case Set::Sub: width = 0.25; curve = 0.3; twist = 0.5; bend = 0.3; break;
    // The flutes: wide, curved and twisted, each speaking into a wooden tube.
    case Set::E: width = 0.32; curve = 0.45; twist = 0.7; bend = 1.4; r.tubeHz = 1.7 * hz; r.tubeEdge = 0.7; break;
    case Set::F: width = 0.30; curve = 0.45; twist = 0.7; bend = 1.0; r.tubeHz = 1.9 * hz; r.tubeEdge = 0.65; break;
  }
  // As long as a real tongue of this pitch (KB §2.4; r.L is the model's own), its frame, and the open end.
  r.cellHz = 343 / (4 * (0.040 * std::pow(hz / 130, -0.45) * cell + 0.011));
  r.W = std::min(width * r.L, 12.7e-3);
  // A curved tongue: small swings barely chop the air, so a note starts pure and brightens as it
  // grows. The tip stands higher for it, which keeps the settled tone where it was.
  // `curve` is the bend that would give the same settled tone lying flat; `bend` the real one.
  r.curve = bend * r.set; r.set += 0.5 * (r.curve - curve * r.set); r.twist = twist * r.clearance;
  r.M = kBlock * kBrass * r.L * r.W * (hz * r.L * r.L / 565) * load;   // a brass tongue of the thickness that gives hz
  return r;
}

}  // namespace reed
