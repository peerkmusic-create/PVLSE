#pragma once
#include "Engine.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <mutex>
#include <optional>

struct MidiExtractSession {
    juce::String path;
    double seconds{}, sourceStart{}, sourceLength{};
    extract::Mode mode=extract::Mode::chords;
    float sensitivity=.5f;
    std::vector<float> peaks;
    extract::Notes raw, edited;
};
class ExtractProcessor final : public juce::AudioProcessor, private juce::Thread, private juce::AsyncUpdater {
public:
    ExtractProcessor();
    ~ExtractProcessor() override;
    const juce::String getName() const override { return "Peerk MIDI Extract"; }
    void prepareToPlay(double,int) override {}
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int,const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*,int) override;

    std::atomic<bool> follow{true};
    std::atomic<double> manual{130.},hostTempo{0.};
    std::atomic<int> grid{16};
    double bpm() const;
    juce::String status() const;
    float progress() const { return done.load(); } // -1 when idle
    uint64_t revision() const { return version.load(); }
    MidiExtractSession snapshot(uint64_t& revision) const;
    bool edit(uint64_t expected, const extract::Notes&, uint64_t& newVersion);
    void analyse(juce::File,extract::Mode,float,double sourceStart=0,double sourceLength=0);
    void changed();

private:
    struct Request {juce::File file;extract::Mode mode;float sensitivity;uint64_t id;double start,length;};
    void handleAsyncUpdate() override { changed(); }
    void run() override;
    void processFile(const Request&);
    mutable std::mutex guard;
    MidiExtractSession doc;
    std::optional<Request> next;
    juce::String message;
    std::atomic<uint64_t> generation{0},version{1};
    std::atomic<float> done{-1};
};
