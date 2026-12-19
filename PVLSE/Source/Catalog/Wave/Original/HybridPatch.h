#pragma once
#include "Engine.h"
#include <array>
namespace wave {
struct SampleData {
  std::string name;
  float rate = 44100;
  int root = 60;
  std::vector<float> left, right;
  float read(double p, int channel) const {
    const auto &a = channel && !right.empty() ? right : left;
    if (p < 0 || p >= a.size() || a.empty())
      return 0;
    int i = (int)p;
    float u = (float)(p - i);
    auto at = [&](int n) {
      return a[std::max(0, std::min((int)a.size() - 1, n))];
    };
    float y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
    return y1 + .5f * u *
                    (y2 - y0 +
                     u * (2 * y0 - 5 * y1 + 4 * y2 - y3 +
                          u * (3 * (y1 - y2) + y3 - y0)));
  }
};
struct Curve {
  std::vector<float> x{0, .5f, 1}, y{0, 1, 0}, power{.5f, .5f, .5f};
  float read(float p) const {
    if (x.empty() || y.size() != x.size())
      return 0;
    if (p <= x.front())
      return y.front();
    for (size_t i = 1; i < x.size(); i++)
      if (p <= x[i]) {
        float t =
            clamp((p - x[i - 1]) / std::max(.000001f, x[i] - x[i - 1]), 0, 1);
        float c = i - 1 < power.size() ? power[i - 1] : .5f;
        float k = (c - .5f) * 12;
        if (std::abs(k) > .001f)
          t = std::expm1(k * t) / std::expm1(k);
        return y[i - 1] + t * (y[i] - y[i - 1]);
      }
    return y.back();
  }
};
// Target layout: oscillator 5x12, filter 2x6, envelope 4x8, LFO 10, FX 48x16,
// global 8.
constexpr int HMFilter = 60, HMEnv = 72, HMLfo = 104, HMFX = 114,
              HMGlobal = 882, HMExtraEnv = 890, HMCount = 906;
struct ModRoute {
  int source = 0, aux = 0, dest = -1;
  float amount = 0, scale = 1;
  bool bipolar = false;
  std::string label;
};
struct SampleRegion {
  int low = 0, high = 127, lowVelocity = 0, highVelocity = 127, root = 60;
  float gain = 1, tune = 0, pan = 0;
  double offset = 0, end = 0, loopStart = 0, loopEnd = 0;
  bool loop = false;
  std::shared_ptr<const SampleData> sample;
};
struct HybridOsc {
  int route = 0;
  float balance = 0, send1 = 0, send2 = 0;
  bool loop = true, keytrack = true, oneshot = false;
  float sampleStart = 0, loopStart = 0, loopEnd = 1, grainSize = .08f,
        density = 4, jitter = .1f;
  std::shared_ptr<const SampleData> sample;
  std::shared_ptr<const UserTable> spectral;
  std::vector<SampleRegion> regions;
};
struct FxSpec {
  float outputKnob = -1;
  int auxSync = -1;
  bool equalPowerMix = false, logarithmicFrequencyMod = false;
  std::string name, type;
  int bus = 0, instance = 0;
  bool enabled = true, serumMix = false, tempoSync = false;
  std::array<float, 16> p{};
  std::shared_ptr<const SampleData> impulse;
};
struct ClipNote {
  float at = 0, duration = .25f, velocity = .8f, chance = 1;
  int note = 60;
};
struct NoteClip {
  std::string name;
  std::vector<ClipNote> notes;
  float length = 4, rate = 1, transpose = 0, gate = 1;
  bool noteGate = true;
};
struct HybridPatch {
  int sourceFormat = 0;
  std::array<std::array<float,8>,2> extraEnv{{{{.01f,0,1,1,.1f,.5f,.5f,.5f}},{{.01f,0,1,1,.1f,.5f,.5f,.5f}}}};
  std::array<float,6> envDelay{};
  std::array<std::array<float,3>,10> lfoTiming{}; // phase, delay seconds, fade seconds

  std::array<int,10> lfoDirection{}; // 0 forward, 1 reverse, 2 ping-pong
  std::array<float,10> lfoSmooth{}; // one-pole time constant, seconds
  std::array<bool,10> lfoHost{};
  std::array<NoteClip, 12> clips, arps;
  std::array<std::string, 8> macroNames;
  std::array<HybridOsc, 5> osc;
  std::array<Curve, 10> lfo;
  std::vector<ModRoute> routes;
  std::vector<FxSpec> fx;
  std::array<float, 2> filterSend1{}, filterSend2{}, filterGain{1, 1};
  float bus1 = 1, bus2 = 1;
  bool s1Compatibility = false;
  std::string sourceInfo;
};
} // namespace wave
