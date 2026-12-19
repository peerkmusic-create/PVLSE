#include "../Source/Instruments/Circuit338/Circuit.h"
#include <iostream>
#include <stdexcept>
using namespace juce;
using namespace peerk338;
struct Clock final : AudioPlayHead {
    PositionInfo info;
    Optional<PositionInfo> getPosition() const override { return info; }
};
static void check(bool result, const char *message) {
    if (!result)
        throw std::runtime_error(message);
    std::cout << "OK  " << message << std::endl;
}
static std::array<double, 6> render(Processor &p, Clock &clock, int count, double ppq, double bpm, bool play,
                                    int channel = 0, int key = 36) {
    std::array<double, 6> energy{};
    int done = 0;
    while (done < count) {
        int n = jmin(173, count - done);
        clock.info.setBpm(bpm);
        clock.info.setPpqPosition(ppq + done * bpm / (60 * p.getSampleRate()));
        clock.info.setIsPlaying(play);
        AudioBuffer<float> out(p.getTotalNumOutputChannels(), n);
        MidiBuffer m;
        if (channel && done == 0)
            m.addEvent(MidiMessage::noteOn(channel, key, (uint8)112), 0);
        if (channel && done < 1400 && done + n >= 1400)
            m.addEvent(MidiMessage::noteOff(channel, key), jlimit(0, n - 1, 1400 - done));
        p.processBlock(out, m);
        for (int c = 0; c < out.getNumChannels(); ++c)
            for (int j = 0; j < n; ++j) {
                double x = out.getSample(c, j);
                if (!std::isfinite(x))
                    throw std::runtime_error("nonfinite");
                energy[c] += x * x;
            }
        done += n;
    }
    return energy;
}
int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI gui;
    try {
        Processor p;
        Clock clock;
        p.setPlayHead(&clock);
        auto bus = p.getBusesLayout();
        for (int i = 1; i < 5; ++i)
            bus.outputBuses.getReference(i) = AudioChannelSet::mono();
        check(p.setBusesLayout(bus), "Stereo + four mono auxiliary buses");
        for (double rate : {44100., 48000., 96000.}) {
            p.setRateAndBufferSizeDetails(rate, 173);
            p.prepareToPlay(rate, 173);
            auto en = render(p, clock, (int)rate, 0, 140, true);
            for (double x : en)
                check(x > 0.015, "Pattern signal in mix or device tap");
            render(p, clock, (int)(rate * 0.19), 8, 120, true);
            check(p.head[0].load() <= 2, "Seek restarts on requested bar");
            render(p, clock, 173, 0, 120, false);
        }
        p.change(10, 0, 1);
        for (int d = 1; d <= 4; ++d) {
            p.prepareToPlay(44100, 173);
            p.setRateAndBufferSizeDetails(44100, 173);
            auto en = render(p, clock, 44100, 0, 120, false, d, d == 2 ? 43 : 36);
            check(en[(size_t)d + 1] > 0.05, "MIDI input sounds on requested instrument");
        }
        auto pat = p.pattern(2, 31);
        pat[1] = 7;
        pat[2] = 9;
        pat[3] = 1;
        pat[4] = 1;
        pat[7] = 0;
        p.editPattern(2, 31, pat);
        p.change(2, 3, 111);
        p.change(2, 1, 31);
        p.change(10, 2, 2);
        p.assignBar(2, 4, 31);
        auto rbsFile = p.rbs();
        check(rbsFile.getSize() > 16000, "RBS file serialized");
        MemoryBlock saved;
        p.getStateInformation(saved);
        Processor restored;
        restored.setStateInformation(saved.getData(), (int)saved.getSize());
        check(restored.get(2, 3) == 111 && restored.get(2, 1) == 31 && restored.get(10, 0) == 1 &&
                  restored.get(10, 2) == 2,
              "Automation, MIDI mode and destination restored");
        check(restored.pattern(2, 31) == p.pattern(2, 31) && restored.bar(2, 4) == 31,
              "Notes, slide, accent, pattern length and song event restored");
        check(restored.openRbs(rbsFile), "Open exported RBS");
        check(!restored.openRbs(MemoryBlock("bad", 3)) && restored.get(2, 3) == 111,
              "Invalid RBS leaves current song playable");
        if (argc > 2) {
            File kit = File::getCurrentWorkingDirectory().getChildFile(String::fromUTF8(argv[2]));
            check(restored.selectKit(kit), "Read 46 local AIFF resources without loading executable code");
            MemoryBlock withKit;
            restored.getStateInformation(withKit);
            Processor reloadKit;
            reloadKit.setStateInformation(withKit.getData(), (int)withKit.getSize());
            check(reloadKit.kitName() == "ReBirth local", "Local kit selection reopens from project state");
            check(reloadKit.selectKit(File{}) && reloadKit.kitName() == "Peerk", "Restore factory kit");
        }
        if (argc > 3) {
            File folder = File::getCurrentWorkingDirectory().getChildFile(String::fromUTF8(argv[3]));
            auto songs = folder.findChildFiles(File::findFiles, false, "*.rbs");
            int passed = 0;
            for (auto &song : songs) {
                MemoryBlock content;
                if (song.loadFileAsData(content) && restored.openRbs(content))
                    ++passed;
                else
                    std::cerr << song.getFileName() << std::endl;
            }
            check(songs.size() > 0 && passed == songs.size(), "Read upstream diagnostic RBS songs");
            std::cout << "RBS checked: " << passed << std::endl;
        }
        if (argc > 1) {
            Processor screen;
            std::unique_ptr<AudioProcessorEditor> editor(screen.createEditor());
            auto snap = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.0f);
            File file = File::getCurrentWorkingDirectory().getChildFile(String::fromUTF8(argv[1]));
            file.deleteFile();
            FileOutputStream stream(file);
            check(stream.openedOk() && PNGImageFormat().writeImageToStream(snap, stream),
                  "Editor snapshot written");
        }
        p.setPlayHead(nullptr);
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
    return 0;
}
