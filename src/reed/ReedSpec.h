// One free reed, as its voicer would describe it (SI units). docs/MODEL.md has
// the equations and where each number comes from.
#pragma once
namespace reed {

constexpr double kRho = 1.17;            // air, kg/m3
constexpr double kPi = 3.14159265358979323846;
constexpr double kBrass = 8490;          // kg/m3
constexpr double kSwept = 0.39;          // share of the tongue's area that moves with its tip (a cantilever's first mode)
constexpr double kBlock = 0.64;          // tongue mass -> the mass of the block that stands in for it (0.25 / 0.39)

struct ReedSpec {
  double f1 = 267.6;        // the tongue's own frequency, Hz
  double zeta = 0.003;      // its damping
  double L = 32.8e-3;       // tongue length
  double W = 3.45e-3;       // and width
  double M = 1.6533e-4;     // moving mass (of the equivalent block), kg
  double clearance = 0.05e-3;  // fit: tongue to slot, each side
  double set = 0.3e-3;      // the tip's height above the plate at rest
  double plate = 2e-3;      // thickness the tongue passes through (a dished frame is thin)
  double curve = 0;         // the tongue crosses the plate over this range of tip heights
  double twist = 0;         // extra opening left by a twisted tip, as an equivalent clearance
  double jetScale = 1;      // jet length d = jetScale * 0.5 sqrt(S / pi) + jetPlate
  double jetPlate = 0.7e-3;
  double drag = 1;          // air drag on the tongue
  double Kr = 8;            // loss through the gap
  double Kp = 2.6;          // loss through the pallet hole
  double hole = 2.0e-4;     // pallet hole area, m2
  double cellHz = 0;        // its cell's own resonance, a tube closed at the reed and open at the mouth (0: no cell)
  double tubeHz = 0;        // a qualifying tube instead: a wooden pipe that everything passes through (0: none)
  double swing = 1e-3;      // how far its tip swings to each side at 600 Pa: a full voice (Tuning.h)
  double tubeEdge = 0;      // how much of the reed's edge still gets past it
};

}  // namespace reed
