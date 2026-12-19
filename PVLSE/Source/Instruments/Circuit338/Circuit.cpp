#include "Circuit.h"
#include <cmath>
namespace peerk338 {
using namespace juce;
AudioProcessor::BusesProperties Processor::buses() {
    BusesProperties b;
    b.addBus(false, "Mix", AudioChannelSet::stereo(), true);
    for (auto name : {"303 A", "303 B", "808", "909"})
        b.addBus(false, name, AudioChannelSet::mono(), false);
    return b;
}
bool Processor::isBusesLayoutSupported(const BusesLayout &l) const {
    if (l.inputBuses.size() != 0 || l.getMainOutputChannelSet() != AudioChannelSet::stereo())
        return false;
    for (int i = 1; i < l.outputBuses.size(); ++i)
        if (!l.outputBuses[i].isDisabled() && l.outputBuses[i] != AudioChannelSet::mono())
            return false;
    return true;
}
void Processor::add(int d, int c, const String &prefix, const String &label, int lo, int hi, int def) {
    auto id = "pc338_" + String(d) + "_" + String(c);
    auto *v = new AudioParameterInt(ParameterID(id, 1), prefix + " " + label, lo, hi, jlimit(lo, hi, def));
    addParameter(v);
    params.push_back({d, c, label, v, def});
}
Processor::Processor() : AudioProcessor(buses()), engine(pc338_open(nullptr, 0), &pc338_close) {
    auto control = [&](int d, int c, const String &group, const String &name, int hi = 127, int lo = 0) {
        add(d, c, group, name, lo, hi, engine ? pc338_get(engine.get(), (uint8)d, (uint8)c) : lo);
    };
    for (int d = 1; d <= 4; ++d) {
        const String group = d == 1 ? "303 A" : d == 2 ? "303 B" : d == 3 ? "808" : "909";
        control(d, 0, group, "On", 1);
        control(d, 1, group, "Pattern", 31);
        StringArray names;
        if (d <= 2)
            names = {"Tune", "Cutoff", "Resonance", "Env mod", "Decay", "Accent", "Wave"};
        if (d == 3)
            names = {"Accent",   "BD level",  "BD tone",   "BD decay",  "SD level", "SD tone",   "SD snappy",
                     "LT level", "LT tune",   "LT select", "MT level",  "MT tune",  "MT select", "HT level",
                     "HT tune",  "HT select", "RS level",  "RS select", "CP level", "CP select", "CB level",
                     "CY level", "CY tone",   "CY decay",  "OH level",  "OH decay", "CH level"};
        if (d == 4)
            names = {"Accent",     "BD level",   "BD tune",   "BD attack", "BD decay", "SD level",
                     "SD tune",    "SD tone",    "SD snappy", "LT level",  "LT tune",  "LT decay",
                     "MT level",   "MT tune",    "MT decay",  "HT level",  "HT tune",  "HT decay",
                     "HH level",   "RS level",   "CP level",  "CH decay",  "OH decay", "Crash level",
                     "Crash tune", "Ride level", "Ride tune", "Flam"};
        for (int i = 0; i < names.size(); ++i)
            control(d, i + 2, group, names[i], names[i] == "Wave" || names[i].endsWith("select") ? 1 : 127);
    }
    control(0, 0, "Mix", "Master");
    control(0, 1, "Mix", "Comp route", 5);
    control(0, 2, "Mix", "PCF route", 4);
    for (int i = 0; i < 4; ++i) {
        String group = StringArray{"303 A", "303 B", "808", "909"}[i];
        StringArray names = {"On", "Level", "Pan", "Delay send", "Dist insert"};
        for (int j = 0; j < 5; ++j)
            control(0, 5 + i * 6 + j, group + " mix", names[j], j == 0 || j == 4 ? 1 : 127);
    }
    StringArray groups = {"Delay", "Distortion", "PCF", "Compressor"};
    std::array<StringArray, 4> names = {
        StringArray{"On", "Steps", "Straight", "Feedback", "Pan"}, StringArray{"On", "Drive", "Shape"},
        StringArray{"On", "Cutoff", "Resonance", "Depth", "Pattern", "Decay", "Low pass"},
        StringArray{"On", "Amount", "Threshold"}};
    for (int d = 5; d <= 8; ++d)
        for (int c = 0; c < names[d - 5].size(); ++c) {
            int hi = (c == 0 || (d == 5 && c == 2) || (d == 7 && c == 6)) ? 1 : 127;
            if (d == 5 && c == 1)
                hi = 32;
            if (d == 7 && c == 4)
                hi = 54;
            control(d, c, groups[d - 5], names[d - 5][c], hi, d == 5 && c == 1 ? 1 : 0);
        }
    control(9, 0, "Clock", "Shuffle");
    control(9, 1, "Engine", "Vintage", 1);
    control(9, 2, "Clock", "Song", 1);
    add(10, 2, "MIDI", "Target", 0, 4, 0);
    add(10, 0, "Clock", "MIDI notes", 0, 1, 0);
    add(10, 1, "Clock", "Preview BPM", 30, 300, 140);
    clearClock();
}
Parameter *Processor::find(int d, int c) {
    for (auto &p : params)
        if (p.device == d && p.control == c)
            return &p;
    return nullptr;
}
int Processor::get(int d, int c) const {
    for (auto &p : params)
        if (p.device == d && p.control == c)
            return p.value->get();
    return 0;
}
void Processor::change(int d, int c, int v) {
    if (auto *p = find(d, c)) {
        auto &a = *p->value;
        a.beginChangeGesture();
        a.setValueNotifyingHost(a.convertTo0to1((float)v));
        a.endChangeGesture();
    }
}
void Processor::update() {
    for (auto &p : params) {
        const int v = p.value->get();
        if (v == p.last)
            continue;
        p.last = v;
        if (p.device < 10)
            pc338_set(engine.get(), (uint8)p.device, (uint8)p.control, (uint8)v);
        else if (p.control == 1)
            pc338_write_tempo(engine.get(), v);
    }
}
Pattern Processor::pattern(int d, int k) {
    Pattern a{};
    const ScopedLock guard(getCallbackLock());
    if (engine)
        pc338_pattern(engine.get(), (uint8)d, (uint8)k, a.data(), false);
    return a;
}
void Processor::editPattern(int d, int k, Pattern a) {
    {
        const ScopedLock guard(getCallbackLock());
        if (engine)
            pc338_pattern(engine.get(), (uint8)d, (uint8)k, a.data(), true);
    }
    ++revision;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}
MemoryBlock Processor::rbs() {
    const ScopedLock guard(getCallbackLock());
    if (!engine)
        return {};
    update();
    size_t n = 0;
    auto *raw = pc338_save(engine.get(), &n);
    MemoryBlock b;
    if (raw) {
        b.append(raw, n);
        pc338_free(raw, n);
    }
    return b;
}
bool Processor::openRbs(const MemoryBlock &b) {
    if (b.getSize() == 0 || b.getSize() > 16 * 1024 * 1024)
        return false;
    Handle replacement(pc338_open(b.getData(), b.getSize()), &pc338_close);
    if (!replacement)
        return false;
    {
        const ScopedLock guard(getCallbackLock());
        if (localKit)
            pc338_apply_kit(replacement.get(), localKit.get());
        engine.swap(replacement);
        for (auto &p : params) {
            if (p.device == 10 && p.control != 1)
                continue;
            int v = p.device == 10 ? roundToInt(pc338_tempo(engine.get()))
                                   : pc338_get(engine.get(), (uint8)p.device, (uint8)p.control);
            p.value->setValueNotifyingHost(p.value->convertTo0to1((float)v));
            p.last = p.value->get();
        }
        clearClock();
    }
    ++revision;
    return true;
}
File Processor::kitPreference() {
    return File::getSpecialLocation(File::userApplicationDataDirectory)
        .getChildFile("Peerk")
        .getChildFile("Circuit338")
        .getChildFile("kit-path.txt");
}
String Processor::kitName() const {
    const ScopedLock guard(getCallbackLock());
    return localKit ? "ReBirth local" : wantedLocalKit ? "Peerk / falta kit local" : "Peerk";
}
bool Processor::selectKit(const File &file) {
    decltype(localKit) next(nullptr, &pc338_drop_kit);
    if (file != File{}) {
        MemoryBlock b;
        if (!file.hasFileExtension("dll") || file.getSize() <= 0 || file.getSize() > 32 * 1024 * 1024 ||
            !file.loadFileAsData(b))
            return false;
        next.reset(pc338_read_kit(b.getData(), b.getSize()));
        if (!next)
            return false;
    }
    {
        const ScopedLock guard(getCallbackLock());
        if (!engine)
            return false;
        pc338_apply_kit(engine.get(), next.get());
        localKit.swap(next);
        wantedLocalKit = localKit != nullptr;
    }
    if (file != File{}) {
        auto dest = kitPreference();
        if (dest.loadFileAsString() != file.getFullPathName()) {
            dest.getParentDirectory().createDirectory();
            dest.replaceWithText(file.getFullPathName());
        }
    }
    ++revision;
    return true;
}
int Processor::bar(int d, int b) {
    const ScopedLock guard(getCallbackLock());
    return engine ? pc338_bar(engine.get(), d, b) : -1;
}
void Processor::assignBar(int d, int b, int pat) {
    MemoryBlock document;
    {
        const ScopedLock guard(getCallbackLock());
        if (!engine)
            return;
        pc338_assign(engine.get(), d, b, pat);
        document = rbs();
    }
    if (openRbs(document))
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}
void Processor::getStateInformation(MemoryBlock &out) {
    const ScopedLock guard(getCallbackLock());
    auto b = rbs();
    MemoryOutputStream stream(out, false);
    stream.writeInt(0x50433338);
    stream.writeInt(3);
    stream.writeInt(wantedLocalKit ? 1 : 0);
    stream.writeInt(get(10, 2));
    stream.writeInt(get(10, 0));
    stream.writeInt((int)b.getSize());
    stream.write(b.getData(), b.getSize());
}
void Processor::setStateInformation(const void *data, int bytes) {
    if (!data || bytes < 16)
        return;
    MemoryInputStream stream(data, (size_t)bytes, false);
    if (stream.readInt() != 0x50433338 || stream.readInt() != 3 || bytes < 24)
        return;
    bool wantsKit = stream.readInt() != 0;
    int target = stream.readInt();
    int notes = stream.readInt(), size = stream.readInt();
    if (size <= 0 || size != bytes - 24)
        return;
    if (openRbs(MemoryBlock(static_cast<const char *>(data) + 24, (size_t)size))) {
        selectKit(File{});
        if (wantsKit) {
            auto name = kitPreference().loadFileAsString().trim();
            if (name.isEmpty() || !selectKit(File(name)))
                wantedLocalKit = true;
        }
        for (auto [c, v] : std::array<std::pair<int, int>, 2>{{{0, notes != 0}, {2, jlimit(0, 4, target)}}}) {
            auto *a = find(10, c)->value;
            a->setValueNotifyingHost(a->convertTo0to1((float)v));
        }
    }
}
void Processor::clearClock() {
    phase = 0;
    cursor = 64;
    historyIndex = 0;
    for (auto &f : history)
        f.fill(0);
    expected = 0;
    previewBeat = 0;
    wasRunning = false;
    wasNotes = false;
    wasPreview = false;
}
void Processor::reset() {
    if (engine) {
        pc338_panic(engine.get());
        pc338_clock(engine.get(), 140, 0, false, true, false);
    }
    clearClock();
}
void Processor::prepareToPlay(double hostRate, int) {
    rate = jlimit(8000.0, 384000.0, hostRate);
    ratio = 44100.0 / rate;
    const double cut = 0.94 * std::min(1.0, rate / 44100.0);
    for (int p = 0; p < phases; ++p) {
        double sum = 0;
        for (int i = 0; i < taps; ++i) {
            const double x = i - (taps / 2 - 1) + (double)p / phases;
            const double sinc = std::abs(x) < 1.e-9 ? cut
                                                    : std::sin(MathConstants<double>::pi * x * cut) /
                                                          (MathConstants<double>::pi * x);
            const double w = 0.42 - 0.5 * std::cos(MathConstants<double>::twoPi * i / (taps - 1)) +
                             0.08 * std::cos(2 * MathConstants<double>::twoPi * i / (taps - 1));
            kernel[p][i] = (float)(sinc * w);
            sum += kernel[p][i];
        }
        for (auto &v : kernel[p])
            v /= (float)sum;
    }
    setLatencySamples(rate == 44100 ? 0 : roundToInt((taps / 2) * rate / 44100.0));
    reset();
}
void Processor::nextFrame(std::array<float, 6> &out) {
    auto take = [&]() -> const std::array<float, 6> & {
        if (cursor >= 64) {
            pc338_block(engine.get(), block[0].data());
            cursor = 0;
        }
        return block[(size_t)cursor++];
    };
    if (rate == 44100) {
        out = take();
        return;
    }
    phase += ratio;
    while (phase >= 1.0) {
        historyIndex = (historyIndex + 1) % taps;
        history[historyIndex] = take();
        phase -= 1;
    }
    out.fill(0);
    const auto &k = kernel[jlimit(0, phases - 1, (int)(phase * phases))];
    for (int i = 0; i < taps; ++i) {
        const auto &f = history[(historyIndex - i + taps) % taps];
        for (int c = 0; c < 6; ++c)
            out[c] += k[i] * f[c];
    }
}
void Processor::midi(const MidiMessage &msg) {
    int d = msg.getChannel();
    if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
        pc338_panic(engine.get());
        return;
    }
    if (d == 10)
        d = 4;
    if (int target = get(10, 2))
        d = target;
    if (d < 1 || d > 4)
        return;
    if (msg.isNoteOnOrOff())
        pc338_note(engine.get(), (uint8)d, (uint8)msg.getNoteNumber(),
                   msg.isNoteOn() ? msg.getVelocity() : 0);
}
void Processor::processBlock(AudioBuffer<float> &audio, MidiBuffer &events) {
    ScopedNoDenormals noDenormals;
    audio.clear();
    if (!engine) {
        events.clear();
        return;
    }
    update();
    auto pos = getPlayHead() ? getPlayHead()->getPosition() : Optional<AudioPlayHead::PositionInfo>{};
    bool host = pos && pos->getIsPlaying();
    bool local = !host && preview.load();
    bool play = host || local;
    bool notes = get(10, 0) != 0;
    double tempo =
        local ? get(10, 1) : (pos ? pos->getBpm().orFallback((double)get(10, 1)) : (double)get(10, 1));
    tempo = jlimit(10.0, 999.0, tempo);
    double ppq = host && pos ? pos->getPpqPosition().orFallback(expected) : local ? previewBeat : 0;
    bool seek = (play != wasRunning) || (notes != wasNotes) || (local != wasPreview) ||
                (host && std::abs(expected - ppq) > std::max(0.001, tempo / (30 * rate)));
    if (seek) {
        pc338_panic(engine.get());
        cursor = 64;
        phase = 0;
        for (auto &f : history)
            f.fill(0);
    }
    pc338_clock(engine.get(), tempo, ppq, play, seek, notes);
    if (host)
        preview.store(false);
    double duration = audio.getNumSamples() * tempo / (60.0 * rate);
    expected = ppq + duration;
    previewBeat = local ? expected : 0;
    wasRunning = play;
    wasNotes = notes;
    wasPreview = local;
    running.store(play);
    auto event = events.cbegin();
    float maxSample = 0;
    std::array<int, 4> aux{};
    aux.fill(-1);
    for (int c = 0; c < 4; ++c) {
        auto *b = getBus(false, c + 1);
        if (b && b->isEnabled())
            aux[c] = getChannelIndexInProcessBlockBuffer(false, c + 1, 0);
    }
    for (int i = 0; i < audio.getNumSamples(); ++i) {
        while (event != events.cend() && (*event).samplePosition <= i) {
            auto m = (*event).getMessage();
            if (notes)
                midi(m);
            ++event;
        }
        std::array<float, 6> f;
        nextFrame(f);
        for (int c = 0; c < jmin(2, audio.getNumChannels()); ++c)
            audio.setSample(c, i, f[c]);
        for (int c = 0; c < 4; ++c)
            if (aux[c] >= 0 && aux[c] < audio.getNumChannels())
                audio.setSample(aux[c], i, f[c + 2]);
        maxSample = jmax(maxSample, std::abs(f[0]), std::abs(f[1]));
    }
    events.clear();
    peak.store(std::max(maxSample, peak.load() * 0.88f));
    for (int d = 1; d <= 4; ++d) {
        head[d - 1].store(pc338_step(engine.get(), (uint8)d));
        activePattern[d - 1].store(pc338_active(engine.get(), (uint8)d));
    }
}
} // namespace peerk338
#include "Panel.h"
std::unique_ptr<juce::AudioProcessor> makeCircuit338() { return std::make_unique<peerk338::Processor>(); }
