#pragma once
#include "../Engine/Core/SettingsFast.h"
#include "Processor.h"
#include "Profile.h"
#include "HarmonicBank.h"
#include "SpectralBank.h"
namespace pk {
enum Route { Synth, Reference, BankWav, Layers };
enum Extra { Tone, Space, Duck, Monitor, ClickRef, BodyRef, TailRef, PitchRef, WidthRef, Variation, CountExtra };
inline const std::array<peerk::Param, CountExtra> studioExtras{
    {{"tailTone", "Rumble / filtro Hz", 45, 1600, 210},
     {"tailSpace", "Rumble / espacio", 0, 1, .42},
     {"tailDuck", "Rumble / duck ms", 0, 450, 75},
     {"monitor", "Escucha", 0, 3, 0, true},
     {"refClick", "Click dB", -72, 12, 0},
     {"refBody", "Cuerpo dB", -72, 12, 0},
     {"refTail", "Cola dB", -72, 12, 0},
     {"refPitch", "Tono st", -24, 24, 0},
     {"refWidth", "Anchura", 0, 2, 1}, {"variation","Variación %",0,100,22}}};
struct StudioPatch {
    peerk::HarmonicMorph sound;
    std::shared_ptr<const peerk::SpectralKit> spectral;
    peerk::Settings s;
    std::array<float, CountExtra> extra{};
    uint32_t seed = 140;
    float out = 1;
    std::array<float, 7> offsets{};
};
struct SynthDSP {
    peerk::AudioEngine e;
    void configure(StudioPatch patch) {
        auto s = patch.s;
        const int listen = (int)patch.extra[Monitor];
        e.studioMode = true;
        e.voiceModel = patch.sound;
        e.spectralKit=patch.spectral;
        e.variation=patch.extra[Variation]*.01f;
        for(auto& voice:e.voices)voice.variation=e.variation;
        e.onlyRumble = listen == 3;
        e.rumbleToneHz = patch.extra[Tone];
        e.rumbleSpace = jlimit(0.f, 1.f, patch.extra[Space] + patch.offsets[4]);
        e.wetDrive = std::exp2(3. * patch.offsets[3]);
        e.wetPhase = patch.offsets[5] / 180.;
        e.rumbleToneHz *= std::exp2(3. * patch.offsets[2]);
        s.rumble *= amp(patch.offsets[1]);
        for (auto &l : s.layers)
            l.gain *= amp(patch.offsets[0]);
        e.rumbleDuckMs = patch.extra[Duck] * std::exp2(patch.offsets[6]);
        if (listen == 1 || listen == 2) {
            for (int i = 0; i < 5; i++) {
                s.layers[i].solo = false;
                if ((i == 3) != (listen == 1))
                    s.layers[i].mute = true;
            }
            s.rumble = 0;
        }
        e.set(s);
        for (auto &voice : e.voices)
            if (voice.active) {
                auto &prev = voice.s;
                double ratio = s.tune / std::max(1., prev.tune) *
                               std::exp2(((s.tracking ? (voice.note - s.root) : 0) -
                                          (prev.tracking ? (voice.note - prev.root) : 0)) /
                                         12.);
                voice.fundamental *= ratio;
                for (int i = 0; i < 5; ++i) {
                    double shift = s.phase - prev.phase + s.layers[i].phase - prev.layers[i].phase;
                    voice.phases[i] += shift;
                    voice.phases[i] -= std::floor(voice.phases[i]);
                }
                voice.s = s;
            }
    }
    void prepare(double sr, StudioPatch p) {
        e.studioMode = true;
        e.settings = p.s;
        e.prepare(sr);
        configure(p);
    }
    void hit(int note, float v, uint32_t seed) {
        e.setSeed(seed);
        e.noteOn(note, v);
    }
};
inline bool writeNative(File path, const Wave &wave, double rate, int channels) {
    if (channels == 2)
        return writeWave(path, wave, rate);
    if (wave.empty())
        return false;
    TemporaryFile tmp(path);
    auto out = tmp.getFile().createOutputStream();
    if (!out)
        return false;
    int bytes = (int)wave.size() * 4;
    out->write("RIFF", 4);
    out->writeInt(36 + bytes);
    out->write("WAVEfmt ", 8);
    out->writeInt(16);
    out->writeShort(3);
    out->writeShort(1);
    out->writeInt((int)rate);
    out->writeInt((int)rate * 4);
    out->writeShort(4);
    out->writeShort(32);
    out->write("data", 4);
    out->writeInt(bytes);
    for (auto x : wave)
        out->writeFloat(x[0]);
    out->flush();
    bool ok = out->getStatus().wasOk();
    out.reset();
    return ok && tmp.overwriteTargetFileWithTemporary();
}
class Studio : public Processor {
  public:
    std::vector<peerk::Param> defs = peerk::parameterList();
    const int coreCount = (int)defs.size();
    std::vector<AudioParameterFloat *> controls;
    std::vector<Profile> profiles = loadProfiles();
    const std::vector<peerk::HarmonicShape>& sounds = harmonicShapes();
    std::atomic<uint64_t> modelCode{0};
    std::shared_ptr<const peerk::SpectralKit> spectralKit;
    std::vector<std::shared_ptr<const peerk::SpectralKit>> oldKits;
    std::shared_ptr<spectrum::Source> importedSpectrum;
    MemoryBlock importedModel;
    double importedTune=50;
    std::atomic<int> anchorIndex{-1};
    std::atomic<bool> pinned{false}, freeMode{false};
    StringArray groups;
    std::atomic<int> route{Synth};
    std::atomic<uint32_t> seed{140};
    std::array<std::atomic<int>, 8> slotsMap, cc;
    std::array<std::atomic<float>, 256> scopeMin{}, scopeMax{};
    std::atomic<int> learning{-1};
    std::atomic<bool> fire{false}, repeat{false};
    String selectedGroup = "Hardgroove", waveID, donors;
    std::shared_ptr<Material> reference, original, auditionSource;
    std::weak_ptr<Material> importOriginal;
    std::atomic<bool> requestAB{false};
    std::shared_ptr<Material> abPlaying;
    double abPos=0;
    bool auditionAnchor() {
        std::shared_ptr<Material> m;
        int idx=anchorIndex;
        if(idx==-2)m=importOriginal.lock();
        else if(idx>=0 && idx<int(profiles.size())){
            Item entry;{ScopedLock guard(mutex);auto* found=bank.get(profiles[idx].id);if(!found)return false;entry=*found;}
            auto stream=factoryStream(entry.path);if(!stream)return false;
            AudioFormatManager fm;fm.registerBasicFormats();
            m=Material::fromReader(std::unique_ptr<AudioFormatReader>(fm.createReaderFor(std::move(stream))),entry.name,false);
        }
        if(!m)return false;
        swapAsset(auditionSource,m);repeat=false;fire=false;requestAB=true;return true;
    }
    std::vector<std::shared_ptr<Material>> retired;
    SynthDSP engine;
    std::array<float, 256> previous{};
    double rate = 48000, loopCounter = 0;
    int lastRoute = -1;
    unsigned long scopePos = 0;
    int scopeStride = 96;
    std::atomic<float> hostTempo{0};
    std::atomic<uint32_t> serial{1};
    struct Playback {
        std::shared_ptr<Material> source;
        double pos = 0, step = 1;
        float velocity = 1;
    };
    std::array<Playback, 12> playing{};
    size_t nextVoice = 0;
    Studio() : Processor(false, false) {
        defs.insert(defs.end(), studioExtras.begin(), studioExtras.end());
        for (const auto &d : defs) {
            auto range = NormalisableRange<float>(d.lo, d.hi, d.integral ? 1.f : 0.f);
            if ((d.hi >= 300 && d.lo >= 0) && d.hi > d.lo + 100)
                range.setSkewForCentre(d.lo + (d.hi - d.lo) * .23f);
            auto *p =
                new AudioParameterFloat(ParameterID("ke_" + String(d.id), 1), String(d.name), range, d.def);
            addParameter(p);
            controls.push_back(p);
        }
        for (const auto &profile : profiles)
            groups.addIfNotAlreadyThere(profile.group);
        groups.sort(true);
        const char *defaults[] = {"tune",   "decay",  "pitchDepth", "l3gain",
                                  "l1gain", "rumble", "drive",      "variation"};
        for (int i = 0; i < 8; i++) {
            slotsMap[i] = index(defaults[i]);
            cc[i] = 16 + i;
        }
        for (auto &x : scopeMin)
            x = 0;
        for (auto &x : scopeMax)
            x = 0;
        generate(selectedGroup, 140);
        previous.fill(std::numeric_limits<float>::quiet_NaN());
    }
    int index(const String &id) const {
        for (size_t i = 0; i < defs.size(); ++i)
            if (id == defs[i].id.c_str())
                return (int)i;
        return 0;
    }
    void value(int i, float v) {
        auto *p = controls[(size_t)i];
        p->setValueNotifyingHost(p->convertTo0to1(v));
    }
    void values(const peerk::Values &values) {
        for (int i = 0; i < coreCount; i++) {
            auto k = values.find(defs[i].id);
            if (k != values.end())
                value(i, k->second);
        }
        serial.fetch_add(1);
    }
    StringArray generationStyles() const {
        auto list = groups;
        list.add("Rumble Clean");
        list.add("Psy Techno");
        list.add("Newstyle");
        list.sort(true);
        return list;
    }
    void setRoute(int r) {
        r = jlimit(0, 3, r);
        route = r;
        legacyAudio = r == Layers;
        if (r != Layers) {
            loop = false;
            preview = false;
        }
        if (r == Layers)
            wake.signal();
        serial.fetch_add(1);
    }
    void publishKit(std::shared_ptr<const peerk::SpectralKit> kit) {
        ScopedLock lock(mutex);
        auto old=std::atomic_exchange(&spectralKit,std::move(kit));
        if(old)oldKits.push_back(std::move(old));
        oldKits.erase(std::remove_if(oldKits.begin(),oldKits.end(),[](auto& p){return p.use_count()==1;}),oldKits.end());
    }
    peerk::Values sourcePatch(const spectrum::Source& source,double tune) const {
        auto v=peerk::defaults();
        v["tune"]=jlimit(25.,150.,tune);v["decay"]=jlimit(50.,2500.,1000.*source.samples/source.rate);
        v["tracking"]=1;v["root"]=41;v["sub"]=.78;v["transient"]=.78;
        v["attack"]=.1;v["phase"]=0;v["wave"]=0;v["width"]=1;v["bassMono"]=0;
        v["oversample"]=0;v["drive"]=0;v["driveMix"]=.025;v["compMix"]=0;
        v["clip"]=0;v["limit"]=0;v["output"]=0;v["input"]=0;
        v["rumble"]=.009;v["rumbleFeedback"]=.18;v["rumbleTime"]=.5;
        for(int i=0;i<5;i++){
            auto key="l"+std::to_string(i);v[key+"gain"]=.78;v[key+"length"]=1;v[key+"attack"]=.1;
            v[key+"phase"]=0;v[key+"tune"]=0;v[key+"drive"]=0;v[key+"curve"]=0;
        }
        return v;
    }
    void installSpectral(const spectrum::Source& anchor,const spectrum::Source& colour,double tune,
                         uint32_t key,bool resetParameters) {
        const auto v=sourcePatch(anchor,tune);
        auto next=spectrum::synthesize(anchor,colour,key);
        next->anchor=peerk::settingsOf(v);
        publishKit(std::move(next));
        if(resetParameters) {
            values(v);value(coreCount+Monitor,0);
        }
    }
    bool generateBank(String group,uint32_t key,int fixed=-1,bool resetParameters=true) {
        String refs;
        auto code=chooseMorph(profiles,group,key,refs);
        int a=fixed>=0?fixed:int(code&2047)-1,b=int((code>>11)&2047)-1;
        if(a<0 || a>=int(profiles.size()))return false;
        if(b<0 || b>=int(profiles.size()))b=a;
        auto one=spectrum::read(profiles[a].id);
        auto two=(b==a)?one:spectrum::read(profiles[b].id);
        if(!one)return false;
        {
            ScopedLock guard(mutex);
            selectedGroup=group;donors=profiles[a].group+" / "+profiles[a].name;
        }
        code=(code&~uint64_t(2047))|uint64_t(a+1);
        modelCode=code;anchorIndex=a;freeMode=false;seed=key;
        installSpectral(*one,two?*two:*one,profiles[a].v[1],key,resetParameters);
        setRoute(Synth);
        return true;
    }
    void generate(String group,uint32_t key){
        pinned=false;
        if(generateBank(group,key))return;
        String used;auto v=compose(profiles,group,key,&used);
        publishKit({});anchorIndex=-1;modelCode=0;seed=key;
        {ScopedLock guard(mutex);selectedGroup=group;donors=used;}
        values(v);value(coreCount+Monitor,0);setRoute(Synth);
    }
    bool generateSelected(String id){
        for(int i=0;i<int(profiles.size());i++)if(profiles[i].id==id) {
            bool ok=generateBank(profiles[i].group,(uint32_t)newSeed(),i);
            pinned=ok;return ok;
        }
        return false;
    }
    void generateOscillator(String group,uint32_t key){
        if(!generationStyles().contains(group))group="Hardgroove";
        String label;
        auto code=chooseMorph(profiles,group,key,label);auto sound=unpackMorph(code,sounds);
        publishKit({});anchorIndex=-1;pinned=false;freeMode=true;modelCode=code;seed=key;
        auto v=sound.body?fitHarmonics(sound,group,key):compose(profiles,group,key,&label);
        {ScopedLock guard(mutex);selectedGroup=group;donors=label;}
        values(v);value(coreCount+Monitor,0);setRoute(Synth);
    }
    void vary(){
        auto key=(uint32_t)newSeed();
        if(freeMode){generateOscillator(selectedGroup,key);return;}
        if(anchorIndex==-2 && importedSpectrum) {
            seed=key;installSpectral(*importedSpectrum,*importedSpectrum,importedTune,key,false);
            setRoute(Synth);
        } else if(pinned && anchorIndex>=0)generateBank(selectedGroup,key,anchorIndex,false);
        else generate(selectedGroup,key);
    }
    void fittedPreset(int i) {
        publishKit({});anchorIndex=-1;pinned=false;freeMode=true;
        modelCode = 0;
        seed = 140 + (uint32_t)i;
        values(peerk::generate(i, seed));
        {
            ScopedLock g(mutex);
            donors = "PEERK ENGINE  /  " + String(i + 1);
        }
        setRoute(Synth);
    }
    StudioPatch patch(bool checkTempo = true) const {
        std::array<float, 256> vals{};
        for (size_t i = 0; i < controls.size(); ++i)
            vals[i] = controls[i]->get();
        StudioPatch p;
        p.s = peerk::settingsFast(vals.data());
        p.sound = unpackMorph(modelCode.load(),sounds);
        p.spectral=std::atomic_load(&spectralKit);
        p.offsets = readMacros();
        for (int j = 0; j < CountExtra; j++)
            p.extra[j] = vals[coreCount + j];
        if(!p.spectral && freeMode){
            const double swing=(p.extra[Variation]-22.)/100.;
            if(p.sound.body)p.sound.mix=jlimit(0.,1.,p.sound.mix+swing*.75);
            p.s.pitchDepth=jlimit(0.,60.,p.s.pitchDepth*(1.+swing*.36));
            p.s.transient=jlimit(0.,1.,p.s.transient+swing*.15);
        }
        if (checkTempo && p.s.sync && hostTempo.load() > 0)
            p.s.bpm = hostTempo.load();
        p.seed = seed;
        p.out = amp(trim->get());
        return p;
    }
    void swapAsset(std::shared_ptr<Material> &dst, std::shared_ptr<Material> next) {
        ScopedLock guard(mutex);
        auto old = std::atomic_exchange(&dst, std::move(next));
        if (old)
            retired.push_back(old);
        retired.erase(
            std::remove_if(retired.begin(), retired.end(), [](auto &a) { return a.use_count() == 1; }),
            retired.end());
    }
    void resetReferenceControls() {
        for (int i = ClickRef; i <= WidthRef; i++)
            value(coreCount + i, studioExtras[i].def);
    }
    bool importReference(File file) {
        AudioFormatManager fm;
        fm.registerBasicFormats();
        auto m = Material::fromReader(std::unique_ptr<AudioFormatReader>(fm.createReaderFor(file)),
                                      "Referencia", true);
        if (!m)
            return false;
        swapAsset(reference, m);
        resetReferenceControls();
        setRoute(Reference);
        fire = true;
        return true;
    }
    bool auditionBank(String id, bool asModel = false, bool trigger = true) {
        Item item;
        {
            ScopedLock g(mutex);
            auto *p = bank.get(id);
            if (!p || p->group.isEmpty())
                return false;
            item = *p;
        }
        AudioFormatManager fm;
        fm.registerBasicFormats();
        auto input = factoryStream(item.path);
        if (!input)
            return false;
        auto m =
            Material::fromReader(std::unique_ptr<AudioFormatReader>(fm.createReaderFor(std::move(input))),
                                 item.group + " / " + item.name, asModel);
        if (!m)
            return false;
        if (asModel) {
            swapAsset(reference, m);
            resetReferenceControls();
            setRoute(Reference);
        } else {
            {
                ScopedLock g(mutex);
                waveID = id;
            }
            swapAsset(original, m);
            setRoute(BankWav);
        }
        if (trigger)
            fire = true;
        return true;
    }
    void generateFromReference() {
        auto m = std::atomic_load(&reference);
        if (!m)
            return;
        auto profile = measureReference(*m);
        auto s = (uint32_t)newSeed();
        seed = s;
        auto analysed=spectrum::analyse(*m);
        MemoryBlock packed=spectrum::pack(*analysed);
        auto source=spectrum::unpack(packed);
        if(!source)return;
        {
            ScopedLock guard(mutex);
            importOriginal=m;importedModel=std::move(packed);importedSpectrum=source;importedTune=profile.v[1];
            selectedGroup="Referencia";donors="WAV IMPORTADO";
        }
        modelCode=0;anchorIndex=-2;pinned=true;freeMode=false;
        installSpectral(*source,*source,importedTune,s,true);
        setRoute(Synth);
        fire = true;
    }
    void plot(const Wave &w) {
        for (size_t j = 0; j < 256; j++) {
            float lo = 0, hi = 0;
            for (size_t i = j * w.size() / 256; i < (j + 1) * w.size() / 256; i++) {
                float v = .5f * (w[i][0] + w[i][1]);
                lo = std::min(v, lo);
                hi = std::max(v, hi);
            }
            scopeMin[j] = lo;
            scopeMax[j] = hi;
        }
    }
    Wave exportAudio(double &sr, int &channels) {
        auto which = route.load();
        auto p = patch();
        channels = 2;
        sr = hostRate.load();
        if (which == Layers) {
            auto existing = std::atomic_load(&published);
            return existing ? existing->root->master : Wave{};
        }
        if (which == Reference || which == BankWav) {
            auto m = which == Reference ? std::atomic_load(&reference) : std::atomic_load(&original);
            if (!m)
                return {};
            sr = m->rate;
            channels = m->channels;
            bool untouched = which == BankWav ||
                             (p.extra[ClickRef] == 0 && p.extra[BodyRef] == 0 && p.extra[TailRef] == 0 &&
                              p.extra[PitchRef] == 0 && p.extra[WidthRef] == 1);
            if (untouched && p.out == 1)
                return m->audio;
            double step = which == Reference ? std::exp2(p.extra[PitchRef] / 12.) : 1.;
            Wave out((size_t)std::ceil(m->audio.size() / step));
            for (size_t i = 0; i < out.size(); ++i) {
                auto x = m->frame(i * step, amp(p.extra[ClickRef]), amp(p.extra[BodyRef]),
                                  amp(p.extra[TailRef]), p.extra[WidthRef]);
                out[i] = {x[0] * p.out, x[1] * p.out};
            }
            return out;
        }
        SynthDSP dsp;
        sr = jlimit(8000., 192000., sr);
        dsp.prepare(sr, p);
        dsp.hit(p.s.root, 1., p.seed);
        double length = 0;
        for (auto l : p.s.layers)
            if (l.gain > 0 && !l.mute)
                length = std::max(length, l.length * p.s.decay * .001);
        if(p.spectral)length*=p.spectral->duration()/(.001*p.spectral->anchor.decay);
        const double echo = 60. / p.s.bpm * p.s.rumbleTime;
        const double end = std::min(
            12.,
            std::max(.1, length) + .045 +
                (p.s.rumble > .0001
                     ? echo * (2 +
                               std::ceil(5. / std::max(.3, -std::log(std::max(.01, p.s.rumbleFeedback))))) +
                           .15
                     : 0.));
        Wave w((size_t)std::ceil(sr * end));
        for (size_t i = 0; i < w.size(); ++i) {
            if (!p.s.oneShot && i == (size_t)(sr * length))
                dsp.e.noteOff(p.s.root);
            auto x = dsp.e.tick();
            w[i] = {x[0] * p.out, x[1] * p.out};
        }
        while (w.size() > 128 && std::abs(w.back()[0]) + std::abs(w.back()[1]) < 1e-7f)
            w.pop_back();
        return w;
    }
    void prepareToPlay(double sr, int block) override {
        Processor::prepareToPlay(sr, block);
        rate = sr;
        engine.prepare(sr, patch());
        lastRoute = -1;
        loopCounter = 0;
        for (auto &v : playing)
            v = {};
    }
    void processBlock(AudioBuffer<float> &out, MidiBuffer &midi) override {
        const int which = route.load();
        if (which == Layers) {
            lastRoute = Layers;
            Processor::processBlock(out, midi);
            return;
        }
        ScopedNoDenormals no;
        out.clear();
        if (out.getNumChannels() < 1)
            return;
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    if (*bpm >= 30 && *bpm <= 400)
                        hostTempo = (float)*bpm;
        if (which != lastRoute) {
            for (auto &v : playing)
                v = {};
            abPlaying.reset();engine.e.reset();
            lastRoute = which;
            loopCounter = 0;
            previous.fill(-999999);
        }
        auto p = patch();
        bool changed = false;
        for (size_t i = 0; i < controls.size(); ++i) {
            float v = controls[i]->get();
            if (v != previous[i]) {
                changed = true;
                previous[i] = v;
            }
        }
        if (p.offsets != liveMacros) {
            changed = true;
            liveMacros = p.offsets;
        }
        if (changed || p.spectral!=engine.e.spectralKit || engine.e.voiceModel.body!=p.sound.body || engine.e.voiceModel.colour!=p.sound.colour || engine.e.voiceModel.attack!=p.sound.attack || engine.e.voiceModel.mix!=p.sound.mix || p.s.bpm != engine.e.settings.bpm ||
            (engine.e.actualFactor() != (1 << p.s.oversample) && engine.e.meter.peak < .0001))
            engine.configure(p);
        auto m = which == Reference ? std::atomic_load(&reference)
                 : which == BankWav ? std::atomic_load(&original)
                                    : nullptr;
        float gClick = amp(p.extra[ClickRef]), gBody = amp(p.extra[BodyRef]), gTail = amp(p.extra[TailRef]);
        double transpose = which == Reference ? std::exp2(p.extra[PitchRef] / 12.) : 1;
        if(requestAB.exchange(false) && which==Synth){
            abPlaying=std::atomic_load(&auditionSource);abPos=0;engine.e.reset();
        }
        auto trigger = [&](int note, float vel) {
            abPlaying.reset();
            if (which == Synth)
                engine.hit(note, vel, p.seed);
            else if (m) {
                auto &v = playing[nextVoice++ % playing.size()];
                v = {m, 0., m->rate / rate * transpose, vel};
            }
            scopePos = 0;
            scopeStride = std::max(
                1, (int)(rate *
                         (which == Synth
                              ? std::min(2., std::max(.28, p.s.decay * .001 + 60. / p.s.bpm * p.s.rumbleTime))
                          : m ? m->audio.size() / m->rate
                              : .5) /
                         256));
        };
        auto it = midi.begin(), end = midi.end();
        float peakNow = 0;
        bool pressed = fire.exchange(false);
        for (int i = 0; i < out.getNumSamples(); ++i) {
            while (it != end && (*it).samplePosition <= i) {
                auto msg = (*it).getMessage();
                ++it;
                if (msg.isNoteOn())
                    trigger(msg.getNoteNumber(), msg.getFloatVelocity());
                else if (msg.isNoteOff())
                    engine.e.noteOff(msg.getNoteNumber());
                else if (msg.isAllSoundOff() || msg.isAllNotesOff()) {
                    engine.e.allOff();
                    for (auto &v : playing)
                        v.source.reset();
                } else if (msg.isController()) {
                    int num = msg.getControllerNumber(), slot = learning.exchange(-1);
                    if (slot >= 0 && slot < 8) {
                        for (int k = 0; k < 8; k++)
                            if (cc[k] == num)
                                cc[k] = -1;
                        cc[slot] = num;
                    }
                    for (int k = 0; k < 8; k++)
                        if (cc[k] == num) {
                            auto *par = controls[slotsMap[k]];
                            par->setValueNotifyingHost(msg.getControllerValue() / 127.f);
                        }
                }
            }
            if (pressed) {
                trigger(p.s.root, 1);
                pressed = false;
            }
            if (repeat) {
                if (loopCounter <= 0) {
                    trigger(p.s.root, 1);
                    loopCounter += rate * 60. / p.s.bpm;
                }
                --loopCounter;
            } else
                loopCounter = 0;
            Stereo y{};
            if (which == Synth)
                y = engine.e.tick();
            else
                for (auto &v : playing)
                    if (v.source) {
                        auto a = v.source->frame(v.pos, gClick, gBody, gTail, p.extra[WidthRef]);
                        for (int c = 0; c < 2; ++c)
                            y[c] += a[c] * v.velocity;
                        v.pos += v.source->rate / rate * transpose;
                        if (v.pos >= v.source->audio.size())
                            v.source.reset();
                    }
            if(which==Synth && abPlaying){
                y=at(abPlaying->audio,abPos);abPos+=abPlaying->rate/rate;
                if(abPos>=abPlaying->audio.size())abPlaying.reset();
            }
            float L = y[0] * p.out, R = y[1] * p.out;
            out.setSample(0, i, L);
            if (out.getNumChannels() > 1)
                out.setSample(1, i, R);
            peakNow = std::max({peakNow, std::abs(L), std::abs(R)});
            if (scopePos < (size_t)scopeStride * 256) {
                int j = scopePos / scopeStride;
                float x = .5f * (L + R);
                if (scopePos % scopeStride == 0) {
                    scopeMin[j] = std::min(0.f, x);
                    scopeMax[j] = std::max(0.f, x);
                } else {
                    if (x < scopeMin[j])
                        scopeMin[j] = x;
                    if (x > scopeMax[j])
                        scopeMax[j] = x;
                }
                ++scopePos;
            }
        }
        peak = std::max(peakNow, peak.load() * .92f);
        midi.clear();
    }
    void getStateInformation(MemoryBlock &out) override {
        MemoryBlock legacy;
        Processor::getStateInformation(legacy);
        Tree t("Studio2");
        put(t, "legacy", var(legacy));
        put(t, "route", route.load());
        put(t, "seed", (int64)seed.load());
        put(t,"harmonicModel",(int64)modelCode.load());
        put(t,"anchorIndex",anchorIndex.load());put(t,"pinned",pinned.load());put(t,"freeMode",freeMode.load());
        {
            ScopedLock g(mutex);
            if(anchorIndex==-2){
                put(t,"sameReference",importOriginal.lock()==std::atomic_load(&reference));
                put(t,"spectralImport",var(importedModel));put(t,"spectralTune",importedTune);
            }
            put(t, "group", selectedGroup);
            put(t, "wav", waveID);
            put(t, "credits", donors);
        }
        for (size_t i = 0; i < controls.size(); ++i)
            put(t, Identifier(defs[i].id), controls[i]->get());
        for (int i = 0; i < 8; ++i) {
            put(t, "assign" + String(i), defs[slotsMap[i]].id.c_str());
            put(t, "cc" + String(i), cc[i].load());
        }
        auto m = std::atomic_load(&reference);
        if (m) {
            put(t, "model", var(m->coefficients));
            put(t, "modelName", m->label);
        }
        MemoryOutputStream mem(out, false);
        t.writeToStream(mem);
    }
    void setStateInformation(const void *ptr, int size) override {
        if (!ptr || size <= 0)
            return; // Existing version-one host states use JUCE XML chunks.
        if (auto xml = getXmlFromBinary(ptr, size)) {
            publishKit({});anchorIndex=-1;pinned=false;modelCode=0;
            Processor::setStateInformation(ptr, size);
            setRoute(Layers);
            return;
        }
        if (size > 96 * 1024 * 1024)
            return;
        Tree t = Tree::readFromData(ptr, (size_t)size);
        if (!t.hasType("Studio2"))
            return;
        if (auto *data = t["legacy"].getBinaryData())
            Processor::setStateInformation(data->getData(), (int)data->getSize());
        for (size_t i = 0; i < controls.size(); ++i)
            value((int)i, (float)val(t, Identifier(defs[i].id), defs[i].def));
        seed = (uint32_t)(int64)t["seed"];
        modelCode = (uint64_t)(int64)t["harmonicModel"];
        {
            ScopedLock g(mutex);
            selectedGroup = str(t, "group", "Hardgroove");
            donors = str(t, "credits");
            waveID.clear();
        }
        const int selected=int(val(t,"anchorIndex",-1));
        anchorIndex=-1;pinned=false;freeMode=val(t,"freeMode",selected==-1);
        publishKit({});
        if(selected>=0 && selected<int(profiles.size())) {
            generateBank(selectedGroup,seed.load(),selected,false);
            pinned=(bool)t["pinned"];
        } else if(selected==-2) {
            const auto imported=t.getProperty("spectralImport");
            if(auto* bytes=imported.getBinaryData()){
                auto source=spectrum::unpack(*bytes);
                if(source){
                    {ScopedLock lock(mutex);importedModel=*bytes;importedSpectrum=source;importedTune=val(t,"spectralTune",50);}
                    anchorIndex=-2;pinned=true;installSpectral(*source,*source,importedTune,seed,false);
                }
            }
        }
        for (int i = 0; i < 8; i++) {
            slotsMap[i] = index(str(t, "assign" + String(i)));
            cc[i] = jlimit(-1, 127, (int)val(t, "cc" + String(i), 16 + i));
        }
        const auto model = t.getProperty("model");
        std::shared_ptr<Material> m;
        if (auto *b = model.getBinaryData())
            m = Material::decode(*b, str(t, "modelName", "Referencia"));
        swapAsset(reference, m);
        auto id = str(t, "wav");
        if (id.isNotEmpty())
            auditionBank(id, false, false);
        else
            swapAsset(original, {});
        importOriginal.reset();
        if(anchorIndex==-2 && (bool)t["sameReference"])importOriginal=m;
        setRoute((int)val(t, "route", Synth));
        fire = false;
    }
    AudioProcessorEditor *createEditor() override;
};
} // namespace pk
