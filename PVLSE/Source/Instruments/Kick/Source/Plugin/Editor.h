#pragma once
#include "Processor.h"
#include "Knob.h"
#include "UiText.h"
#include <complex>
#include <future>
struct PeerkLook : juce::LookAndFeel_V4
{
    juce::Typeface::Ptr typeface;
    juce::Typeface::Ptr getTypefaceForFont(const juce::Font &) override
    {
        return typeface;
    }
    bool spanish = true, light = false, metal = false;
    peerkui::Palette colours = peerkui::palette(false);
    void updateTheme(bool);
    PeerkLook();
    juce::Font getTextButtonFont(juce::TextButton&,int h) override { return juce::Font(typeface).withHeight(juce::jmin(13.f,float(h)*.48f)); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(typeface).withHeight(13.f); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;

    void drawTabButton(juce::TabBarButton&,juce::Graphics&,bool,bool) override;
    int getTabButtonBestWidth(juce::TabBarButton&,int) override;
    void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&) override;
    void drawRotarySlider(juce::Graphics &, int, int, int, int, float, float, float,
                          juce::Slider &) override;
    juce::Slider::SliderLayout getSliderLayout(juce::Slider &) override;
};
struct ParameterControl : juce::Component
{
    juce::Label label, noteLabel;
    bool spanishNote = true;
    void refreshPitch();
    PrecisionSlider knob;
    juce::ComboBox choice;
    juce::ToggleButton toggle;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choiceLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleLink;
    std::string id;
    std::set<std::string> &locks;
    ParameterControl(PeerkProcessor &, const std::string &, std::set<std::string> &);
    ~ParameterControl() override { knob.gesture.reset(); }
    void refresh(bool spanish);
    void resized() override;
    void mouseDown(const juce::MouseEvent &) override;
};
class EnvelopeView : public juce::Component
{
    PeerkProcessor &p;
    int selected = -1;
    std::vector<std::string> gestures;
    void finishGesture();

  public:
    int mode = 0, selectedBand = 0;
    std::function<void(int)> onBandSelected;
    double zoomX = 1, zoomY = 1;
    std::vector<std::array<float, 2>> wave;
    std::array<float, 1024> spectrum{};
    explicit EnvelopeView(PeerkProcessor &proc) : p(proc) { spectrum.fill(-90.f); }
    ~EnvelopeView() override { finishGesture(); }
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
};
struct SecondaryTabs : juce::TabbedButtonBar
{
    std::function<void()> onChange;
    SecondaryTabs() : TabbedButtonBar(juce::TabbedButtonBar::TabsAtTop) {}
    void addItemList(const juce::StringArray &names, int)
    {
        for (auto &name : names)
            addTab(name, juce::Colour(0xff20242a), -1);
    }
    void setSelectedId(int id)
    {
        setCurrentTabIndex(id - 1);
    }
    int getSelectedId() const
    {
        return getCurrentTabIndex() + 1;
    }
    void currentTabChanged(int, const juce::String &) override
    {
        if (onChange)
            onChange();
    }
};
class PresetNameDialog : public juce::Component
{
    bool spanish;
  public:
    juce::TextEditor name;
    juce::TextButton confirm, cancel;
    PresetNameDialog(bool, const juce::String&);
    void paint(juce::Graphics&) override;
    void resized() override;
};
class PeerkEditor : public juce::AudioProcessorEditor,
                    private juce::Timer,
                    public juce::FileDragAndDropTarget
{
    PeerkProcessor &p;
    PeerkLook look;
    std::set<std::string> locked;
    EnvelopeView envelope;
    std::vector<std::unique_ptr<ParameterControl>> shape, compress, drive, secondary, master;
    juce::TextButton amp{"AMPLITUDE"}, pitch{"PITCH"}, eq{"EQ"}, audition{"AUDITION"},
        generate{"GENERATE"}, mutate{"MUTATE"}, random{"RANDOM"}, undo{"UNDO"}, redo{"REDO"},
        lockButton{"LOCK ALL"}, ab{"A / B"};
    juce::ComboBox style, preset, layer, curve, format, rate, eqBand, language, skin;
    juce::TextButton previousPreset{"<"}, nextPreset{">"};
    juce::Array<juce::File> presetFiles;
    std::unique_ptr<PresetNameDialog> renameDialog;
    juce::TextButton theme;
    juce::TextButton lowCut{"LOW CUT"}, highCut{"HIGH CUT"}, eqPower{"EQ ON"};
    std::array<juce::TextButton, 6> bandPower;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 6> bandLinks;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqPowerLink;
    void updateEqControls();
    juce::HyperlinkButton brand{"", juce::URL("https://www.instagram.com/peerk_pvlse/")};
    juce::String tr(const juce::String& text) const { return peerkui::translate(text,look.spanish); }
    void refreshInterface();
    juce::TextButton load{"LOAD"}, save{"SAVE"}, rename{"RENAME"}, remove{"DELETE"},
        exportButton{"EXPORT WAV"}, batch{"BATCH x8"}, dragWav{"DRAG WAV"};
    SecondaryTabs tab;
    juce::TextEditor description, presetName;
    juce::Label status, meters;
    juce::Slider zoomH, zoomV, duration, headroom;
    juce::ToggleButton normalize{"Normalize"};
    std::vector<peerk::Values> history;
    int historyIndex = -1;
    peerk::Values slotA, slotB;
    bool isB = false;
    uint32_t seed = 100;
    std::unique_ptr<juce::FileChooser> chooser;
    std::future<std::vector<std::array<float, 2>>> previewJob;
    std::future<juce::String> exportJob;
    peerk::Values lastPreview;
    juce::File lastExport;
    juce::dsp::FFT fft{11};
    std::array<float, 4096> fftData{};
    std::array<float, 2048> fftRing{};
    int fftPos = 0;
    juce::Image spectrogram{juce::Image::RGB, 512, 128, true};
    int spectrumColumn = 0;
    float truePeak = 0, measuredFundamental = 0, transientMs = 0;
    juce::File presetFolder;
    void timerCallback() override;
    void rebuildSecondary();
    void change(const peerk::Values &);
    void refreshPresets(const juce::File& selected = {});
    void renamePreset();
    void exportWav(bool);
    void savePreset();
    void loadPreset();
    void setStatus(juce::String);

  public:
    explicit PeerkEditor(PeerkProcessor &, const juce::File& customPresetFolder = {});
    ~PeerkEditor() override;
    void paint(juce::Graphics &) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray &f) override
    {
        (void)f; return false;
    }
    void filesDropped(const juce::StringArray &, int, int) override;
};
