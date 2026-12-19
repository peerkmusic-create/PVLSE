#pragma once
#include "Processor.h"
#include <deque>
class ExtractEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit ExtractEditor(ExtractProcessor&);
    ~ExtractEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&,int,int) override;
    void fileDragEnter(const juce::StringArray&,int,int) override;
    void fileDragExit(const juce::StringArray&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
private:
    struct Skin : juce::LookAndFeel_V4 {
        Skin();
        void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool) override;
        void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool) override;
        void drawLinearSlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider::SliderStyle,juce::Slider&) override;
    } skin;
    struct DragButton : juce::TextButton {
        DragButton():TextButton("ARRASTRAR MIDI") {}
        bool started=false; std::function<void()> exportDrag;
        void mouseDown(const juce::MouseEvent& e) override {started=false;TextButton::mouseDown(e);}
        void mouseDrag(const juce::MouseEvent& e) override {
            if(!started && e.getDistanceFromDragStart()>4 && isEnabled()) {started=true;if(exportDrag)exportDrag();}
            else TextButton::mouseDrag(e);
        }
    };
    void timerCallback() override;
    void refresh();
    void open();
    void exportFile(bool drag);
    void import(const juce::File&);
    void resetRange();
    void zoom(double factor,double anchor);
    void navigate(double t);
    juce::Rectangle<int> plot() const;
    juce::Rectangle<int> overview() const;
    float xFor(double t) const;
    double timeAt(float x) const;
    int pitchAt(float y) const;
    juce::Rectangle<float> noteBox(const extract::Note&) const;
    int hit(juce::Point<float>) const;
    void saveEdit(const extract::Notes& before);
    void erase();
    void undo();
    void drawRoll(juce::Graphics&);
    void toast(juce::String);

    ExtractProcessor& proc;
    MidiExtractSession doc;
    uint64_t version=0;
    extract::Mode wanted=extract::Mode::chords;
    juce::TextButton openButton{"ABRIR AUDIO"}, mono{juce::String::fromUTF8("MELODÍA")},poly{"ACORDES"}, drums{juce::String::fromUTF8("BATERÍA")};
    juce::TextButton run{"EXTRAER"},host{"DAW"}, manual{"MANUAL"},raw{"ORIGINAL"},edited{juce::String::fromUTF8("EDICIÓN")};
    juce::TextButton shrink{juce::String::fromUTF8("−")},grow{"+"}, fit{"VER TODO"},snap{"CUANTIZAR"},back{"DESHACER"},del{"BORRAR"},save{"GUARDAR .MID"};
    juce::Slider threshold,tempo;
    juce::ComboBox division;
    DragButton drag;
    juce::TooltipWindow tips{this,600};
    std::unique_ptr<juce::FileChooser> chooser;
    std::deque<extract::Notes> history;
    bool original=false,hoverFile=false,refreshing=false,resizingNote=false,tracking=false,nav=false;
    int selected=-1,low=44,high=77;
    double left=0,span=4;
    juce::Point<float> press;
    extract::Note initial{};
    extract::Notes beforeGesture;
    juce::String feedback;
    juce::int64 feedbackUntil=0;
    int rail=202;
};
