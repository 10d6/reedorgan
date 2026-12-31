// Playing gestures from singing, not from the organ: a note slides up into its pitch, and a held
// one grows a vibrato (docs/MODEL.md, "Expression"). The behaviour is Parlour's (10d6/parlour,
// docs/decisions.md D28 and D29).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace sing {

constexpr double kPi = 3.14159265358979323846;
enum ScoopOn { Top, Leaps, Every, ByVelocity, Accents };
enum Curve { EaseIn, SCurve, LateSnap };
constexpr int kLeap = 3;                  // semitones: a minor third up counts as a leap
constexpr double kChord = 0.035;          // s: notes this close together are one chord
constexpr float kNever = 2.5f;            // Delay's top: the vibrato never starts
constexpr double kColour = 4.5;           // dB on the upper harmonics at full Voice Colour

// What's left of a scoop at x, 0 to 1 through it. Ends at exactly 0, so the note lands in tune.
inline double left(double x, int curve) {
  const double u = std::clamp(x, 0.0, 1.0);
  if (curve == SCurve) return 1 - u * u * u * (u * (6 * u - 15) + 10);
  if (curve == LateSnap) return 1 - u * u * u;
  return (1 - u) * (1 - u);
}

// How far below its pitch a note starts, in cents. before: the melody's previous note (-1: none).
inline double scoop(int on, double depth, int note, bool top, int before, float velocity, float crossover) {
  if (on == Every) return depth;
  if (on == ByVelocity) return depth * std::clamp(velocity, 0.f, 1.f);
  if (on == Accents) return velocity * 127 >= crossover - 0.01f ? depth : 0;
  return top && (on != Leaps || (before >= 0 && note - before >= kLeap)) ? depth : 0;
}

// A value that wanders slowly between -1 and 1, going round in a loop. A voice's vibrato is never quite even.
template <int N> struct Wander {
  std::array<float, N> at{}; double step = 0.5;
  double operator()(double t) const {
    const double x = t / step, w = std::floor(x), f = (1 - std::cos(kPi * (x - w))) / 2; const auto i = static_cast<std::size_t>(std::fmod(w, double(N)));
    return at[i] + (at[(i + 1) % N] - at[i]) * f;
  }
};

struct Settings { float width = 0, rate = 5.5f, delay = 0.4f, colour = 0; };   // each note can have its own

// One note's gestures.
struct Line {
  double cents = 0, colour = 0;   // now: pitch, and brightness in dB

  void start(double depth, double seconds, int curve, bool sings) { *this = Line{}; depth_ = depth; lasts_ = std::max(seconds, 1e-3); curve_ = curve; sings_ = sings; cents = -depth; }
  // It turned out to be a chord's inner note: slides the rest of the way at once.
  void settle() { if (depth_ > 0 && given_ < 0 && t_ < lasts_) { given_ = t_; from_ = scooped(); } }
  // The melody has moved on: its vibrato fades.
  void hush() { hushed_ = true; }

  // rate, width: the two wanders now. natural, 0-1: how much of them.
  void step(double dt, const Settings& s, float fade, float natural, double rateWander, double widthWander) {
    t_ += dt; cents = scooped(); colour = 0;
    if (!sings_) return;
    auto ease = [dt](double& v, double to, double tau) { v += (to - v) * (1 - std::exp(-dt / tau)); };
    if (!begun_) {
      width_ = s.width; tint_ = s.colour; rate_ = s.rate * (1 - 0.2 * natural);   // starts slow, and speeds up as it grows
      // The wait is from when the note lands. Shortened under a held note, it can bring the vibrato in at once.
      if (hushed_ || s.delay >= kNever - 1e-4f || t_ < (depth_ > 0 ? lasts_ : 0) + s.delay) return;
      begun_ = true; since_ = 0; grows_ = std::max(0.02f, fade); asked_ = s.rate; pace_ = grows_ / 2;
    }
    since_ += dt; ease(width_, s.width, 0.03); ease(tint_, s.colour, 0.03);
    if (s.rate != asked_) { asked_ = s.rate; pace_ = 0.1; }
    ease(rate_, s.rate, pace_);
    if (hushed_) { ease(swell_, 0, 0.05); if (swell_ < 1e-15) swell_ = 0; } else { const double u = std::clamp(since_ / grows_, 0.0, 1.0); swell_ = u * u * (3 - 2 * u); }
    phase_ += dt * (rate_ + s.rate * 0.08 * natural * rateWander); phase_ -= std::floor(phase_);
    const double wave = std::sin(2 * kPi * phase_) * swell_;
    cents += wave * width_ * (1 + 0.25 * natural * widthWander);
    colour = width_ > 0 ? wave * tint_ * kColour : 0;   // up in pitch is brighter, as a throat's resonances make it
  }

 private:
  double scooped() const {
    if (depth_ <= 0) return 0;
    if (given_ >= 0) return from_ * std::max(0.0, 1 - (t_ - given_) / 0.015);
    return -depth_ * left(t_ / lasts_, curve_);
  }
  double t_ = 0, depth_ = 0, lasts_ = 0.1, given_ = -1, from_ = 0;
  double since_ = 0, grows_ = 0.5, pace_ = 0.1, asked_ = 0, rate_ = 5.5, width_ = 0, tint_ = 0, swell_ = 0, phase_ = 0;
  int curve_ = 0; bool sings_ = false, hushed_ = false, begun_ = false;
};

}  // namespace sing
