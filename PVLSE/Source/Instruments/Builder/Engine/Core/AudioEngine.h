#pragma once
#include "StereoControl.h"
#include "Equalizer.h"
#include "HarmonicModel.h"
#include "SpectralVoice.h"
#include <cstdint>
namespace peerk
{
struct Sample
{
    std::vector<float> mono;
    double sampleRate = 48000;
};
struct Voice
{
    Settings s;
    bool active = false, releasing = false, studio = false;
    int note = 36;
    double age = 0, relAge = 0, velocity = 1, fundamental = 50, textureOutput = 0;
    std::array<double, 5> phases{};
    HarmonicMorph model;
    SpectralVoice spectral;
    float variation=.22f;
    double noiseLow=0, noiseHigh=0, clickLast=0;
    uint32_t random = 1;
    double noise()
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return double(random) / 2147483648.0 - 1;
    }
    void start(const Settings &config, int n, double v, uint32_t seed)
    {
        s = config;
        active = true;
        releasing = false;
        note = n;
        age = relAge = noiseLow = noiseHigh = clickLast = 0;
        velocity = v;
        spectral.reset();
        random = seed ? seed : 1;
        fundamental =
            s.tune * std::pow(2., ((s.tracking ? (n - s.root) : 0) + noise() * s.drift / 100) / 12);
        for (int i = 0; i < 5; ++i)
            phases[i] = fmod(s.phase + s.layers[i].phase, 1.);
    }
    double tick(double sr, const std::array<const Sample *, 5> &samples)
    {
        (void)samples;
        textureOutput = 0;
        spectral.side=0;
        if (!active)
            return 0;
        if(spectral.kit) {
            double mid=spectral.tick(s,sr,age,releasing,relAge,velocity,fundamental,variation,active);
            age+=1/sr;if(releasing)relAge+=1/sr;
            return mid;
        }
        double length = s.decay * .001;
        bool solo = false;
        for (auto &l : s.layers)
            solo |= l.solo;
        double sum = 0;
        const bool measured = model.body != nullptr;
        for (int i = 0; i < 5; ++i)
        {
            auto &l = s.layers[i];
            if (l.mute || (solo && !l.solo))
                continue;
            double ll = length * l.length, amp = s.amp.value(age / ll);
            if (!s.oneShot)
                amp = s.sustain + (1 - s.sustain) * amp;
            if (age > ll)
                amp = s.oneShot ? 0 : s.sustain;
            if (s.oneShot)
                amp *= clamp((ll - age) / .003, 0, 1);
            amp = std::pow(std::max(0., amp), std::exp(l.curve));
            amp *= std::min(1., age / (l.attack * .001));
            amp *= std::min(1., age / std::max(.0001, s.attack * .001));
            if (releasing)
                amp *= std::max(0., 1 - relAge / (s.release * .001));
            double pitch = s.pitch.value(age / (s.pitchTime * .001)) * s.pitchDepth;
            double f =
                fundamental * std::pow(2., (l.tune + (i == 0 && !measured ? 0 : pitch) +
                                            s.modDepth * .01 * sin(2 * pi * s.modRate * age)) /
                                               12);
            f = std::min(f, sr * .45);
            double dt = f / sr, signal = 0;
            if (measured && i == 1) {
                const auto t = model.position(age / ll);
                signal = model.oscillator(t, phases[i]);
                if (s.wave != 0)
                    signal = .22*signal + .78*oscillator(s.wave,phases[i],dt);
            }
            else if (measured && i == 3) {
                const double time = age / std::max(.08, l.length);
                auto t = model.position(time / model.attack->duration);
                double white = noise();
                double cutoff = std::clamp(2400.*std::exp2(l.tune/12.),480.,sr*.36);
                noiseHigh += -std::expm1(-2*pi*cutoff/sr)*(white-noiseHigh);
                double hiss = model.level(*model.attack,t,&HarmonicFrame::air);
                double grain = model.level(*model.attack,t,&HarmonicFrame::mid);
                double snap = std::sin(2*pi*(1350.*std::exp2(l.tune/12.)*time+l.phase));
                signal = s.transient*((white-noiseHigh)*hiss*2.7 + snap*grain*.65*std::exp(-time/.003))
                         * std::exp(-time/.018);
                amp = std::min(1.,age/std::max(.00008,(l.attack+s.attack)*.00065))
                    * std::pow(std::max(0.,1.-time/.09),std::exp(l.curve));
                if (releasing) amp *= std::max(0.,1-relAge/(s.release*.001));
            }
            else if (measured && i == 4) {
                auto t = model.position(age / ll);
                double white=noise();
                double cutoff=std::min(sr*.35, 1550.*std::exp2(l.tune/12.));
                noiseLow += -std::expm1(-2*pi*cutoff/sr)*(white-noiseLow);
                double hiss=model.level(*model.body,t,&HarmonicFrame::air);
                double grit=model.level(*model.body,t,&HarmonicFrame::mid);
                signal=(noiseLow*.45*grit+(white-noiseLow)*hiss*1.65) * (.8+.2*sin(2*pi*(phases[i]+l.phase)));
            }
            else if (i == 3) {
                if (studio) {
                    const double time = .003 * l.length;
                    const double hz = 2450. * std::exp2(l.tune / 12.);
                    signal = (.68*noise() + .32*sin(2*pi*(hz*age+l.phase))) * exp(-age/std::max(.00012,time)) * s.transient;
                } else signal = noise() * exp(-age / .003) * s.transient;
            }
            else if (i == 4)
                signal = (noise() * .7 + sin(2 * pi * phases[i] * 7) * .3) * exp(-age / .045) *
                         s.transient;
            else
                signal = oscillator(i == 0 ? 0 : s.wave, phases[i], dt) *
                         (i == 0   ? s.sub
                          : i == 2 ? exp(-age / .025) * (1 + s.transient)
                                   : 1.);
            phases[i] += dt;
            phases[i] -= floor(phases[i]);
            if (measured) {
                if(l.drive > .001)signal = tanh(signal*db(l.drive))/std::tanh(db(l.drive));
            } else signal = tanh(signal * db(l.drive)) / std::max(1., db(l.drive) * .4);
            sum += signal * amp * l.gain;
            if (i == 4)
                textureOutput = signal * amp * l.gain * velocity;
        }
        age += 1 / sr;
        if (releasing)
            relAge += 1 / sr;
        double maxLength = 0;
        for (auto &l : s.layers)
            maxLength = std::max(maxLength, length * l.length);
        if ((s.oneShot && age >= maxLength) || (releasing && relAge >= s.release * .001))
            active = false;
        return sum * velocity;
    }
};
class AudioEngine
{
    double sr = 48000, internal = 96000, outputGain = db(-9), dcX = 0, dcY = 0, driveHPState = 0,
           driveLPState = 0, envFast = 0, envSlow = 0, rumbleLP = 0, multiLow = 0, multiHigh = 0,
           sideLow = 0, gateGain = 1;
    int factor = 2, taps = 65, write = 0;
    uint32_t sequence = 1;
    size_t delayPos = 0;
    std::array<double, 257> fir{}, history{};
    Equalizer eq;
    StereoControl stereoControl;
    Distortion distortion;
    Compressor compressor;
    std::array<Compressor, 3> bandComp{};
    std::vector<double> delay;
    void configureRate(int f)
    {
        factor = f;
        internal = sr * factor;
        taps = factor == 1 ? 33 : factor * 32 + 1;
        fir.fill(0);
        history.fill(0);
        write = 0;
        if (factor == 1)
        {
            fir[16] = 1;
            return;
        }
        double sum = 0;
        for (int i = 0; i < taps; ++i)
        {
            int n = i - (taps - 1) / 2;
            double fc = .45 / factor;
            double h = n == 0 ? 2 * fc : sin(2 * pi * fc * n) / (pi * n);
            h *= .42 - .5 * cos(2 * pi * i / (taps - 1)) + .08 * cos(4 * pi * i / (taps - 1));
            fir[i] = h;
            sum += h;
        }
        for (int i = 0; i < taps; ++i)
            fir[i] /= sum;
    }

  public:
    HarmonicMorph voiceModel;
    std::shared_ptr<const SpectralKit> spectralKit;
    float variation=.22f;
    std::array<double,257> sideHistory{};
    bool studioMode = false, onlyRumble = false;
    double wetDrive=1.,wetPhase=0.,wetAllpass=0.;
    double rumbleToneHz = 170., rumbleSpace = .36, rumbleDuckMs = 60., sinceHit = 20.;
    void setSeed(uint32_t s) { sequence = s ? s : 1; }
    Settings settings;
    std::array<Voice, 16> voices{};
    std::array<const Sample *, 5> samples{};
    Meter meter;
    void prepare(double sampleRate)
    {
        sr = sampleRate;
        (void)oscillator(4, .1, .01);
        delay.assign(size_t(sr * 4) + 1, 0);
        delayPos = 0;
        configureRate(1 << settings.oversample);
        eq.prepare(sr, settings);
        reset();
        set(settings);
    }
    void reset()
    {
        for (auto &v : voices)
            v.active = false;
        history.fill(0);
        std::fill(delay.begin(), delay.end(), 0);
        dcX = dcY = driveHPState = driveLPState = envFast = envSlow = rumbleLP = multiLow =
            multiHigh = 0;
        compressor = {};
        bandComp = {};
        distortion = {};
        eq.reset();
        meter = {};
        outputGain = db(settings.output);
        smDrive = settings.drive;
        smMix = settings.driveMix;
        smInput = settings.input;
        stealTail = 0;
        lastVoiceOutput.fill(0);sideHistory.fill(0);
        sideLow = 0;
        stereoControl.prepare(sr,settings.mono,settings.bassMono);
        gateGain = 1;
        wetAllpass=0;
    }
    void set(const Settings &s)
    {
        settings = s;
        stereoControl.set(s.mono,s.bassMono);
        if ((1 << s.oversample) != factor && meter.peak < .0001 &&
            std::none_of(voices.begin(), voices.end(), [](const auto &v) { return v.active; }))
            configureRate(1 << s.oversample);
        eq.set(s);
    }
    int latency() const
    {
        return 16;
    }
    int actualFactor() const
    {
        return factor;
    }
    void noteOn(int n, double velocity)
    {
        Voice *target = nullptr;
        for (int i = 0; i < settings.poly; ++i)
            if (!voices[i].active)
            {
                target = &voices[i];
                break;
            }
        if (!target)
        {
            target = &voices[0];
            for (int i = 1; i < settings.poly; ++i)
                if (voices[i].age > target->age)
                    target = &voices[i];
        }
        // retiring tail crossfade is applied by voice stealing accumulator
        stealTail += target->active ? lastVoiceOutput[target - &voices[0]] : 0;
        target->model = voiceModel;target->spectral.kit=spectralKit;target->variation=variation;
        target->studio = studioMode; sinceHit = 0.;
        target->start(settings, n, clamp(velocity, 0, 1), ++sequence);
    }
    void noteOff(int n)
    {
        for (auto &v : voices)
            if (v.active && v.note == n && !v.s.oneShot)
                v.releasing = true;
    }
    void allOff()
    {
        for (auto &v : voices)
            if (v.active)
                v.releasing = true;
    }
    std::array<double, 16> lastVoiceOutput{};
    double stealTail = 0, smDrive = 6, smMix = .25, smInput = 0;
    std::array<float, 2> tick()
    {
        double y = 0, spectralSide=0;
        for (int k = 0; k < factor; ++k)
        {
            double smoothing = 1 - exp(-1 / (internal * .005));
            smDrive += smoothing * (settings.drive - smDrive);
            smMix += smoothing * (settings.driveMix - smMix);
            smInput += smoothing * (settings.input - smInput);
            double x = stealTail, sides=0;
            stealTail *= exp(-1 / (internal * .002));
            for (size_t j = 0; j < voices.size(); ++j)
            {
                lastVoiceOutput[j] = voices[j].tick(internal, samples);
                x += lastVoiceOutput[j];sides+=voices[j].spectral.side;
            }
            x *= db(smInput);
            envFast += (1 - exp(-1 / (internal * .001))) * (std::abs(x) - envFast);
            envSlow += (1 - exp(-1 / (internal * .03))) * (std::abs(x) - envSlow);
            double onset = clamp((envFast - envSlow) / (envFast + 1.e-6), 0, 1);
            x *= db(settings.snap * onset);
            double level = toDb(envSlow);
            double gateTarget = level < settings.gate ? 0 : 1;
            gateGain += (1 - exp(-1 / (internal * (gateTarget > gateGain ? .001 : .02)))) *
                        (gateTarget - gateGain);
            if (settings.gate > -89)
                x *= gateGain;
            if (level < settings.gate)
                x *= db((level - settings.gate) * (settings.expander - 1));
            driveHPState += (1 - exp(-2 * pi * settings.driveHP / internal)) * (x - driveHPState);
            double driven = distortion.process(
                x - driveHPState, settings.algorithm,
                db(smDrive + clamp(envSlow, 0, 1) * settings.followDrive), internal);
            driveLPState +=
                (1 - exp(-2 * pi * std::min(settings.driveLP, internal * .4) / internal)) *
                (driven - driveLPState);
            x = x * (1 - smMix) + driveLPState * smMix;
            if (settings.multiComp > 0)
            {
                multiLow += (1 - exp(-2 * pi * 150 / internal)) * (x - multiLow);
                multiHigh += (1 - exp(-2 * pi * 2500 / internal)) * (x - multiHigh);
                double m = bandComp[0].process(multiLow, settings, internal) +
                           bandComp[1].process(multiHigh - multiLow, settings, internal) +
                           bandComp[2].process(x - multiHigh, settings, internal);
                x += settings.multiComp * (m - x);
            }
            x = compressor.process(x, settings, internal);
            x = clamp(x, -db(settings.clip), db(settings.clip));
            history[write] = x;sideHistory[write]=sides*db(smInput);
            write = (write + 1) % taps;
            if (k == factor - 1)
            {
                for (int j = 0; j < taps; ++j)
                {
                    const int idx=(write-1-j+taps)%taps;
                    y+=fir[j]*history[idx];spectralSide+=fir[j]*sideHistory[idx];
                }
            }
        }
        size_t lag =
            std::min(delay.size() - 1, size_t(sr * 60 / settings.bpm * settings.rumbleTime));
        double echo = delay[(delayPos + delay.size() - lag) % delay.size()];
        if (studioMode && rumbleSpace>0) {
            size_t spread = size_t(sr*(.011+.063*rumbleSpace));
            auto tap = [&](size_t d) { return delay[(delayPos+delay.size()-(d%delay.size()))%delay.size()]; };
            echo = (1.-.6*rumbleSpace)*echo + rumbleSpace*(.37*tap(lag+spread) + .23*tap(lag+2*spread));
        }
        rumbleLP += (1 - exp(-2 * pi * (studioMode?rumbleToneHz:170.) / sr)) * (echo - rumbleLP);
        delay[delayPos] = tanh(y + rumbleLP * settings.rumbleFeedback);
        delayPos = (delayPos + 1) % delay.size();
        if (studioMode) {
            double duck = rumbleDuckMs <= 0 ? 1. : clamp(sinceHit*1000./rumbleDuckMs,0.,1.);
            double wet=rumbleLP;
            if(wetDrive!=1.)wet=std::tanh(wet*wetDrive)/std::tanh(wetDrive);
            const double coeff = (1-2*pi*80./sr)/(1+2*pi*80./sr);
            double rotated=wetAllpass-coeff*wet;wetAllpass=wet+coeff*rotated;
            wet=wet*std::cos(wetPhase*pi)+rotated*std::sin(wetPhase*pi);
            y = (onlyRumble ? 0. : y) + wet * settings.rumble * duck*duck;
            sinceHit += 1./sr;
        } else y += rumbleLP * settings.rumble;
        double dc = y - dcX + exp(-2 * pi * 8 / sr) * dcY;
        dcX = y;
        dcY = dc;
        if(!spectralKit)y = dc;
        outputGain += (1 - exp(-1 / (sr * .005))) * (db(settings.output) - outputGain);
        y *= outputGain * (settings.polarity ? -1 : 1);
        y = clamp(y, -db(settings.limit), db(settings.limit));
        if (!std::isfinite(y))
        {
            reset();
            y = 0;
        }
        meter.gainReduction = compressor.reduction;
        // width is confined to the texture contribution; bass path remains identical L/R
        double side = 0;
        for (auto &v : voices)
            side +=
                v.textureOutput * sin(v.age * 2 * pi * 5371) * settings.width * .15 * outputGain;
        sideLow += (1 - exp(-2 * pi * 180 / sr)) * (side - sideLow);
        side -= sideLow;
        if(!onlyRumble)side+=spectralSide*outputGain*(settings.polarity?-1.:1.)*settings.width;
        side = stereoControl.processSide(side);
        auto filtered = eq.process(y + side, y - side);
        if (!std::isfinite(filtered[0]) || !std::isfinite(filtered[1])) { reset(); return {0, 0}; }
        const double left = clamp(filtered[0], -db(settings.limit), db(settings.limit));
        const double right = clamp(filtered[1], -db(settings.limit), db(settings.limit));
        meter.peak = std::max(std::max(std::abs(left), std::abs(right)), meter.peak * .9998);
        meter.rms = .999 * meter.rms + .001 * .5 * (left * left + right * right);
        return {float(left), float(right)};
    }
};
} // namespace peerk
