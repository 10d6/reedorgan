// The Vox Humana: a cardboard paddle on a spindle in front of the reed cells,
// turned by a small air motor on the organ's own wind (docs/MODEL.md, "The fan").
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

class Fan {
 public:
  static constexpr int kZones = 4;   // the keyboard's four groups of reeds, bass to treble

  void reset() { angle_ = kOpen; speed_ = 0; }
  double beats() const { return std::fabs(speed_) / kPi; }   // pulses a second: the paddle is symmetrical, so two a turn
  double angle() const { return angle_; }
  bool still() const { return speed_ == 0; }

  // Moves on by `dt` seconds. valve: how far the stop is drawn. beatsAtNormal:
  // what the builder set it to give at 600 Pa.
  void advance(double dt, double valve, double pressure, double beatsAtNormal) {
    const double w0 = kPi * beatsAtNormal;
    // Set faster than a real one, it gets a stronger motor, brake and weight, so it starts and stops in the same time.
    const double strong = std::max(1.0, beatsAtNormal / 5.25), push = kPush * strong;
    // The motor's push goes as its airflow, the paddle's drag as speed squared: so twice
    // the air gives at most 1.41 times the speed (KB 2.5).
    const double drag = push * (1 - kRub) / (w0 * w0);
    double torque = push * valve * std::sqrt(std::max(0.0, pressure) / 600) - drag * speed_ * std::fabs(speed_);
    double rub = push * kRub;
    if (valve <= 0) {   // pushed in: a brake that eases off as it slows, and a weight that swings it edge-on
      const double c = std::cos(angle_), side = std::sin(2 * angle_); rub += kBrake * strong * std::min(1.0, std::fabs(speed_));
      torque += kCatch * strong * (side + (side < 0 ? -0.25 : 0.25) * c * c);   // the second part: it can't balance flat across the reeds
    }
    const double before = speed_; speed_ += torque * dt;
    const double loss = rub * dt;
    speed_ = speed_ > loss ? speed_ - loss : speed_ < -loss ? speed_ + loss : 0;
    if (valve <= 0 && before * speed_ <= 0 && std::fabs(std::cos(angle_)) < 0.25) { speed_ = 0; angle_ += (nearestOpen() - angle_) * std::min(1.0, 4 * dt); }
    angle_ += speed_ * dt;
    if (angle_ > 64 * kPi) angle_ -= 64 * kPi;
  }

  // How much of zone z's opening the paddle covers, 0 (edge-on) to 1 (flat across it).
  // The card is a little warped, so it doesn't reach every reed at once, and a little off
  // centre, so its two edges differ. It sits towards the treble, so it covers the bass less.
  float cover(int z) const {
    static constexpr double lag[kZones] = {-0.36, -0.12, 0.12, 0.36};
    static constexpr double reach[kZones] = {0.45, 0.75, 1, 1};
    // Parked, the whole card counts as edge-on, so a stopped fan leaves the tone alone.
    const double turning = std::min(1.0, beats() / 1.0), c = std::cos(angle_ - turning * lag[z]);
    return static_cast<float>(reach[z] * std::clamp(c * c * (1 + 0.08 * c), 0.0, 1.0));
  }

 private:
  static constexpr double kPi = 3.14159265358979323846, kOpen = kPi / 2;
  static constexpr double kPush = 12;     // rad/s2 at normal wind: up to speed in about 2.3 s
  static constexpr double kRub = 0.13;    // the bearings' share of that
  static constexpr double kBrake = 5, kCatch = 14;
  double nearestOpen() const { return (std::floor(angle_ / kPi) + 0.5) * kPi; }
  double angle_ = kOpen, speed_ = 0;      // rad, rad/s
};
