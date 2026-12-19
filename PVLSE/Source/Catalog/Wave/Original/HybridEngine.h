#pragma once
#include "CompatibilityDSP.h"
#include "HybridPatch.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
namespace wave {
inline float unit(float x) { return x - std::floor(x); }
inline float dbGain(float x) { return std::pow(10.f, clamp(x, -120, 48) / 20); }
struct HEnvelope {
  int stage = 0;
  int delaySamples = 0;
  float phase = 0, value = 0, start = 0;
  void on() {
    delaySamples = 0;
    stage = 1;
    phase = 0;
    start = 0;
    value = 0;
  }
  void off() {
    delaySamples = 0;
    if (stage && stage != 5) {
      start = value;
      stage = 5;
      phase = 0;
    }
  }
  static float bend(float x, float c) {
    float k = (.5f - c) * 12;
    return std::abs(k) < .0001f ? x : std::expm1(k * x) / std::expm1(k);
  }
  float tick(const float *p, float sr) {
    if (!stage)
      return value = 0;
    if(delaySamples>0){--delaySamples;return value=0;}
    int key = stage == 1 ? 0 : stage == 2 ? 1 : stage == 3 ? 2 : 4;
    if (stage == 4)
      return value = p[3];
    phase = std::min(1.f, phase + 1 / std::max(1.f, p[key] * sr));
    if (stage == 1)
      value = bend(phase, p[5]);
    if (stage == 2)
      value = 1;
    if (stage == 3)
      value = 1 - (1 - p[3]) * bend(phase, p[6]);
    if (stage == 5)
      value = start * (1 - bend(phase, p[7]));
    if (phase >= 1) {
      phase = 0;
      if (stage == 5) {
        stage = 0;
        value = 0;
      } else
        ++stage;
    }
    return value;
  }
};
struct HFilter {
  float z1 = 0, z2 = 0, z3 = 0, z4 = 0, one = 0, hold = 0, count = 0, g = .1f,
        k = 1;
  int type = 0;
  float rate = .1f;
  void set(float hz, float res, float sr, int t) {
    g = std::tan(pi * clamp(hz, 8, sr * .43f) / sr);
    k = 2 - 1.96f * clamp(res, 0, .98f);
    type = t;
    rate = clamp(hz / sr, 0, 1);
  }
  float step(float x, float &a, float &b, int mode) {
    float v1 = (a + g * (x - b)) / (1 + g * (g + k)), v2 = b + g * v1;
    a = 2 * v1 - a;
    b = 2 * v2 - b;
    float hp = x - k * v1 - v2;
    switch (mode) {
    case 2:
    case 3:
      return hp;
    case 4:
      return v1 * k;
    case 5:
      return hp + v2;
    case 6:
      return v2 - hp;
    case 7:
      return x - 2 * k * v1;
    default:
      return v2;
    }
  }
  float tick(float x) {
    if (type == 11) {
      count += rate;
      if (count >= 1) {
        count -= 1;
        hold = x;
      }
      return hold;
    }
    one += std::min(1.f, 2 * g / (1 + g)) * (x - one);
    if (type == 8)
      return one;
    float y = step(x, z1, z2, type);
    if (type == 1 || type == 3)
      y = step(y, z3, z4, type);
    if (type == 9) {
      z3 += std::min(1.f, 2 * g / (1 + g)) * (y - z3);
      y = z3;
    }
    return std::isfinite(y) ? y : 0;
  }
};
struct HBiquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  void set(float freq, float q, float db, int type, float sr) {
    float w = 2 * pi * clamp(freq, 10, sr * .45f) / sr, c = std::cos(w),
          s = std::sin(w), al = s / (2 * clamp(q, .1f, 18)),
          A = std::pow(10.f, db / 40), a0 = 1 + al / A;
    if (type == 1) {
      b0 = 1 + al * A;
      b1 = -2 * c;
      b2 = 1 - al * A;
      a1 = -2 * c;
      a2 = 1 - al / A;
    } else if (type == 2 || type == 4) {
      a0 = 1 + al;
      b0 = (type == 2 ? 1 + c : 1 - c) * .5f;
      b1 = type == 2 ? -(1 + c) : 1 - c;
      b2 = b0;
      a1 = -2 * c;
      a2 = 1 - al;
    } else {
      float beta = 2 * std::sqrt(A) * al;
      if (type == 0) {
        a0 = (A + 1) + (A - 1) * c + beta;
        b0 = A * ((A + 1) - (A - 1) * c + beta);
        b1 = 2 * A * ((A - 1) - (A + 1) * c);
        b2 = A * ((A + 1) - (A - 1) * c - beta);
        a1 = -2 * ((A - 1) + (A + 1) * c);
        a2 = (A + 1) + (A - 1) * c - beta;
      } else {
        a0 = (A + 1) - (A - 1) * c + beta;
        b0 = A * ((A + 1) + (A - 1) * c + beta);
        b1 = -2 * A * ((A - 1) + (A + 1) * c);
        b2 = A * ((A + 1) + (A - 1) * c - beta);
        a1 = 2 * ((A - 1) - (A + 1) * c);
        a2 = (A + 1) - (A - 1) * c - beta;
      }
    }
    b0 /= a0;
    b1 /= a0;
    b2 /= a0;
    a1 /= a0;
    a2 /= a0;
  }
  float tick(float x) {
    float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
  }
};
struct HEffect {
  std::vector<float> left, right;
  int pos = 0;
  float phase = 0, env = 0, low[2]{}, high[2]{}, bandEnv[3]{}, aps[2][6]{},
        fb[2]{};
  std::array<HFilter, 2> filter;
  HBiquad eq[2][2];
  AnalyticSignal analytic[2];
  juce::Reverb reverb;
  std::unique_ptr<juce::dsp::Convolution> convolution;
  float sr = 48000;
  std::array<float, 16> p{};
  std::string type;
  bool serumMix = false, equalPowerMix = false;
  void prepare(float rate, const std::string &kind,
               const FxSpec *spec = nullptr) {
    sr = rate;
    left.assign(
        (kind == "FXDelay" || kind == "FXConv") ? (size_t)(sr * 4) + 8
        : (kind == "FXChorus" || kind == "FXHyperD" || kind == "FXFlanger")
            ? (size_t)(sr * .08f) + 8
            : 16,
        0);
    right = left;
    reverb.setSampleRate(sr);
    convolution.reset();
    if (kind == "FXConv" && spec && spec->impulse) {
      auto &sample = *spec->impulse;
      convolution = std::make_unique<juce::dsp::Convolution>();
      juce::AudioBuffer<float> ir(2, (int)sample.left.size());
      for (int i = 0; i < ir.getNumSamples(); i++) {
        float envelope =
            (spec->p[5] <= 0 ? 1.f
                             : std::min(1.f, i / (spec->p[5] * sample.rate))) *
            std::exp(-i / (std::max(.001f, spec->p[6]) * sample.rate));
        ir.setSample(0, i, sample.left[i] * envelope);
        ir.setSample(1, i,
                     (sample.right.empty() ? sample.left[i] : sample.right[i]) *
                         envelope);
      }
      convolution->loadImpulseResponse(
          std::move(ir), sample.rate / clamp(spec->p[11], .125f, 4),
          juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no,
          juce::dsp::Convolution::Normalise::yes);
      convolution->prepare({(double)sr, 512, 2});
    }
    reset();
  }
  void reset() {
    pos = 0;
    analytic[0] = AnalyticSignal{}; analytic[1] = AnalyticSignal{};
    phase = env = 0;
    std::fill(left.begin(), left.end(), 0);
    std::fill(right.begin(), right.end(), 0);
    for (auto &f : filter)
      f = HFilter{};
    for (auto &pair : eq)
      for (auto &e : pair)
        e = HBiquad{};
    for (auto &x : low)
      x = 0;
    for (auto &x : high)
      x = 0;
    for (auto &x : bandEnv)
      x = 0;
    for (auto &a : aps)
      for (auto &x : a)
        x = 0;
    fb[0] = fb[1] = 0;
    reverb.reset();
    if (convolution)
      convolution->reset();
  }
  void configure(const FxSpec &spec, const float *mods, float bpm = 120) {
    type = spec.type;
    serumMix = spec.serumMix; equalPowerMix = spec.equalPowerMix;
    p = spec.p;
    for (int i = 0; i < 16; i++)
      p[i] += mods ? mods[i] : 0;
    if (spec.outputKnob >= 0) {
      float originalDb =
          40 * std::log10(std::max(.000001f, 2 * spec.outputKnob));
      float modulated = clamp(spec.outputKnob + (mods ? mods[15] : 0), 0, 1);
      p[15] = spec.p[15] - originalDb +
              40 * std::log10(std::max(.000001f, 2 * modulated));
    }
    if (type == "FXComp" && mods)
      p[15] += mods[8];
    p[0] = clamp(p[0], 0, 1);
    if(type=="FXDelay") {
      if(spec.tempoSync) p[12]*=60/std::max(1.f,bpm);
      if(spec.auxSync<0?spec.tempoSync:spec.auxSync!=0) p[11]*=60/std::max(1.f,bpm);
    } else if(spec.tempoSync) p[9]=bpm/(60*std::max(.001f,p[9]));
    if(spec.logarithmicFrequencyMod && mods){
      p[3]=spec.p[3]*std::pow(2.f,clamp(mods[3]*11.43f,-16,16));
      p[6]=spec.p[6]*std::pow(2.f,clamp(mods[6]*11.43f,-16,16));
    }
    for (auto &f : filter)
      f.set(p[3], p[4], sr, (int)p[2]);
    for (int c = 0; c < 2; c++) {
      eq[c][0].set(p[3], p[4], p[5], (int)p[1], sr);
      eq[c][1].set(p[6], p[7], p[8], (int)p[2], sr);
    }
    juce::Reverb::Parameters r;
    r.roomSize = clamp(p[11], 0, 1);
    r.damping = clamp(p[4], 0, 1);
    r.width = clamp(p[9], 0, 1);
    r.wetLevel = 1;
    r.dryLevel = 0;
    reverb.setParameters(r);
  }
  float delay(const std::vector<float> &data, float time) {
    return Engine::readDelay(data, pos,
                             clamp(time * sr, 1, (float)data.size() - 2));
  }
  void tick(float &l, float &r) {
    float a = l, b = r;
    float wet = serumMix ? std::pow(std::sin(pi * .5f * p[0]), 2) : p[0],
          dry = serumMix ? 1 - p[0] * p[0] : 1 - p[0];
    if(equalPowerMix){wet=std::sin(pi*.5f*p[0]);dry=std::cos(pi*.5f*p[0]);}
    phase = unit(phase + (type == "FXBode" ? clamp(p[9], -sr*.45f, sr*.45f) : clamp(p[9], 0, 100)) / sr);
    if (type == "FXDistortion") {
      auto f = [&](float x) {
        x *= dbGain(p[1]);
        switch ((int)p[2]) {
        case 1:
          return clamp(x, -1, 1);
        case 2:
          return std::sin(x);
        case 3:
          return 2 * std::abs(2 * unit(x * .25f + .25f) - 1) - 1;
        case 4:
          return std::round(x * 16) / 16;
        default:
          return std::tanh(x);
        }
      };
      a = f(a);
      b = f(b);
    } else if (type == "FXEQ") {
      a = eq[0][1].tick(eq[0][0].tick(a));
      b = eq[1][1].tick(eq[1][0].tick(b));
    } else if (type == "FXFilter") {
      a = filter[0].tick(a * dbGain(p[1]));
      b = filter[1].tick(b * dbGain(p[1]));
    } else if (type == "FXComp") {
      float att = std::exp(-1 / (std::max(.0001f, p[11]) * sr)),
            rel = std::exp(-1 / (std::max(.001f, p[12]) * sr));
      auto compress = [&](float l0, float r0, float &e) {
        float peak = std::max(std::abs(l0), std::abs(r0));
        float c = peak > e ? att : rel;
        e = peak + (e - peak) * c;
        float over = std::max(0.f, 20 * std::log10(std::max(1e-8f, e)) - p[13]);
        return dbGain(-over * (1 - 1 / std::max(1.f, p[14])) + p[15]);
      };
      if (p[2] > .5f) {
        float ll[2], hh[2], mid[2];
        float vals[] = {a, b};
        for (int c = 0; c < 2; c++) {
          low[c] += (1 - std::exp(-2 * pi * 180 / sr)) * (vals[c] - low[c]);
          high[c] += (1 - std::exp(-2 * pi * 2500 / sr)) * (vals[c] - high[c]);
          ll[c] = low[c];
          mid[c] = high[c] - low[c];
          hh[c] = vals[c] - high[c];
        }
        float g0 = compress(ll[0], ll[1], bandEnv[0]),
              g1 = compress(mid[0], mid[1], bandEnv[1]),
              g2 = compress(hh[0], hh[1], bandEnv[2]);
        a = ll[0] * g0 + mid[0] * g1 + hh[0] * g2;
        b = ll[1] * g0 + mid[1] * g1 + hh[1] * g2;
      } else {
        float gain = compress(a, b, env);
        a *= gain;
        b *= gain;
      }
    } else if (type == "FXDelay") {
      a = delay(left, p[12]);
      b = delay(right, p[11]);
      left[pos] = l + std::tanh(p[2] > .5f ? b : a) * clamp(p[10], 0, .95f);
      right[pos] = r + std::tanh(p[2] > .5f ? a : b) * clamp(p[10], 0, .95f);
    } else if (type == "FXChorus" || type == "FXHyperD" ||
               type == "FXFlanger") {
      float base = type == "FXFlanger" ? .001f : .012f,
            depth = clamp(p[11], .00001f, .03f);
      a = delay(left, base + depth * (.5f + .5f * std::sin(2 * pi * phase)));
      b = delay(right, base + depth * (.5f + .5f * std::cos(2 * pi * phase)));
      left[pos] = l + std::tanh(a) * clamp(p[10], -.9f, .9f);
      right[pos] = r + std::tanh(b) * clamp(p[10], -.9f, .9f);
    } else if (type == "FXPhaser") {
      float coef = .1f + .8f * (.5f + .5f * std::sin(2 * pi * phase));
      float vals[] = {a + fb[0] * p[10], b + fb[1] * p[10]};
      for (int c = 0; c < 2; c++)
        for (int i = 0; i < 6; i++) {
          float y = -coef * vals[c] + aps[c][i];
          aps[c][i] = vals[c] + coef * y;
          vals[c] = y;
        }
      a = fb[0] = vals[0];
      b = fb[1] = vals[1];
    } else if (type == "FXBode") {
      float vals[] = {a, b};
      for (int c = 0; c < 2; c++) {
        float x = vals[c] + std::tanh(fb[c]) * clamp(p[10], -.8f, .8f);
        float inPhase=0, quad=0;
        analytic[c].tick(x,inPhase,quad);
        vals[c] = inPhase * std::cos(2*pi*phase) - quad * std::sin(2*pi*phase);
        fb[c] = vals[c];
      }
      a = vals[0];
      b = vals[1];
    } else if (type == "FXConv") {
      if (convolution) {
        a *= dbGain(p[1]);
        b *= dbGain(p[1]);
        left[pos] = a;
        right[pos] = b;
        if (p[12] > 0) {
          a = delay(left, p[12]);
          b = delay(right, p[12]);
        }
        float *channels[] = {&a, &b};
        juce::dsp::AudioBlock<float> block(channels, 2, 1);
        juce::dsp::ProcessContextReplacing<float> context(block);
        convolution->process(context);
      } else {
        a = b = 0;
      }
    } else if (type == "FXReverb")
      reverb.processStereo(&a, &b, 1);
    else if (type == "FXUtils") {
      a = filter[0].tick(a);
      b = filter[1].tick(b);
      float mid = (a + b) * .5f, side = (a - b) * .5f * clamp(p[11], 0, 2);
      a = mid + side;
      b = mid - side;
    }
    if (++pos >= (int)left.size())
      pos = 0;
    l = (l * dry + a * wet) * dbGain(type == "FXComp" ? 0 : p[15]);
    r = (r * dry + b * wet) * dbGain(type == "FXComp" ? 0 : p[15]);
    if (!std::isfinite(l) || !std::isfinite(r)) {
      l = r = 0;
    }
  }
};
struct HGrain {
  double position = 0;
  float age = 0, length = 0;
  bool active = false;
};
struct HVoice {
  bool active = false, held = false, sustained = false;
  int note = 60, ch = 1, age = 0, control = 0, clipOwner = -1;
  double gateBeats = -1;
  float velocity = 1, pitch = 60, drift = 0, random = 0, random2 = 0,
        shPhase = 0, shTarget = 0, polyPressure = 0, releaseVelocity = 0;
  std::array<int, 4> region{{-1, -1, -1, -1}};
  uint32_t rng = 1;
  std::array<HEnvelope, 6> env;
  uint64_t elapsedSamples=0;
  float envParams[6][8]{};
  float lfoPhase[10]{}, lfo[10]{}, lfoSmoothed[10]{};
  std::array<float, HMCount> mod{};
  float phase[4][16]{}, increment[4][16]{}, gainL[5][16]{}, gainR[5][16]{},
      lastOsc[5]{}, position[4]{}, warp[4][2]{}, filterMix[2]{},
      filterDrive[2]{};
  int mip[4][16]{};
  double samplePos[5]{}, sampleVoicePos[4][16]{}, grainClock[4]{};
  HGrain grains[4][8]{};
  HFilter filters[2][2];
};
struct ClipRunner {
  bool active = false, stopAtEnd = false;
  int note = 60, ch = 1, slot = 0, type = 0, cursor = 0;
  double beat = 0;
  float velocity = 1;
};
class HybridEngine {
public:
  const ImportAssets *assets = nullptr;
  const HybridPatch *patch = nullptr;
  Values values = defaults();
  float sr = 48000, bpm = 130, wheel[16]{}, modwheel[16]{}, pressure[16]{},
        timbre[16]{};
  bool pedalDown[16]{};
  std::array<HVoice, 24> voices;
  std::vector<std::unique_ptr<HEffect>> effects;
  float freePhase[10]{};
  double hostBeat=0;bool hostPositionValid=false,transportPlaying=false;
  int age = 0, globalCounter = 0;
  float master = .5f;
  const HybridPatch *preparedPatch = nullptr;
  std::array<ClipRunner, 16> clipRunners;
  bool held[16][128]{};
  float heldVel[16][128]{};
  int lastNote = 60, seqStep = 0, seqNote = -1, seqChannel = 1;
  double seqClock = 0, gateClock = 0;
  bool seqRunning = false;
  uint32_t random = 9876543;
  std::array<float, HMCount> globalMods{};
  std::array<HEffect, 3> legacyEffects;
  float legacyPhase = 0, legacyLfo = 0, legacyHeld = 0;
  HybridEngine() {
    for (auto &v : voices)
      v = HVoice{};
  }
  void prepare(double rate) {
    sr = (float)rate;
    effects.clear();
    for (int i = 0; i < 48; i++) {
      auto e = std::make_unique<HEffect>();
      e->prepare(sr,
                 patch && i < (int)patch->fx.size() ? patch->fx[i].type
                                                    : std::string(),
                 patch && i < (int)patch->fx.size() ? &patch->fx[i] : nullptr);
      effects.push_back(std::move(e));
    }
    legacyEffects[0].prepare(sr, "FXChorus");
    legacyEffects[1].prepare(sr, "FXDelay");
    legacyEffects[2].prepare(sr, "FXReverb");
    reset();
  }
  void reset() {
    for (auto &v : voices)
      v = HVoice{};
    for (auto &e : effects)
      e->reset();
    for (auto &e : legacyEffects)
      e.reset();
    for (auto &h : held)
      std::fill(std::begin(h), std::end(h), false);
    for (auto &s : pedalDown)
      s = false;
    for (auto &w : wheel)
      w = 0;
    for (auto &clip : clipRunners)
      clip = ClipRunner{};
    seqRunning = false;
    seqNote = -1;
    seqClock = gateClock = 0;
    globalCounter = 0;
  }
  void set(const Values &v, double tempo, const ImportAssets *a) {
    if ((values[ClipEnable] > .5f) != (v[ClipEnable] > .5f)) {
      for (auto &r : clipRunners)
        r.active = false;
      for (auto &voice : voices)
        if (voice.active)
          release(voice);
      seqRunning = false;
    }
    values = v;
    bpm = (float)tempo;
    assets = a;
    patch = a && a->hybrid ? a->hybrid.get() : nullptr;
    if (patch != preparedPatch) {
      preparedPatch = patch;
      globalCounter = 0;
    }
  }
  int activeCount() const {
    int n = 0;
    for (int i = 0; i < 16; i++)
      n += voices[i].active;
    return n;
  }
  int startNote(int ch, int note, float velocity) {
    int slot = -1;
    bool mono = values[VoiceMode] > .5f;
    if (mono)
      slot = 0;
    else {
      for (int i = 0; i < 16; i++)
        if (!voices[i].active) {
          slot = i;
          break;
        }
      if (slot < 0) {
        slot = 0;
        for (int i = 1; i < 16; i++)
          if (voices[i].age < voices[slot].age)
            slot = i;
      }
    }
    auto &v = voices[slot];
    if (mono && values[VoiceMode] > 1.5f && v.active && v.held) {
      v.note = note;
      v.ch = ch;
      v.velocity = velocity;
      return slot;
    }
    float oldPitch = v.active ? v.pitch : (float)note;
    v = HVoice{};
    v.active = v.held = true;
    v.note = note;
    v.ch = ch;
    v.age = ++age;
    v.pitch = values[GlideOn] > .5f ? oldPitch : (float)note;
    v.velocity = velocity;
    v.rng = 0x9e3779b9u + (uint32_t)age * 747796405u;
    if (!v.rng)
      v.rng = 1;
    v.random = random01(v.rng);
    v.random2 = random01(v.rng);
    v.shTarget = random01(v.rng) * 2 - 1;
    for (auto &e : v.env)
      e.on();
    if(patch)for(int e=0;e<6;e++)v.env[e].delaySamples=(int)(patch->envDelay[e]*sr);
    control(v);
    v.control = 1;
    for (int o = 0; o < 4; o++) {
      int x = OscExtraBase + o * 12;
      for (int u = 0; u < 16; u++)
        v.phase[o][u] = unit(values[x + 2] + v.mod[o * 12 + 8] +
                             clamp(values[x + 3] + v.mod[o * 12 + 9], 0, 1) *
                                 random01(v.rng));
      if (patch && patch->osc[o].sample) {
        v.samplePos[o] =
            patch->osc[o].sampleStart * patch->osc[o].sample->left.size();
        for (auto &sp : v.sampleVoicePos[o])
          sp = v.samplePos[o];
      }
    }
    if (patch && patch->osc[4].sample)
      v.samplePos[4] = (patch->osc[4].oneshot ? 0 : random01(v.rng)) *
                       patch->osc[4].sample->left.size();
    return slot;
  }
  void noteOn(int ch, int note, float velocity) {
    held[ch - 1][note] = true;
    heldVel[ch - 1][note] = velocity;
    lastNote = note;
    if (values[ClipEnable] > .5f && patch) {
      int runner = 0;
      if (values[ClipPoly] > .5f) {
        for (int i = 0; i < 16; i++)
          if (!clipRunners[i].active) {
            runner = i;
            break;
          }
      } else if (values[ClipBankMode] > .5f && clipRunners[0].active)
        return;
      for (auto &voice : voices)
        if (voice.active && voice.clipOwner == runner)
          release(voice);
      auto &r = clipRunners[runner];
      r = ClipRunner{};
      r.active = true;
      r.note = note;
      r.ch = ch;
      r.slot = (int)values[ClipSlot];
      r.type = (int)values[ClipBankMode];
      r.velocity = velocity;
      return;
    }
    if (values[SeqEnable] > .5f) {
      if (!seqRunning) {
        seqRunning = true;
        seqClock = 0;
        seqStep = 0;
      }
      return;
    }
    startNote(ch, note, velocity);
  }
  void release(HVoice &v) {
    v.held = false;
    v.sustained = false;
    for (auto &e : v.env)
      e.off();
  }
  void stopNote(int ch, int note, float rv = 0) {
    for (auto &v : voices)
      if (v.active && v.ch == ch && v.note == note && v.held) {
        v.held = false;
        v.releaseVelocity = rv;
        if (pedalDown[ch - 1])
          v.sustained = true;
        else
          release(v);
      }
  }
  void noteOff(int ch, int note, float rv = 0) {
    held[ch - 1][note] = false;
    if (values[ClipEnable] > .5f && patch) {
      bool any = false;
      for (auto &channel : held)
        for (bool down : channel)
          any |= down;
      for (int i = 0; i < 16; i++) {
        auto &r = clipRunners[i];
        if (!r.active)
          continue;
        if (r.type == 1 && any)
          continue;
        if (r.ch == ch && r.note == note || r.type == 1 && !any) {
          auto &clip = r.type ? patch->arps[r.slot] : patch->clips[r.slot];
          if (clip.noteGate) {
            r.active = false;
            for (auto &voice : voices)
              if (voice.active && voice.clipOwner == i)
                release(voice);
          } else
            r.stopAtEnd = true;
        }
      }
      return;
    }
    if (values[VoiceMode] > 1.5f && values[SeqEnable] < .5f &&
        voices[0].active && voices[0].note == note) {
      for (int n = 127; n >= 0; n--)
        if (held[ch - 1][n]) {
          voices[0].note = n;
          voices[0].held = true;
          voices[0].velocity = heldVel[ch - 1][n];
          return;
        }
    }
    if (values[SeqEnable] > .5f) {
      bool any = false;
      for (auto &channel : held)
        for (bool n : channel)
          any |= n;
      if (!any) {
        seqRunning = false;
        if (seqNote >= 0)
          stopNote(seqChannel, seqNote);
        seqNote = -1;
      }
      return;
    }
    stopNote(ch, note, rv);
    if (values[VoiceMode] > .5f) {
      for (int n = 127; n >= 0; n--)
        if (held[ch - 1][n]) {
          startNote(ch, n, heldVel[ch - 1][n]);
          break;
        }
    }
  }
  void sustain(int ch, bool down) {
    pedalDown[ch - 1] = down;
    if (!down)
      for (auto &v : voices)
        if (v.ch == ch && v.sustained)
          release(v);
  }
  void allNotesOff(int ch) {
    for (auto &v : voices)
      if (v.active && (ch == 0 || v.ch == ch))
        release(v);
    for (int c = 0; c < 16; c++)
      if (ch == 0 || c == ch - 1)
        std::fill(std::begin(held[c]), std::end(held[c]), false);
    seqRunning = false;
    seqNote = -1;
    for (auto &r : clipRunners)
      if (ch == 0 || r.ch == ch)
        r.active = false;
  }
  float source(HVoice &v, int id) {
    if(id==60||id==61)return v.env[id-56].value;
    if (id >= 2 && id <= 5)
      return v.env[id - 2].value;
    if (id >= 6 && id <= 15)
      return v.lfo[id - 6];
    if (id >= 25 && id <= 32)
      return values[MacroBase + id - 25];
    switch (id) {
    case 1:
      return std::max(values[ModWheel], modwheel[v.ch - 1]);
    case 16:
      return v.velocity;
    case 17:
      return v.note / 127.f;
    case 18:
    case 36:
      return std::max(values[Pressure], pressure[v.ch - 1]);
    case 19:
      return v.polyPressure;
    case 20:
      return (v.lastOsc[4] + 1) * .5f;
    case 21:
    case 59:
      return v.random;
    case 22:
      return v.random2;
    case 23:
      return (v.age & 1) ? 1 : 0;
    case 24:
      return (v.age & 1) ? 0 : 1;
    case 33:
      return wheel[v.ch - 1] * .5f + .5f;
    case 34:
      return wheel[v.ch - 1] * .5f + .5f;
    case 35:
      return timbre[v.ch - 1];
    case 37:
      return v.releaseVelocity;
    case 38:
      return 1;
    case 49:
      return (v.lastOsc[0] + 1) * .5f;
    case 50:
      return (v.lastOsc[1] + 1) * .5f;
    case 51:
      return (v.lastOsc[2] + 1) * .5f;
    case 52:
      return (v.lastOsc[3] + 1) * .5f;
    case 55:
      return activeCount() / 16.f;
    default:
      return 0;
    }
  }
  static float modTime(float seconds, float delta) {
    return delta == 0
               ? seconds
               : 32 *
                     std::pow(clamp(std::pow(std::max(0.f, seconds) / 32, .2f) +
                                        delta,
                                    0, 1),
                              5);
  }
  static float modLevel(float base, float delta) {
    return delta == 0
               ? base
               : std::pow(clamp(std::sqrt(std::max(0.f, base)) + delta, 0, 1),
                          2);
  }
  void control(HVoice &v) {
    for (int l = 0; l < 10; l++) {
      int q = LfoExtraBase + l * 4;
      float hz = values[q + 1] > .5f ? bpm / (60 * values[q + 3]) : values[q];
      hz *= std::pow(2.f, clamp(v.mod[HMLfo + l], -16, 16));
      int direction=patch?patch->lfoDirection[l]:0;
      float speed=direction==2?.5f:1.f;
      int mode = (int)values[q + 2];
      if (mode == 0)
        v.lfoPhase[l] = patch&&patch->lfoHost[l]&&hostPositionValid&&values[q+1]>.5f?unit((float)(hostBeat/std::max(.0001f,values[q+3]))*speed):freePhase[l];
      else {
        float elapsed=v.elapsedSamples/sr;
        float delay=patch?patch->lfoTiming[l][1]:0.f;
        float advance=clamp(elapsed-delay,0.f,16.f/sr);
        v.lfoPhase[l] += hz * advance * speed;
      }
      if (mode == 2)
        v.lfoPhase[l] = std::min(v.lfoPhase[l], 1.f);
      else
        v.lfoPhase[l] = unit(v.lfoPhase[l]);
      float readPhase=v.lfoPhase[l];
      if(patch)readPhase=mode==2?std::min(1.f,readPhase+patch->lfoTiming[l][0]):unit(readPhase+patch->lfoTiming[l][0]);
      if(direction==1)readPhase=1-readPhase;else if(direction==2)readPhase=1-std::abs(2*readPhase-1);
      float target=patch?patch->lfo[l].read(readPhase):(.5f-.5f*std::cos(2*pi*readPhase));
      float smooth=patch?patch->lfoSmooth[l]:0;
      if(smooth>0)v.lfoSmoothed[l]+=(target-v.lfoSmoothed[l])*(1-std::exp(-16/(sr*smooth)));else v.lfoSmoothed[l]=target;
      v.lfo[l]=v.lfoSmoothed[l];
      if(patch){float time=v.elapsedSamples/sr-patch->lfoTiming[l][1];float fade=time<0?0:patch->lfoTiming[l][2]>0?clamp(time/patch->lfoTiming[l][2],0,1):1;float initial=patch->sourceFormat==2?patch->lfo[l].read(direction==1?1-patch->lfoTiming[l][0]:patch->lfoTiming[l][0]):0;v.lfo[l]=initial+(v.lfo[l]-initial)*fade;}

    }
    v.mod.fill(0);
    if (patch)
      for (auto &m : patch->routes)
        if (m.dest >= 0 && m.dest < HMCount) {
          float x = source(v, m.source);
          if (m.bipolar)
            x = 2 * x - 1;
          if (m.aux)
            x *= source(v, m.aux);
          v.mod[m.dest] += x * m.amount * m.scale;
        }
    int oldDest = (int)values[LfoTarget];
    if (oldDest == 1)
      for (int o = 0; o < 4; o++)
        v.mod[o * 12 + 3] += legacyLfo * .5f;
    if (oldDest == 2)
      v.mod[HMFilter + 1] += legacyLfo * 4 / 11.43f;
    if (oldDest == 3)
      v.mod[HMGlobal + 1] += legacyLfo;
    for (int e = 0; e < 6; e++)
      for (int k = 0; k < 8; k++) {
        float base = e<4?values[EnvExtraBase + e * 8 + k]:(patch?patch->extraEnv[e-4][k]:0.f),
              d = v.mod[e<4?HMEnv + e * 8 + k:HMExtraEnv+(e-4)*8+k];
        v.envParams[e][k] = (k == 0 || k == 1 || k == 2 || k == 4)
                                ? (patch&&patch->sourceFormat==3?std::pow(clamp(std::pow(std::max(0.f,base),.25f)+d,0.f,k==1?1.4142135624f:2.37842f),4):modTime(base, d))
                                : clamp(base + d, 0, 1);
      }
    float pitch = v.pitch + wheel[v.ch - 1] * values[FullBend] +
                  v.mod[HMGlobal + 1] +
                  (values[GlideOn] > .5f
                       ? v.drift * values[DriftRange] * v.env[1].value * .01f
                       : 0);
    for (int f = 0; f < 2; f++) {
      int q = FilterExtraBase + f * 6, m = HMFilter + f * 6;
      float cutoff =
          values[q + 1] *
          std::pow(2.f, v.mod[m + 1] * 11.43f +
                            values[q + 5] * (pitch - 60) / 12 +
                            (f == 0 ? values[FilterEnv] * v.env[1].value : 0));
      float res = clamp(values[q + 2] + v.mod[m + 2], 0, .98f);
      v.filterMix[f] = clamp(values[q + 4] + v.mod[m + 4], 0, 1);
      v.filterDrive[f] = dbGain(values[q + 3] + v.mod[m + 3] * 24);
      for (auto &filter : v.filters[f])
        filter.set(cutoff, res, sr, (int)values[q]);
    }
    for (int o = 0; o < 4; o++) {
      int q = OscExtraBase + o * 12, m = o * 12, b = o * 8;
      int unison = (int)values[q];
      if (patch && !patch->osc[o].regions.empty()) {
        auto &regions = patch->osc[o].regions;
        int note = std::max(
                0,
                std::min(127, (int)std::round(v.note + values[b + Octave] * 12 +
                                              values[Tune1 + o]))),
            vel = (int)std::round(v.velocity * 127);
        auto matches = [&](int index) {
          return index >= 0 && index < (int)regions.size() &&
                 note >= regions[index].low && note <= regions[index].high &&
                 vel >= regions[index].lowVelocity &&
                 vel <= regions[index].highVelocity;
        };
        if (!matches(v.region[o])) {
          v.region[o] = -1;
          for (int index = 0; index < (int)regions.size(); index++)
            if (matches(index)) {
              v.region[o] = index;
              for (auto &sp : v.sampleVoicePos[o])
                sp = regions[index].offset;
              break;
            }
        }
      }
      float hz =
          440 *
          std::pow(2.f, (pitch - 69 + values[Tune1 + o] + v.mod[m + 2]) / 12 +
                            values[b + Octave]);
      float detune =
          200 *
          std::pow(clamp(std::sqrt(values[q + 1] / 200) + v.mod[m + 4], 0, 1),
                   2);
      float spread = clamp(values[q + 4] + v.mod[m + 5], 0, 1);
      v.position[o] = clamp(values[b + Position] + v.mod[m + 3], 0, 1);
      v.warp[o][0] = clamp(values[q + 6] + v.mod[m + 6], 0, 1);
      v.warp[o][1] = clamp(values[q + 8] + v.mod[m + 7], 0, 1);
      float gain = modLevel(values[b + Level], v.mod[m]);
      for (int u = 0; u < unison; u++) {
        float d = unison == 1 ? 0 : 2 * u / (float)(unison - 1) - 1;
        float freq = hz * std::pow(2.f, d * detune / 1200);
        v.increment[o][u] = std::min(.49f, freq / sr);
        int mip = 0;
        float maxh = sr * .45f / std::max(1.f, freq);
        bool custom = values[UseTable1 + o] > .5f;
        while (mip < (custom ? 10 : 9) && ((custom ? 1023 : 511) >> mip) > maxh)
          ++mip;
        v.mip[o][u] = mip;
        float regionPan = patch && v.region[o] >= 0
                              ? patch->osc[o].regions[v.region[o]].pan
                              : 0;
        float pan = clamp(
            values[b + Pan] + regionPan + 2 * v.mod[m + 1] + d * spread, -1, 1);
        v.gainL[o][u] = std::sqrt((1 - pan) * .5f) / std::sqrt((float)unison);
        v.gainR[o][u] = std::sqrt((1 + pan) * .5f) / std::sqrt((float)unison);
      }
      v.lastOsc[o] = 0;
    }
  }
  float raw(int o, float pos, int mip, float ph) {
    ph = unit(ph);
    if (values[UseTable1 + o] > .5f) {
      auto t = assets ? assets->tables[o] : nullptr;
      return t ? t->read(pos, mip, ph) : 0;
    }
    return tables().read((int)values[o * 8 + Bank], pos, mip, ph);
  }
  float warpPhase(int mode, float ph, float amount, float mod) {
    switch (mode) {
    case 1:
      return unit(ph * (1 + amount * 15));
    case 2:
      return std::pow(ph, 1 + amount * 7);
    case 3:
      return std::pow(ph, 1 / (1 + amount * 7));
    case 4:
      return ph < .5f ? .5f * std::pow(2 * ph, 1 + amount * 7)
                      : 1 - .5f * std::pow(2 * (1 - ph), 1 + amount * 7);
    case 5:
      return unit(ph / (1 - amount * .95f));
    case 6:
      return unit(ph + amount * mod * .5f);
    case 7:
      return unit(ph + amount * mod * 4);
    case 11:
      return ph < .5f ? ph / (1 + amount) : .5f + (ph - .5f) * (1 + amount);
    case 12:
      return unit(ph + amount * std::sin(2 * pi * ph) * .25f);
    default:
      return ph;
    }
  }
  float warpAmplitude(int mode, float x, float amount, float mod) {
    if (mode == 8)
      return x * ((1 - amount) + amount * (mod * .5f + .5f));
    if (mode == 9)
      return x * ((1 - amount) + amount * mod);
    if (mode == 10)
      return std::sin(x * (1 + amount * 8));
    if (mode == 13) {
      float q = std::pow(2.f, 12 - amount * 10);
      return std::round(x * q) / q;
    }
    if (mode == 14)
      return std::tanh(x * (1 + amount * 12));
    return x;
  }
  void sequence() {
    if (!seqRunning || values[SeqEnable] < .5f || values[ClipEnable] > .5f)
      return;
    if (seqNote >= 0 && --gateClock <= 0) {
      stopNote(seqChannel, seqNote);
      seqNote = -1;
    }
    if (--seqClock > 0)
      return;
    int notes[2048], channels[2048], count = 0;
    for (int c = 0; c < 16; c++)
      for (int n = 0; n < 128; n++)
        if (held[c][n]) {
          notes[count] = n;
          channels[count++] = c + 1;
        }
    if (!count) {
      seqRunning = false;
      return;
    }
    int mode = (int)values[SeqMode], octs = (int)values[SeqOctaves],
        full = count * octs, idx = seqStep % full;
    if (mode == 1)
      idx = full - 1 - idx;
    if (mode == 2) {
      int span = std::max(1, full * 2 - 2), t = seqStep % span;
      idx = t < full ? t : span - t;
    }
    if (mode == 3)
      idx = (int)(random01(random) * full) % full;
    int step = seqStep % 16;
    int n = notes[idx % count] + 12 * (idx / count), ch = channels[idx % count];
    if (mode == 4)
      n = lastNote + (int)values[SeqStepsBase + step * 3];
    float duration = sr * 60 / bpm * values[SeqRate] *
                     (1 + ((seqStep & 1) ? -1 : 1) * values[SeqSwing]);
    if (mode != 4 || values[SeqStepsBase + step * 3 + 2] > .5f) {
      if (seqNote >= 0)
        stopNote(seqChannel, seqNote);
      seqNote = std::max(0, std::min(127, n));
      seqChannel = ch;
      startNote(ch, seqNote,
                mode == 4 ? values[SeqStepsBase + step * 3 + 1]
                          : heldVel[ch - 1][notes[idx % count]]);
      gateClock = duration * values[SeqGate];
    }
    seqClock = duration;
    ++seqStep;
  }
  void playClips() {
    if (!patch || values[ClipEnable] < .5f)
      return;
    for (int index = 0; index < 16; index++) {
      auto &r = clipRunners[index];
      if (!r.active)
        continue;
      auto &clip = r.type ? patch->arps[r.slot] : patch->clips[r.slot];
      if (clip.notes.empty())
        continue;
      double speed = values[ClipSpeed] * clip.rate;
      while (r.cursor < (int)clip.notes.size() &&
             clip.notes[r.cursor].at <= r.beat) {
        auto n = clip.notes[r.cursor++];
        if (n.at >= clip.length || random01(random) > n.chance)
          continue;
        int pitch = n.note + r.note - 60;
        if (r.type) {
          int notes[128], count = 0;
          for (int k = 0; k < 128; k++)
            if (held[r.ch - 1][k])
              notes[count++] = k;
          if (!count)
            continue;
          int octave = (int)std::floor(n.note / (float)count),
              position = n.note - octave * count;
          pitch = notes[position] + 12 * octave;
        }
        pitch = std::max(0, std::min(127, pitch + (int)values[ClipTranspose] +
                                              (int)clip.transpose));
        int voice = startNote(r.ch, pitch, n.velocity * r.velocity);
        voices[voice].clipOwner = index;
        voices[voice].gateBeats = std::max(.001f, n.duration * clip.gate) /
                                  (float)std::max(.001, speed);
      }
      r.beat += bpm / (60 * sr) * speed;
      if (r.beat >= std::max(.015625f, clip.length)) {
        r.beat = std::fmod(r.beat, std::max(.015625f, clip.length));
        r.cursor = 0;
        if (r.stopAtEnd)
          r.active = false;
      }
    }
  }
  void tick(float &L, float &R) {
    playClips();
    sequence();
    float legacyRate =
        values[LfoSync] > .5f
            ? bpm / 60 * .25f * std::pow(2.f, std::round(values[LfoRate] * .4f))
            : values[LfoRate];
    float nextPhase = legacyPhase + legacyRate / sr;
    if (nextPhase >= 1)
      legacyHeld = random01(random) * 2 - 1;
    legacyPhase = unit(nextPhase);
    legacyLfo =
        values[LfoDepth] *
        ((int)values[LfoShape] == 1   ? 1 - 4 * std::abs(legacyPhase - .5f)
         : (int)values[LfoShape] == 2 ? 2 * legacyPhase - 1
         : (int)values[LfoShape] == 3 ? legacyHeld
                                      : std::sin(2 * pi * legacyPhase));
    for (int l = 0; l < 10; l++) {
      int q = LfoExtraBase + l * 4;
      float hz = values[q + 1] > .5f ? bpm / (60 * values[q + 3]) : values[q];
      freePhase[l] = unit(freePhase[l] + hz / sr * (patch&&patch->lfoDirection[l]==2?.5f:1.f));
    }
    if(hostPositionValid&&transportPlaying)hostBeat+=bpm/(60.0*sr);
    float buses[3][2]{}, masterDry[2]{};
    HVoice *latest = nullptr;
    for (auto &v : voices) {
      if (!v.active)
        continue;
      if (v.gateBeats >= 0) {
        v.gateBeats -= bpm / (60 * sr);
        if (v.gateBeats <= 0) {
          v.gateBeats = -1;
          if (pedalDown[v.ch - 1]) {
            v.held = false;
            v.sustained = true;
          } else
            release(v);
        }
      }
      if (values[GlideOn] < .5f)
        v.pitch = (float)v.note;
      else
        v.pitch +=
            (v.note - v.pitch) *
            (1 - std::exp(-1 / (std::max(.001f, modTime(values[GlideTime],
                                                        v.mod[HMGlobal + 3])) *
                                sr)));
      v.shPhase += values[DriftRate] / sr;
      if (v.shPhase >= 1) {
        v.shPhase -= 1;
        v.shTarget = random01(v.rng) * 2 - 1;
      }
      v.drift += (v.shTarget - v.drift) * (1 - std::exp(-1 / (.003f * sr)));
      if ((v.control++ & 15) == 0)
        control(v);
      ++v.elapsedSamples;
      for (int e = 0; e < 6; e++)
        v.env[e].tick(v.envParams[e], sr);
      if (!v.env[0].stage) {
        v.active = false;
        continue;
      }
      if (!latest || v.age > latest->age)
        latest = &v;
      float direct[2]{}, bypass[2]{}, inputs[2][2]{}, sends[2][2]{};
      for (int o = 0; o < 5; o++) {
        bool on = o < 4 ? values[o * 8 + On] > .5f : values[NoiseEnable] > .5f;
        if (!on)
          continue;
        const HybridOsc *os = patch ? &patch->osc[o] : nullptr;
        const SampleRegion *region =
            os && o < 4 && v.region[o] >= 0 &&
                    v.region[o] < (int)os->regions.size()
                ? &os->regions[v.region[o]]
                : nullptr;
        const SampleData *sample = region ? region->sample.get()
                                   : os   ? os->sample.get()
                                          : nullptr;
        float a = 0, b = 0;
        int mode = o < 4 ? (int)values[OscExtraBase + o * 12 + 10] : 1;
        int unison = o < 4 ? (int)values[OscExtraBase + o * 12] : 1;
        float level = o < 4 ? modLevel(values[o * 8 + Level], v.mod[o * 12])
                            : modLevel(values[NoiseLevel], v.mod[48]);
        if (o < 4 && mode == 0) {
          int q = OscExtraBase + o * 12,
              wm[] = {(int)values[q + 5], (int)values[q + 7]},
              src = (int)values[q + 9];
          for (int u = 0; u < unison; u++) {
            float ph = v.phase[o][u], mod = raw(src, values[src * 8 + Position],
                                                v.mip[src][0], v.phase[src][0]);
            int over = wm[0] || wm[1] ? 2 : 1;
            float x = 0;
            for (int k = 0; k < over; k++) {
              float pp = unit(ph + v.increment[o][u] * k / over);
              for (int w = 0; w < 2; w++)
                pp = warpPhase(wm[w], pp, v.warp[o][w], mod);
              float y = raw(o, v.position[o], v.mip[o][u], pp);
              for (int w = 0; w < 2; w++)
                y = warpAmplitude(wm[w], y, v.warp[o][w], mod);
              x += y / over;
            }
            v.phase[o][u] = unit(ph + v.increment[o][u]);
            a += x * v.gainL[o][u];
            b += x * v.gainR[o][u];
            v.lastOsc[o] = x;
          }
        } else if (os && sample && !sample->left.empty()) {
          auto &s = *sample;
          double length = (double)s.left.size(),
                 pitch = (os->keytrack ? v.pitch - 60 : 0) + values[NoiseTune];
          if (o < 4)
            pitch = (os->keytrack ? v.pitch - (region ? region->root : s.root) : 0) +
                    values[o * 8 + Octave] * 12 + values[Tune1 + o] +
                    v.mod[o * 12 + 2];
          double increment =
              s.rate / sr * std::pow(2., pitch / 12);
          if (o < 4 && mode == 2) {
            double size = clamp(os->grainSize, .005f, 1) * sr;
            v.grainClock[o] -= 1;
            if (v.grainClock[o] <= 0) {
              v.grainClock[o] += size / clamp(os->density, 1, 8);
              for (auto &gr : v.grains[o])
                if (!gr.active) {
                  gr.active = true;
                  gr.age = 0;
                  gr.length = (float)size;
                  gr.position = std::fmod(
                      v.samplePos[o] +
                          (random01(v.rng) - .5) * os->jitter * length + length,
                      length);
                  break;
                }
            }
            for (auto &gr : v.grains[o])
              if (gr.active) {
                float gain = .5f - .5f * std::cos(2 * pi * gr.age / gr.length);
                a += s.read(gr.position, 0) * gain;
                b += s.read(gr.position, 1) * gain;
                gr.position = std::fmod(gr.position + increment, length);
                if (++gr.age >= gr.length)
                  gr.active = false;
              }
            a /= std::sqrt(os->density);
            b /= std::sqrt(os->density);
            v.samplePos[o] = std::fmod(
                v.samplePos[o] +
                    s.rate / sr * values[OscExtraBase + o * 12 + 11] + length,
                length);
          } else if (o < 4 && mode == 3 && os->spectral) {
            float position = (float)(v.samplePos[o] / length);
            a = b = os->spectral->read(position, std::min(10, v.mip[o][0] + 1),
                                       v.phase[o][0]);
            v.phase[o][0] = unit(v.phase[o][0] + v.increment[o][0]);
            v.samplePos[o] = std::fmod(
                v.samplePos[o] +
                    s.rate / sr * values[OscExtraBase + o * 12 + 11] + length,
                length);
          } else if (o < 4) {
            for (int u = 0; u < unison; u++) {
              double &sp = v.sampleVoicePos[o][u];
              double inc =
                  v.increment[o][u] * s.rate /
                  (440 * std::pow(2., ((region ? region->root : s.root) - 69) /
                                          12.)) *
                  std::pow(2., (region ? region->tune : 0) / 12.);
              a += (region && sp >= region->end ? 0 : s.read(sp, 0)) *
                   v.gainL[o][u] * (region ? region->gain : 1);
              b += (region && sp >= region->end ? 0 : s.read(sp, 1)) *
                   v.gainR[o][u] * (region ? region->gain : 1);
              sp += inc * values[OscExtraBase + o * 12 + 11];
              double end = region ? region->loopEnd
                                  : std::max(1., os->loopEnd * length),
                     start =
                         region ? region->loopStart : os->loopStart * length;
              if ((region ? region->loop : os->loop && !os->oneshot) &&
                  (sp >= end || sp < 0)) {
                double span = std::max(1., end - start);
                sp = start + std::fmod(sp - start + span * 100, span);
              }
            }
          } else {
            a = s.read(v.samplePos[o], 0);
            b = s.read(v.samplePos[o], 1);
            v.samplePos[o] +=
                increment * (o < 4 ? values[OscExtraBase + o * 12 + 11] : 1);
            double end = std::max(1., os->loopEnd * length),
                   start = os->loopStart * length;
            if (os->loop && !os->oneshot &&
                (v.samplePos[o] >= end || v.samplePos[o] < start)) {
              double span = std::max(1., end - start);
              v.samplePos[o] =
                  start + std::fmod(v.samplePos[o] - start + span * 100, span);
            }
          }
          float pan = clamp((o < 4 ? values[o * 8 + Pan] : values[NoisePan]) +
                                v.mod[o * 12 + 1] * 2,
                            -1, 1);
          if (o == 4 || (mode != 1 && mode != 4)) {
            a *= std::sqrt((1 - pan) * .5f);
            b *= std::sqrt((1 + pan) * .5f);
          }
          v.lastOsc[o] = (a + b) * .5f;
        } else if (o == 4) {
          a = b = (random01(v.rng) * 2 - 1) * .7071f;
          v.lastOsc[o] = a;
        }
        float pair[] = {a, b};
        for (int c = 0; c < 2; c++) {
          float x = pair[c];
          if (os) {
            sends[0][c] += x * os->send1;
            sends[1][c] += x * os->send2;
          }
          x *= level;
          int route = os ? os->route : 0;
          if (route == 0) {
            float bal = os ? clamp(os->balance, 0, 1) : 0;
            inputs[0][c] += x * (1 - bal);
            inputs[1][c] += x * bal;
          } else if (route == 1)
            inputs[0][c] += x;
          else if (route == 2)
            inputs[1][c] += x;
          else if(route==3)
            direct[c] += x;
          else if(route==5) bypass[c]+=x;
        }
      }
      for (int f = 0; f < 2; f++)
        for (int c = 0; c < 2; c++) {
          float x = inputs[f][c],
                filtered = v.filters[f][c].tick(x * v.filterDrive[f]);
          float y = (x * (1 - v.filterMix[f]) + filtered * v.filterMix[f]) *
                    (patch ? patch->filterGain[f] : 1);
          direct[c] += y;
          if (patch) {
            sends[0][c] += y * patch->filterSend1[f];
            sends[1][c] += y * patch->filterSend2[f];
          }
        }
      float gain = (patch && patch->sourceFormat==3?v.env[0].value*v.env[0].value:v.env[0].value) * (patch && patch->sourceFormat >= 2 ? 1.f : std::sqrt(clamp(v.velocity, 0, 1))) * .5f *
                   clamp(1 + v.mod[HMGlobal], 0, 2);
      for (int c = 0; c < 2; c++) {
        buses[0][c] += direct[c] * gain;
        masterDry[c] += bypass[c] * gain;
        buses[1][c] += sends[0][c] * gain;
        buses[2][c] += sends[1][c] * gain;
      }
    }
    if ((globalCounter++ & 31) == 0) {
      globalMods = latest ? latest->mod : std::array<float, HMCount>{};
      master = dbGain(values[Output] + globalMods[HMGlobal + 2] * 48);
      if (patch)
        for (size_t i = 0; i < patch->fx.size() && i < effects.size(); i++)
          effects[i]->configure(patch->fx[i], globalMods.data() + HMFX + i * 16,
                                bpm);
      FxSpec c;
      c.type = "FXChorus";
      c.p[0] = values[Chorus] * .5f;
      c.p[9] = .22f;
      c.p[11] = .004f;
      legacyEffects[0].configure(c, nullptr);
      c = FxSpec{};
      c.type = "FXDelay";
      c.p[0] = values[DelayMix];
      c.p[10] = values[DelayFeedback];
      static const float beats[] = {.25f, .5f, 1, 1.5f, 2};
      c.p[11] = c.p[12] = 60 / bpm * beats[(int)values[DelayDivision]];
      c.p[2] = 1;
      legacyEffects[1].configure(c, nullptr);
      c = FxSpec{};
      c.type = "FXReverb";
      c.p[0] = values[ReverbMix] * .4f;
      c.p[11] = values[ReverbSize];
      c.p[9] = 1;
      c.p[4] = .5f;
      legacyEffects[2].configure(c, nullptr);
    }
    if (patch)
      for (size_t i = 0; i < patch->fx.size() && i < effects.size(); i++)
        if (patch->fx[i].enabled) {
          int bus = std::max(0, std::min(2, patch->fx[i].bus));
          effects[i]->tick(buses[bus][0], buses[bus][1]);
        }
    L = (masterDry[0] + buses[0][0] + buses[1][0] * (patch ? patch->bus1 : 1) +
         buses[2][0] * (patch ? patch->bus2 : 1)) *
        master;
    R = (masterDry[1] + buses[0][1] + buses[1][1] * (patch ? patch->bus1 : 1) +
         buses[2][1] * (patch ? patch->bus2 : 1)) *
        master;
    legacyEffects[0].tick(L, R);
    for (int i = 1; i < 3; i++) {
      float a = L, b = R;
      legacyEffects[i].tick(L, R);
      L += a * legacyEffects[i].p[0];
      R += b * legacyEffects[i].p[0];
    }
  }
};
} // namespace wave
