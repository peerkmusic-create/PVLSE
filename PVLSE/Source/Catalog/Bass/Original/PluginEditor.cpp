#include "PluginEditor.h"
#include <cmath>

namespace {
    const auto background = juce::Colour::fromRGB(13,16,16);
    const auto panel = juce::Colour::fromRGB(22,27,27);
    const auto panelBorder = juce::Colour::fromRGB(62,73,72);
    const auto ink = juce::Colour::fromRGB(231,233,220);
    const auto muted = juce::Colour::fromRGB(135,149,143);
    const auto accent = juce::Colour::fromRGB(222,236,91);
    const auto deep = juce::Colour::fromRGB(40,49,46);
}

class PeerkBassEditor::IndustrialLook final : public juce::LookAndFeel_V4 {
public:
    IndustrialLook() {
        setColour (juce::Slider::textBoxTextColourId, ink);
        setColour (juce::Slider::textBoxBackgroundColourId, deep);
        setColour (juce::Slider::textBoxOutlineColourId, panelBorder);
        setColour (juce::ComboBox::backgroundColourId, deep);
        setColour (juce::ComboBox::textColourId, ink);
        setColour (juce::ComboBox::outlineColourId, panelBorder);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, ink);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour (juce::PopupMenu::highlightedTextColourId, background);
        setColour (juce::ToggleButton::textColourId, ink);
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, ink);
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, background);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, deep);
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent.withAlpha(.35f));
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float pos, float start, float end, juce::Slider&) override {
        const auto area = juce::Rectangle<float>(static_cast<float>(x),static_cast<float>(y),
                                                  static_cast<float>(width),static_cast<float>(height));
        const auto centre = area.getCentre();
        const float radius = std::min(area.getWidth(),area.getHeight())*.35f;
        const auto arc = start + pos*(end-start);
        juce::Path circle, lit;
        circle.addCentredArc(centre.x,centre.y,radius,radius,0.f,start,end,true);
        lit.addCentredArc(centre.x,centre.y,radius,radius,0.f,start,arc,true);
        g.setColour(panelBorder); g.strokePath(circle, juce::PathStrokeType(5.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        g.setColour(accent); g.strokePath(lit, juce::PathStrokeType(5.f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        const auto dial=juce::Rectangle<float>(centre.x-radius*.75f,centre.y-radius*.75f,radius*1.5f,radius*1.5f);
        g.setColour(deep); g.fillEllipse(dial);
        g.setColour(panelBorder);g.drawEllipse(dial,1.f);
        g.setColour(ink);
        const auto px=centre.x+std::sin(arc)*(radius*.68f);
        const auto py=centre.y-std::cos(arc)*(radius*.68f);
        g.drawLine(centre.x,centre.y,px,py,2.4f);
        g.setColour(accent);g.fillEllipse(centre.x-2.f,centre.y-2.f,4.f,4.f);
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool, bool) override {
        auto b=button.getLocalBounds().reduced(3);
        auto check=b.removeFromLeft(25).reduced(3);
        g.setColour(button.getToggleState()?accent:deep);g.fillRect(check);
        g.setColour(button.getToggleState()?background:panelBorder);g.drawRect(check,1);
        if (button.getToggleState()) {
            g.setColour(background);
            g.drawLine(static_cast<float>(check.getX()+5),static_cast<float>(check.getCentreY()),static_cast<float>(check.getX()+10),static_cast<float>(check.getBottom()-5),2.f);
            g.drawLine(static_cast<float>(check.getX()+10),static_cast<float>(check.getBottom()-5),static_cast<float>(check.getRight()-4),static_cast<float>(check.getY()+5),2.f);
        }
        g.setColour(ink);g.setFont(juce::Font(12.f,juce::Font::bold));
        g.drawFittedText(button.getButtonText(),b,juce::Justification::centredLeft,1);
    }
};

class PeerkBassEditor::Knob final : public juce::Component {
public:
    Knob (juce::AudioProcessorValueTreeState& state, const char* id, const char* text)
        : attachment(state,id,slider) {
        caption.setText(text,juce::dontSendNotification);
        caption.setJustificationType(juce::Justification::centred);
        caption.setColour(juce::Label::textColourId, muted);
        caption.setFont(juce::Font(10.f,juce::Font::bold));
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(juce::MathConstants<float>::pi*1.2f,
                                   juce::MathConstants<float>::pi*2.8f,true);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,75,19);
        slider.setVelocityBasedMode(false);
        addAndMakeVisible(caption);addAndMakeVisible(slider);
    }
    void resized() override {
        auto b=getLocalBounds().reduced(1);
        caption.setBounds(b.removeFromTop(17));
        slider.setBounds(b);
    }
private:
    juce::Slider slider;
    juce::Label caption;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class PeerkBassEditor::Selector final : public juce::Component {
public:
    Selector (juce::AudioProcessorValueTreeState& state, const char* id, const char* text)
        : attachment(state,id,selector) {
        caption.setText(text,juce::dontSendNotification);
        caption.setJustificationType(juce::Justification::centred);
        caption.setColour(juce::Label::textColourId,muted);
        caption.setFont(juce::Font(10.f,juce::Font::bold));
        if (auto* choice=dynamic_cast<juce::AudioParameterChoice*>(state.getParameter(id))) {
            if (selector.getNumItems()==0) selector.addItemList(choice->choices,1);
            selector.setSelectedId(choice->getIndex()+1,juce::dontSendNotification);
        }
        addAndMakeVisible(caption);addAndMakeVisible(selector);
    }
    void resized() override {
        auto b=getLocalBounds().reduced(4);
        caption.setBounds(b.removeFromTop(17));
        selector.setBounds(b.withSizeKeepingCentre(std::min(105,b.getWidth()),28));
    }
private:
    juce::ComboBox selector;
    juce::Label caption;
    juce::AudioProcessorValueTreeState::ComboBoxAttachment attachment;
};

class PeerkBassEditor::Switch final : public juce::Component {
public:
    Switch (juce::AudioProcessorValueTreeState& state, const char* id, const char* text)
        : attachment(state,id,button) {
        button.setButtonText(text);
        addAndMakeVisible(button);
    }
    void resized() override { button.setBounds(getLocalBounds().reduced(3)); }
private:
    juce::ToggleButton button;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

PeerkBassEditor::PeerkBassEditor (PeerkBassProcessor& p)
  : juce::AudioProcessorEditor(&p), processor(p), appearance(std::make_unique<IndustrialLook>()),
    keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard) {
    setLookAndFeel(appearance.get());
    sections = {
        {"01","OSCILLATORS","DUAL ANALOG VCO",{},{}},
        {"02","SUB / GAIN","LOW FREQUENCY GENERATOR",{},{}},
        {"03","FILTER","NONLINEAR LP24",{},{}},
        {"04","AMPLITUDE ENV","ADSR GENERATOR",{},{}},
        {"05","FILTER ENV","MODULATION GENERATOR",{},{}},
        {"06","PERFORMANCE","MONO / GLIDE / MIDI",{},{}}
    };
    addSelector(0,"waveA","OSC A / SHAPE");
    addSelector(0,"waveB","OSC B / SHAPE");
    addKnob(0,"oscA","VCO A LEVEL");
    addKnob(0,"oscB","VCO B LEVEL");
    addKnob(0,"semiB","B / SEMITONES");
    addKnob(0,"fineB","B / FINE CENTS");
    addKnob(1,"pwm","PULSE WIDTH");
    addKnob(1,"sub","SUB LEVEL");
    addSwitch(1,"sub2","SUB -2 OCT");
    addKnob(1,"noise","NOISE LEVEL");
    addKnob(1,"drive","DRIVE dB");
    addKnob(1,"output","OUTPUT dB");
    addKnob(2,"cutoff","CUTOFF Hz");
    addKnob(2,"reso","RESONANCE");
    addKnob(2,"fenv","ENV DEPTH");
    addKnob(2,"keytrk","KEY TRACK");
    addKnob(2,"lforate","LFO RATE");
    addKnob(2,"lfodepth","LFO DEPTH");
    addKnob(3,"aatt","ATTACK");
    addKnob(3,"adec","DECAY");
    addKnob(3,"asus","SUSTAIN");
    addKnob(3,"arel","RELEASE");
    addKnob(4,"fatt","ATTACK");
    addKnob(4,"fdec","DECAY");
    addKnob(4,"fsus","SUSTAIN");
    addKnob(4,"frel","RELEASE");
    addKnob(5,"glide","PORTAMENTO ms");
    addSwitch(5,"legato","LEGATO MODE");

    presets.addItemList(juce::StringArray{"00 / INIT","01 / DEEP SUB","02 / ACID DRIVER",
                                           "03 / HARDGROOVE ROLL","04 / WARM DETUNE",
                                           "05 / INDUSTRIAL","06 / DUB PRESSURE"},1);
    presets.setSelectedId(1,juce::dontSendNotification);
    presets.onChange = [this] { processor.loadFactoryPreset (presets.getSelectedId()-1); };
    addAndMakeVisible(presets);
    keyboard.setAvailableRange(24,84);
    keyboard.setKeyWidth(21.0f);
    keyboard.setScrollButtonsVisible(false);
    addAndMakeVisible(keyboard);
    setSize(1196,838);
}
PeerkBassEditor::~PeerkBassEditor() {
    keyboard.setVisible(false);
    setLookAndFeel(nullptr);
}
void PeerkBassEditor::addKnob (int n, const char* id, const char* name) {
    auto obj=std::make_unique<Knob>(processor.parameters,id,name);
    sections[static_cast<size_t>(n)].members.push_back(obj.get());
    addAndMakeVisible(*obj);controls.push_back(std::move(obj));
}
void PeerkBassEditor::addSelector (int n, const char* id, const char* name) {
    auto obj=std::make_unique<Selector>(processor.parameters,id,name);
    sections[static_cast<size_t>(n)].members.push_back(obj.get());
    addAndMakeVisible(*obj);controls.push_back(std::move(obj));
}
void PeerkBassEditor::addSwitch (int n, const char* id, const char* name) {
    auto obj=std::make_unique<Switch>(processor.parameters,id,name);
    sections[static_cast<size_t>(n)].members.push_back(obj.get());
    addAndMakeVisible(*obj);controls.push_back(std::move(obj));
}
void PeerkBassEditor::paint (juce::Graphics& g) {
    g.fillAll(background);
    g.setColour(accent);
    g.fillRect(20,19,7,47);
    g.setColour(ink);g.setFont(juce::Font(31.f,juce::Font::bold));
    g.drawText("PEERK / BASS 01", 44,18,530,44,juce::Justification::centredLeft,false);
    g.setColour(muted);g.setFont(juce::Font(11.f));
    g.drawText("MONOPHONIC ANALOG-MODELLED BASS SYNTHESIZER    /    VST3    /    SYSTEM 001",44,59,820,18,juce::Justification::centredLeft,false);
    g.setColour(panelBorder);
    g.drawLine(20.f,81.f,static_cast<float>(getWidth()-20),81.f,1.f);
    g.setFont(juce::Font(11.f,juce::Font::bold));
    for (const auto& s : sections) {
        const auto r=s.bounds;
        g.setColour(panel);g.fillRect(r);
        g.setColour(panelBorder);g.drawRect(r,1);
        g.setColour(accent);g.fillRect(r.getX(),r.getY(),4,33);
        g.setFont(juce::Font(16.f,juce::Font::bold));g.drawText(s.title,r.getX()+18,r.getY()+8,235,21,juce::Justification::centredLeft,false);
        g.setColour(muted);g.setFont(juce::Font(10.f));
        g.drawText(s.index+" // "+s.description,r.getRight()-189,r.getY()+11,180,17,juce::Justification::centredRight,false);
        g.setColour(panelBorder);g.drawLine(static_cast<float>(r.getX()+12),static_cast<float>(r.getY()+38),static_cast<float>(r.getRight()-12),static_cast<float>(r.getY()+38),1.f);
        if (s.title=="PERFORMANCE") {
            g.setFont(juce::Font(11.f,juce::Font::bold));g.setColour(muted);
            g.drawText("INPUT  /  MIDI CHANNEL 1–16",r.getX()+19,r.getBottom()-90,r.getWidth()-38,16,juce::Justification::centredLeft,false);
            g.drawText("PITCH WHEEL  /  +/- 2 SEMITONES",r.getX()+19,r.getBottom()-69,r.getWidth()-38,16,juce::Justification::centredLeft,false);
            g.drawText("CC 01  /  FILTER LFO DEPTH",r.getX()+19,r.getBottom()-48,r.getWidth()-38,16,juce::Justification::centredLeft,false);
            g.setColour(accent);g.fillRect(r.getX()+19,r.getBottom()-18,r.getWidth()-38,2);
        }
    }
    const auto bottomY=getHeight()-107;
    g.setColour(panelBorder);g.drawLine(20.f,static_cast<float>(bottomY-10),static_cast<float>(getWidth()-20),static_cast<float>(bottomY-10),1.f);
    g.setColour(muted);g.setFont(juce::Font(10.f,juce::Font::bold));
    g.drawText("KEYBOARD / VELOCITY SENSITIVE",20,bottomY-30,250,17,juce::Justification::centredLeft,false);
    g.drawText("OUTPUT: MONO-SUMMED / DUAL CHANNEL",getWidth()-360,bottomY-30,340,17,juce::Justification::centredRight,false);
}
void PeerkBassEditor::resized() {
    const int margin=20, gap=12, top=91;
    const int width=getWidth()-margin*2;
    const int groupWidth=(width-gap*2)/3;
    const int remaining=getHeight()-top-132;
    const int groupHeight=(remaining-gap)/2;
    for (size_t i=0;i<sections.size();++i) {
        const int col=static_cast<int>(i)%3, row=static_cast<int>(i)/3;
        auto rect=juce::Rectangle<int>(margin+col*(groupWidth+gap),top+row*(groupHeight+gap),groupWidth,groupHeight);
        auto& section=sections[i];section.bounds=rect;
        auto area=rect.reduced(11);
        area.removeFromTop(44);
        if (section.members.size() <= 2) area.removeFromBottom(104);
        const int count=static_cast<int>(section.members.size());
        const int cols=count<=4?2:3;
        const int rows=(count+cols-1)/cols;
        const int cellWidth=area.getWidth()/cols,cellHeight=area.getHeight()/std::max(1,rows);
        for (int j=0;j<count;++j)
            section.members[static_cast<size_t>(j)]->setBounds(area.getX()+(j%cols)*cellWidth,
                 area.getY()+(j/cols)*cellHeight,cellWidth,cellHeight);
    }
    presets.setBounds(getWidth()-267,27,247,35);
    keyboard.setBounds(20,getHeight()-97,getWidth()-40,89);
}
