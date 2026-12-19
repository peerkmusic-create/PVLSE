#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
namespace rave {
constexpr double pi = 3.141592653589793;
inline const char* names[] = {
 "Cathedral Impact", "Belgian Choir", "Orchestra Strike", "Dark Choral",
 "Warehouse Fifth", "Minor Alarm", "Brass Assembly", "Rave Orchestra",
 "Hoover Classic", "Hoover Swarm", "Hoover Falling", "Hoover Metal",
 "House Piano", "Minor Piano", "Organ Stab", "Reese Foundation",
 "Rubber Bass", "Sub Pulse", "Rave Siren", "Industrial Rise"
};
struct Sample {
 std::vector<float> left, right;
 double rate = 32000;
};
inline Sample makeSample(int preset) {
 Sample result;
 const int count = 64000;
 result.left.resize(count);
 result.right.resize(count);
 const double root = 261.625565;
 const int minor[] = {0, 3, 7};
 const int fifth[] = {0, 7, 12};
 uint32_t random = 12345 + preset;
 for (int i = 0; i < count; ++i) {
  double t = double(i) / result.rate;
  double left = 0, right = 0;
  random = 1664525u * random + 1013904223u;
  double noise = (double(random) / 4294967296.0 - .5) * 2;
  if (preset < 8) {
   for (int voice = 0; voice < 3; ++voice) {
    double frequency = root * std::pow(2., (preset == 4 ? fifth[voice] : minor[voice]) / 12.);
    for (int h = 1; h <= 45; ++h) {
     double frequencyH = frequency * h;
     if (frequencyH > 14000) break;
     double formant = .15 + 2.8 * std::exp(-std::pow((frequencyH - (650 + preset * 65)) / 230., 2))
                         + 2.0 * std::exp(-std::pow((frequencyH - (1400 + preset * 110)) / 360., 2))
                         + 1.3 * std::exp(-std::pow((frequencyH - 2800) / 550., 2));
     if (preset == 2 || preset >= 6) formant = 1.3 * std::exp(-frequencyH / (2200 + 260 * preset));
     double amplitude = formant / std::pow(double(h), 1.12);
     double phase = 2 * pi * frequencyH * t;
     left += amplitude * std::sin(phase + voice * .4);
     right += amplitude * std::sin(phase * 1.0015 + voice * .4);
    }
   }
   double envelope = (1 - std::exp(-t / (preset == 3 ? .018 : .002))) * std::exp(-t / (.23 + preset * .035));
   left = (left + noise * .14 * std::exp(-t * 70)) * envelope;
   right = (right + noise * .14 * std::exp(-t * 70)) * envelope;
  } else if (preset < 12) {
   for (int voice = 0; voice < 7; ++voice) {
    double frequency = root * std::pow(2., (voice - 3) * (.08 + (preset - 8) * .02) / 12.);
    double integral = t + (preset == 10 ? .11 : .035) * (1 - std::exp(-t * 14));
    for (int h = 1; h < 35; ++h) {
     double amplitude = std::exp(-h / (12. + 4 * std::sin(t * 5))) / h;
     left += amplitude * std::sin(2 * pi * h * frequency * integral + voice);
     right += amplitude * std::sin(2 * pi * h * frequency * integral * 1.002 - voice);
    }
   }
   double envelope = (1 - std::exp(-t * 250)) * std::exp(-t / .8);
   left *= envelope; right *= envelope;
  } else if (preset < 15) {
   int notes = preset == 13 ? 3 : 1;
   for (int note = 0; note < notes; ++note) {
    double frequency = root * std::pow(2., minor[note] / 12.);
    for (int h = 1; h <= 16; ++h) {
     double amplitude = std::pow(.62, h - 1) * std::exp(-t * (1.8 + h * .7));
     if (preset == 14) amplitude = (h == 1 || h == 2 || h == 3 || h == 4 || h == 6 ? 1. / h : 0) * std::exp(-t * 3);
     left += amplitude * std::sin(2 * pi * frequency * h * std::sqrt(1 + .00015 * h * h) * t);
     right += amplitude * std::sin(2 * pi * frequency * h * 1.001 * t);
    }
   }
   left = (left + noise * .12 * std::exp(-t * 90)) * (1 - std::exp(-t * 800));
   right = (right + noise * .12 * std::exp(-t * 90)) * (1 - std::exp(-t * 800));
  } else if (preset < 18) {
   for (int h = 1; h < 32; ++h) {
    double amplitude = std::exp(-h / (preset == 17 ? 2. : 7.)) / h;
    double phase = 2 * pi * root * .25 * h * (t + (preset == 16 ? .03 : 0) * (1 - std::exp(-t * 25)));
    left += amplitude * std::sin(phase);
    right += amplitude * std::sin(phase * (preset == 15 ? 1.006 : 1));
   }
   double envelope = (1 - std::exp(-t * 400)) * std::exp(-t / .7);
   left *= envelope; right *= envelope;
  } else {
   double phase = 2 * pi * (root * t + root * .7 * (1 - std::cos(2 * pi * t * 2)) / (4 * pi));
   left = (std::sin(phase) + .3 * std::sin(phase * 2) + noise * (preset == 19 ? t * .3 : .02)) * std::sin(pi * t / 2);
   right = (std::sin(phase + .12) + .3 * std::sin(phase * 2) + noise * (preset == 19 ? t * .3 : .02)) * std::sin(pi * t / 2);
  }
  double fade = std::min(1., (2 - t) * 100);
  result.left[i] = float(left * fade); result.right[i] = float(right * fade);
 }
 double peak = .001;
 for (int i = 0; i < count; ++i) peak = std::max(peak, double(std::max(std::abs(result.left[i]), std::abs(result.right[i]))));
 for (int i = 0; i < count; ++i) { result.left[i] *= float(.75 / peak); result.right[i] *= float(.75 / peak); }
 return result;
}
struct Layer {
 int sample = 0, tune = 0, low = 0, high = 127;
 float gain = 0, pan = 0, start = 0, end = 1;
 bool loop = false, reverse = false;
};
struct Voice {
 const Sample* sample = nullptr;
 double position = 0, increment = 1, begin = 0, end = 0, pitch = 0;
 float gainL = 0, gainR = 0, envelope = 0;
 int note = -1, stage = 0;
 bool loop = false, reverse = false;
 uint64_t age = 0;
};
struct Engine {
 std::array<Sample, 20> bank;
 std::array<Sample, 16> imported;
 std::array<Layer, 16> layers;
 std::array<Voice, 128> voices{};
 double rate = 48000, pitchAmount = 0, pitchTime = .1;
 float attack = .003f, decay = .4f, sustain = .6f, release = .15f;
 uint64_t serial = 0;
 Engine() { for (int i = 0; i < 20; ++i) bank[i] = makeSample(i); layers[0].gain = .8f; }
 void stop() { for (auto& voice : voices) voice = Voice{}; }
 void off(int note) { for (auto& voice : voices) if (voice.note == note && voice.stage) voice.stage = 4; }
 void releaseAll() { for (auto& voice : voices) if (voice.stage) voice.stage = 4; }
 void on(int note, float velocity) {
  for (int index = 0; index < 16; ++index) {
   const auto& layer = layers[index];
   if (layer.gain <= .0001f || note < layer.low || note > layer.high) continue;
   const Sample* sample = layer.sample == 20 ? &imported[index] : &bank[layer.sample];
   if (sample->left.size() < 4) continue;
   Voice* target = &voices[0];
   for (auto& voice : voices) {
    if (voice.stage == 0) { target = &voice; break; }
    if (voice.age < target->age) target = &voice;
   }
   *target = Voice{};
   target->sample = sample;
   target->begin = layer.start * (sample->left.size() - 2);
   target->end = std::max(target->begin + 1., double(layer.end * (sample->left.size() - 2)));
   target->position = layer.reverse ? target->end - 1 : target->begin;
   target->increment = sample->rate / rate * std::pow(2., (note - 60 + layer.tune) / 12.);
   target->gainL = layer.gain * velocity * std::sqrt((1 - layer.pan) * .5f);
   target->gainR = layer.gain * velocity * std::sqrt((1 + layer.pan) * .5f);
   target->note = note; target->stage = 1; target->loop = layer.loop;
   target->reverse = layer.reverse; target->age = ++serial; target->pitch = pitchAmount;
  }
 }
 void tick(float& left, float& right) {
  left = right = 0;
  double pitchDecay = std::exp(-1. / (std::max(.005, pitchTime) * rate));
  for (auto& voice : voices) {
   if (!voice.stage) continue;
   switch (voice.stage) {
    case 1:
     voice.envelope += float(1 / (std::max(.001f, attack) * rate));
     if (voice.envelope >= 1) { voice.envelope = 1; voice.stage = 2; } break;
    case 2:
     voice.envelope -= float((1 - sustain) / (std::max(.001f, decay) * rate));
     if (voice.envelope <= sustain) { voice.envelope = sustain; voice.stage = 3; } break;
    case 4:
     voice.envelope -= float(1 / (std::max(.001f, release) * rate));
     if (voice.envelope <= 0) { voice.stage = 0; continue; } break;
   }
   int index = int(voice.position);
   float fraction = float(voice.position - index);
   auto interpolate = [&](const std::vector<float>& data) { return data[index] + fraction * (data[index + 1] - data[index]); };
   left += interpolate(voice.sample->left) * voice.gainL * voice.envelope;
   right += interpolate(voice.sample->right) * voice.gainR * voice.envelope;
   double increment = voice.increment * std::pow(2., voice.pitch / 12.);
   voice.pitch *= pitchDecay;
   voice.position += voice.reverse ? -increment : increment;
   if (voice.position < voice.begin || voice.position >= voice.end) {
    if (voice.loop) {
     double length = voice.end - voice.begin;
     double offset = std::fmod(voice.position - voice.begin, length);
     if (offset < 0) offset += length;
     voice.position = voice.begin + offset;
    } else voice.stage = 0;
   }
  }
 }
};
}
