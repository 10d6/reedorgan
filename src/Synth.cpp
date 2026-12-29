// Reed Organ: an American parlour organ, every reed simulated (docs/MODEL.md).
//
// The reeds share the wind, so they sound in processGlobal; voices only track
// keys and carry each key's pitch (scale, bend, master tune) to them.
#include <synthkit/synth.h>

#include <array>
#include <cmath>

#include "Fan.h"
#include "Wind.h"
#include "reed/ReedBank.h"
#include "reed/Scale.h"
#include "reed/Tuning.h"

using namespace sk;

namespace {
constexpr double kNormalWind = 600;      // Pa: what the tuning table is for
constexpr float kLevel = 1.1e-7f;        // flow's rate of change (mL/s per s) -> output
constexpr float kRelease = 0.02f;         // a let-go pallet's whole travel, s
constexpr int kStops = 8;
struct Stop { const char *id, *name; reed::Set set; bool treble; float def; };
constexpr Stop kStop[kStops] = {
    {"stop.subbass", "Sub-Bass 16'", reed::Set::Sub, false, 0}, {"stop.melodia", "Melodia 8'", reed::Set::A, false, 1},
    {"stop.dolce", "Dolce 8'", reed::Set::B, false, 0},         {"stop.viola", "Viola 4'", reed::Set::C, false, 0},
    {"stop.diapason", "Diapason 8'", reed::Set::A, true, 1},    {"stop.dulciana", "Dulciana 8'", reed::Set::B, true, 0},
    {"stop.flute", "Flute 4'", reed::Set::C, true, 0},          {"stop.vox", "Vox Jubilante 8'", reed::Set::D, true, 0}};
}  // namespace

struct ReedOrgan;

struct KeyVoice : Voice {
  explicit KeyVoice(ReedOrgan& s) : synth(s) {}
  void start(const NoteOn&, const StartInfo&) override { up = false; }
  void release() override { up = true; }
  void render(VoiceContext& ctx, Buffer& out) override;
  bool active() const override { return !up; }
  ReedOrgan& synth;
  bool up = true;
};

struct ReedOrgan : Synth {
  std::array<Param, kStops> stops;
  Param wind, swell, touch, uneven, room, fanStop, fanDepth, fanBeats, pumping, direct, tread, grand, couple[2];
  MessageId treadle[2];   // from the page: 1 as a foot goes down, 0 as it lifts
  ModSource gauge, fanGauge, footSource[2];   // meters for the page

  void defineParams(ParamBuilder& b) override {
    for (int i = 0; i < kStops; ++i) stops[std::size_t(i)] = b.add(kStop[i].id).name(kStop[i].name).range(0, 1).def(kStop[i].def).group("Stops");
    couple[0] = b.add("couple.bass").name("Bass Coupler").toggle().def(0).group("Couplers");
    couple[1] = b.add("couple.treble").name("Treble Coupler").toggle().def(0).group("Couplers");
    grand = b.add("grand").name("Grand Organ").range(0, 1).def(0).group("Grand Organ and swell").cc(66);   // a middle pedal is the knee
    wind = b.add("wind.pressure").name("Pumping").range(0, 900).def(kNormalWind).unit("Pa").group("Wind").cc(1);   // what the player holds it at
    pumping = b.add("wind.auto").name("Automatic Pumping").toggle().def(1).group("Wind");
    direct = b.add("wind.direct").name("Direct Wind").toggle().def(0).group("Wind");
    tread = b.add("wind.tread").name("Treading Speed").range(10, 90).def(36).unit("/min").group("Wind");   // your feet, not the player's
    swell = b.add("swell").name("Knee Swell").range(0, 1).def(0.6).smoothing(30).group("Grand Organ and swell").cc(11).cc(4);
    touch = b.add("key.touch").name("Touch").range(0, 1).def(0.3).group("Action");
    uneven = b.add("reeds.uneven").name("Unevenness").range(0, 1).def(0.4).group("Action");
    fanStop = b.add("stop.voxhumana").name("Vox Humana").range(0, 1).def(0).group("Vox Humana").cc(92);   // CC 92 is MIDI's tremolo
    fanDepth = b.add("fan.depth").name("Depth").range(0, 1).def(0.6).smoothing(30).group("Vox Humana");
    fanBeats = b.add("fan.beats").name("Beats").range(2.5, 8).def(5.25).unit("Hz").group("Vox Humana");
    room = b.add("room.mix").name("Room").range(0, 1).def(0.2).group("Room");
  }
  void defineMessages(MessageBuilder& b) override { treadle[0] = b.add("treadle.left"); treadle[1] = b.add("treadle.right"); }
  void defineModSources(ModSourceBuilder& b) override {
    gauge = b.add("wind.now").name("Wind");   // 0-1 for 0-1000 Pa
    fanGauge = b.add("fan.now").name("Fan Speed");   // 0-1 for 0-10 beats a second
    footSource[0] = b.add("foot.left").name("Left Treadle"); footSource[1] = b.add("foot.right").name("Right Treadle");
  }
  void processEvents(EventContext& ctx) override {
    for (auto& m : ctx.messages()) for (std::size_t f = 0; f < 2; ++f) if (m.is(treadle[f])) pageFoot[f] = m.value() > 0.5f;
    if (!scaled || ctx.retuned()) { scaled = true; for (int k = 0; k < 128; ++k) scale[std::size_t(k)] = static_cast<float>(ctx.scalePitch(k)); }
    for (auto& e : ctx.in()) ctx.out(e);
  }
  std::unique_ptr<Voice> makeVoice() override { return std::make_unique<KeyVoice>(*this); }

  struct Key { bool down = false; float gain = 1, seconds = 0.006f; double hz = 0; };
  std::array<Key, 128> keys;
  std::array<float, 128> scale{}; bool scaled = false;   // each key's pitch in the scale being played
  std::array<bool, 2> coupled{};
  std::array<float, reed::kReeds> strayCents{}, strayLevel{}, opening{};
  std::array<float, kStops> drawn{};
  reed::ReedBank bank;
  std::array<reed::Decimator, reed::kMaxBuses> down;
  std::array<float, reed::kMaxBuses> panL{}, panR{};
  dsp::Svf lid[2];
  dsp::OnePole rumble[2];
  dsp::Reverb reverb;
  dsp::FxSwitch roomFx;
  Wind bellows;
  std::array<bool, 2> pageFoot{}, pedalFoot{};
  Fan fan;
  std::array<float, reed::kMaxBuses> cover{};
  dsp::OnePole behind[reed::kMaxBuses];   // what gets round the paddle: mostly lows
  float diffScale = 1;
  int os = 4;

  void prepare(const PrepareInfo& info) override {
    os = info.sampleRate > 50000 ? 2 : 4;
    std::vector<reed::ReedSpec> specs; std::vector<int> buses;
    dsp::Rng rng(1886);   // this organ's own small faults, the same every time
    for (int s = 0; s < reed::kSets; ++s)
      for (int k = reed::kSetInfo[s].lo; k <= reed::kSetInfo[s].hi; ++k) {
        const std::size_t i = specs.size();
        specs.push_back(reed::reedFor(reed::Set(s), reed::soundingHz(reed::Set(s), 440 * std::exp2((k - 69) / 12.0))));
        buses.push_back(std::min(3, (k - reed::kLowKey) * 4 / 61));
        strayCents[i] = 6.f * static_cast<float>(rng.normal());   // a real harmonium's notes: 3 cents rms (calibration/)
        strayLevel[i] = 2.f * static_cast<float>(rng.normal());
      }
    bank.prepare(specs, buses, info.sampleRate, os);
    diffScale = kLevel * static_cast<float>(info.sampleRate) * static_cast<float>(os);
    for (int b = 0; b < reed::kMaxBuses; ++b) {
      down[std::size_t(b)].prepare(os);
      dsp::panGains((b - 1.5f) * 0.3f, panL[std::size_t(b)], panR[std::size_t(b)]);   // the keyboard's width
    }
    static_assert(Fan::kZones == reed::kMaxBuses);
    bellows.prepare(1.0 / (info.sampleRate * os)); pageFoot = {}; pedalFoot = {};
    fan.reset(); cover.fill(0);
    for (auto& f : behind) { f.prepare(static_cast<float>(info.sampleRate)); f.set(900); }
    for (int c = 0; c < 2; ++c) { lid[c].prepare(static_cast<float>(info.sampleRate)); lid[c].setMode(dsp::Svf::Mode::LowPass); rumble[c].prepare(static_cast<float>(info.sampleRate)); rumble[c].set(25); }
    reverb.prepare(info.sampleRate); roomFx.prepare(static_cast<float>(info.sampleRate));
    keys.fill(Key{}); opening.fill(0); drawn.fill(0); coupled = {}; scaled = false;
  }

  // A coupler is a lever from each key to the pallet an octave away: down from the bass
  // keys, up from the treble ones. It moves the pallet and not the key, so it never chains.
  static int partner(int note) { return note >= reed::kSplit ? note + 12 : note - 12; }
  // What holds a note's pallet open: its own key, or one coupled to it. Both is one pallet.
  Key holder(int note) const {
    Key k = keys[std::size_t(note)];
    const int from = note >= reed::kSplit + 12 ? note - 12 : note < reed::kSplit - 12 ? note + 12 : -1;
    if (from < 0 || !coupled[from >= reed::kSplit] || !keys[std::size_t(from)].down) return k;
    const Key& c = keys[std::size_t(from)];
    if (!k.down) { k = c; k.hz = c.hz * std::exp2((scale[std::size_t(note)] - scale[std::size_t(from)]) / 12.0); }
    else k.gain = std::max(k.gain, c.gain);
    return k;
  }
  static bool onBoard(int note) { return note >= reed::kLowKey && note <= reed::kHighKey; }

  // Sends every reed of a key its opening: the pallet, times its stop's mute.
  void setKey(int note, float seconds) {
    if (!onBoard(note)) return;
    const Key k = holder(note);
    for (int s = 0; s < kStops; ++s) {
      if (kStop[s].treble != (note >= reed::kSplit) || !reed::hasReed(kStop[s].set, note)) continue;
      const int i = reed::reedAt(kStop[s].set, note); const float want = k.down ? drawn[std::size_t(s)] : 0.f;
      if (want != opening[std::size_t(i)]) { opening[std::size_t(i)] = want; bank.setOpening(i, want, seconds); }
    }
  }
  void tuneKey(int note, float unevenness) {
    const Key k = holder(note); if (!k.down || k.hz <= 0) return;
    for (int s = 0; s < reed::kSets; ++s) if (reed::hasReed(reed::Set(s), note)) {
      const int i = reed::reedAt(reed::Set(s), note);
      bank.setFrequency(i, reed::soundingHz(reed::Set(s), k.hz) * std::exp2((reed::kFiled[i] + unevenness * strayCents[std::size_t(i)]) / 1200.0));
      bank.setLevel(i, k.gain * dsp::dbToGain(unevenness * strayLevel[std::size_t(i)]));
    }
  }

  void processGlobal(GlobalContext& ctx, Buffer& io) override {
    const int n = io.frames; const float unevenness = ctx.get(uneven), tch = ctx.get(touch);
    bool moved = false; const float lever = ctx.get(grand);   // lifts every mute, those not already drawn further
    for (std::size_t c = 0; c < 2; ++c) if (const bool on = ctx.on(couple[c]); on != coupled[c]) { coupled[c] = on; moved = true; }
    for (int s = 0; s < kStops; ++s) { float v = std::max(ctx.get(stops[std::size_t(s)]), lever); if (v < 0.02f) v = 0; if (v != drawn[std::size_t(s)]) { drawn[std::size_t(s)] = v; moved = true; } }
    for (auto& e : ctx.events()) {
      if (e.isCC(120)) { bank.silence(); opening.fill(0); for (auto& k : keys) k.down = false; }
      else if (e.isCC(123)) { for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) keys[std::size_t(k)].down = false; for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) setKey(k, kRelease); }
      else if (e.isCC(64)) pedalFoot[1] = e.value >= 0.5f;   // an organ has no sustain: its pedals are treadles
      else if (e.isCC(67)) pedalFoot[0] = e.value >= 0.5f;
      else if (e.isNoteOn()) {   // a fast key opens the pallet faster; nothing else about the touch matters
        Key& k = keys[std::size_t(e.note)]; k.down = true; k.gain = e.gain; k.seconds = dsp::lerp(0.012f, dsp::lerp(0.045f, 0.004f, e.vel), tch);
        if (!onBoard(e.note)) continue;
        for (const int note : {int(e.note), partner(e.note)}) if (onBoard(note)) { tuneKey(note, unevenness); setKey(note, k.seconds); }
      } else if (e.isNoteOff()) {
        keys[std::size_t(e.note)].down = false;
        if (onBoard(e.note)) { setKey(e.note, kRelease); setKey(partner(e.note), kRelease); }
      }
    }
    for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) { tuneKey(k, unevenness); if (moved) setKey(k, 0.05f); }

    const Ramp lidOpen = ctx.ramp(swell);
    float air[reed::kMaxBuses][8], revL[kControlBlock], revR[kControlBlock], wetL[kControlBlock], wetR[kControlBlock];
    const float open = ctx.get(swell);
    for (auto& f : lid) f.set(1300.f * std::pow(7.f, open), 0.05f);   // provisional: stage 5 models the lid and case
    // Tread, then let the fan have its share. It turns whether or not a key is down.
    const float drawnFan = ctx.get(fanStop) < 0.02f ? 0 : ctx.get(fanStop), depth = ctx.get(fanDepth); const double dt = n / ctx.sampleRate();
    Wind::Player who; who.automatic = ctx.on(pumping); who.direct = ctx.on(direct); who.aim = ctx.get(wind); who.tread = ctx.get(tread) / 60;
    for (std::size_t f = 0; f < 2; ++f) who.foot[f] = pageFoot[f] || pedalFoot[f];
    bellows.advance(dt, who, 400 * drawnFan * std::sqrt(bellows.reservoir() / kNormalWind));
    ctx.setSource(gauge, static_cast<float>(std::min(1.0, bellows.reservoir() / 1000)));
    for (std::size_t f = 0; f < 2; ++f) ctx.setSource(footSource[f], static_cast<float>(bellows.foot(int(f))));
    fan.advance(dt, drawnFan, bellows.reservoir(), ctx.get(fanBeats));
    std::array<float, reed::kMaxBuses> coverStep{};
    for (std::size_t b = 0; b < cover.size(); ++b) coverStep[b] = (depth * fan.cover(int(b)) - cover[b]) / static_cast<float>(n);
    ctx.setSource(fanGauge, static_cast<float>(std::min(1.0, fan.beats() / 10)));

    for (int i = 0; i < n; ++i) {
      bank.tick([this](float flow) { return bellows.step(flow); }, air);
      float l = 0, r = 0;
      for (std::size_t b = 0; b < reed::kMaxBuses; ++b) { float x = down[b].process(air[b], diffScale);
        cover[b] += coverStep[b]; const float low = behind[b].lowpass(x), c = 0.9f * cover[b];
        x = (x + c * (low - x)) * (1 - 0.4f * c);   // covered, it's duller and a little softer
        l += x * panL[b]; r += x * panR[b]; }
      const float g = 0.45f + 0.55f * lidOpen.at(i);
      l = lid[0].process(rumble[0].highpass(l)) * g; r = lid[1].process(rumble[1].highpass(r)) * g;
      io.left[i] += l; io.right[i] += r; revL[i] = l; revR[i] = r;
    }
    if (ctx.bus().shared) return;   // in a multi, the shared Room takes the output
    const float mix = ctx.get(room); roomFx.set(mix > 0.001f && !ctx.fxBypassed());
    dsp::Reverb::Settings st{}; st.type = 0; st.decay = 1; st.size = 1; st.damping = 55; st.predelayMs = 4; st.earlyDb = 0; st.lowCutHz = 60; st.highCutHz = 9000; st.on = roomFx.active();
    if (!reverb.process(st, revL, revR, wetL, wetR, n)) { roomFx.skip(n); return; }
    for (int i = 0; i < n; ++i) { const float w = roomFx.next() * mix * 0.3f; io.left[i] += w * wetL[i]; io.right[i] += w * wetR[i]; }
  }
};

void KeyVoice::render(VoiceContext& ctx, Buffer&) { synth.keys[std::size_t(ctx.key())].hz = ctx.pitchHz(); }

SK_SYNTH(ReedOrgan)
