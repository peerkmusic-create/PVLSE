#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace peerk338 {
struct Engine;
extern "C" {
Engine *pc338_open(const void *, size_t);
void pc338_close(Engine *);
void *pc338_read_kit(const void *, size_t);
void pc338_drop_kit(void *);
void pc338_apply_kit(Engine *, const void *);
unsigned char *pc338_save(const Engine *, size_t *);
void pc338_free(unsigned char *, size_t);
int pc338_get(Engine *, unsigned char, unsigned char);
void pc338_set(Engine *, unsigned char, unsigned char, unsigned char);
void pc338_pattern(Engine *, unsigned char, unsigned char, unsigned char *, bool);
void pc338_clock(Engine *, double, double, bool, bool, bool);
void pc338_note(Engine *, unsigned char, unsigned char, unsigned char);
void pc338_panic(Engine *);
void pc338_block(Engine *, float *);
int pc338_active(const Engine *, unsigned char);
int pc338_step(const Engine *, unsigned char);
double pc338_tempo(const Engine *);
void pc338_write_tempo(Engine *, double);
int pc338_bar(const Engine *, int, int);
void pc338_assign(Engine *, int, int, int);
}
struct Parameter {
    int device, control;
    juce::String label;
    juce::AudioParameterInt *value;
    int last;
};
using Pattern = std::array<unsigned char, 194>;
class Processor final : public juce::AudioProcessor {
  public:
    Processor();
    const juce::String getName() const override { return "Peerk Circuit 338"; }
    void prepareToPlay(double, int) override;
    void releaseResources() override {}
    void reset() override;
    void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
    bool isBusesLayoutSupported(const BusesLayout &) const override;
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor *createEditor() override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String &) override {}
    void getStateInformation(juce::MemoryBlock &) override;
    void setStateInformation(const void *, int) override;
    int get(int, int) const;
    void change(int, int, int);
    Parameter *find(int, int);
    Pattern pattern(int, int);
    void editPattern(int, int, Pattern);
    bool openRbs(const juce::MemoryBlock &);
    juce::MemoryBlock rbs();
    int bar(int, int);
    bool selectKit(const juce::File &);
    juce::String kitName() const;
    void assignBar(int, int, int);
    std::vector<Parameter> params;
    std::array<std::atomic<int>, 4> head{}, activePattern{};
    std::atomic<bool> preview{false}, running{false};
    std::atomic<unsigned> revision{0};
    std::atomic<float> peak{0};

  private:
    using Handle = std::unique_ptr<Engine, decltype(&pc338_close)>;
    Handle engine{nullptr, &pc338_close};
    std::unique_ptr<void, decltype(&pc338_drop_kit)> localKit{nullptr, &pc338_drop_kit};
    bool wantedLocalKit = false;
    static juce::File kitPreference();
    static BusesProperties buses();
    void add(int, int, const juce::String &, const juce::String &, int, int, int);
    void update();
    void clearClock();
    void nextFrame(std::array<float, 6> &);
    void midi(const juce::MidiMessage &);
    double rate = 44100, ratio = 1, phase = 0, expected = 0, previewBeat = 0;
    bool wasRunning = false, wasNotes = false, wasPreview = false;
    static constexpr int taps = 24, phases = 256;
    int cursor = 64, historyIndex = 0;
    std::array<std::array<float, 6>, 64> block{};
    std::array<std::array<float, 6>, taps> history{};
    std::array<std::array<float, taps>, phases> kernel{};
};
} // namespace peerk338
