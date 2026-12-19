#pragma once
#include "Processor.h"
class SnareSkin final: public juce::LookAndFeel_V4
{
public:
    SnareSkin();
    void drawRotarySlider(juce::Graphics &, int, int, int, int, float, float, float, juce::Slider &) override;
    void drawButtonBackground(juce::Graphics &, juce::Button &, const juce::Colour &, bool, bool) override;
};
class SnareEditor final: public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SnareEditor(SnareProcessor &);
    ~SnareEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
private:
    enum class FileAction { wav, save, load };
    SnareProcessor &processor;
    SnareSkin skin;
    juce::ComboBox presets;
    juce::TextButton previous{"<"}, next{">"}, hit{"ESCUCHAR"}, wave{"EXPORTAR WAV"}, variation{"VARIAR"}, open{"ABRIR"}, save{"GUARDAR"};
    std::array<juce::Slider, snare::Count> sliders;
    std::array<std::unique_ptr<SnareProcessor::State::SliderAttachment>, snare::Count> attachments;
    std::array<juce::Rectangle<int>, 4> panels;
    juce::Rectangle<int> scope;
    juce::TooltipWindow tips{this, 600};
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float, 384> pos{}, neg{};
    juce::String status;
    int duration = 0;
    double sampleRate = 0;
    bool plotted = false;
    snare::Patch observed{};
    void timerCallback() override;
    void plot();
    void fileAction(FileAction);
    void runFile(FileAction, const juce::File &, const snare::Patch &, int, int);
    void message(const juce::String &);
    void choosePreset(int);
};
