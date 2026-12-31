// The wind: two feeders under the feet, a sprung reservoir, and the chest the reeds
// draw from (docs/MODEL.md, "The wind"). Pressures are how far below the room's, Pa;
// air in mL, flows in mL/s.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

class Wind {
 public:
  static constexpr double kSlack = 250;     // Pa: below this the reservoir hangs open and stores nothing
  static constexpr double kRelief = 930;    // its safety valve starts to open
  static constexpr double kRoom = 34;       // mL a Pa: 24 litres over the spring's range
  static constexpr double kDirectRoom = 3;  // the same without the reservoir: trunk, chest and slack cloth
  static constexpr double kStroke = 6000;   // mL a foot moves in a full stroke: a sound reservoir takes four

  struct Player { bool automatic = true, direct = false, playing = true, swayed = false; double leaks = 0, aim = 600, tread = 0.6; std::array<double, 2> foot{}; };   // foot: how far down each is held, 0-1; tread: strokes a second, going down; playing: a key's been down in the last second (reeds ringing shut still sip air)

  void prepare(double stepSeconds) { dt_ = stepSeconds; ready_ = false; }

  // Once a block: the feet, the leaks and the reservoir. drawn: what else takes wind (the fan).
  void advance(double dt, const Player& who, double drawn) {
    if (!ready_) { ready_ = true; store_ = chest_ = who.automatic ? who.aim : 0; through_ = 0; load_ = 0; beat_ = 0; foot_ = rose_ = {}; took_ = 0; steps_ = 0; }
    const double reeds = steps_ ? took_ / steps_ : 0, load = reeds + drawn; took_ = 0; steps_ = 0;
    leaks_ = who.leaks > 0 ? std::pow(std::min(who.leaks, 1.0), 0.7) : 0;
    const double held = kRoom * (1 - kTired * leaks_);
    const double strength = std::max(0.0, 1 - store_ / 1500);   // the stronger the wind, the harder the treadle pushes back
    double pump = 0; fell_ = -1;
    for (std::size_t f = 0; f < 2; ++f) {   // your feet: down draws air, a spring brings it back
      const double was = foot_[f], to = std::clamp(who.foot[f], 0.0, 1.0);
      // It lands from all the way up, or once it has risen a good way: a treadle that's swayed never quite lifts.
      if (to > was && (was == 0 ? to > 0.02 : who.swayed && rose_[f] > 0.25)) { fell_ = int(f); fellBy_ = was == 0 && to >= 1 ? 1 : std::clamp(0.3 + to - was, 0.0, 1.0); rose_[f] = 0; }
      foot_[f] = to > was ? std::min(to, was + strength * who.tread * dt) : std::max(to, was - 2 * who.tread * dt);
      if (foot_[f] < was) rose_[f] += was - foot_[f];
      pump += std::max(0.0, foot_[f] - was) / dt * kStroke;
    }
    if (who.automatic) {
      // A good player: treads harder as the chord lands, so it hardly sags, one foot after the other.
      load_ += (load - load_) * std::min(1.0, dt / (who.direct ? 0.08 : 0.12));
      const double room = who.direct ? kDirectRoom : held, haste = who.direct ? 0.10 : 1.4;
      const double want = std::clamp(load_ + leak() + (who.aim - store_) * room / haste, 0.0, 9000 * strength / 0.6);
      const double rate = std::clamp(1.1 + want / 4500, 1.1, 2.6);   // footfalls a second
      if (want > 60 || beat_ > 0) beat_ += dt * rate;
      if (beat_ >= 2) beat_ -= 2;
      // With no reeds sounding it only makes up the leaks (and the fan's share), too gently to hear.
      if (const int step = int(beat_); step != stepped_) { stepped_ = step; if (who.playing && reeds > 40) { fell_ = step; fellBy_ = depth_; } }
      const double press = std::sin(kPi * (beat_ - std::floor(beat_)));   // within one footfall
      const double lump = who.direct ? 0.12 : 0.7;   // with nothing to smooth it, a player keeps both feet moving
      pump += want * (1 - lump + lump * kPi / 2 * press);
      depth_ += (std::min(1.0, 0.25 + want / 7000) - depth_) * std::min(1.0, 3 * dt);
      const std::size_t f = beat_ >= 1 ? 1 : 0; const bool resting = want < 60;
      auto_[f] = resting ? 0 : depth_ * press; auto_[1 - f] *= std::max(0.0, 1 - 8 * dt); if (auto_[1 - f] < 1e-15) auto_[1 - f] = 0;
      if (!who.playing || reeds <= 40) pump_ = 0; else pump_ = want;
    } else { auto_ = {}; pump_ = pump; }
    if (who.swayed && !who.playing) { fell_ = -1; pump_ = 0; }   // treadles moved by modulation keep the wind up in silence between pieces
    pump /= 1 + kWorn * leaks_;   // tired feeders lose some of each stroke; the player doesn't allow for it
    moving_ += (pump_ - moving_) * std::min(1.0, 12 * dt); if (moving_ < 1e-18) moving_ = 0;
    const double room = who.direct || store_ < kSlack ? kDirectRoom : held;
    double relief = std::max(0.0, store_ - kRelief) * 300;
    // Asked for less wind, the automatic player eases the safety valve open. A liberty: feet
    // alone can only stop and wait for the reeds to use it up.
    if (who.automatic) relief += std::max(0.0, store_ - who.aim - 15) * room / (who.direct ? 0.08 : 0.4);
    // Load and leaks fall as the wind does, so take them at the new pressure.
    const double out = (load + leak()) / std::max(store_, 20.0);
    store_ = std::max(0.0, (store_ + dt * (pump - relief) / room) / (1 + dt * out / room));
  }

  // Once a step, before the reeds: their total flow in, the chest's pressure out. The trunk
  // from the reservoir has inertia and some drag; the chest has spring.
  float step(float flow) {
    took_ += flow; ++steps_;
    through_ += dt_ / kTrunk * (store_ - chest_ - kDrag * through_);
    chest_ += dt_ / kChest * (through_ - flow);
    return static_cast<float>(std::max(0.0, chest_));
  }

  // For the noises: air the feet are moving, mL/s; and which foot has just gone down (-1: neither), how hard.
  double moving() const { return moving_; }
  double lost() const { return kHoles * leaks_ * std::sqrt(std::max(0.0, store_) / 600); }   // through the holes, mL/s
  int footfall() const { return fell_; }
  double weight() const { return fellBy_; }
  double reservoir() const { return store_; }
  double foot(int f) const { return std::max(foot_[std::size_t(f)], auto_[std::size_t(f)]); }

 private:
  static constexpr double kPi = 3.14159265358979323846;
  static constexpr double kHoles = 2600;     // mL/s through a worn-out organ's cloth and joints, at 600 Pa
  static constexpr double kWorn = 1.6;       // worn-out feeders move this much less air a stroke: 1 in 2.6
  static constexpr double kTired = 0.6;      // of the reservoir's store, lost to tired springs
  static constexpr double kTrunk = 39e-6;    // Pa s2/mL: 5 cm of 15 cm2 opening
  static constexpr double kChest = 0.106;    // mL/Pa: 15 litres of air
  static constexpr double kDrag = 0.013;     // Pa s/mL: 65 Pa lost at full organ
  double leak() const { return (130 + kHoles * leaks_) * std::sqrt(std::max(0.0, store_) / 600); }   // a full reservoir sighs open in about three minutes
  double leaks_ = 0, moving_ = 0, pump_ = 0, fellBy_ = 0; int fell_ = -1, stepped_ = 0;
  double dt_ = 1 / 192000.0, store_ = 0, chest_ = 0, through_ = 0, took_ = 0, load_ = 0, beat_ = 0, depth_ = 0; long steps_ = 0;
  std::array<double, 2> rose_{}, foot_{}, auto_{}; bool ready_ = false;
};
