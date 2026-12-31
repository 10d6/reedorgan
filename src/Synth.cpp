// Reed Organ: an American parlour organ, every reed simulated (docs/MODEL.md).
//
// The reeds share the wind, so they sound in processGlobal; voices only track
// keys and carry each key's pitch (scale, bend, master tune) to them.
#include <synthkit/synth.h>

#include <array>
#include <cmath>

#include "Sing.h"
#include "Case.h"
#include "Fan.h"
#include "Noises.h"
#include "Wind.h"
#include "reed/ReedBank.h"
#include "reed/Scale.h"
#include "reed/Tuning.h"

using namespace sk;

namespace {
constexpr double kNormalWind = 600;      // Pa: what the tuning table is for
constexpr float kOutput = 0.5f;           // everything, last of all: room for full organ under 0 dBFS
constexpr float kLevel = 1.1e-7f;        // flow's rate of change (mL/s per s) -> output
constexpr float kEdge = 12;               // Brightness at full: dB on the upper harmonics
constexpr float kRelease = 0.045f;        // a let-go pallet's whole travel, s
constexpr float kKnock = 0.02f;           // a key's knock at full level, against full scale
constexpr float kHiss = 5.0e-4f;         // air: set against a real harmonium (calibration/)
constexpr float kRattle = 0.040f;         // a loose tongue's
constexpr float kLoose = 0.45f;           // of each row, buzzing with Buzz at full
constexpr float kPuff = 250;             // mL/s: the hiss of a pallet cracking open, for each set drawn
constexpr float kBody = 3.0f;            // how strongly the case answers at full
// A noise control: 0 is off, 0.5 as meant, 1 is 12 dB more.
inline float loud(float v) { return v <= 0 ? 0.f : 4 * v * v; }
constexpr int kStops = 11;
struct Stop { const char *id, *name; reed::Set set; bool treble; float def; };
constexpr Stop kStop[kStops] = {
    {"stop.subbass", "Sub-Bass 16'", reed::Set::Sub, false, 0}, {"stop.melodia", "Melodia 8'", reed::Set::A, false, 1},
    {"stop.dolce", "Dolce 8'", reed::Set::B, false, 0},         {"stop.viola", "Viola 4'", reed::Set::C, false, 0},
    {"stop.diapason", "Diapason 8'", reed::Set::A, true, 1},    {"stop.dulciana", "Dulciana 8'", reed::Set::B, true, 0},
    {"stop.flute", "Flute 4'", reed::Set::C, true, 0},          {"stop.vox", "Vox Jubilante 8'", reed::Set::D, true, 0},
    {"stop.melodia.treble", "Melodia 8' (treble)", reed::Set::E, true, 0},
    {"stop.bourdon.bass", "Bourdon 16' (bass)", reed::Set::F, false, 0}, {"stop.bourdon.treble", "Bourdon 16' (treble)", reed::Set::F, true, 0}};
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
  std::array<Param, kStops> stops, volumes;
  Param touchVolume;
  Param scoopDepth, scoopTime, scoopOn, scoopCurve, scoopCross, vibWidth, vibRate, vibDelay, vibFade, vibOn, vibNatural, vibColour;   // Expression
  Param age, dirt, leaks, buzz, bleed, creaks;
  Param brightness, bloom, letGo, ring, cells;   // the voicer's
  Param foot[2], wind, swell, touch, uneven, room, fanStop, fanDepth, fanBeats, pumping, direct, tread, grand, couple[2], forte[2], body, airNoise, actionNoise, footNoise;
  MessageId treadle[2];   // from the page: 1 as a foot goes down, 0 as it lifts
  // The kit's own, which it applies to voices; ours are silent, so the reeds follow them (Heard, below).
  Param latch, phraseA, phraseD, phraseS, phraseR, arpOn, arpEnvMode, arpRelease, arpFade, arpRate, keyOn, keyLevel, seqLevel, level;
  ModSource gauge, fanGauge, footSource[2];   // meters for the page

  void defineParams(ParamBuilder& b) override {
    for (int i = 0; i < kStops; ++i) stops[std::size_t(i)] = b.add(kStop[i].id).name(kStop[i].name).range(0, 1).def(kStop[i].def).modulatable().group("Stops");
    // Not an organ's: a real stop has no volume. Drawing one part way is softer too, but it also flattens it.
    for (int i = 0; i < kStops; ++i) volumes[std::size_t(i)] = b.add(std::string("volume") + (kStop[i].id + 4)).name(std::string(kStop[i].name) + " Volume").range(-24, 12).def(0).modulatable().unit("dB").group("Stop volumes");
    couple[0] = b.add("couple.bass").name("Bass Coupler").toggle().def(0).modulatable().group("Couplers");
    couple[1] = b.add("couple.treble").name("Treble Coupler").toggle().def(0).modulatable().group("Couplers");
    forte[0] = b.add("stop.forte1").name("I Forte").range(0, 1).def(0).modulatable().smoothing(60).group("Stops");   // props the bass half of the swell open
    forte[1] = b.add("stop.forte2").name("II Forte").range(0, 1).def(0).modulatable().smoothing(60).group("Stops");
    grand = b.add("grand").name("Grand Organ").range(0, 1).def(0).modulatable().group("Grand Organ and swell").cc(66);   // a middle pedal is the knee
    wind = b.add("wind.pressure").name("Pumping").range(0, 900).def(kNormalWind).modulatable().unit("Pa").group("Wind").cc(1);   // what the player holds it at
    pumping = b.add("wind.auto").name("Automatic Pumping").toggle().def(1).group("Wind");
    direct = b.add("wind.direct").name("Direct Wind").toggle().def(0).group("Wind");
    // How far down each foot is held. Page, pedals and arrow keys hold one all the way.
    foot[0] = b.add("wind.left").name("Left Treadle").range(0, 1).def(0).modulatable().group("Wind"); foot[1] = b.add("wind.right").name("Right Treadle").range(0, 1).def(0).modulatable().group("Wind");
    tread = b.add("wind.tread").name("Treading Speed").range(10, 90).def(36).modulatable().unit("/min").group("Wind");   // your feet, not the player's
    swell = b.add("swell").name("Knee Swell").range(0, 1).def(0.6).modulatable().smoothing(30).group("Grand Organ and swell").cc(11).cc(4);
    touch = b.add("key.touch").name("Touch").range(0, 1).def(0.3).modulatable().group("Action");
    uneven = b.add("reeds.uneven").name("Unevenness").range(0, 1).def(0.4).modulatable().group("Action");
    fanStop = b.add("stop.voxhumana").name("Vox Humana").range(0, 1).def(0).modulatable().group("Vox Humana").cc(92);   // CC 92 is MIDI's tremolo
    fanDepth = b.add("fan.depth").name("Depth").range(0, 1).def(0.6).modulatable().smoothing(30).group("Vox Humana");
    fanBeats = b.add("fan.beats").name("Beats").range(2.5, 20).def(5.25).modulatable().unit("Hz").group("Vox Humana");
    airNoise = b.add("noise.air").name("Air").range(0, 1).def(0.5).modulatable().group("Noises");
    actionNoise = b.add("noise.action").name("Keys and Stops").range(0, 1).def(0.4).modulatable().group("Noises");
    footNoise = b.add("noise.feet").name("Pedals").range(0, 1).def(0.3).modulatable().group("Noises");
    body = b.add("case.body").name("Case").range(0, 1).def(0.5).modulatable().smoothing(60).group("Room");
    room = b.add("room.mix").name("Room").range(0, 1).def(0.2).modulatable().group("Room");
    brightness = b.add("voice.brightness").name("Brightness").range(-1, 1).def(0).modulatable().group("Voicing");
    bloom = b.add("voice.bloom").name("Bloom").range(0, 1).def(0).modulatable().group("Voicing");
    letGo = b.add("voice.release").name("Release").range(0.01f, 0.5f).def(kRelease).unit("s").modulatable().group("Voicing");
    ring = b.add("voice.ring").name("Ring On").range(0, 1).def(0.5f).modulatable().group("Voicing");
    cells = b.add("voice.cells").name("Cell Ring").range(0, 1).def(0.5f).modulatable().group("Voicing");
    age = b.add("age.all").name("Age").range(0, 1).def(0).modulatable().group("Age");   // adds to each of the others
    dirt = b.add("age.dirt").name("Dirt").range(0, 1).def(0).modulatable().group("Age");
    leaks = b.add("age.leaks").name("Leaks").range(0, 1).def(0).modulatable().group("Age");
    buzz = b.add("age.buzz").name("Buzz").range(0, 1).def(0).modulatable().group("Age");
    bleed = b.add("age.bleed").name("Bleed").range(0, 1).def(0).modulatable().group("Age");
    creaks = b.add("age.creaks").name("Creaks").range(0, 1).def(0).modulatable().group("Age");
    touchVolume = b.add("key.volume").name("Touch Volume").range(0, 1).def(0).modulatable().group("Action");
    scoopDepth = b.add("scoop.depth").name("Scoop").range(0, 200).def(0).unit("ct").modulatable().group("Expression");
    scoopTime = b.add("scoop.time").name("Scoop Time").range(0.04f, 0.3f).def(0.12f).unit("s").modulatable().group("Expression");
    scoopOn = b.add("scoop.on").name("Scoop On").choices({"Top voice", "Top voice, leaps up", "Every note", "Every note, by velocity", "Accents"}).group("Expression");
    scoopCurve = b.add("scoop.curve").name("Scoop Curve").choices({"Ease in", "S-curve", "Late snap"}).group("Expression");
    scoopCross = b.add("scoop.cross").name("Crossover").range(1, 127).def(90).integer().group("Expression");
    vibWidth = b.add("vib.depth").name("Vibrato").range(0, 100).def(0).unit("ct").modulatable().group("Expression");
    vibRate = b.add("vib.rate").name("Vibrato Rate").range(3, 8).def(5.5f).unit("Hz").modulatable().group("Expression");
    vibDelay = b.add("vib.delay").name("Vibrato Delay").range(0, sing::kNever).def(0.4f).unit("s").modulatable().group("Expression");
    vibFade = b.add("vib.fade").name("Vibrato Fade In").range(0, 1.5f).def(0.5f).unit("s").modulatable().group("Expression");
    vibOn = b.add("vib.on").name("Vibrato On").choices({"Top voice", "Every note"}).group("Expression");
    vibNatural = b.add("vib.natural").name("Natural Variation").range(0, 1).def(0.5f).modulatable().group("Expression");
    vibColour = b.add("vib.colour").name("Voice Colour").range(0, 1).def(0.3f).modulatable().group("Expression");
    b.kitDefault("arp.gate", 90); b.kitDefault("arp.rate", 6);   // a reed needs time to speak: 1/8
    b.kitDefault("arp.envMode", 0);   // and shapes its own notes
  }
  void defineMessages(MessageBuilder& b) override { treadle[0] = b.add("treadle.left"); treadle[1] = b.add("treadle.right"); }
  void defineModSources(ModSourceBuilder& b) override {
    gauge = b.add("wind.now").name("Wind");   // 0-1 for 0-1000 Pa
    fanGauge = b.add("fan.now").name("Fan Speed");   // 0-1 for 0-25 beats a second
    footSource[0] = b.add("foot.left").name("Left Foot"); footSource[1] = b.add("foot.right").name("Right Foot");
  }
  void processEvents(EventContext& ctx) override {
    for (auto& m : ctx.messages()) for (std::size_t f = 0; f < 2; ++f) if (m.is(treadle[f])) pageFoot[f] = m.value() > 0.5f;
    if (!scaled || ctx.retuned()) { scaled = true; for (int k = 0; k < 128; ++k) scale[std::size_t(k)] = static_cast<float>(ctx.scalePitch(k)); }
    const bool arp = ctx.choice(arpOn) != 0, latched = ctx.on(latch);
    phrase.count = phrase.next = phrase.at = 0; phrase.want(arp && (phrase.down > 0 || (latched && phrase.wanted)), 0);
    for (auto& e : ctx.in()) {
      if (e.isNoteOn()) phrase.key(e.note, true);
      else if (e.isNoteOff()) phrase.key(e.note, false);
      else if (e.isCC(120) || e.isCC(123)) { phrase.keys.fill(false); phrase.down = 0; phrase.want(false, e.sample); }
      if (e.isNoteOn() || e.isNoteOff()) phrase.want(arp && (phrase.down > 0 || (latched && phrase.wanted)), e.sample);
      // A foot on a treadle isn't a sustain pedal: the arpeggiator would hold its keys with it.
      if (arp && e.isCC(64)) { pedalFoot[1] = e.value >= 0.5f; continue; }
      ctx.out(e);
    }
  }
  std::unique_ptr<Voice> makeVoice() override { return std::make_unique<KeyVoice>(*this); }

  // The arpeggiator's phrase, from the first key down to the last one up. The kit fades its voices with
  // it and leaves their note-offs for the end of the step, so the reeds have to follow it here.
  struct Phrase {
    static constexpr int kMost = 128;
    std::array<bool, 128> keys{}; int down = 0;          // the player's keys, as processEvents sees them
    std::array<std::pair<int, bool>, kMost> turns{}; int count = 0, next = 0, at = 0;   // this audio block's starts and ends, by sample
    bool wanted = false, on = false, falling = false; float value = 0;
    void want(bool v, int sample) { if (v == wanted) return; wanted = v; if (count == kMost) --count; turns[std::size_t(count++)] = {sample, v}; }
    void key(int note, bool v) { bool& k = keys[std::size_t(note)]; if (k != v) { k = v; down += v ? 1 : -1; } }
    // Moves on by a block. True as it ends.
    bool step(float seconds, int frames, float attack, float decay, float sustain, float release) {
      bool ended = false;
      while (next < count && turns[std::size_t(next)].first <= at) { on = turns[std::size_t(next++)].second; if (on) falling = false; else if (release <= 0.06f) { value = 0; ended = true; } }
      at += frames;
      if (on) { if (!falling) { value += seconds / std::max(attack, 0.001f); if (value >= 1) { value = 1; falling = true; } } else value = sustain + (value - sustain) * std::exp(-5 * seconds / std::max(decay, 0.001f)); }
      else if (value > 0) { value *= std::exp(-5 * seconds / std::max(release, 0.001f)); if (value < 0.003f) { value = 0; ended = true; } }
      return ended;
    }
  };
  Phrase phrase; int playing = 0;   // what arp.on was
  // held: by a player's key. notes: how many of the arpeggiator's or sequencer's, which can overlap.
  // One pitch is one key on the board, so it's down while anything holds it.
  struct Key {
    bool held = false; int notes = 0; float gain = 1, seconds = 0.006f; double hz = 0;
    sing::Line line; sing::Settings voice;   // its scoop and vibrato, and how it's to sing
    float bright = 0;                     // its Brightness
    float level = 1, fade = 1;            // the note's own level; what each block of a slow release leaves of it, per second
    float scoop = 0;                      // Scoop, as this note has it
    std::array<float, kStops> volume{};   // each stop's, as a gain
    std::array<float, kStops> stop{};     // each stop as this note has it: its modulation can differ from the knob
    bool down() const { return held || notes > 0; }
    void up() { held = false; notes = 0; }
  };
  // What a note's voices say about it, block by block: the loudest, and the stops drawn furthest.
  struct Heard { bool any = false; float level = 0, bright = -1, scoop = 0; sing::Settings voice; std::array<float, kStops> stop{}, volume{}; };
  std::array<Heard, 128> heard;
  std::array<Key, 128> keys;
  std::array<float, 128> scale{}; bool scaled = false;   // each key's pitch in the scale being played
  std::array<bool, 2> coupled{};
  std::array<float, reed::kReeds> strayCents{}, strayLevel{}, opening{};
  // What age has done to each reed: how much dirt it gathers, and how soon it starts to buzz and its cell's wall to crack (0 first, 1 last).
  std::array<float, reed::kReeds> gathers{}, buzzes{}, cracks{}, seep{}, rattleHz{}, wasTip{};
  std::array<std::uint32_t, reed::kReeds> dice{}; std::array<int, reed::kReeds> noteOf{}; float grime = 0;
  std::array<int, reed::kReeds> loose{}, stopOf{}; std::array<float, reed::kReeds> rattling{}, pitch{}; int looseCount = 0;   // the reeds that buzz now

  std::array<float, kStops> drawn{}, loudness{};
  // A stop's volume as a gain. Most blocks every note asks for the same one, so it's kept.
  std::array<float, kStops> askedDb{}, askedGain{};
  float volumeGain(int s, float db) { const std::size_t i = std::size_t(s); if (db != askedDb[i] || askedGain[i] == 0) { askedDb[i] = db; askedGain[i] = dsp::dbToGain(db); } return askedGain[i]; }
  // What tuneKey last worked from, for each key's reeds. The same again would only set them where they are.
  struct Tuned { double hz = 0, cents = 0, colour = 0; float bright = 0, gain = 0, level = 0, uneven = 0, grime = 0; std::array<float, kStops> volume{}; bool operator==(const Tuned&) const = default; };
  std::array<Tuned, reed::kHighKey - reed::kLowKey + 1> tuned{};
  reed::ReedBank bank;
  reed::Decimator down;
  std::array<float, reed::kMaxBuses> panL{}, panR{};
  Case cabinet;
  Noises noises;
  sing::Wander<51> rateWander; sing::Wander<48> widthWander; double clock = 0, topAt = -1;   // every note wanders together
  int topKey = -1, topBefore = -1, singer = -1;   // the melody's last note, the one before, and who has the vibrato
  bool playedLast = false, seeping = false;
  float zoneGain = 1;
  float sigh = 0;   // mL/s of leaking air you can hear
  bool settled = false;   // past the first block: a patch loading isn't someone moving stops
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
    arpOn = info.param("arp.on"); arpEnvMode = info.param("arp.envMode"); arpRelease = info.param("arp.release"); arpFade = info.param("arp.xfade"); arpRate = info.param("arp.rate");
    latch = info.param("arp.latch"); phraseA = info.param("arp.phraseAttack"); phraseD = info.param("arp.phraseDecay"); phraseS = info.param("arp.phraseSustain"); phraseR = info.param("arp.phraseRelease");
    phrase = {}; playing = 0;
    keyOn = info.param("arp.keyOn"); keyLevel = info.param("arp.keyLevel"); seqLevel = info.param("arp.seqLevel"); level = info.param("sk.level");
    std::vector<reed::ReedSpec> specs; std::vector<int> buses;
    dsp::Rng rng(1886);   // this organ's own small faults, the same every time
    for (int s = 0; s < reed::kSets; ++s)
      for (int k = reed::kSetInfo[s].lo; k <= reed::kSetInfo[s].hi; ++k) {
        const std::size_t i = specs.size();
        specs.push_back(reed::reedFor(reed::Set(s), reed::soundingHz(reed::Set(s), 440 * std::exp2((k - 69) / 12.0)))); specs.back().swing = reed::kSwing[i] * 1e-3;
        buses.push_back(std::min(3, (k - reed::kLowKey) * 4 / 61));
        strayCents[i] = 6.f * static_cast<float>(rng.normal());   // a real harmonium's notes: 3 cents rms (calibration/)
        strayLevel[i] = 2.f * static_cast<float>(rng.normal());
      }
    dsp::Rng wander(1886 + 44); rateWander.step = 0.45; widthWander.step = 0.6; clock = 0; topAt = -1; topKey = topBefore = singer = -1;
    for (float& v : rateWander.at) v = wander.bipolar();
    for (float& v : widthWander.at) v = wander.bipolar();
    dsp::Rng wear(1930);
    for (int s = 0; s < reed::kSets; ++s) {
      const int lo = reed::kSetInfo[s].lo, count = reed::kSetInfo[s].hi - lo + 1, first = reed::reedAt(reed::Set(s), lo);
      std::array<int, 61> a{}, c{}; for (int j = 0; j < count; ++j) a[std::size_t(j)] = c[std::size_t(j)] = j;
      auto shuffle = [&](std::array<int, 61>& v) { for (int j = count - 1; j > 0; --j) std::swap(v[std::size_t(j)], v[std::size_t(std::clamp(int((wear.bipolar() * 0.5f + 0.5f) * float(j + 1)), 0, j))]); };
      shuffle(a); shuffle(c);   // spread evenly over each row
      for (int j = 0; j < count; ++j) {
        const std::size_t i = std::size_t(first + j); noteOf[i] = lo + j;
        const float small = std::clamp(0.35f + 0.65f * static_cast<float>(std::log2(specs[i].f1 / 65.0)) / 5, 0.25f, 1.f);   // dust stops the small ones first
        gathers[i] = small * std::clamp(0.62f + 0.33f * static_cast<float>(wear.normal()), 0.1f, 1.4f);
        buzzes[i] = (static_cast<float>(a[std::size_t(j)]) + 0.5f) / static_cast<float>(count); cracks[i] = (static_cast<float>(c[std::size_t(j)]) + 0.5f) / static_cast<float>(count);
        pitch[i] = static_cast<float>(specs[i].f1); for (int q = 0; q < kStops; ++q) if (int(kStop[q].set) == s && kStop[q].treble == (lo + j >= reed::kSplit)) stopOf[i] = q;
        dice[i] = 0x9E3779B9u * std::uint32_t(i + 1) | 1u;
        rattleHz[i] = 3200 + 1800 * wear.bipolar();
      }
    }
    seep.fill(0); wasTip.fill(0); looseCount = 0; grime = 0;
    bank.prepare(specs, buses, info.sampleRate, os); down.prepare(os); tuned.fill(Tuned{});
    diffScale = kLevel * static_cast<float>(info.sampleRate) * static_cast<float>(os);
    for (int b = 0; b < reed::kMaxBuses; ++b) {
      dsp::panGains((b - 1.5f) * 0.3f, panL[std::size_t(b)], panR[std::size_t(b)]);   // the keyboard's width
    }
    static_assert(Fan::kZones == reed::kMaxBuses);
    bellows.prepare(1.0 / (info.sampleRate * os)); pageFoot = {}; pedalFoot = {};
    fan.reset(); cover.fill(0);
    for (auto& f : behind) { f.prepare(static_cast<float>(info.sampleRate)); f.set(900); }
    static_assert(Case::kZones == reed::kMaxBuses && Noises::kZones == reed::kMaxBuses);
    cabinet.prepare(info.sampleRate); noises.prepare(info.sampleRate); settled = false; playedLast = false; seeping = false; sigh = 0; zoneGain = 1;
    reverb.prepare(info.sampleRate); roomFx.prepare(static_cast<float>(info.sampleRate));
    keys.fill(Key{}); heard.fill(Heard{}); opening.fill(0); drawn.fill(0); coupled = {}; scaled = false;
  }

  // A coupler is a lever from each key to the pallet an octave away: down from the bass
  // keys, up from the treble ones. It moves the pallet and not the key, so it never chains.
  static int partner(int note) { return note >= reed::kSplit ? note + 12 : note - 12; }
  // What holds a note's pallet open: its own key, or one coupled to it. Both is one pallet.
  Key holder(int note) const {
    Key k = keys[std::size_t(note)];
    const int from = note >= reed::kSplit + 12 ? note - 12 : note < reed::kSplit - 12 ? note + 12 : -1;
    if (from < 0 || !coupled[from >= reed::kSplit] || !(keys[std::size_t(from)].down() || keys[std::size_t(from)].fade < 1)) return k;
    const Key& c = keys[std::size_t(from)];
    if (!k.down()) { k = c; k.hz = c.hz * std::exp2((scale[std::size_t(note)] - scale[std::size_t(from)]) / 12.0); }
    else if (c.gain * c.level > k.gain * k.level) { k.gain = c.gain; k.level = c.level; }
    return k;
  }
  static int zone(int note) { return std::clamp((note - reed::kLowKey) * 4 / 61, 0, 3); }
  static bool onBoard(int note) { return note >= reed::kLowKey && note <= reed::kHighKey; }

  // Sends every reed of a key its opening: the pallet, times its stop's mute.
  void setKey(int note, float seconds) {
    if (!onBoard(note)) return;
    const Key k = holder(note); float opened = 0;
    for (int s = 0; s < kStops; ++s) {
      if (kStop[s].treble != (note >= reed::kSplit) || !reed::hasReed(kStop[s].set, note)) continue;
      const int i = reed::reedAt(kStop[s].set, note); const float want = k.down() && k.level > 0 ? k.stop[std::size_t(s)] : 0.f;
      if (want != opening[std::size_t(i)]) { opened += std::max(0.f, want - opening[std::size_t(i)]) * k.volume[std::size_t(s)]; opening[std::size_t(i)] = want; bank.setOpening(i, std::max(want, seep[std::size_t(i)]), seconds); }
    }
    if (opened > 0) noises.puff(zone(note), kPuff * opened * k.gain * k.level * static_cast<float>(std::sqrt(std::max(0.0, bellows.reservoir()) / kNormalWind)));
  }
  void tuneKey(int note, float unevenness) {
    auto sounds = [this](int n) { const Key& k = keys[std::size_t(n)]; return k.down() || k.fade < 1; };
    if (!sounds(note) && !(note >= reed::kSplit + 12 ? sounds(note - 12) : note < reed::kSplit - 12 && sounds(note + 12))) return;
    const Key k = holder(note); if (k.hz <= 0 || (!k.down() && k.fade >= 1)) return;
    const Tuned now{k.hz, k.line.cents, k.line.colour, k.bright, k.gain, k.level, unevenness, grime, k.volume};
    Tuned& last = tuned[std::size_t(note - reed::kLowKey)]; if (now == last) return;
    last = now;
    const double sung = k.hz * std::exp2(k.line.cents / 1200);
    // Brighter is a little louder, most of all for high notes. Taken back out, so it only changes the tone.
    const float high = std::clamp(0.35f + 0.021f * static_cast<float>(note - reed::kLowKey), 0.35f, k.bright > 0 ? 1.f : 1.6f);
    // (Not what the vibrato's colour adds: a voice does swell a little as it brightens.)
    const float edge = dsp::dbToGain(kEdge * std::clamp(k.bright + static_cast<float>(k.line.colour / kEdge), -1.f, 1.f)), even = dsp::dbToGain(-2.5f * high * std::tanh(2.2f * k.bright));
    for (int s = 0; s < kStops; ++s) if (kStop[s].treble == (note >= reed::kSplit) && reed::hasReed(kStop[s].set, note)) {
      const int i = reed::reedAt(kStop[s].set, note);
      bank.setFrequency(i, reed::soundingHz(kStop[s].set, sung) * std::exp2((reed::kFiled[i] + unevenness * strayCents[std::size_t(i)] - sunk(i)) / 1200.0));
      bank.setLevel(i, even * k.gain * k.level * k.volume[std::size_t(s)] * dsp::dbToGain(unevenness * strayLevel[std::size_t(i)]));
      bank.setEdge(i, edge);
    }
  }
  // How flat dirt has made a reed, in cents, besides what its weight does.
  float sunk(int i) const { return 45 * grime * gathers[std::size_t(i)] * gathers[std::size_t(i)]; }
  // Air creeps through a cracked cell wall into the next reed, which sounds faintly along with its neighbour.
  void seepage(float amount, float unevenness) {
    for (int s = 0; s < kStops; ++s) {
      const auto set = kStop[s].set; const int lo = std::max(reed::kSetInfo[int(set)].lo, kStop[s].treble ? reed::kSplit : 0), hi = std::min(reed::kSetInfo[int(set)].hi, kStop[s].treble ? 127 : reed::kSplit - 1);
      for (int note = lo; note <= hi; ++note) {
        const std::size_t i = std::size_t(reed::reedAt(set, note)); const float crack = std::clamp((0.7f * amount - cracks[i]) / 0.15f, 0.f, 1.f);
        float want = 0; const int from = note < hi ? note + 1 : note - 1;
        if (crack > 0) { const Key k = holder(from); if (k.down() && k.level > 0 && k.hz > 0 && k.stop[std::size_t(s)] > 0) {
          const float low = std::clamp(1 - std::log2(pitch[i] / 60) / 4, 0.f, 1.f);   // a big reed needs more air to speak at all
          want = (0.28f + 0.06f * crack + 0.27f * low) * k.stop[std::size_t(s)];
          if (opening[i] == 0) {
            bank.setFrequency(int(i), reed::soundingHz(set, k.hz * std::exp2((scale[std::size_t(note)] - scale[std::size_t(from)]) / 12.0 + k.line.cents / 1200)) * std::exp2((reed::kFiled[i] + unevenness * strayCents[i] - sunk(int(i))) / 1200.0));
            bank.setLevel(int(i), k.gain * k.level * k.volume[std::size_t(s)] * (0.4f + 0.6f * crack) * (0.42f + 0.4f * low));
          } } }
        if (want != seep[i]) { seep[i] = want; bank.setOpening(int(i), std::max(opening[i], want), 0.08f); }
      }
    }
  }

  // Takes in what a note's voices said this block. They speak before processGlobal runs.
  void hear(int note) {
    const Heard& h = heard[std::size_t(note)]; Key& k = keys[std::size_t(note)];
    if (h.any && k.down()) { k.level = h.level; k.stop = h.stop; k.volume = h.volume; k.bright = h.bright; k.voice = h.voice; k.scoop = h.scoop; }
  }
  // How long a note of the arpeggiator's or sequencer's lasts once it's let go: by its envelope, or its crossfade.
  float arpTail(GlobalContext& ctx) const {
    const int mode = ctx.choice(arpEnvMode); if (mode == 0) return 0;
    if (mode < 3) return ctx.get(arpRelease);
    static constexpr float beats[] = {4, 2, 1.5f, 1, 2 / 3.f, 0.75f, 0.5f, 1 / 3.f, 0.375f, 0.25f, 1 / 6.f, 0.125f};
    return ctx.get(arpFade) * 0.01f * beats[std::clamp(ctx.choice(arpRate), 0, 11)] * 60 / static_cast<float>(ctx.transport().bpm);
  }

  // A key goes down: is it the melody, does it scoop, does it get the vibrato?
  void sings(GlobalContext& ctx, int note, float velocity) {
    Key& key = keys[std::size_t(note)]; bool top = true;
    for (int k = note + 1; k < 128; ++k) if (keys[std::size_t(k)].down()) top = false;
    const int on = ctx.choice(scoopOn), who = ctx.choice(vibOn); int before = topKey;
    if (top && topKey >= 0 && topKey < note && clock - topAt < sing::kChord) {   // a chord's notes come a few ms apart: the lower one wasn't the melody
      before = topBefore; if (on == sing::Top || on == sing::Leaps) keys[std::size_t(topKey)].line.settle();
    }
    if (top && who == 0 && singer >= 0 && singer != note) keys[std::size_t(singer)].line.hush();
    // It lands no sooner than the reed is at full voice, about 20 swings, so pitch and tone arrive together.
    const double rise = key.hz > 0 ? std::min(0.2, 20 / key.hz) : 0;
    key.line.start(sing::scoop(on, key.scoop, note, top, before, velocity, ctx.get(scoopCross)), std::max(double(ctx.get(scoopTime)), rise), ctx.choice(scoopCurve), who == 1 || top);
    if (top) { topBefore = before; topKey = note; topAt = clock; singer = who == 0 ? note : -1; }
  }
  void processGlobal(GlobalContext& ctx, Buffer& io) override {
    const int n = io.frames; const float unevenness = ctx.get(uneven), tch = ctx.get(touch);
    const float knock = kKnock * loud(ctx.get(actionNoise));
    bool moved = false; const float lever = ctx.get(grand);   // lifts every mute, those not already drawn further
    for (std::size_t c = 0; c < 2; ++c) if (const bool on = ctx.on(couple[c]); on != coupled[c]) { coupled[c] = on; moved = true; }
    for (int s = 0; s < kStops; ++s) { float v = std::max(ctx.get(stops[std::size_t(s)]), lever); if (v < 0.02f) v = 0; if (v != drawn[std::size_t(s)]) {
      const float was = drawn[std::size_t(s)]; if (settled && (was == 0 || v == 0)) noises.hit(v == 0 ? Noises::StopIn : Noises::StopOut, kStop[s].treble ? 2 : 0, knock * 2, 0);
      drawn[std::size_t(s)] = v; moved = true; } }
    for (std::size_t s = 0; s < kStops; ++s) loudness[s] = volumeGain(int(s), ctx.get(volumes[s]));
    const sing::Settings voice{ctx.get(vibWidth), ctx.get(vibRate), ctx.get(vibDelay), ctx.get(vibColour)}; const float dip = ctx.get(scoopDepth);
    const float bright = ctx.get(brightness), release = ctx.get(letGo);
    bank.setVoicing(ctx.get(bloom), ctx.get(ring), ctx.get(cells));
    const double span = n / ctx.sampleRate();
    const float years = ctx.get(age); auto old = [&](Param p) { return std::min(1.f, ctx.get(p) + years); };
    const float bleeding = old(bleed), clack = 1 + 2.5f * old(creaks);   // hard leather and tired felt
    if (const float d = old(dirt); d != grime) { grime = d; for (int i = 0; i < reed::kReeds; ++i) bank.setDirt(i, d * gathers[std::size_t(i)]); }
    const int kind = ctx.choice(arpOn); const bool switched = kind != playing; playing = kind;
    if (phrase.step(static_cast<float>(span), n, ctx.get(phraseA), ctx.get(phraseD), ctx.get(phraseS), ctx.get(phraseR)) || switched)
      for (int k = 0; k < 128; ++k) if (Key& key = keys[std::size_t(k)]; key.notes > 0) { key.notes = 0; if (!key.held && onBoard(k)) { setKey(k, release); setKey(partner(k), release); } }
    for (auto& e : ctx.events()) {
      if (e.isCC(120)) { bank.silence(); opening.fill(0); seep.fill(0); for (auto& k : keys) k.up(); }
      else if (e.isCC(123)) { for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) keys[std::size_t(k)].up(); for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) setKey(k, release); }
      else if (e.isCC(64)) pedalFoot[1] = e.value >= 0.5f;   // an organ has no sustain: its pedals are treadles
      else if (e.isCC(67)) pedalFoot[0] = e.value >= 0.5f;
      else if (e.isNoteOn()) {   // a fast key opens the pallet faster; nothing else about the touch matters
        if (e.arp && !phrase.on && phrase.value <= 0) continue;   // the phrase is over
        Key& k = keys[std::size_t(e.note)]; const bool already = k.down();
        if (e.arp) ++k.notes; else k.held = true;
        k.gain = already ? std::max(k.gain, e.gain) : e.gain; k.fade = 1; if (!already) { k.level = 1; k.stop = drawn; k.volume = loudness; k.bright = bright; k.voice = voice; k.scoop = dip; }
        hear(e.note); k.seconds = dsp::lerp(0.020f, dsp::lerp(0.060f, 0.005f, e.vel), tch);
        if (!already) sings(ctx, e.note, e.vel);
        if (!onBoard(e.note) || already) continue;   // nothing moves: the key is down
        if (k.level > 0) noises.hit(Noises::KeyDown, zone(e.note), clack * knock * e.gain * (0.35f + 0.9f * e.vel), k.seconds * 0.7);
        for (const int note : {int(e.note), partner(e.note)}) if (onBoard(note)) { tuneKey(note, unevenness); setKey(note, k.seconds); }
      } else if (e.isNoteOff()) {
        Key& k = keys[std::size_t(e.note)]; const bool was = k.down();
        if (e.arp) k.notes = std::max(0, k.notes - 1); else k.held = false;
        if (!was || k.down()) continue;
        // A long note envelope lets the pallet down slowly and fades the note as it goes.
        const float tail = e.arp ? arpTail(ctx) : 0; const bool slow = tail > 0.06f; const float shut = slow ? std::max(tail, release) : release;
        k.fade = slow ? std::exp(-5 / tail) : 1.f;
        if (!onBoard(e.note)) continue;
        if (k.level > 0) noises.hit(Noises::PalletShut, zone(e.note), clack * knock * k.gain * 0.8f, shut * 0.95);
        setKey(e.note, shut); setKey(partner(e.note), shut);
      }
    }
    const float fadesIn = ctx.get(vibFade), natural = ctx.get(vibNatural); const double rateNow = rateWander(clock), widthNow = widthWander(clock); clock += span;
    for (Key& k : keys) if (k.down() || k.fade < 1) k.line.step(span, k.voice, fadesIn, natural, rateNow, widthNow);
    std::array<bool, 128> shifted{};
    { float most = 0; for (const Key& k : keys) if (k.down()) most = std::max(most, k.gain); if (most > 0) zoneGain = most; }   // the feet creak as loudly as what's played, in a zone turned down
    for (int note = 0; note < 128; ++note) {
      Key& k = keys[std::size_t(note)]; const bool said = heard[std::size_t(note)].any;
      if (k.down()) { const auto was = k.stop; const bool open = k.level > 0; hear(note); if (!said) { k.volume = loudness; k.bright = bright; k.voice = voice; if (moved) k.stop = drawn; } shifted[std::size_t(note)] = k.stop != was || open != (k.level > 0); }
      else if (k.fade < 1) { k.level *= static_cast<float>(std::pow(k.fade, span)); if (k.level < 1e-4f) { k.level = 0; k.fade = 1; } }
      heard[std::size_t(note)].any = false;
    }
    for (int k = reed::kLowKey; k <= reed::kHighKey; ++k) {
      tuneKey(k, unevenness);
      const int other = k >= reed::kSplit ? k - 12 : k + 12;   // a key coupled to this pallet
      if (moved || shifted[std::size_t(k)] || shifted[std::size_t(other)]) setKey(k, 0.05f);
    }

    if (bleeding > 0 || seeping) { tuned.fill(Tuned{});   // it retunes reeds of its own
      seepage(bleeding, unevenness); seeping = bleeding > 0; }
    looseCount = 0; if (const float b = old(buzz); b > 0) for (int i = 0; i < reed::kReeds; ++i) if (buzzes[std::size_t(i)] < kLoose * b && opening[std::size_t(i)] > 0) {
      const Key k = holder(noteOf[std::size_t(i)]); const std::size_t at = std::size_t(looseCount++); loose[at] = i;
      rattling[at] = kRattle * k.gain * k.level * k.volume[std::size_t(stopOf[std::size_t(i)])] * 262 / pitch[std::size_t(i)];   // high reeds strike more often, and are lighter
    }
    const float buzzing = old(buzz), dry = old(creaks), creaking = zoneGain * kKnock * 9 * dry * (1.3f - 0.3f * dry);

    settled = true;
    float air[reed::kMaxBuses][8], revL[kControlBlock], revR[kControlBlock], wetL[kControlBlock], wetR[kControlBlock];
    const float open = ctx.get(swell);
    cabinet.set(std::max(open, ctx.get(forte[0])), std::max(open, ctx.get(forte[1])), kBody * ctx.get(body), n);
    // Tread, then let the fan have its share. It turns whether or not a key is down.
    const float drawnFan = ctx.get(fanStop) < 0.02f ? 0 : ctx.get(fanStop), depth = ctx.get(fanDepth); const double dt = n / ctx.sampleRate();
    Wind::Player who; who.automatic = ctx.on(pumping); who.direct = ctx.on(direct); { const bool now = bank.played(); who.playing = now || playedLast; playedLast = now; } who.aim = ctx.get(wind); who.tread = ctx.get(tread) / 60; who.leaks = old(leaks);
    const bool played = who.playing;
    for (std::size_t f = 0; f < 2; ++f) { const float to = ctx.get(foot[f]); who.swayed = who.swayed || (to > 0 && !pageFoot[f] && !pedalFoot[f]); who.foot[f] = pageFoot[f] || pedalFoot[f] ? 1.0 : double(to); }
    bellows.advance(dt, who, 400 * drawnFan * std::sqrt(bellows.reservoir() / kNormalWind));
    ctx.setSource(gauge, static_cast<float>(std::min(1.0, bellows.reservoir() / 1000)));
    for (std::size_t f = 0; f < 2; ++f) ctx.setSource(footSource[f], static_cast<float>(bellows.foot(int(f))));
    const float feet = kKnock * loud(ctx.get(footNoise));
    if (const int f = bellows.footfall(); f >= 0) noises.hit(Noises::Foot, f ? 2 : 1, feet * 1.6f * static_cast<float>(bellows.weight()), 0);
    if (creaking > 0 && bellows.footfall() >= 0) {   // one hinge squeals, the leather creaks
      const int f = bellows.footfall(); const float w = static_cast<float>(std::min(1.0, bellows.weight() + 0.2));
      const float odds = noises.chance(), low = noises.chance(), high = noises.chance(), lasts = noises.chance();   // one at a time: a call's arguments are worked out in any order
      if (odds < 0.45f + 0.5f * dry) { if (f == 0) noises.creak(1, 520 + 160 * low, 760 + 240 * high, 1500, 0.16 + 0.12 * lasts, creaking * w * 0.35f); else noises.creak(2, 34, 19, 620, 0.4 + 0.25 * lasts, creaking * w * 1.4f); }
    }
    // Leaks hiss, but only while you play: an organ that's left alone keeps its wind up in silence.
    sigh += ((played ? static_cast<float>(bellows.lost()) * 0.5f : 0.f) - sigh) * static_cast<float>(std::min(1.0, 8 * dt)); if (sigh < 0.01f) sigh = 0;
    const float hissing = kHiss * loud(ctx.get(airNoise)), rushing = feet * 0.012f, moving = static_cast<float>(bellows.moving());
    fan.advance(dt, drawnFan, bellows.reservoir(), ctx.get(fanBeats));
    std::array<float, reed::kMaxBuses> coverStep{};
    for (std::size_t b = 0; b < cover.size(); ++b) { if (std::fabs(cover[b]) < 1e-15f) cover[b] = 0; const float to = depth * fan.cover(int(b)); coverStep[b] = ((to < 1e-15f ? 0 : to) - cover[b]) / static_cast<float>(n); }
    ctx.setSource(fanGauge, static_cast<float>(std::min(1.0, fan.beats() / 25)));

    for (int i = 0; i < n; ++i) {
      bank.tick([this](float flow) { return bellows.step(flow); }, air);
      float l = 0, r = 0, under[reed::kMaxBuses], beside[reed::kMaxBuses] = {}, direct4[reed::kMaxBuses];
      down.process(air, diffScale, direct4);
      for (std::size_t b = 0; b < reed::kMaxBuses; ++b) { float x = direct4[b] + hissing * noises.hiss(int(b), air[b][os - 1] + (b == 1 || b == 2 ? sigh : 0.f));
        cover[b] += coverStep[b]; const float low = behind[b].lowpass(x), c = 0.9f * cover[b];
        x = (x + c * (low - x)) * (1 - 0.4f * c);   // covered, it's duller and a little softer
        under[b] = x; }
      for (int j = 0; j < looseCount; ++j) {   // a tongue going down through its slot catches the brass
        const std::size_t k = std::size_t(loose[std::size_t(j)]); const float tip = bank.tip(int(k));
        if (tip < 0 && wasTip[k] >= 0) {
          // Each reed has its own dice, so none of them shifts another's, or the other noises'.
          std::uint32_t& die = dice[k]; auto roll = [&die] { die ^= die << 13; die ^= die >> 17; die ^= die << 5; return static_cast<float>(die >> 8) / 16777216.f; };
          const float odds = roll(), tone = roll(), force = roll();
          const float s = std::abs(bank.swing(int(k))), hard = std::min(1.f, 0.3f + (kLoose * buzzing - buzzes[k]) / 0.15f); if (s > 0.35f && odds < 0.55f + 0.4f * s) noises.rattle(std::min(3, (noteOf[k] - reed::kLowKey) * 4 / 61), rattleHz[k] * (0.97f + 0.06f * tone), rattling[std::size_t(j)] * hard * s * s * (0.4f + 0.6f * force)); }
        wasTip[k] = tip;
      }
      noises.knocks(beside); noises.worn(beside); const float rush = rushing * noises.rush(moving); beside[1] += rush; beside[2] += rush;
      cabinet.process(under, beside, panL.data(), panR.data(), l, r); l *= kOutput; r *= kOutput;
      io.left[i] += l; io.right[i] += r; revL[i] = l; revR[i] = r;
    }
    cabinet.rest(); noises.rest();
    if (ctx.bus().shared) return;   // in a multi, the shared Room takes the output
    const float mix = ctx.get(room); roomFx.set(mix > 0.001f && !ctx.fxBypassed());
    dsp::Reverb::Settings st{}; st.type = 0; st.decay = 1; st.size = 1; st.damping = 55; st.predelayMs = 4; st.earlyDb = 0; st.lowCutHz = 60; st.highCutHz = 9000; st.on = roomFx.active();
    if (!reverb.process(st, revL, revR, wetL, wetR, n)) { roomFx.skip(n); return; }
    for (int i = 0; i < n; ++i) { const float w = roomFx.next() * mix * 0.3f; io.left[i] += w * wetL[i]; io.right[i] += w * wetR[i]; }
  }
};

// A voice makes no sound. It tells the reeds what the kit would have done to it: its pitch, its
// level (envelopes, the sequencer's levels, modulation) and the stops as this note has them.
void KeyVoice::render(VoiceContext& ctx, Buffer&) {
  const std::size_t note = std::size_t(ctx.key()); synth.keys[note].hz = ctx.pitchHz(); if (up) return;
  float level = ctx.get(synth.level); const int arp = ctx.choice(synth.arpOn);
  if (arp == 2) { const float db = ctx.get(ctx.arpNote() ? synth.seqLevel : synth.keyLevel); level *= db <= -59.9f || (!ctx.arpNote() && !ctx.on(synth.keyOn)) ? 0.f : dsp::dbToGain(db); }
  // Touch Volume: a reed organ's keys have none. The hardest touch is always full, so it only ever makes notes softer.
  if (const float by = ctx.get(synth.touchVolume); by > 0) level *= std::max(0.01f, std::pow(std::max(0.01f, ctx.velocity()), 2 * by));
  if (ctx.arpNote()) level *= synth.phrase.value;
  if (ctx.arpNote() && ctx.choice(synth.arpEnvMode) != 0) level *= std::max(1e-4f, ctx.arpEnv());   // the pallet stays open under it
  ReedOrgan::Heard& h = synth.heard[note]; if (!h.any) h = {}; h.any = true; h.level = std::max(h.level, level); h.bright = std::max(h.bright, ctx.get(synth.brightness));
  h.scoop = ctx.get(synth.scoopDepth); h.voice = {ctx.get(synth.vibWidth), ctx.get(synth.vibRate), ctx.get(synth.vibDelay), ctx.get(synth.vibColour)};
  const float lever = ctx.get(synth.grand);
  for (int s = 0; s < kStops; ++s) if (kStop[s].treble == (int(note) >= reed::kSplit)) { const float v = std::max(ctx.get(synth.stops[std::size_t(s)]), lever); h.stop[std::size_t(s)] = std::max(h.stop[std::size_t(s)], v < 0.02f ? 0.f : v);
    h.volume[std::size_t(s)] = std::max(h.volume[std::size_t(s)], synth.volumeGain(s, ctx.get(synth.volumes[std::size_t(s)]))); }
}

SK_SYNTH(ReedOrgan)
