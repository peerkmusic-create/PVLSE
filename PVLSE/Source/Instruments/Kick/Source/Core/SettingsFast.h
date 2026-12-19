#pragma once
#include "Parameters.h"
namespace peerk
{
inline Settings settingsFast(const float *v)
{
    Settings s;
    s.sub = static_cast<decltype(s.sub)>(*v++);
    s.tune = static_cast<decltype(s.tune)>(*v++);
    s.decay = static_cast<decltype(s.decay)>(*v++);
    s.transient = static_cast<decltype(s.transient)>(*v++);
    s.wave = static_cast<decltype(s.wave)>(*v++);
    s.phase = static_cast<decltype(s.phase)>(*v++);
    s.drift = static_cast<decltype(s.drift)>(*v++);
    s.pitchDepth = static_cast<decltype(s.pitchDepth)>(*v++);
    s.pitchTime = static_cast<decltype(s.pitchTime)>(*v++);
    s.attack = static_cast<decltype(s.attack)>(*v++);
    s.sustain = static_cast<decltype(s.sustain)>(*v++);
    s.release = static_cast<decltype(s.release)>(*v++);
    s.oneShot = static_cast<decltype(s.oneShot)>(*v++);
    s.poly = static_cast<decltype(s.poly)>(*v++);
    s.tracking = static_cast<decltype(s.tracking)>(*v++);
    s.root = static_cast<decltype(s.root)>(*v++);
    s.oversample = static_cast<decltype(s.oversample)>(*v++);
    s.input = static_cast<decltype(s.input)>(*v++);
    s.output = static_cast<decltype(s.output)>(*v++);
    s.polarity = static_cast<decltype(s.polarity)>(*v++);
    s.threshold = static_cast<decltype(s.threshold)>(*v++);
    s.ratio = static_cast<decltype(s.ratio)>(*v++);
    s.compAttack = static_cast<decltype(s.compAttack)>(*v++);
    s.compRelease = static_cast<decltype(s.compRelease)>(*v++);
    s.knee = static_cast<decltype(s.knee)>(*v++);
    s.makeup = static_cast<decltype(s.makeup)>(*v++);
    s.detector = static_cast<decltype(s.detector)>(*v++);
    s.compMix = static_cast<decltype(s.compMix)>(*v++);
    s.algorithm = static_cast<decltype(s.algorithm)>(*v++);
    s.drive = static_cast<decltype(s.drive)>(*v++);
    s.driveMix = static_cast<decltype(s.driveMix)>(*v++);
    s.driveHP = static_cast<decltype(s.driveHP)>(*v++);
    s.driveLP = static_cast<decltype(s.driveLP)>(*v++);
    s.gate = static_cast<decltype(s.gate)>(*v++);
    s.expander = static_cast<decltype(s.expander)>(*v++);
    s.snap = static_cast<decltype(s.snap)>(*v++);
    s.clip = static_cast<decltype(s.clip)>(*v++);
    s.limit = static_cast<decltype(s.limit)>(*v++);
    s.rumble = static_cast<decltype(s.rumble)>(*v++);
    s.bpm = static_cast<decltype(s.bpm)>(*v++);
    s.sync = static_cast<decltype(s.sync)>(*v++);
    s.rumbleTime = static_cast<decltype(s.rumbleTime)>(*v++);
    s.rumbleFeedback = static_cast<decltype(s.rumbleFeedback)>(*v++);
    s.modDepth = static_cast<decltype(s.modDepth)>(*v++);
    s.modRate = static_cast<decltype(s.modRate)>(*v++);
    s.width = static_cast<decltype(s.width)>(*v++);
    s.multiComp = static_cast<decltype(s.multiComp)>(*v++);
    s.amp.count = static_cast<decltype(s.amp.count)>(*v++);
    s.pitch.count = static_cast<decltype(s.pitch.count)>(*v++);
    s.followDrive = static_cast<decltype(s.followDrive)>(*v++);
    s.eqOn = static_cast<decltype(s.eqOn)>(*v++);
    for (auto *e : {&s.amp, &s.pitch})
        for (int i = 0; i < 8; ++i)
        {
            auto &n = e->points[i];
            n.t = *v++;
            n.v = *v++;
            n.curve = *v++;
            n.mode = int(*v++);
            if (i)
                n.t = std::max(n.t, e->points[i - 1].t);
        }
    for (auto &l : s.layers)
    {
        l.gain = *v++;
        l.tune = *v++;
        l.length = *v++;
        l.phase = *v++;
        l.mute = *v++ > .5f;
        l.solo = *v++ > .5f;
        l.drive = *v++;
        l.sample = false;
        l.attack = *v++;
        l.curve = *v++;
    }
    for (auto &b : s.bands)
    {
        b.freq = *v++;
        b.gain = *v++;
        b.q = *v++;
        b.type = int(*v++);
        b.slope = int(*v++);
    }
    s.mono = *v++ > .5f;
    s.bassMono = *v++;
    for (auto &b : s.bands) b.enabled = *v++ > .5f;
    return s;
}
} // namespace peerk
