#include "BassEngine.h"
#include <algorithm>
#include <limits>

namespace peerk {

void Envelope::setSampleRate (double sr) { sampleRate = std::max (sr, 1.0); }
void Envelope::set (float aa, float dd, float ss, float rr) {
    a = std::max(0.f, aa); d = std::max(0.f, dd);
    s = std::clamp(ss, 0.f, 1.f); r = std::max(0.f, rr);
}
void Envelope::reset() { stage = 0; level = 0.f; releaseStep = 0.f; }
void Envelope::noteOn (bool retrigger) {
    if (retrigger) level = 0.f;
    stage = 1;
}
void Envelope::noteOff() {
    if (stage != 0 && stage != 4) {
        releaseStep = level / std::max(1.f, r * static_cast<float>(sampleRate));
        // Round only the final fraction of the existing release. Preserve
        // both its initial slope and the original sample at which it ends.
        releaseKnee = std::min (level * .25f, releaseStep * float(sampleRate * .00075));
        stage = 4;
    }
}
float Envelope::next() {
    switch (stage) {
        case 1:
            level += 1.f / std::max (1.f, a * static_cast<float>(sampleRate));
            if (level >= 1.f) { level = 1.f; stage = 2; }
            break;
        case 2:
            level -= (1.f - s) / std::max (1.f, d * static_cast<float>(sampleRate));
            if (level <= s) { level = s; stage = 3; }
            break;
        case 3: level = s; break;
        case 4:
            level -= releaseStep;
            if (level <= 0.f) { level = 0.f; stage = 0; }
            else if (level < releaseKnee) {
                const float t = level / releaseKnee;
                return level * t * (2.f - t);
            }
            break;
        default: level = 0.f; break;
    }
    return level;
}

float BassEngine::polyBlep (double t, double dt) {
    if (dt <= 0.0) return 0.f;
    if (t < dt) { t /= dt; return static_cast<float> (t + t - t*t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return static_cast<float> (t*t + t + t + 1.0); }
    return 0.f;
}

double BassEngine::noteFrequency (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

float BassEngine::oscillator (int waveform, double& phase, double rate, float pw) {
    const double t = phase;
    const double dt = std::clamp (rate, 0.0, 0.45);
    float sample = 0.f;
    switch (waveform) {
        case 0: // Band-limited descending saw
            sample = static_cast<float> (2.0 * t - 1.0) - polyBlep (t, dt);
            break;
        case 1: { // Band-limited variable pulse
            const double width = std::clamp (static_cast<double>(pw), 0.10, 0.90);
            sample = t < width ? 1.f : -1.f;
            sample += polyBlep (t, dt);
            double t2 = t - width; if (t2 < 0.) t2 += 1.;
            sample -= polyBlep (t2, dt);
            break;
        }
        case 2: // Triangle is a gentle, low-harmonic waveform; suitable for bass notes
            sample = static_cast<float> (4.0 * std::abs(t - 0.5) - 1.0);
            break;
        default: sample = static_cast<float>(std::sin (2.0 * 3.14159265358979323846 * t));
    }
    phase += rate;
    phase -= std::floor (phase);
    return sample;
}

void BassEngine::prepare (double sr) {
    sampleRate = std::max (8000.0, sr);
    dcCoefficient = std::exp(-2.0 * 3.14159265358979323846 * 4.0 / sampleRate);
    amp.setSampleRate (sampleRate);
    filterEnv.setSampleRate (sampleRate);
    reset();
}

void BassEngine::reset() {
    amp.reset(); filterEnv.reset();
    rampLength = std::max(2, int(std::lround(sampleRate * .0015)));
    rampIndex = rampLength;
    previousGain = transitionGain = 0.f;
    heldCount = 0; currentMidiNote = -1;
    phaseA = 0.; phaseB = 0.37; phaseSub = .07; phaseLfo = 0.;
    for (auto& v : filterStages) v = 0.;
    dcPreviousInput = 0.; dcPreviousOutput = 0.;
    currentNoteValue = desiredNote = 36.;
    pitchBendSemitones = 0.f; modWheel = 0.f;
}

void BassEngine::setParameters (const BassParams& p) {
    params = p;
    amp.set (p.ampAttack, p.ampDecay, p.ampSustain, p.ampRelease);
    filterEnv.set (p.filterAttack, p.filterDecay, p.filterSustain, p.filterRelease);
}

void BassEngine::startTransition() {
    // Smooth only voice reuse. The first attack and a note following silence
    // use the unmodified envelope, including zero attack presets.
    if (!amp.isActive()) { rampIndex = rampLength; return; }
    transitionGain = previousGain;
    rampIndex = 0;
}

void BassEngine::noteOn (int note, float velocity) {
    if (note < 0 || note > 127 || velocity <= 0.f) { if (velocity <= 0.f) noteOff(note); return; }
    for (int i = 0; i < heldCount; ++i)
        if (held[i].note == note) {
            for (int j = i; j < heldCount - 1; ++j) held[j] = held[j+1];
            --heldCount; break;
        }
    if (heldCount < static_cast<int>(held.size())) held[heldCount++] = {note, clamp(velocity, 0.f, 1.f)};
    const bool connected = currentMidiNote >= 0 && params.legato && amp.isActive();
    if (!connected || noteVelocity != velocity) startTransition();
    currentMidiNote = note;
    noteVelocity = clamp(velocity, 0.f, 1.f);
    desiredNote = static_cast<double>(note);
    if (!connected) {
        currentNoteValue = desiredNote;
        amp.noteOn (true);
        filterEnv.noteOn (true);
    }
}

void BassEngine::noteOff (int note) {
    for (int i = 0; i < heldCount; ++i) {
        if (held[i].note == note) {
            for (int j = i; j < heldCount - 1; ++j) held[j] = held[j+1];
            --heldCount; break;
        }
    }
    if (heldCount == 0) {
        currentMidiNote = -1;
        amp.noteOff(); filterEnv.noteOff();
    } else if (currentMidiNote == note) {
        const auto last = held[heldCount - 1];
        if (!params.legato || noteVelocity != last.velocity) startTransition();
        currentMidiNote = last.note;
        noteVelocity = last.velocity;
        desiredNote = static_cast<double>(last.note);
        if (!params.legato) { amp.noteOn(true); filterEnv.noteOn(true); }
    }
}

void BassEngine::allNotesOff() {
    heldCount = 0; currentMidiNote = -1;
    amp.noteOff(); filterEnv.noteOff();
}

float BassEngine::renderSample() {
    if (!amp.isActive()) return 0.f;
    if (params.glideMs < 0.5f) currentNoteValue = desiredNote;
    else {
        const double glideSamples = sampleRate * (static_cast<double>(params.glideMs) * .001);
        currentNoteValue += (desiredNote - currentNoteValue) * (1.0 - std::exp(-1.0 / std::max(1.0, glideSamples)));
    }
    const double freq = noteFrequency(currentNoteValue + pitchBendSemitones);
    const double rateA = std::min(0.45, freq / sampleRate);
    const double rateB = std::min(0.45, freq * std::pow(2., (params.oscBSemitones + params.oscBFineCents / 100.f) / 12.) / sampleRate);
    const double subFreq = freq * (params.subTwoOctaves ? .25 : .5);
    const double rateSub = std::min(.45, subFreq / sampleRate);
    const float a = oscillator (params.waveA, phaseA, rateA, params.pulseWidth);
    const float b = oscillator (params.waveB, phaseB, rateB, params.pulseWidth);
    const float sub = oscillator (3, phaseSub, rateSub, .5f);
    randomState ^= randomState << 13; randomState ^= randomState >> 17; randomState ^= randomState << 5;
    const float noise = static_cast<float>(static_cast<int32_t>(randomState) / 2147483648.0);
    const float mixed = (a * params.oscA + b * params.oscB + sub * params.sub + noise * params.noise * .35f) * .32f;
    const float drive = std::pow (10.f, clamp(params.driveDb, 0.f, 30.f) / 20.f);
    const double x = std::tanh(static_cast<double>(mixed) * drive);
    const float fe = filterEnv.next();
    const float amplitude = amp.next();
    phaseLfo += params.lfoHz / sampleRate;
    phaseLfo -= std::floor (phaseLfo);
    const double lfo = std::sin (2. * 3.14159265358979323846 * phaseLfo);
    const double keyOctaves = (currentNoteValue - 36.0) / 12.0 * params.filterKeyTrack;
    const double envOctaves = fe * params.filterEnvOctaves * (0.5 + noteVelocity * 0.5);
    const double lfoOctaves = lfo * params.lfoDepthOctaves * (0.35 + .65 * modWheel);
    const double cutoff = std::clamp(static_cast<double>(params.cutoffHz) * std::pow(2.0, keyOctaves + envOctaves + lfoOctaves), 22.0, std::min(18000.0, sampleRate * 0.43));
    // Saturated zero-safe four-pole feedback cascade (24 dB/octave in pass-band).
    const double pole = 1.0 - std::exp (-2. * 3.14159265358979323846 * cutoff / sampleRate);
    const double feedback = std::clamp(static_cast<double>(params.resonance), 0., .96) * 3.8;
    const double u = std::tanh (x - feedback * filterStages[3]);
    filterStages[0] += pole * (u - filterStages[0]);
    for (int i = 1; i < 4; ++i) filterStages[i] += pole * (filterStages[i-1] - filterStages[i]);
    // One-pole DC blocker after distortion/filter to avoid subsonic offset.
    const double filtered = filterStages[3];
    const double dc = filtered - dcPreviousInput + dcCoefficient * dcPreviousOutput;
    dcPreviousInput = filtered; dcPreviousOutput = dc;
    const double outputGain = std::pow (10.0, static_cast<double>(params.outputDb) / 20.0);
    double gain = amplitude * (.48 + .52 * noteVelocity);
    if (rampIndex < rampLength) {
        const float u = float(rampIndex++) / float(rampLength - 1);
        gain = transitionGain + (gain - transitionGain) * (u*u*(3.f - 2.f*u));
    }
    previousGain = float(gain);
    return static_cast<float>(std::tanh(dc * gain * outputGain * 2.5));
}

} // namespace peerk
