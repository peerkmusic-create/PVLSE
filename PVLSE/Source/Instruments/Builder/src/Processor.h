#pragma once
#include <deque>
#include "Render.h"
#include <atomic>
#include <mutex>
#include <thread>
namespace pk {
struct Set {
    std::shared_ptr<Shot> root;
    std::array<std::shared_ptr<Shot>, 12> notes{};
    Tree state;
    BlendSpec spec;
    uint64_t revision = 0;
};
class Processor : public AudioProcessor, private Thread {
  public:
    Bank bank;
    Tree state;
    CriticalSection mutex;
    WaitableEvent wake;
    std::atomic<uint64_t> revision{1};
    std::atomic<bool> preview{false}, loop{false};
    std::atomic<float> peak{0}, tempo{140};
    std::atomic<double> hostRate{48000};
    static constexpr int macroCount = 7;
    std::array<AudioParameterFloat *, macroCount> macros{};
    using Macro = std::array<float, macroCount>;
    Macro liveMacros{};
    Macro readMacros() const {
        Macro v{};
        for (int i = 0; i < macroCount; i++)
            v[i] = macros[i]->get();
        return v;
    }
    static void automation(Tree t, const Macro &v) {
        auto b = blend(t);
        put(b, "dry", val(b, "dry") + v[0]);
        put(b, "wet", val(b, "wet", -4) + v[1]);
        for (auto c : chains(t)) {
            put(c, "tone", jlimit(0., 1., val(c, "tone", .42) + v[2]));
            put(c, "drive", jlimit(0., 1., val(c, "drive", .20) + v[3]));
            put(c, "space", jlimit(0., 1., val(c, "space", .36) + v[4]));
        }
        put(b, "phase", val(b, "phase") + v[5]);
        for (auto k : {"low", "mid", "high"})
            put(b, k, val(b, k) * std::exp2(v[6]));
    }
    static void automation(BlendSpec &b, const Macro &v) {
        b.dry *= amp(v[0]);
        b.wet *= amp(v[1]);
        for (auto &c : b.c) {
            c.colour = jlimit(0.f, 1.f, c.colour + v[2]);
            c.drive = jlimit(0.f, 1.f, c.drive + v[3]);
            c.space = jlimit(0.f, 1.f, c.space + v[4]);
        }
        b.phase += v[5];
        for (auto &x : b.duck)
            x *= std::exp2(v[6]);
    }
    AudioParameterFloat *trim = nullptr;
    std::atomic<bool> acquiredTempo{false};
    std::atomic<bool> legacyAudio{true};
    bool fx = false;
    std::shared_ptr<Set> published;
    std::deque<Tree> undoStack, redoStack;
    String status;
    std::atomic<int> progress{0};
    std::atomic<bool> editorOpen{false};
    Processor(bool useFX, bool legacy=true)
        : AudioProcessor(useFX ? BusesProperties()
                                     .withInput("Input", AudioChannelSet::stereo(), true)
                                     .withOutput("Output", AudioChannelSet::stereo(), true)
                               : BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)),
          Thread("Peerk sample render"), fx(useFX) {
        addParameter(trim = new AudioParameterFloat(ParameterID("outputTrim", 1), "Output Trim",
                                                    NormalisableRange<float>(-36, 6, .1f), 0.f));
        const char *ids[macroCount] = {"punchTrim",   "rumbleTrim",  "toneOffset", "driveOffset",
                                       "spaceOffset", "phaseOffset", "duckTime"};
        const char *names[macroCount] = {"Punch Trim",   "Rumble Trim",  "Rumble Tone", "Rumble Drive",
                                         "Rumble Space", "Rumble Phase", "Duck Time"};
        float limits[macroCount] = {24, 24, 1, 1, 1, 180, 2};
        for (int i = 0; i < macroCount; i++)
            addParameter(macros[i] = new AudioParameterFloat(
                             ParameterID(ids[i], 1), names[i],
                             NormalisableRange<float>(-limits[i], limits[i], limits[i] / 1000), 0.f));
        legacyAudio=legacy;
        bank.load(bankDir());
        loadUserIndex();
        state = initial();
        reroll(state, bank, 140);
        if (fx)
            put(blend(state), "wet", -3.);
        startThread();
    }
    ~Processor() override {
        signalThreadShouldExit();
        wake.signal();
        stopThread(-1);
    }
    String getProgramNameInternal() const {
        return fx ? "Peerk Rumble FX" : "Peerk Kick Builder";
    }
    const String getName() const override {
        return getProgramNameInternal();
    }
    bool acceptsMidi() const override {
        return !fx;
    }
    bool producesMidi() const override {
        return false;
    }
    bool isMidiEffect() const override {
        return false;
    }
    double getTailLengthSeconds() const override {
        return fx ? 3. : 12.;
    }
    int getNumPrograms() override {
        return 1;
    }
    int getCurrentProgram() override {
        return 0;
    }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override {
        return "Current";
    }
    void changeProgramName(int, const String &) override {}
    bool isBusesLayoutSupported(const BusesLayout &l) const override {
        auto o = l.getMainOutputChannelSet();
        return (o == AudioChannelSet::stereo() || o == AudioChannelSet::mono()) &&
               (!fx || l.getMainInputChannelSet() == o);
    }
    void getStateInformation(MemoryBlock &b) override {
        auto t = copy();
        put(t, "automationTrim", trim->get());
        for (int i = 0; i < macroCount; i++)
            put(t, "macro" + String(i), macros[i]->get());
        if (auto x = t.createXml())
            copyXmlToBinary(*x, b);
    }
    void setStateInformation(const void *d, int n) override {
        if (auto x = getXmlFromBinary(d, n)) {
            auto t = Tree::fromXml(*x);
            if (valid(t)) {
                *trim = (float)val(t, "automationTrim");
                for (int i = 0; i < macroCount; i++)
                    *macros[i] = (float)val(t, "macro" + String(i));
                restore(t, false);
            }
        }
    }
    bool hasEditor() const override {
        return true;
    }
    AudioProcessorEditor *createEditor() override;
    Tree copy() {
        const ScopedLock g(mutex);
        return state.createCopy();
    }
    static bool valid(Tree t) {
        return t.hasType("PeerkKickBuilder") && slots(t).getNumChildren() == 12 &&
               chains(t).getNumChildren() == 3 && rack(t).isValid() && blend(t).isValid() &&
               val(t, "style") >= 0 && val(t, "style") < styles.size();
    }
    void touch() {
        revision.fetch_add(1);
        wake.signal();
    }
    void history() {
        undoStack.push_back(state.createCopy());
        while (undoStack.size() > (size_t)jlimit(25, 100, (int)val(state, "history", 50)))
            undoStack.pop_front();
        redoStack.clear();
    }
    template <class F> void edit(F f, bool remember = true) {
        const ScopedLock g(mutex);
        if (remember)
            history();
        f(state);
        touch();
    }
    void restore(Tree t, bool keepLocks) {
        if (!valid(t))
            return;
        edit([&](Tree) {
            auto previous = state;
            state = t.createCopy();
            bank.refreshSampleLabels(state);
            if (keepLocks)
                for (auto k : {"chains", "blend", "rack"})
                    if (val(previous.getChildWithName(k), "lock")) {
                        state.removeChild(state.getChildWithName(k), nullptr);
                        state.addChild(previous.getChildWithName(k).createCopy(), -1, nullptr);
                    }
        });
    }
    void back(bool redo) {
        const ScopedLock g(mutex);
        auto &a = redo ? redoStack : undoStack;
        auto &b = redo ? undoStack : redoStack;
        if (a.empty())
            return;
        b.push_back(state.createCopy());
        state = a.back();
        a.pop_back();
        touch();
    }
    int newSeed() {
        return Random::getSystemRandom().nextInt() & 0x7fffffff;
    }
    void random(int only = -1, bool fill = false) {
        edit([&](Tree t) { reroll(t, bank, newSeed(), only, fill); });
    }
    void prepareToPlay(double sr, int) override {
        hostRate = sr;
        auto previous = std::atomic_load(&published);
        if (legacyAudio.load() && (!previous || std::abs(previous->root->sr - sr) > .01)) {
            auto t = copy();
            Bank index;
            {
                const ScopedLock guard(mutex);
                index = bank;
            }
            RenderCache cache;
            auto built = std::make_shared<Set>();
            built->state = t;
            built->revision = revision.load();
            built->spec.read(t);
            automation(t, readMacros());
            built->root = render(t, index, cache, sr, (int)val(t, "root", 41));
            std::atomic_store(&published, built);
        }
        live.prepare(sr);
        liveCfg = 0;
        for (auto &v : voices)
            v = {};
        loopPhase = 0;
        duckMeter = 0;
        lastAttack = -1000000;
        sampleClock = 0;
        lastPeak = 0;
        captureCount = 0;
        captureGoal = 0;
        captureSlot = -1;
        for (auto &b : captures) {
            if (b.used.load() != 2) {
                b.wave.resize((size_t)std::ceil(sr * 2));
                b.used = 0;
            }
        }
        touch();
    }
    void releaseResources() override {
        loop = false;
    }
    void processBlock(AudioBuffer<float> &buffer, MidiBuffer &midi) override {
        ScopedNoDenormals no;
        auto data = std::atomic_load(&published);
        double sr = hostRate.load();
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto bpm = pos->getBpm())
                    if (*bpm >= 30 && *bpm <= 400) {
                        tempo = (float)*bpm;
                        acquiredTempo = true;
                    }
        const int count = buffer.getNumSamples(), nc = buffer.getNumChannels();
        if (nc < 1)
            return;
        auto *L = buffer.getWritePointer(0);
        auto *R = nc > 1 ? buffer.getWritePointer(1) : nullptr;
        float gg = amp(trim->get()), pk = 0;
        if (fx) {
            if (!data)
                return;
            auto macro = readMacros();
            if (liveCfg != data->revision || macro != liveMacros) {
                auto spec = data->spec;
                automation(spec, macro);
                live.configure(spec);
                liveCfg = data->revision;
                liveMacros = macro;
            }
            float bpm = (float)data->root->bpm;
            for (int i = 0; i < count; i++) {
                Stereo input{L[i], R ? R[i] : L[i]};
                float m = std::max(std::abs(input[0]), std::abs(input[1]));
                lastPeak = std::max(m, lastPeak * .998f);
                bool onset = m > .022f && m > duckMeter * 2.15f + .012f &&
                             (sampleClock - lastAttack) > sr * 60 / bpm * .46;
                duckMeter += float((m - duckMeter) * (m > duckMeter ? .018 : .0018));
                if (onset) {
                    lastAttack = sampleClock;
                    live.trigger();
                    if (captureSlot < 0 && editorOpen.load())
                        for (int j = 0; j < 2; j++) {
                            int free = 0;
                            if (!captures[j].wave.empty() &&
                                captures[j].used.compare_exchange_strong(free, -1)) {
                                captureSlot = j;
                                captureCount = 0;
                                captureGoal =
                                    std::min((int)captures[j].wave.size(), (int)std::round(sr * 60 / bpm));
                                break;
                            }
                        }
                }
                if (captureSlot >= 0) {
                    auto &b = captures[captureSlot];
                    b.wave[captureCount++] = input;
                    if (captureCount >= captureGoal) {
                        b.frames = captureCount;
                        b.rate = sr;
                        b.used = 1;
                        captureSlot = -1;
                    }
                }
                auto y = live.tick(input).mix;
                if (data->spec.bypass)
                    y = input;
                L[i] = y[0] * gg;
                if (R)
                    R[i] = y[1] * gg;
                pk = std::max({pk, std::abs(L[i]), R ? std::abs(R[i]) : 0.f});
                ++sampleClock;
            }
        } else {
            buffer.clear();
            if (!data || !data->root)
                return;
            auto start = [&](int note, float vel) {
                Voice *v = &voices[nextVoice++ % voices.size()];
                auto variant = data->notes[note % 12];
                v->clip = variant ? variant : data->root;
                v->p = 0;
                v->v = vel;
                v->active = true;
            };
            if (preview.exchange(false))
                start(data->root->note, 1);
            auto iter = midi.begin(), end = midi.end();
            for (int i = 0; i < count; i++) {
                while (iter != end && (*iter).samplePosition <= i) {
                    auto ev = *iter;
                    auto msg = ev.getMessage();
                    if (msg.isNoteOn())
                        start(msg.getNoteNumber(), msg.getFloatVelocity());
                    if (msg.isAllSoundOff() || msg.isAllNotesOff())
                        for (auto &v : voices)
                            v.active = false;
                    ++iter;
                }
                if (loop.load()) {
                    if (loopPhase <= 0) {
                        start(data->root->note, 1);
                        loopPhase += sr * 60. / data->root->bpm;
                    }
                    --loopPhase;
                } else
                    loopPhase = 0;
                Stereo y{};
                for (auto &v : voices)
                    if (v.active && v.clip) {
                        auto a = at(v.clip->master, v.p);
                        for (int c = 0; c < 2; c++)
                            y[c] += a[c] * v.v;
                        v.p += v.clip->sr / sr;
                        if (v.p >= v.clip->master.size())
                            v.active = false;
                    }
                L[i] = y[0] * gg;
                if (R)
                    R[i] = y[1] * gg;
                pk = std::max({pk, std::abs(L[i]), R ? std::abs(R[i]) : 0.f});
            }
        }
        peak.store(std::max(pk, peak.load() * .92f));
        midi.clear();
    }
    void selectItem(int slot, const Item &item) {
        edit([&](Tree t) {
            auto l = slots(t).getChild(slot);
            assign(l, item);
            put(l, "cropMs", 0.);
        });
    }
    bool importFile(File f, int slot, String role, bool persist = true) {
        if (!f.existsAsFile())
            return false;
        AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> rd(fm.createReaderFor(f));
        if (!rd)
            return false;
        int note = -1;
        double confidence = 0;
        int len = (int)std::min<int64>(rd->lengthInSamples, rd->sampleRate * .28);
        if (len > 128) {
            AudioBuffer<float> a(1, len);
            rd->read(&a, 0, len, 0, true, false);
            int stride = std::max(1, (int)(rd->sampleRate / 4000));
            int start = (int)(rd->sampleRate * .05), best = 0;
            double score = .48;
            for (int lag = (int)rd->sampleRate / 185;
                 lag < rd->sampleRate / 28 && start + lag + stride * 30 < len; lag += stride) {
                double ab = 0, aa = 1e-10, bb = 1e-10;
                for (int k = start; k + lag < len; k += stride) {
                    float x = a.getSample(0, k), y = a.getSample(0, k + lag);
                    ab += x * y;
                    aa += x * x;
                    bb += y * y;
                }
                double c = ab / std::sqrt(aa * bb);
                if (c > score + .014) {
                    score = c;
                    best = lag;
                }
            }
            if (best) {
                note = (int)std::round(69 + 12 * std::log2(rd->sampleRate / best / 440));
                confidence = score;
            }
        }
        Item item{"user-" + String::toHexString(f.getFullPathName().hashCode64()),
                  role,
                  "User",
                  {},
                  f.getFullPathName(),
                  note,
                  (float)confidence};
        {
            const ScopedLock g(mutex);
            bank.add(item);
            if (slot >= 0)
                selectItem(slot, *bank.get(item.id));
        }
        if (persist)
            saveUserIndex();
        return true;
    }
    void saveUserIndex() {
        Tree list("library");
        {
            const ScopedLock g(mutex);
            for (auto &e : bank.items)
                if (e.id.startsWith("user-")) {
                    Tree a("sample");
                    put(a, "id", e.id);
                    put(a, "role", e.role);
                    put(a, "tags", e.tags);
                    put(a, "name", e.name);
                    put(a, "file", e.path);
                    put(a, "note", e.note);
                    put(a, "confidence", e.confidence);
                    list.addChild(a, -1, nullptr);
                }
        }
        saveTree(list, userDir().getChildFile("Library.xml"));
    }
    void loadUserIndex() {
        for (auto a : readTree(userDir().getChildFile("Library.xml")))
            bank.add({str(a, "id"), str(a, "role"), str(a, "tags"), str(a, "name"), str(a, "file"),
                      (int)val(a, "note", -1), (float)val(a, "confidence")});
    }
    void align(int slot, bool phase) {
        auto set = std::atomic_load(&published);
        if (!set || slot == 0 || slot >= 12)
            return;
        auto shot = set->root;
        auto &a = shot->parts[0];
        auto &b = shot->parts[slot];
        if (a.empty() || b.empty())
            return;
        auto t = copy();
        auto l = slots(t).getChild(slot);
        if (val(l, "lock") || val(l, "hand"))
            return;
        double sr = shot->sr, offs = val(l, "offset"), change = 0;
        bool invert = false;
        if (phase) {
            int n = std::min(a.size(), b.size());
            std::vector<float> p(n), q(n);
            float lp = 0, lq = 0, k = coeff(val(t, "phaseHz", 120), sr);
            double E = 0;
            for (int i = 0; i < n; i++) {
                p[i] = damp((a[i][0] + a[i][1]) * .5f, lp, k);
                q[i] = damp((b[i][0] + b[i][1]) * .5f, lq, k);
                E += std::abs(p[i] * q[i]);
            }
            if (E < 1e-4)
                return;
            double best = -1e30;
            int limit = (int)(sr * .003);
            for (int shift = -limit; shift <= limit; shift += 2) {
                double dot = 0;
                for (int i = limit; i < n - limit; i += 3)
                    dot += p[i] * q[i - shift];
                double cost = std::abs(dot) - E * .004 * std::abs(shift) / limit;
                if (cost > best) {
                    best = cost;
                    change = shift * 1000. / sr;
                    invert = dot < 0;
                }
            }
        } else {
            auto edge = [&](const Wave &w, bool last) {
                float peak = 0;
                for (auto s : w)
                    peak = std::max(peak, std::abs(s[0]));
                if (last) {
                    for (int i = (int)w.size() - 1; i >= 0; i--)
                        if (std::abs(w[i][0]) > peak * .1f)
                            return i;
                }
                for (int i = 0; i < (int)w.size(); i++)
                    if (std::abs(w[i][0]) > peak * .09f)
                        return i;
                return 0;
            };
            change = (edge(a, true) - edge(b, false)) * 1000. / sr;
        }
        edit([&](Tree s) {
            auto u = slots(s).getChild(slot);
            put(u, "offset", jlimit(-500., 1500., offs + change));
            if (invert)
                put(u, "flip", !val(u, "flip"));
        });
    }

  private:
    struct Voice {
        std::shared_ptr<Shot> clip;
        double p = 0;
        float v = 0;
        bool active = false;
    };
    std::array<Voice, 16> voices{};
    size_t nextVoice = 0;
    double loopPhase = 0;
    RumbleGraph live;
    uint64_t liveCfg = 0;
    float duckMeter = 0, lastPeak = 0;
    int64_t sampleClock = 0, lastAttack = -1000000;
    struct Capture {
        Wave wave;
        std::atomic<int> used{0};
        int frames = 0;
        double rate = 48000;
    };
    Capture captures[2];
    int captureSlot = -1, captureCount = 0, captureGoal = 0;
    void run() override {
        RenderCache cache;
        uint64_t done = 0;
        float lastBPM = 140;
        Macro prior{};
        Wave capture;
        double capRate = 48000;
        std::vector<std::shared_ptr<Set>> retired;
        while (!threadShouldExit()) {
            if(!legacyAudio.load()) { wake.wait(75); continue; }
            bool captured = false;
            if (fx)
                for (auto &b : captures) {
                    int ready = 1;
                    if (b.used.compare_exchange_strong(ready, 2)) {
                        capture.assign(b.wave.begin(), b.wave.begin() + b.frames);
                        capRate = b.rate;
                        b.used = 0;
                        captured = true;
                    }
                }
            auto req = revision.load();
            float nowBPM = tempo.load();
            auto macro = readMacros();
            if (done == req && !captured && macro == prior && std::abs(nowBPM - lastBPM) < .01f) {
                wake.wait(75);
                continue;
            }
            Tree t;
            Bank local;
            {
                const ScopedLock g(mutex);
                t = state.createCopy();
                local = bank;
            }
            prior = macro;
            lastBPM = nowBPM;
            if (val(t, "follow") && acquiredTempo.load())
                put(t, "bpm", nowBPM);
            double sr = jlimit(8000., 192000., hostRate.load());
            if (fx) {
                rack(t).removeAllChildren(nullptr);
                put(t, "autoGain", 0);
                put(t, "out", 0.);
            }
            if (fx && !capture.empty()) {
                auto ls = slots(t);
                for (auto l : ls)
                    put(l, "id", "");
                auto l = ls.getChild(0);
                put(l, "id", "capture");
                put(l, "file", "@capture");
                put(l, "name", "INPUT");
                put(l, "gain", 0.);
                put(l, "cropMs", 0.);
                put(l, "in", 0.);
                put(l, "out", 0.);
                put(t, "autoGain", 0);
                put(t, "out", 0.);
                cache.files["@capture" + String(sr)] = changeRate(capture, capRate / sr);
                rack(t).removeAllChildren(nullptr);
            }
            auto next = std::make_shared<Set>();
            next->state = t;
            next->spec.read(t);
            automation(t, macro);
            next->revision = req;
            int root = (int)val(t, "root", 41);
            progress = 1;
            next->root = render(t, local, cache, sr, root);
            if (threadShouldExit())
                break;
            if (!fx && val(t, "melodic"))
                for (int i = 0; i < 12 && req == revision.load() && !threadShouldExit(); i++) {
                    if (i == root % 12)
                        next->notes[i] = next->root;
                    else
                        next->notes[i] = render(t, local, cache, sr, (root / 12) * 12 + i, false);
                    progress = i + 2;
                }
            if (req != revision.load() || threadShouldExit())
                continue;
            if (!fx && val(t, "melodic") && val(t, "autoGain")) {
                float common = next->root->gain;
                for (auto &v : next->notes)
                    if (v)
                        common = std::min(common, v->gain);
                calibrate(*next->root, common);
                for (auto &v : next->notes)
                    if (v && v != next->root)
                        calibrate(*v, common);
            }
            if (fx) {
                int latency = next->spec.linear && !next->spec.bypass ? RumbleGraph::H : 0;
                if (getLatencySamples() != latency)
                    setLatencySamples(latency);
            }
            auto old = std::atomic_exchange(&published, next);
            if (old)
                retired.push_back(old);
            retired.erase(std::remove_if(retired.begin(), retired.end(),
                                         [](auto &set) {
                                             if (set.use_count() != 1 || set->root.use_count() > 2)
                                                 return false;
                                             for (auto &n : set->notes)
                                                 if (n && n != set->root && n.use_count() > 1)
                                                     return false;
                                             return true;
                                         }),
                          retired.end());
            done = req;
            progress = 0;
        }
    }
};
} // namespace pk
