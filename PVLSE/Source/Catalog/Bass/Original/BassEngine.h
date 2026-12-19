#pragma once
// PEERK BASS 01 — dependency-free analog-modelled monophonic synth DSP core.
// Copyright (c) 2026. Distributed under MIT licence.
#include <array>
#include <cstdint>
#include <cmath>

namespace peerk {

struct BassParams {
    int waveA = 0;                 // 0 saw, 1 pulse, 2 triangle, 3 sine
    int waveB = 1;
    float oscA = 0.75f;
    float oscB = 0.36f;
    int oscBSemitones = 0;
    float oscBFineCents = 7.0f;
    float pulseWidth = 0.49f;       // 0.1 ... 0.9
    float sub = 0.45f;
    bool subTwoOctaves = false;
    float noise = 0.0f;
    float cutoffHz = 350.0f;
    float resonance = 0.35f;       // 0..0.95
    float filterEnvOctaves = 2.5f; // 0..8 octaves
    float filterKeyTrack = 0.35f;  // 0..1
    float filterAttack = 0.003f;
    float filterDecay = 0.22f;
    float filterSustain = 0.05f;
    float filterRelease = 0.18f;
    float ampAttack = 0.003f;
    float ampDecay = 0.35f;
    float ampSustain = 0.74f;
    float ampRelease = 0.17f;
    float driveDb = 6.0f;          // 0..24
    float glideMs = 65.0f;         // 0..1000 ms
    bool legato = true;
    float lfoHz = 0.35f;
    float lfoDepthOctaves = 0.0f; // 0..3 octaves
    float outputDb = -8.0f;
};

class Envelope {
public:
    void setSampleRate (double sr);
    void set (float a, float d, float s, float r);
    void noteOn (bool retrigger);
    void noteOff();
    float next();
    void reset();
    bool isActive() const { return stage != 0; }
private:
    int stage = 0;  // off, attack, decay, sustain, release
    double sampleRate = 44100.0;
    float a = .003f, d = .2f, s = .7f, r = .2f;
    float level = 0.f, releaseStep = 0.f;
    float releaseKnee = 0.f;
};

class BassEngine {
public:
    void prepare (double sampleRate);
    void reset();
    void setParameters (const BassParams& p);
    void noteOn (int midiNote, float velocity);
    void noteOff (int midiNote);
    void allNotesOff();
    void setPitchBend (float semitones) { pitchBendSemitones = semitones; }
    void setModWheel (float value) { modWheel = clamp(value, 0.f, 1.f); }
    float renderSample();
    bool active() const { return amp.isActive(); }
    int currentNote() const { return currentMidiNote; }
private:
    struct Held { int note = -1; float velocity = 0.f; };
    static float clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    float oscillator (int waveform, double& phase, double rate, float pulseWidth);
    static float polyBlep (double phase, double dt);
    static double noteFrequency (double note);
    double sampleRate = 44100.0;
    BassParams params;
    Envelope amp, filterEnv;
    // Keep the oscillator and filter running through a monophonic retrigger.
    float previousGain = 0.f, transitionGain = 0.f;
    int rampIndex = 0, rampLength = 1;
    void startTransition();
    std::array<Held, 128> held{};
    int heldCount = 0;
    int currentMidiNote = -1;
    float noteVelocity = 0.8f;
    double currentNoteValue = 36.0, desiredNote = 36.0;
    double phaseA = 0.0, phaseB = 0.37, phaseSub = 0.0, phaseLfo = 0.0;
    float pitchBendSemitones = 0.f, modWheel = 0.f;
    double filterStages[4]{};
    double dcPreviousInput = 0.0, dcPreviousOutput = 0.0, dcCoefficient = 0.999;
    uint32_t randomState = 0x7f4a7c15;
};

} // namespace peerk
