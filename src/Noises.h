// The sounds an organ makes besides its notes: keys and pallets, stops, feet and air
// (docs/MODEL.md, "Noises").
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

class Noises {
 public:
  static constexpr int kZones = 4;
  enum Kind { KeyDown, PalletShut, StopOut, StopIn, Foot };

  void prepare(double rate) { rate_ = rate; for (Knock& k : knock_) k.left = 0; rattle_ = {}; creak_ = {}; seed_ = 0x1886u; hiss_ = {}; bed_ = {}; rush_ = 0; hissLow_ = coef(1700); hissHigh_ = coef(500); top_ = {}; rushLow_ = coef(420);
    puff_ = {}; blown_ = {}; puffFade_ = float(std::exp(-1 / (0.045 * rate))); puffRise_ = float(1 - std::exp(-1 / (0.006 * rate))); }

  // Something hits something, `after` seconds from now.
  void hit(Kind kind, int zone, float amount, double after) {
    if (amount <= 0) return;
    //                               push s  push   grain  grain Hz  fades in s
    static constexpr Sound sounds[] = {{0.006, 0.60f, 0.40f, 1100, 0.007},    // a key's front on felt
                                       {0.0022, 0.70f, 0.60f, 2600, 0.005},   // a leather-faced pallet, sprung shut
                                       {0.004, 0.35f, 0.50f, 1500, 0.014},    // a stop pulled out: wire and rockers
                                       {0.003, 1.00f, 0.70f, 1900, 0.010},    // a mute snapped down by its springs
                                       {0.022, 1.00f, 0.25f, 500, 0.045}};    // a treadle, its strap and the feeder's flaps
    Knock* k = &knock_[0]; for (Knock& o : knock_) { if (o.left == 0) { k = &o; break; } if (o.left < k->left) k = &o; }   // or the one nearest done
    const Sound& s = sounds[kind]; amount *= 0.8f + 0.4f * unit();
    k->zone = std::clamp(zone, 0, kZones - 1); k->wait = int(after * rate_); k->turn = float(3.14159265 / (s.push * rate_)); k->at = 0; k->push = s.pushed * amount;
    k->grain = s.grain * amount * 2; k->fade = float(std::exp(-1 / (s.fade * rate_))); k->cut = coef(s.hz * (0.85 + 0.3 * unit())); k->low = 0; k->left = k->wait + int(s.fade * 9 * rate_ + s.push * rate_);
  }
  bool busy() const { for (const Knock& k : knock_) if (k.left > 0) return true; return false; }

  // One sample: the knocks, into each quarter of the case.
  void knocks(float* out) {
    for (Knock& k : knock_) {
      if (k.left == 0) continue;
      --k.left; if (k.wait > 0) { --k.wait; continue; }
      float x = 0; if (k.at < 3.14159265f) { x = std::sin(k.at); x *= x * k.push; k.at += k.turn; }
      k.low += k.cut * (white() * k.grain - k.low); k.grain *= k.fade; out[k.zone] += x + k.low;
    }
  }
  // A pallet cracking open: the wind squeezes past its edge before the reed has begun to swing.
  // flow: mL/s of air that would hiss as much.
  void puff(int zone, float flow) { float& p = puff_[std::size_t(std::clamp(zone, 0, kZones - 1))]; p = std::min(p + flow, 4000.f); }
  // Air rushing through a quarter's reeds. flow: how much, mL/s, this sample: it hisses in time with the tongues.
  float hiss(int z, float flow) {
    const std::size_t i = std::size_t(z);
    puff_[i] = puff_[i] > 0.01f ? puff_[i] * puffFade_ : 0.f; blown_[i] += puffRise_ * (puff_[i] - blown_[i]); if (blown_[i] < 0.001f) blown_[i] = 0;
    const float x = white() * std::sqrt(std::max(0.f, flow) + blown_[i]);
    top_[i] += hissLow_ * (x - top_[i]); hiss_[i] += hissLow_ * (top_[i] - hiss_[i]); bed_[i] += hissHigh_ * (hiss_[i] - bed_[i]); return hiss_[i] - bed_[i];
  }
  // A loose tongue or rivet strikes brass, once in a swing. Never quite the same twice.
  void rattle(int zone, float hz, float amount) {
    Rattle* r = &rattle_[0]; for (Rattle& o : rattle_) { if (o.energy < 1e-7f) { r = &o; break; } if (o.energy < r->energy) r = &o; }
    const double w = 6.283185307 * std::min(double(hz), 0.4 * rate_) / rate_, d = std::exp(-1 / (0.002 * rate_));
    r->zone = std::clamp(zone, 0, kZones - 1); r->a = float(2 * d * std::cos(w)); r->b = float(d * d); r->y1 = amount * float(std::sin(w)); r->y2 = 0; r->energy = 1;
  }
  // Dry leather and hinges: slip after slip, `from` to `to` a second, each knocking the wood or iron at `hz`.
  void creak(int zone, double from, double to, double hz, double seconds, float amount) {
    if (amount <= 0) return;
    Creak* c = &creak_[0]; for (Creak& o : creak_) { if (o.left == 0) { c = &o; break; } if (o.left < c->left) c = &o; }
    const double w = 6.283185307 * hz / rate_, d = std::exp(-1 / (0.004 * rate_));
    c->zone = std::clamp(zone, 0, kZones - 1); c->total = c->left = int(seconds * rate_); c->rate = float(from / rate_); c->glide = float(std::pow(to / from, 1.0 / c->total)); c->phase = 0; c->next = 1; c->amount = amount;
    c->a = float(2 * d * std::cos(w)); c->b = float(d * d); c->in = float(std::sin(w)); c->y1 = c->y2 = 0;
  }
  void worn(float* out) {
    for (Rattle& r : rattle_) { if (r.energy < 1e-7f) continue; const float y = r.a * r.y1 - r.b * r.y2; r.y2 = r.y1; r.y1 = y; r.energy *= r.b; out[r.zone] += y; }
    for (Creak& c : creak_) {
      if (c.left == 0) continue;
      --c.left; c.phase += c.rate; c.rate *= c.glide; float x = 0;
      if (c.phase >= c.next) { c.next = c.phase + 0.85f + 0.3f * unit(); const float t = 1 - float(c.left) / float(c.total); x = c.in * c.amount * (0.6f + 0.4f * unit()) * std::min(1.f, 6 * t) * std::min(1.f, 4 * (1 - t)); }
      const float y = x + c.a * c.y1 - c.b * c.y2; c.y2 = c.y1; c.y1 = y; out[c.zone] += y * std::min(1.f, float(c.left) * 0.004f);
    }
  }
  // Once a block, after it: drops what has died away (Case::rest says why).
  void rest() {
    auto drop = [](float& v) { if (std::fabs(v) < 1e-20f) v = 0; };
    for (std::size_t z = 0; z < kZones; ++z) { drop(top_[z]); drop(hiss_[z]); drop(bed_[z]); }
    drop(rush_);
  }
  float chance() { return unit(); }
  // Air pushed out of the feeders, low down in the case.
  float rush(float flow) { rush_ += rushLow_ * (white() * std::sqrt(std::max(0.f, flow)) - rush_); return rush_; }

 private:
  struct Rattle { int zone = 0; float a = 0, b = 0, y1 = 0, y2 = 0, energy = 0; };
  struct Creak { int zone = 0, left = 0, total = 1; float rate = 0, glide = 1, phase = 0, next = 1, amount = 0, a = 0, b = 0, in = 0, y1 = 0, y2 = 0; };
  std::array<Rattle, 24> rattle_{}; std::array<Creak, 6> creak_{};
  struct Sound { double push; float pushed, grain; double hz, fade; };
  struct Knock { int zone = 0, wait = 0, left = 0; float at = 0, turn = 0, push = 0, grain = 0, fade = 0, cut = 0, low = 0; };
  float coef(double hz) const { return float(1 - std::exp(-6.283185307 * hz / rate_)); }
  float white() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return float(std::int32_t(seed_)) * 4.6566129e-10f; }
  float unit() { return 0.5f + 0.5f * white(); }
  std::array<Knock, 32> knock_{}; std::array<float, kZones> top_{}, hiss_{}, bed_{}, puff_{}, blown_{}; float puffFade_ = 0, puffRise_ = 0, rush_ = 0, hissLow_ = 0, hissHigh_ = 0, rushLow_ = 0; double rate_ = 48000; std::uint32_t seed_ = 1;
};
