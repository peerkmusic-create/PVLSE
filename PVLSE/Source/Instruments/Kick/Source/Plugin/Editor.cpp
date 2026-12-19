#include "Editor.h"
#include "BinaryData.h"
#include "Metal.h"
#include "Core/PitchName.h"
using namespace juce;
namespace
{
const auto [bg,panel,border,acid,ink,muted,screen] = peerkui::palette(false);
peerkui::Palette paletteFor(Component& c) {if(auto* l=dynamic_cast<PeerkLook*>(&c.getLookAndFeel()))return l->colours;return peerkui::palette(false);}

Font uiFont(float size,int=0){static auto face=Typeface::createSystemTypefaceFor(BinaryData::IndustrialSans_ttf,BinaryData::IndustrialSans_ttfSize);return Font(face).withHeight(size);}
Font brandFont(float size){static auto face=Typeface::createSystemTypefaceFor(BinaryData::BrandSans_otf,BinaryData::BrandSans_otfSize);return Font(face).withHeight(size);}
String presetTitle(const File& file)
{
    if(auto xml=XmlDocument::parse(file)) {
        auto title=xml->getStringAttribute("displayName").trim();
        if(title.isNotEmpty())return title;
    }
    auto title=file.getFileNameWithoutExtension();
    if(title.length()>4 && title.substring(0,3).containsOnly("0123456789") && title[3]=='_')title=title.substring(4);
    return title.replaceCharacter('_',' ');
}
constexpr float twopi = float(peerk::pi * 2);
StringArray options(const std::string &id)
{
    if (id == "algorithm")
        return {"Hard Clip", "Soft Clip", "Analog", "Tape",       "Tube",
                "Wavefold",  "Bitcrush",  "Diode",  "Asymmetric", "Multiband"};
    if (id == "wave")
        return {"Sine", "Triangle", "Saw", "Square", "Harmonic table"};
    if (id == "oversample")
        return {"1x (when idle)", "2x (when idle)", "4x (when idle)", "8x (when idle)"};
    if (id.find("type") != std::string::npos)
        return {"Bell", "Low Cut", "High Cut", "Low Shelf", "High Shelf", "Notch"};
    if (id.find("slope") != std::string::npos)
        return {"12 dB/oct", "24 dB/oct", "48 dB/oct"};
    if (id == "detector")
        return {"Peak", "RMS"};
    return {};
}
void box(Graphics &g, Rectangle<float> r, String title,peerkui::Palette palette,bool metallic)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=palette;
    g.setColour(Colours::black.withAlpha(.24f));g.fillRoundedRectangle(r.translated(0,2),7.f);
    g.setGradientFill(ColourGradient(panel.brighter(.065f),r.getX(),r.getY(),panel.darker(.04f),r.getX(),r.getBottom(),false));g.fillRoundedRectangle(r,7.f);
    g.setColour(Colours::white.withAlpha(.07f));g.drawLine(r.getX()+7,r.getY()+1,r.getRight()-7,r.getY()+1);
    if(metallic) {
        { Graphics::ScopedSaveState state(g);Path clip;clip.addRoundedRectangle(r.reduced(1),7.f);g.reduceClipRegion(clip);peerkui::grain(g,r,.70f); }
        g.setColour(Colours::black.withAlpha(.65f));g.drawRoundedRectangle(r.translated(0,1),8.f,1.2f);
        g.setColour(border.brighter(.32f));g.drawRoundedRectangle(r,7.f,1.f);
        g.setColour(Colours::white.withAlpha(.18f));g.drawLine(r.getX()+9,r.getY()+1.5f,r.getRight()-9,r.getY()+1.5f,.8f);
    } else { g.setColour(border);g.drawRoundedRectangle(r,7.f,1.f); }
    if(title.isNotEmpty()) {
        g.setFont(uiFont(11)); g.setColour(muted);
        g.drawText(title,r.toNearestInt().reduced(16,0).withHeight(28),Justification::centredLeft);
    }
}

} // namespace
PeerkLook::PeerkLook()
{
    typeface = Typeface::createSystemTypefaceFor(BinaryData::IndustrialSans_ttf,
                                                 BinaryData::IndustrialSans_ttfSize);
    updateTheme(false);
    (void)peerkui::metalGrain();(void)peerkui::knobMetal(false);(void)peerkui::knobMetal(true);
}
void PeerkLook::updateTheme(bool isLight)
{
    light=isLight;colours=peerkui::palette(light,metal);
    const auto [bg,panel,border,acid,ink,muted,screen]=colours;
    setColour(TooltipWindow::backgroundColourId,panel);
    setColour(TooltipWindow::textColourId,ink);
    setColour(TooltipWindow::outlineColourId,border);
    setColour(ResizableWindow::backgroundColourId, bg);
    setColour(Slider::textBoxTextColourId, acid);
    setColour(Slider::thumbColourId, acid);
    setColour(Slider::trackColourId, border);
    setColour(TabbedButtonBar::tabTextColourId, ink);
    setColour(TabbedButtonBar::frontTextColourId, acid);
    setColour(Label::outlineColourId, Colours::transparentBlack);
    setColour(Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour(Label::textColourId, ink);
    setColour(TextButton::buttonColourId, panel.brighter(.03f));
    setColour(TextButton::buttonOnColourId, acid);
    setColour(TextButton::textColourOnId, bg);
    setColour(TextButton::textColourOffId, ink);
    setColour(ComboBox::backgroundColourId, screen);
    setColour(ComboBox::outlineColourId, border);
    setColour(ComboBox::textColourId, ink);
    setColour(TextEditor::backgroundColourId, screen);
    setColour(TextEditor::focusedOutlineColourId, acid);
    setColour(PopupMenu::backgroundColourId, panel);
    setColour(PopupMenu::textColourId, ink);
    setColour(PopupMenu::highlightedBackgroundColourId, border);
    setColour(PopupMenu::highlightedTextColourId, acid);
    setColour(Slider::backgroundColourId, border);
    setColour(TextEditor::textColourId, ink);
    setColour(TextEditor::outlineColourId, border);
    setColour(ToggleButton::textColourId, ink);
    setColour(ToggleButton::tickColourId, acid);
    setColour(ToggleButton::tickDisabledColourId,border);
}
Label* PeerkLook::createSliderTextBox(Slider&s){const auto [bg,panel,border,acid,ink,muted,screen]=colours;auto*l=LookAndFeel_V4::createSliderTextBox(s);l->setColour(Label::textColourId,ink);l->setFont(uiFont(14));return l;}
void PeerkLook::drawButtonBackground(Graphics&g,Button&b,const Colour&,bool over,bool down)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=colours;
    auto r=b.getLocalBounds().toFloat().reduced(.5f);
    const bool active=b.getToggleState() || b.getComponentID()=="audition";
    if(!metal) {
        g.setColour(active ? acid : (down ? panel.brighter(.15f) : over ? panel.brighter(.08f) : panel));
        g.fillRoundedRectangle(r,3.f);g.setColour(active?acid:border);g.drawRoundedRectangle(r,3.f,1.f);return;
    }
    auto base=active?acid:(down?panel.darker(.12f):over?panel.brighter(.08f):panel);
    g.setGradientFill(ColourGradient(base.brighter(.15f),0,0,base.darker(.13f),0,r.getBottom(),false));
    g.fillRoundedRectangle(r,4.f);
    if(!active){Graphics::ScopedSaveState state(g);Path clip;clip.addRoundedRectangle(r,4.f);g.reduceClipRegion(clip);peerkui::grain(g,r,.5f);}
    g.setColour(active?acid.brighter(.2f):border.brighter(.22f));g.drawRoundedRectangle(r,4.f,1.f);
    g.setColour(Colours::white.withAlpha(.18f));g.drawLine(4,1.5f,r.getRight()-4,1.5f,.7f);
}
void PeerkLook::drawTabButton(TabBarButton&b,Graphics&g,bool over,bool)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=colours;
    auto r=b.getLocalBounds(); const bool active=b.isFrontTab();
    g.setColour(active?panel:(over?panel.brighter(.05f):bg)); g.fillRect(r);
    if(active){g.setColour(acid);g.fillRect(r.getX()+12,r.getBottom()-3,r.getWidth()-24,2);}
    g.setFont(uiFont(11.5f));g.setColour(active?ink:muted);
    g.drawText(b.getButtonText(),r.reduced(5,2),Justification::centred);
}
int PeerkLook::getTabButtonBestWidth(TabBarButton&,int){return 120;}
void PeerkLook::drawComboBox(Graphics&g,int w,int h,bool,int,int,int,int,ComboBox&)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=colours;
    auto r=Rectangle<float>(.5f,.5f,float(w)-1,float(h)-1);
    g.setColour(screen);g.fillRoundedRectangle(r,3.f);g.setColour(border);g.drawRoundedRectangle(r,3.f,1.f);
    Path arrow;arrow.startNewSubPath(float(w)-17,float(h)*.44f);arrow.lineTo(float(w)-12,float(h)*.6f);arrow.lineTo(float(w)-7,float(h)*.44f);
    g.setColour(muted);g.strokePath(arrow,PathStrokeType(1.3f));
}
void PeerkLook::drawRotarySlider(Graphics &g, int x, int y, int w, int h, float pos, float start,
                                 float end, Slider &slider)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=colours;
    auto r=Rectangle<float>(float(x),float(y),float(w),float(h)).reduced(5.f);
    float size=jmin(r.getWidth(),r.getHeight());r=Rectangle<float>(size,size).withCentre(r.getCentre());
    auto centre=r.getCentre(); const float radius=size*.43f;
    Path rail,active; rail.addCentredArc(centre.x,centre.y,radius,radius,0,start,end,true);
    active.addCentredArc(centre.x,centre.y,radius,radius,0,start,start+pos*(end-start),true);
    g.setColour(border);g.strokePath(rail,PathStrokeType(3.f,PathStrokeType::curved,PathStrokeType::rounded));
    g.setColour(slider.isEnabled()?acid:muted);g.strokePath(active,PathStrokeType(3.f,PathStrokeType::curved,PathStrokeType::rounded));
    const float discRadius=size*.335f;
    auto disc=Rectangle<float>(discRadius*2,discRadius*2).withCentre(centre);
    g.setColour(Colour(0xff0c0e11));g.fillEllipse(disc.translated(0,2));
    g.setGradientFill(ColourGradient(panel.brighter(.2f),centre.x,disc.getY(),panel.darker(.1f),centre.x,disc.getBottom(),false));g.fillEllipse(disc);
    if(metal) {
        g.drawImage(peerkui::knobMetal(light),disc,RectanglePlacement::stretchToFit);
        g.setColour(border.brighter(.36f));g.drawEllipse(disc,.9f);
        g.setColour(Colours::black.withAlpha(.5f));g.drawEllipse(disc.expanded(1.4f),1.f);
    } else {g.setColour(border.brighter(.15f));g.drawEllipse(disc,.8f);}
    float a=start+pos*(end-start);g.setColour(ink);
    g.drawLine(centre.x+sin(a)*discRadius*.49f,centre.y-cos(a)*discRadius*.49f,centre.x+sin(a)*discRadius*.86f,centre.y-cos(a)*discRadius*.86f,2.3f);
}
Slider::SliderLayout PeerkLook::getSliderLayout(Slider &s)
{
    if (s.getSliderStyle() != Slider::RotaryHorizontalVerticalDrag)
        return LookAndFeel_V4::getSliderLayout(s);
    Slider::SliderLayout l;
    l.sliderBounds = s.getLocalBounds().withTrimmedBottom(22);
    l.textBoxBounds =
        Rectangle<int>(0,s.getHeight()-22,s.getWidth(),22);
    return l;
}
ParameterControl::ParameterControl(PeerkProcessor &p, const std::string &param,
                                   std::set<std::string> &l)
    : id(param), locks(l)
{
    auto it = std::find_if(p.specs.begin(), p.specs.end(), [&](auto &a) { return a.id == id; });
    String caption=it->name, unit;
    for(auto suffix:{" Hz"," ms"," st"," dB"," cents"}) if(caption.endsWith(suffix)){unit=String(suffix).trim();caption=caption.dropLastCharacters(String(suffix).length());break;}
    if(id=="pitchTime") caption="PITCH TIME";
    if(id=="pitchDepth") caption="PITCH DEPTH";
    if(id=="limit") caption="CEILING";
    if(id=="oversample") caption="QUALITY";
    if(id=="wave") caption="WAVEFORM";
    if(id=="width") caption="STEREO WIDTH";
    if(id=="followDrive") caption="FOLLOWER";
    if(id=="multiComp") caption="MULTIBAND";
    if(id=="snap") caption="TRANSIENT SHAPE";
    if(id=="rumbleTime") {caption="RUMBLE TIME";unit="beats";}
    if(id=="bpm") {caption="TEMPO";unit="BPM";}
    if(id=="ratio"||id=="expander") unit=":1";
    if(id.size()>2&&id[0]=='l'&&std::isdigit(id[1])) {caption=caption.fromFirstOccurrenceOf(" ",false,false);if(caption=="semitones"){caption="TUNE";unit="st";}if(caption=="saturation"){caption="SATURATION";unit="dB";}}
    if(id.rfind("eq",0)==0&&id.size()>3&&std::isdigit(id[2])) {auto suffix=id.substr(3);caption=suffix=="freq"?"FREQUENCY":suffix=="gain"?"GAIN":suffix=="q"?"Q":suffix=="type"?"TYPE":"SLOPE";}
    label.setText(peerkui::paramText(id,true), dontSendNotification);
    label.setTooltip(String(it->name)+" | Click to lock during generation");
    label.setJustificationType(Justification::centred);
    label.setFont(uiFont(10.f));
    label.addMouseListener(this, false);
    addAndMakeVisible(label);
    auto opts = options(id);
    if (!opts.isEmpty())
    {
        choice.addItemList(opts, 1);
        addAndMakeVisible(choice);
        choiceLink =
            std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, id, choice);
    }
    else if (it->integral && it->lo == 0 && it->hi == 1)
    {
        addAndMakeVisible(toggle);
        toggle.setButtonText("ON");
        toggleLink =
            std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state, id, toggle);
    }
    else
    {
        knob.initial = it->def;
        knob.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle(Slider::TextBoxBelow, false, 70, 20);
        knob.setNumDecimalPlacesToDisplay(it->integral ? 0 : 2);
        knob.setTooltip("Drag anywhere: adjust | Double click: type value | Right click: reset | "
                        "Shift: fine | Click "
                        "label: generator lock");
        addAndMakeVisible(knob);
        sliderLink =
            std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state, id, knob);
        const bool integral = it->integral;
        const float maximum = it->hi;
        knob.textFromValueFunction = [this, integral, maximum, unit](double value)
        {
            int places=integral?0:unit=="ms"?1:unit=="Hz"?(std::abs(value)>=1000?0:1):std::abs(value)>=10?1:2;
            auto number=places==0?String(roundToInt(value)):String(value,places);
            auto displayUnit=unit;
            if(unit=="beats")if(auto*l=dynamic_cast<PeerkLook*>(&getLookAndFeel()))if(l->spanish)displayUnit="pulsos";
            if(id.size()>2&&id[0]=='l'&&id.find("length")!=std::string::npos)displayUnit="x";
            return number+(displayUnit.isEmpty()?String():" "+displayUnit);
        };
        knob.valueFromTextFunction = [this](const String &text)
        {
            auto cleaned = text.trim().replaceCharacter(',', '.');
            const char *begin = cleaned.toRawUTF8();
            char *end = nullptr;
            const double value = std::strtod(begin, &end);
            return end != begin && std::isfinite(value) ? value : knob.getValue();
        };
        knob.setColour(Slider::textBoxTextColourId,ink);
        knob.setColour(Slider::textBoxOutlineColourId, Colours::transparentBlack);
        knob.updateText();
    }
    if(id=="tune") {
        addAndMakeVisible(noteLabel);noteLabel.setFont(uiFont(11.5f));
        noteLabel.setJustificationType(Justification::centred);
        noteLabel.setInterceptsMouseClicks(false,false);
        knob.onValueChange=[this]{refreshPitch();};refreshPitch();
    }
    label.setColour(Label::textColourId, locks.count(id) ? acid : ink);
}
void ParameterControl::refreshPitch() {
    if(id!="tune")return;
    const auto pitch=peerk::pitchName(knob.getValue());
    if(!pitch.valid){noteLabel.setText("--",dontSendNotification);return;}
    const auto name=String(peerk::pitchClassName(pitch.pitchClass,spanishNote));
    const int cents=roundToInt(pitch.cents);
    noteLabel.setText(name+"  "+(cents>0?"+":"")+String(cents)+" c",dontSendNotification);
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    noteLabel.setColour(Label::textColourId,acid);
    auto help=peerkui::paramText(id,spanishNote,true)+String::fromUTF8(spanishNote?
        " Nota más cercana en temperamento igual, con La = 440 Hz. # significa sostenido; c indica cents por encima (+) o por debajo (-). Es la afinación base; el barrido tonal y el seguimiento MIDI pueden cambiar la altura durante el golpe. ":
        " Nearest equal-tempered note at A = 440 Hz. # means sharp; c is cents above (+) or below (-). This is the base tuning; the pitch envelope and MIDI tracking may change pitch during the hit. ");
    help+=String(knob.getValue(),2)+" Hz: "+name+" "+(pitch.cents>0?"+":"")+String(pitch.cents,1)+" cents.";
    knob.setTooltip(help);label.setTooltip(help);setDescription(help);
}
void ParameterControl::refresh(bool spanish)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    label.setText(peerkui::paramText(id,spanish),dontSendNotification);
    const auto detail=peerkui::paramText(id,spanish,true);
    const String gesture=String::fromUTF8(spanish?" Arrastra para ajustar; Mayús: precisión; doble clic: escribir; clic derecho: restablecer. Clic en el nombre: bloquear al generar.":" Drag to adjust; Shift: fine; double click: type; right click: reset. Click the name to lock during generation.");
    label.setTooltip(detail+gesture);knob.setTooltip(detail+gesture);choice.setTooltip(detail);toggle.setTooltip(detail);
    setDescription(detail);
    toggle.setButtonText(spanish?"ACTIVO":"ON");
    auto opts=options(id);int selected=choice.getSelectedId();
    for(int i=0;i<opts.size();++i)choice.changeItemText(i+1,peerkui::translate(opts[i],spanish));
    choice.setSelectedId(selected,dontSendNotification);
    label.setColour(Label::textColourId,locks.count(id)?acid:ink);
    knob.setColour(Slider::textBoxTextColourId,ink);knob.updateText();
    spanishNote=spanish;refreshPitch();
    repaint();
}
void ParameterControl::resized()
{
    label.setBounds(0,0,getWidth(),17);
    const int knobTop=id=="tune"?30:16;
    noteLabel.setBounds(0,15,getWidth(),15);
    knob.setBounds(0,knobTop,getWidth(),getHeight()-knobTop);
    choice.setBounds(6,(getHeight()-28)/2,getWidth()-12,28);
    toggle.setBounds((getWidth()-64)/2,(getHeight()-28)/2,64,28);
}
void ParameterControl::mouseDown(const MouseEvent &)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    if (locks.count(id))
        locks.erase(id);
    else
        locks.insert(id);
    label.setColour(Label::textColourId, locks.count(id) ? acid : ink);
}
void EnvelopeView::paint(Graphics &g)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    g.fillAll(screen);
    auto r = getLocalBounds().toFloat().reduced(28, 20);
    g.setColour(border);
    for (int i = 0; i <= 8; ++i)
    {
        float x = r.getX() + i * r.getWidth() / 8;
        g.drawVerticalLine(int(x), r.getY(), r.getBottom());
        g.drawHorizontalLine(int(r.getY() + i * r.getHeight() / 8), r.getX(), r.getRight());
    }
    auto s = p.currentSettings();
    if (mode < 2)
    {
        g.saveState();g.reduceClipRegion(r.toNearestInt());
        if (!wave.empty())
        {
            const double samplesPerPixel=(mode?s.pitchTime:s.decay)*24.0/r.getWidth()/zoomX;
            g.setColour(Colour(0xff708090).withAlpha(.6f));
            for(int i=0;i<int(r.getWidth());++i){
                size_t a=std::min(wave.size()-1,size_t(i*samplesPerPixel));
                size_t b=std::min(wave.size(),std::max(a+1,size_t((i+1)*samplesPerPixel)));
                float lo=wave[a][0],hi=lo;
                for(size_t k=a;k<b;++k){lo=std::min(lo,wave[k][0]);hi=std::max(hi,wave[k][0]);}
                float top=r.getCentreY()-hi*r.getHeight()*.45f*float(zoomY),bottom=r.getCentreY()-lo*r.getHeight()*.45f*float(zoomY);
                g.drawVerticalLine(int(r.getX())+i,top,std::max(top+.8f,bottom));
            }
        }
        auto &e = mode ? s.pitch : s.amp;
        Path line;
        for (int i = 0; i < int(r.getWidth()); ++i)
        {
            float y = r.getBottom() -
                      float(e.value(double(i) / r.getWidth() / zoomX) * zoomY) * r.getHeight();
            if (i == 0)
                line.startNewSubPath(r.getX(), y);
            else
                line.lineTo(r.getX() + i, y);
        }
        g.setColour(acid);
        g.strokePath(line, PathStrokeType(2));
        for (int i = 0; i < e.count; ++i)
        {
            auto n = e.points[i];
            auto x = r.getX() + float(n.t * zoomX) * r.getWidth(),
                 y = r.getBottom() - float(n.v * zoomY) * r.getHeight();
            g.fillEllipse(x - 4, y - 4, 8, 8);
        }
        g.restoreState();
        g.setColour(muted);
        g.setFont(uiFont(10));
        for (int i = 0; i <= 4; ++i)
        {
            double t = (mode ? s.pitchTime : s.decay) * i / 4 / zoomX;
            g.drawText(String(roundToInt(t)) + " ms", jlimit(0,getWidth()-60,int(r.getX() + i * r.getWidth() / 4) - 30),
                       getHeight() - 18, 60, 16, Justification::centred);
        }
        g.drawText(mode ? String(roundToInt(s.pitchDepth / zoomY))+" st" : String(1.0/zoomY,1),0,1,54,16,Justification::left);
        g.drawText("0",0,int(r.getBottom())-8,22,16,Justification::left);
    }
    else
    {
        g.saveState();g.reduceClipRegion(r.toNearestInt());
        const double sampleRate = p.getSampleRate() > 0 ? p.getSampleRate() : 48000.;
        auto xFor = [&](double frequency) { return r.getX() + float(std::log(frequency / 20.) / std::log(1000.)) * r.getWidth(); };
        auto yFor = [&](double gain) { return r.getY() + float((18. - gain) / 78.) * r.getHeight(); };
        g.setColour(screen); g.fillRect(r);
        for (double f : {20.,50.,100.,200.,500.,1000.,2000.,5000.,10000.,20000.}) {
            g.setColour(border.withAlpha(.6f)); g.drawVerticalLine(int(xFor(f)),r.getY(),r.getBottom());
        }
        for (int d : {12,0,-12,-24,-36,-48,-60}) {
            g.setColour(d == 0 ? muted.withAlpha(.7f) : border.withAlpha(.45f));
            g.drawHorizontalLine(int(yFor(d)),r.getX(),r.getRight());
        }
        Path path, spec, individual;
        for (int i = 0; i <= int(r.getWidth()); ++i) {
            const double freq = 20 * pow(1000., double(i) / r.getWidth());
            const float x = r.getX() + i;
            const float y = yFor(peerk::toDb(peerk::eqMagnitude(s,freq,sampleRate)));
            auto band = s.bands[selectedBand]; band.enabled = true;
            const float by = yFor(peerk::toDb(peerk::eqBandMagnitude(band,freq,sampleRate)));
            if (i == 0) { path.startNewSubPath(x,y); individual.startNewSubPath(x,by); }
            else { path.lineTo(x,y); individual.lineTo(x,by); }
            const int bin = jlimit(0,1023,int(freq / (sampleRate * .5) * 1024));
            const float sy = r.getBottom() - jlimit(0.f,1.f,(spectrum[size_t(bin)]+90)/90) * r.getHeight();
            if(i == 0) spec.startNewSubPath(x,sy); else spec.lineTo(x,sy);
        }
        g.setColour(muted.withAlpha(.4f)); g.strokePath(spec,PathStrokeType(1));
        g.setColour(acid.withAlpha(.24f)); g.strokePath(individual,PathStrokeType(1));
        g.setColour(s.eqOn ? acid : muted); g.strokePath(path,PathStrokeType(2.1f));
        g.restoreState();
        for (int i = 0; i < 6; ++i) {
            const auto& b = s.bands[i]; const float x = xFor(b.freq);
            const float y = yFor(peerk::usesGain(b) ? b.gain : 0.);
            const bool active = s.eqOn && b.enabled;
            g.setColour(active ? acid : screen);g.fillEllipse(x-8,y-8,16,16);
            g.setColour(i == selectedBand ? ink : (active ? acid : muted));
            g.drawEllipse(x-9,y-9,18,18,i == selectedBand ? 1.7f : 1.f);
            g.setColour(active ? screen : muted);g.setFont(uiFont(10));
            g.drawText(String(i+1),int(x)-8,int(y)-8,16,16,Justification::centred);
        }
        g.setColour(muted);g.setFont(uiFont(9.5f));
        for (double f : {20.,100.,1000.,10000.,20000.}) {
            auto label = f >= 1000 ? String(f/1000,0)+"k" : String(f,0);
            g.drawText(label,jlimit(0,getWidth()-40,int(xFor(f))-20),getHeight()-18,40,16,Justification::centred);
        }
        for(int d : {12,0,-24,-48}) g.drawText(String(d),0,int(yFor(d))-7,25,14,Justification::centredRight);
        g.drawText("Hz",getWidth()-24,getHeight()-18,24,16,Justification::centredRight);
        g.drawText("dB",0,0,25,14,Justification::centredRight);
    }
}
void EnvelopeView::mouseDown(const MouseEvent &e)
{
    finishGesture();
    auto r = getLocalBounds().toFloat().reduced(28, 20);
    auto s = p.currentSettings();
    float distance = 18;
    selected = -1;
    if (mode == 2)
    {
        for (int i = 0; i < 6; ++i)
        {
            auto b = s.bands[i];
            Point<float> pt{r.getX() + float(log(b.freq / 20) / log(1000)) * r.getWidth(),
                            r.getY() + float((18. - (peerk::usesGain(b) ? b.gain : 0.)) / 78.) * r.getHeight()};
            auto d = pt.getDistanceFrom(e.position);
            if (d < distance)
            {
                distance = d;
                selected = i;
            }
        }
        if (selected >= 0) {
            selectedBand = selected;
            if (onBandSelected) onBandSelected(selected);
            const auto prefix = "eq" + std::to_string(selected);
            if (e.mods.isPopupMenu()) {
                p.setParam(prefix + "on", s.bands[selected].enabled ? 0.f : 1.f);
                selected = -1; repaint(); return;
            }
            gestures.push_back(prefix + "freq");
            if (peerk::usesGain(s.bands[selected])) gestures.push_back(prefix + "gain");
            for (const auto& id : gestures) if (auto* parameter = p.state.getParameter(id)) parameter->beginChangeGesture();
            repaint();
        }
    }
    else
    {
        auto &env = mode ? s.pitch : s.amp;
        for (int i = 0; i < env.count; ++i)
        {
            auto n = env.points[i];
            Point<float> pt{r.getX() + float(n.t * zoomX) * r.getWidth(),
                            r.getBottom() - float(n.v * zoomY) * r.getHeight()};
            float d = pt.getDistanceFrom(e.position);
            if (d < distance)
            {
                distance = d;
                selected = i;
            }
        }
        if (e.mods.isPopupMenu() && selected > 0 && selected < env.count - 1)
        {
            auto prefix = mode ? "pitch" : "amp";
            for (int i = selected; i < env.count - 1; ++i)
            {
                auto n = env.points[i + 1];
                p.setParam(std::string(prefix) + std::to_string(i) + "t", float(n.t));
                p.setParam(std::string(prefix) + std::to_string(i) + "v", float(n.v));
                p.setParam(std::string(prefix) + std::to_string(i) + "c", float(n.curve));
                p.setParam(std::string(prefix) + std::to_string(i) + "m", float(n.mode));
            }
            p.setParam(std::string(prefix) + "Count", float(env.count - 1));
            selected = -1;
            repaint();
        }
    }
}
void EnvelopeView::mouseDrag(const MouseEvent &e)
{
    if (selected < 0)
        return;
    auto r = getLocalBounds().toFloat().reduced(28, 20);
    float x = float(peerk::clamp((e.x - r.getX()) / r.getWidth(), 0, 1)),
          y = float(peerk::clamp((r.getBottom() - e.y) / r.getHeight(), 0, 1));
    if (mode == 2)
    {
        auto n = "eq" + std::to_string(selected);
        auto update = [&](const std::string& id, float value) {
            if (auto* parameter = p.state.getParameter(id)) parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
        };
        update(n + "freq", 20 * pow(1000.f, x));
        if (peerk::usesGain(p.currentSettings().bands[selected])) update(n + "gain", jlimit(-18.f,18.f,y * 78.f - 60.f));
    }
    else
    {
        auto s = p.currentSettings();
        auto &env = mode ? s.pitch : s.amp;
        auto prefix = std::string(mode ? "pitch" : "amp") + std::to_string(selected);
        double t = x / zoomX;
        if (selected == 0)
            t = 0;
        else if (selected == env.count - 1)
            t = 1;
        else
        {
            double lo = env.points[selected - 1].t + .001, hi = env.points[selected + 1].t - .001;
            t = lo <= hi ? peerk::clamp(t, lo, hi) : env.points[selected].t;
        }
        p.setParam(prefix + "t", float(t));
        p.setParam(prefix + "v", float(y / zoomY));
    }
    repaint();
}
void EnvelopeView::finishGesture() {
    for (const auto& id : gestures) if (auto* parameter = p.state.getParameter(id)) parameter->endChangeGesture();
    gestures.clear();
}
void EnvelopeView::mouseUp(const MouseEvent &) { finishGesture(); selected = -1; }
void EnvelopeView::mouseDoubleClick(const MouseEvent &e)
{
    if (mode == 2) {
        finishGesture();
        if (selected >= 0) p.setParam("eq" + std::to_string(selected) + "on", p.currentSettings().bands[selected].enabled ? 0.f : 1.f);
        selected = -1; repaint(); return;
    }
    auto s = p.currentSettings();
    auto env = mode ? s.pitch : s.amp;
    if (env.count >= 8)
        return;
    auto r = getLocalBounds().toFloat().reduced(28, 20);
    double t = peerk::clamp((e.x - r.getX()) / r.getWidth() / zoomX, .001, .999);
    for (int i = 0; i < env.count; ++i)
        if (std::abs(env.points[i].t - t) < .003)
            return;
    int index = 1;
    while (index < env.count && env.points[index].t < t)
        ++index;
    for (int i = env.count; i > index; --i)
        env.points[i] = env.points[i - 1];
    env.points[index] = {t, peerk::clamp((r.getBottom() - e.y) / r.getHeight() / zoomY, 0, 1), 0,
                         1};
    ++env.count;
    std::string prefix = mode ? "pitch" : "amp";
    for (int i = 0; i < env.count; ++i)
    {
        auto n = prefix + std::to_string(i);
        p.setParam(n + "t", float(env.points[i].t));
        p.setParam(n + "v", float(env.points[i].v));
        p.setParam(n + "c", float(env.points[i].curve));
        p.setParam(n + "m", float(env.points[i].mode));
    }
    p.setParam(prefix + "Count", float(env.count));
    repaint();
}
void EnvelopeView::mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w)
{
    mouseDown(e);
    if (selected < 0)
        return;
    finishGesture();
    auto s = p.currentSettings();
    if (mode == 2)
        p.setParam("eq" + std::to_string(selected) + "q",
                   float(peerk::clamp(s.bands[selected].q + w.deltaY * 3, .1, 12)));
    else
    {
        auto &env = mode ? s.pitch : s.amp;
        auto n = std::string(mode ? "pitch" : "amp") + std::to_string(selected);
        p.setParam(n + "c", float(peerk::clamp(env.points[selected].curve + w.deltaY, -1, 1)));
    }
    selected = -1;
    repaint();
}
PresetNameDialog::PresetNameDialog(bool es,const String& current) : spanish(es)
{
    setComponentID("renameDialog");
    for(auto* c:std::initializer_list<Component*>{&name,&confirm,&cancel})addAndMakeVisible(c);
    name.setFont(uiFont(16));name.setText(current,false);name.setInputRestrictions(80);
    confirm.setButtonText(es?"RENOMBRAR":"RENAME");
    cancel.setButtonText(String::fromUTF8(es?"Cancelar":"Cancel"));
    confirm.onClick=[this]{if(name.getText().trim().isNotEmpty())exitModalState(1);};
    cancel.onClick=[this]{exitModalState(0);};
    name.onReturnKey=[this]{confirm.onClick();};name.onEscapeKey=[this]{cancel.onClick();};
    name.onTextChange=[this]{confirm.setEnabled(name.getText().trim().isNotEmpty());};
}
void PresetNameDialog::resized()
{
    const auto card=getLocalBounds().withSizeKeepingCentre(480,210);
    name.setBounds(card.getX()+24,card.getY()+88,432,34);
    cancel.setBounds(card.getRight()-252,card.getY()+148,108,34);
    confirm.setBounds(card.getRight()-132,card.getY()+148,108,34);
}
void PresetNameDialog::paint(Graphics& g)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    const auto card=getLocalBounds().withSizeKeepingCentre(480,210);
    g.fillAll(Colours::black.withAlpha(.62f));
    g.setColour(panel);g.fillRect(card);
    g.setColour(border);g.drawRect(card,1);
    g.setColour(acid);g.fillRect(card.getX(),card.getY(),4,210);
    g.setColour(ink);g.setFont(brandFont(25));
    g.drawText(spanish?"RENOMBRAR":"RENAME",card.reduced(24).withHeight(30),Justification::left);
    g.setColour(muted);g.setFont(uiFont(13));
    g.drawText(String::fromUTF8(spanish?"Escribe el nuevo nombre del preset.":"Enter the new preset name."),
               card.withTrimmedTop(56).reduced(24,0).withHeight(22),Justification::left);
}
PeerkEditor::PeerkEditor(PeerkProcessor &proc,const File& customPresetFolder) : AudioProcessorEditor(proc), p(proc), envelope(p)
{
    look.spanish = bool(p.state.state.getProperty("uiSpanish",true));
    look.metal=bool(p.state.state.getProperty("uiMetal",false));
    look.updateTheme(bool(p.state.state.getProperty("uiLight",false)));
    setLookAndFeel(&look);
    setResizable(true, true);
    setResizeLimits(1008,765,1680,1275);
    getConstrainer()->setFixedAspectRatio(1120./850.);
    setSize(1120,850);
    for (auto *c : std::initializer_list<Component *>{
             &envelope,     &amp,    &pitch,   &eq,          &audition,   &generate,
             &mutate,       &random, &undo,    &redo,        &lockButton, &ab,
             &style, &preset, &previousPreset, &nextPreset, &tab,     &layer,       &curve,      &format,
             &rate,         &eqBand, &load,    &save,        &rename,     &remove,
             &exportButton, &batch,  &dragWav, &description, &presetName, &status,
             &language, &skin, &theme, &brand, &meters,       &zoomH,  &zoomV,   &duration,    &headroom,   &normalize})
        addAndMakeVisible(c);
    auto add = [&](auto &vec, std::initializer_list<const char *> ids)
    {
        for (auto id : ids)
        {
            vec.push_back(std::make_unique<ParameterControl>(p, id, locked));
            addAndMakeVisible(*vec.back());
        }
    };
    add(shape,{"tune","decay","pitchDepth","pitchTime","attack","transient","sub","drive"});
    add(master,{"output","limit"});
    for(auto* b:{&amp,&pitch,&eq}){b->setClickingTogglesState(true);b->setRadioGroupId(1001);}
    amp.setToggleState(true,dontSendNotification);
    audition.setComponentID("audition");
    status.setFont(uiFont(10.5f)); meters.setFont(uiFont(11.f));
    meters.setJustificationType(Justification::centredLeft);
    description.setFont(uiFont(12.f));presetName.setFont(uiFont(12.f));
    preset.setComponentID("preset");presetName.setComponentID("presetName");
    rename.setComponentID("rename");save.setComponentID("save");status.setComponentID("status");
    previousPreset.setComponentID("previousPreset");nextPreset.setComponentID("nextPreset");
    previousPreset.onClick=[this]{const int n=preset.getNumItems(),i=preset.getSelectedItemIndex();if(n)preset.setSelectedItemIndex(i<0?n-1:(i+n-1)%n,sendNotificationSync);};
    nextPreset.onClick=[this]{const int n=preset.getNumItems();if(n)preset.setSelectedItemIndex((preset.getSelectedItemIndex()+1)%n,sendNotificationSync);};
    preset.setTooltip("Saved presets");style.setTooltip("Starting point for Generate");
    tab.setMinimumTabScaleFactor(.75);
    for (int i = 0; i < 6; ++i) {
        auto& button = bandPower[i]; addAndMakeVisible(button);
        button.setButtonText(String(i+1)); button.setComponentID("eqBandPower"+String(i));
        button.setClickingTogglesState(true);
        bandLinks[i] = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"eq"+String(i)+"on",button);
        button.onClick = [this,i] { eqBand.setSelectedId(i+1,sendNotificationSync); envelope.selectedBand=i; envelope.repaint(); };
    }
    for (auto* button : {&lowCut,&highCut,&eqPower}) addAndMakeVisible(button);
    lowCut.setComponentID("lowCut"); highCut.setComponentID("highCut"); eqPower.setComponentID("eqPower");
    eqPower.setClickingTogglesState(true);
    eqPowerLink=std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state,"eqOn",eqPower);
    auto cut = [this](int band,int type) {
        auto current = p.currentSettings().bands[band]; auto prefix = "eq"+std::to_string(band);
        const bool wasCut = current.type == type;
        if (!wasCut) { p.setParam(prefix+"type",float(type));p.setParam(prefix+"slope",2);p.setParam(prefix+"q",.707f); }
        p.setParam(prefix+"on",wasCut && current.enabled ? 0.f : 1.f);
        eqBand.setSelectedId(band+1,sendNotificationSync);envelope.selectedBand=band;
        updateEqControls();envelope.repaint();
    };
    lowCut.onClick=[cut]{cut(0,1);}; highCut.onClick=[cut]{cut(5,2);};
    envelope.onBandSelected=[this](int band){eqBand.setSelectedId(band+1,sendNotificationSync);};
    amp.onClick = [this]
    {
        amp.setToggleState(true,dontSendNotification);
        envelope.mode = 0;
        curve.setEnabled(true);zoomH.setEnabled(true);zoomV.setEnabled(true);
        resized(); envelope.repaint();
    };
    pitch.onClick = [this]
    {
        pitch.setToggleState(true,dontSendNotification);
        envelope.mode = 1;
        curve.setEnabled(true);zoomH.setEnabled(true);zoomV.setEnabled(true);
        resized(); envelope.repaint();
    };
    eq.onClick = [this]
    {
        eq.setToggleState(true,dontSendNotification);
        envelope.mode = 2;
        curve.setEnabled(false);zoomH.setEnabled(false);zoomV.setEnabled(false);
        tab.setSelectedId(7);
        resized(); envelope.repaint();
    };
    audition.onClick = [this] { p.trigger.store(1); };
    for (int i = 0; i < 20; ++i)
        style.addItem(peerk::styles[i], i + 1);
    style.setSelectedId(1);
    style.setTooltip("Peerk Kicks: oscillator, envelope, noise and effect presets");
    generate.onClick = [this]
    {
        auto v = peerk::generate(style.getSelectedId() - 1, ++seed);
        if (!description.isEmpty())
            v = peerk::interpret(description.getText().toStdString(), v);
        change(v);
    };
    mutate.onClick = [this] { change(peerk::mutate(p.values(), ++seed, locked)); };
    random.onClick = [this] { change(peerk::generate(int(++seed % 20), seed * 7919)); };
    lockButton.onClick = [this]
    {
        if (locked.size() == p.specs.size())
            locked.clear();
        else
            for (auto &s : p.specs)
                locked.insert(s.id);
        lockButton.setButtonText(tr(locked.empty() ? "LOCK ALL" : "UNLOCK ALL"));
        for(auto& c:shape)c->refresh(look.spanish);for(auto& c:master)c->refresh(look.spanish);
        rebuildSecondary();
    };
    undo.onClick = [this]
    {
        if (historyIndex > 0)
        {
            --historyIndex;
            p.apply(history[size_t(historyIndex)]);
        }
    };
    redo.onClick = [this]
    {
        if (historyIndex + 1 < int(history.size()))
            p.apply(history[size_t(++historyIndex)]);
    };
    slotA = slotB = p.values();
    ab.onClick = [this]
    {
        if (isB)
        {
            slotB = p.values();
            p.apply(slotA);
        }
        else
        {
            slotA = p.values();
            p.apply(slotB);
        }
        isB = !isB;
        ab.setButtonText(tr(isB ? "B active" : "A active"));
    };
    eqBand.addItemList({"EQ 1", "EQ 2", "EQ 3", "EQ 4", "EQ 5", "EQ 6"}, 1);
    eqBand.setSelectedId(1);
    eqBand.onChange = [this] { envelope.selectedBand=jlimit(1,6,eqBand.getSelectedId())-1;rebuildSecondary();envelope.repaint(); };
    tab.addItemList({"SYNTH", "LAYERS", "TRANSIENT", "DISTORTION", "DYNAMICS", "MODULATION", "FX",
                     "ANALYZER", "EXPORT"},
                    1);
    tab.setSelectedId(1);
    tab.onChange = [this] { rebuildSecondary(); };
    layer.addItemList({"SUB", "BODY", "PUNCH", "CLICK", "TEXTURE"}, 1);
    layer.setSelectedId(2);
    layer.onChange = [this] { rebuildSecondary(); };
    curve.addItemList({"Linear", "Exponential", "Bezier"}, 1);
    curve.setSelectedId(2);
    curve.onChange = [this]
    {
        if (envelope.mode < 2)
            for (int i = 0; i < 8; ++i)
                p.setParam(std::string(envelope.mode ? "pitch" : "amp") + std::to_string(i) + "m",
                           float(curve.getSelectedId() - 1));
    };
    curve.setTooltip("Curve mode for all segments; wheel on node adjusts curvature. Double click "
                     "empty space adds point; right click interior node deletes.");
    zoomH.setRange(1, 4, .01);
    zoomH.setValue(1);
    zoomV.setRange(1, 4, .01);
    zoomV.setValue(1);
    for (auto *z : {&zoomH, &zoomV})
    {
        z->setSliderStyle(Slider::LinearHorizontal);
        z->setTextBoxStyle(Slider::NoTextBox, false, 0, 0);
    }
    zoomH.onValueChange = [this]
    {
        envelope.zoomX = zoomH.getValue();
        envelope.repaint();
    };
    zoomV.onValueChange = [this]
    {
        envelope.zoomY = zoomV.getValue();
        envelope.repaint();
    };
    zoomH.setTooltip("Horizontal zoom");
    zoomV.setTooltip("Vertical zoom");
    format.addItemList({"16 bit PCM", "24 bit PCM", "32 bit float"}, 1);
    format.setSelectedId(2);
    rate.addItemList({"44100 Hz", "48000 Hz", "96000 Hz"}, 1);
    rate.setSelectedId(2);
    duration.setRange(.1, 10, .01);
    duration.setValue(2.5);
    duration.setTextValueSuffix(" s");
    headroom.setRange(-24, 0, .1);
    headroom.setValue(-1);
    duration.setColour(Slider::textBoxTextColourId,ink);
    headroom.setColour(Slider::textBoxTextColourId,ink);
    headroom.setTextValueSuffix(" dBFS");
    exportButton.onClick = [this] { exportWav(false); };
    batch.onClick = [this] { exportWav(true); };
    dragWav.onClick = [this]
    {
        if (lastExport.existsAsFile())
            DragAndDropContainer::performExternalDragDropOfFiles({lastExport.getFullPathName()},
                                                                 false, this);
        else
            setStatus(tr("Export a WAV first."));
    };
    description.setTextToShowWhenEmpty(
        "140 BPM, grave profundo, ataque seco, cola corta", Colour(0xff7b8186));
    description.setTooltip("Local rule interpreter: BPM, profundo/deep, seco/dry, "
                           "corta/short, larga/long, analog, rumble. Unknown words are ignored.");
    presetName.setText("Peerk Kicks 01");
    save.onClick = [this] { savePreset(); };
    load.onClick = [this] { loadPreset(); };
    preset.onChange = [this] { loadPreset(); };
    rename.onClick = [this] { renamePreset(); };
    remove.onClick = [this]
    {
        const auto files = presetFiles;
        int i = preset.getSelectedItemIndex();
        if (isPositiveAndBelow(i, files.size()))
        {
            auto f = files[i];
            AlertWindow::showAsync(MessageBoxOptions()
                                       .withTitle(tr("Delete preset?"))
                                       .withMessage(f.getFileNameWithoutExtension())
                                       .withButton(tr("Delete"))
                                       .withButton(tr("Cancel")),
                                   [safe = Component::SafePointer<PeerkEditor>(this), f](int result)
                                   {
                                       if (safe && result == 1)
                                       {
                                           f.deleteFile();
                                           safe->refreshPresets();
                                       }
                                   });
        }
    };
    presetFolder = customPresetFolder != File() ? customPresetFolder
        : File::getSpecialLocation(File::userApplicationDataDirectory)
            .getChildFile("PEERK/PeerkKickEnginePure2/Presets");
    presetFolder.createDirectory();
    // Refresh only untouched factory files. User patches and DAW sessions keep their texture level.
    for (int i = 0; i < 20; ++i) {
        auto file=presetFolder.getChildFile(String(i+1).paddedLeft('0',3)+"_"+String(peerk::styles[i]).replaceCharacter(' ','_')+".pkepreset");
        bool writeFactory=!file.existsAsFile();
        if(!writeFactory) if(auto xml=XmlDocument::parse(file)) {
            auto legacy=peerk::defaults();auto specs=peerk::parameterList();
            for(size_t k=0;k<std::size(peerk::fittedPresets[0]);++k)legacy[specs[k].id]=peerk::fittedPresets[i][k];
            bool untouched=xml->hasTagName("PEERK_STATE");int checked=0;
            for(auto* child:xml->getChildIterator())if(child->hasTagName("PARAM")){
                auto id=child->getStringAttribute("id").toStdString();auto found=legacy.find(id);
                if(found==legacy.end()||std::abs(child->getDoubleAttribute("value")-found->second)>1.e-5)untouched=false;
                ++checked;
            }
            writeFactory=untouched && checked>=int(std::size(peerk::fittedPresets[0]));
        }
        if(writeFactory) {
            auto v=peerk::generate(i,0);ValueTree tree("PEERK_STATE");
            tree.setProperty("category",peerk::styles[i],nullptr);
            for(auto&a:v){ValueTree c("PARAM");c.setProperty("id",String(a.first),nullptr);c.setProperty("value",a.second,nullptr);tree.addChild(c,-1,nullptr);}
            if(auto previous=XmlDocument::parse(file))
                tree.setProperty("displayName",previous->getStringAttribute("displayName"),nullptr);
            if(auto xml=tree.createXml())xml->writeTo(file);
        }
    }
    refreshPresets(File(p.state.state.getProperty("uiPresetFile").toString()));
    if(preset.getSelectedItemIndex()<0 && preset.getNumItems()>0)preset.setSelectedItemIndex(0,dontSendNotification);
    presetName.setText(preset.getText(),false);
    history.push_back(p.values());
    historyIndex = 0;
    skin.setComponentID("skin");skin.addItem("Classic",1);skin.addItem("Metal",2);
    skin.setSelectedId(look.metal?2:1,dontSendNotification);
    skin.onChange=[this]{look.metal=skin.getSelectedId()==2;p.state.state.setProperty("uiMetal",look.metal,nullptr);look.updateTheme(look.light);refreshInterface();};
    language.setComponentID("language");theme.setComponentID("theme");
    language.addItem(String::fromUTF8("Español"),1);language.addItem("English",2);
    language.setSelectedId(look.spanish?1:2,dontSendNotification);
    language.onChange=[this]{look.spanish=language.getSelectedId()==1;p.state.state.setProperty("uiSpanish",look.spanish,nullptr);refreshInterface();};
    theme.onClick=[this]{look.updateTheme(!look.light);p.state.state.setProperty("uiLight",look.light,nullptr);refreshInterface();};
    refreshInterface();
    startTimerHz(20);
}
PeerkEditor::~PeerkEditor()
{
    stopTimer();
    renameDialog.reset();
    if (previewJob.valid())
        previewJob.wait();
    if (exportJob.valid())
        exportJob.wait();
    setLookAndFeel(nullptr);
}
void PeerkEditor::setStatus(String text)
{
    status.setText(text, dontSendNotification);
}
void PeerkEditor::change(const peerk::Values &input)
{
    auto v = input, current = p.values();
    for (auto &id : locked)
        v[id] = current[id];
    history.resize(size_t(historyIndex + 1));
    if (history.empty() || history.back() != current)
        history.push_back(current);
    history.push_back(v);
    historyIndex = int(history.size()) - 1;
    p.apply(v);
}
void PeerkEditor::refreshPresets(const File& selected)
{
    File keep=selected;
    if(keep==File() && isPositiveAndBelow(preset.getSelectedItemIndex(),presetFiles.size()))
        keep=presetFiles[preset.getSelectedItemIndex()];
    preset.clear(dontSendNotification);
    presetFiles=presetFolder.findChildFiles(File::findFiles,false,"*.pkepreset");
    presetFiles.sort();
    for(int i=0;i<presetFiles.size();++i) {
        preset.addItem(presetTitle(presetFiles[i]),i+1);
        if(presetFiles[i]==keep)preset.setSelectedItemIndex(i,dontSendNotification);
    }
    previousPreset.setEnabled(!presetFiles.isEmpty());nextPreset.setEnabled(!presetFiles.isEmpty());
}
void PeerkEditor::renamePreset()
{
    const int index=preset.getSelectedItemIndex();
    if(!isPositiveAndBelow(index,presetFiles.size())){setStatus(tr("Select a preset."));return;}
    if(renameDialog){renameDialog->toFront(true);return;}
    const File file=presetFiles[index];
    renameDialog=std::make_unique<PresetNameDialog>(look.spanish,presetTitle(file));
    addAndMakeVisible(*renameDialog);
    renameDialog->setBounds(getLocalBounds());
    renameDialog->toFront(false);
    const auto [bg,panel,border,acid,ink,muted,screen]=look.colours;
    renameDialog->name.setColour(TextEditor::backgroundColourId,screen);
    renameDialog->name.setColour(TextEditor::textColourId,ink);
    renameDialog->enterModalState(true,ModalCallbackFunction::create(
        [safe=Component::SafePointer<PeerkEditor>(this),file](int result){
            if(!safe || !safe->renameDialog)return;
            const auto name=safe->renameDialog->name.getText().trim();
            safe->renameDialog.reset();
            if(result!=1)return;
            if(name.isEmpty()){safe->setStatus(String::fromUTF8(safe->look.spanish?"Escribe un nombre.":"Enter a name."));return;}
            for(const auto& other:safe->presetFolder.findChildFiles(File::findFiles,false,"*.pkepreset"))
                if(other!=file && presetTitle(other).equalsIgnoreCase(name)){
                    safe->setStatus(safe->tr("Name already exists."));return;
                }
            auto xml=XmlDocument::parse(file);
            if(!xml || !xml->hasTagName("PEERK_STATE")){safe->setStatus(safe->tr("Invalid preset."));return;}
            xml->setAttribute("displayName",name);
            if(!xml->writeTo(file)){safe->setStatus(safe->tr("Preset write failed."));return;}
            safe->refreshPresets(file);
            safe->presetName.setText(name,false);
            safe->p.state.state.setProperty("uiPresetFile",file.getFullPathName(),nullptr);
            safe->setStatus(safe->tr("Renamed.")+" "+name);
        }),false);
    renameDialog->name.grabKeyboardFocus();
    renameDialog->name.selectAll();
}
void PeerkEditor::savePreset()
{
    if(presetName.getText().trim().isEmpty()) {
        setStatus(String::fromUTF8(look.spanish?"Escribe un nombre.":"Enter a name."));return;
    }
    auto file = presetFolder.getNonexistentChildFile(
        File::createLegalFileName(presetName.getText()), ".pkepreset", false);
    MemoryBlock data;
    p.getStateInformation(data);
    auto xml = AudioProcessor::getXmlFromBinary(data.getData(), int(data.getSize()));
    if (xml)
    {
        xml->setAttribute("category", style.getText());
        xml->setAttribute("displayName",file.getFileNameWithoutExtension());
        if (xml->writeTo(file))
        {
            refreshPresets(file);
            presetName.setText(presetTitle(file),false);
            p.state.state.setProperty("uiPresetFile",file.getFullPathName(),nullptr);
            setStatus(tr("Saved: ") + file.getFileName());
        }
        else
            setStatus(tr("Preset write failed."));
    }
}
void PeerkEditor::loadPreset()
{
    const auto files=presetFiles;
    int i = preset.getSelectedItemIndex();
    if (!isPositiveAndBelow(i, files.size()))
    {
        setStatus(tr("Select a preset."));
        return;
    }
    auto xml = XmlDocument::parse(files[i]);
    if (!xml || !xml->hasTagName("PEERK_STATE"))
    {
        setStatus(tr("Invalid preset."));
        return;
    }
    MemoryBlock bytes;
    AudioProcessor::copyXmlToBinary(*xml, bytes);
    const auto savedSpanish=look.spanish,savedLight=look.light,savedMetal=look.metal;
    p.setStateInformation(bytes.getData(), int(bytes.getSize()));
    p.state.state.setProperty("uiSpanish",savedSpanish,nullptr);
    p.state.state.setProperty("uiLight",savedLight,nullptr);
    p.state.state.setProperty("uiMetal",savedMetal,nullptr);
    p.state.state.setProperty("uiPresetFile",files[i].getFullPathName(),nullptr);
    presetName.setText(presetTitle(files[i]),false);
    const auto category=xml->getStringAttribute("category");
    for(int j=0;j<style.getNumItems();++j)if(style.getItemText(j)==category)style.setSelectedItemIndex(j,dontSendNotification);
    setStatus(tr("Loaded ") + presetTitle(files[i]));
}
void PeerkEditor::filesDropped(const StringArray &files, int, int)
{
    (void)files;setStatus(tr("Pure synthesis: WAV import is disabled."));
}
void PeerkEditor::rebuildSecondary()
{
    secondary.clear();
    int t = tab.getSelectedId();
    StringArray ids;
    switch (t)
    {
    case 1:
        ids = {"wave",       "phase",   "drift",   "pitchDepth", "pitchTime", "attack",
               "sustain",    "release", "oneShot", "poly",       "tracking",  "root",
               "oversample", "input",   "output",  "polarity"};
        break;
    case 2:
    {
        auto n = "l" + String(jlimit(1,5,layer.getSelectedId()) - 1);
        for (auto suffix : {"gain", "tune", "length", "phase", "drive", "mute", "solo",
                            "attack", "curve"})
            ids.add(n + suffix);
        break;
    }
    case 3:
        ids = {"transient", "snap",   "pitchTime", "attack",  "l2gain",
               "l3gain",    "l4gain", "l3length",  "l4length"};
        break;
    case 4:
        ids = {"algorithm", "drive", "driveMix", "driveHP", "driveLP", "clip"};
        break;
    case 5:
        ids = {"threshold", "ratio", "compAttack", "compRelease", "makeup", "knee", "detector", "compMix", "gate", "expander", "snap", "multiComp", "limit", "output"};
        break;
    case 6:
        ids = {"followDrive", "modDepth", "modRate", "drift", "phase", "tracking", "root"};
        break;
    case 7:
        envelope.mode=2;eq.setToggleState(true,dontSendNotification);
        curve.setEnabled(false);zoomH.setEnabled(false);zoomV.setEnabled(false);
        for (auto suffix : {"on", "freq", "gain", "q", "type", "slope"})
            ids.add("eq" + String(jlimit(1,6,eqBand.getSelectedId()) - 1) + suffix);
        ids.addArray({"rumble", "bpm", "sync", "rumbleTime", "rumbleFeedback", "width", "eqOn", "mono", "bassMono"});
        break;
    default:
        break;
    }
    for (auto &id : ids)
    {
        secondary.push_back(std::make_unique<ParameterControl>(p, id.toStdString(), locked));
        addAndMakeVisible(*secondary.back());
        secondary.back()->refresh(look.spanish);
    }
    bool exp = t == 9;
    for (auto *c : std::initializer_list<Component *>{&format, &rate, &duration, &headroom,
                                                      &normalize, &exportButton, &batch, &dragWav})
        c->setVisible(exp);
    layer.setVisible(t == 2);
    eqBand.setVisible(t == 7);
    updateEqControls();
    resized();
    repaint();
}
void PeerkEditor::exportWav(bool many)
{
    if (exportJob.valid())
    {
        setStatus(tr("Export is busy."));
        return;
    }
    chooser = std::make_unique<FileChooser>(
        many ? tr("Export variations folder") : tr("Export kick WAV"),
        File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Peerk_Kick.wav"),
        "*.wav");
    chooser->launchAsync(
        many ? FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories
             : FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles |
                   FileBrowserComponent::warnAboutOverwriting,
        [safe = Component::SafePointer<PeerkEditor>(this), many](const FileChooser &fc)
        {
            if (!safe)
                return;
            auto file = fc.getResult();
            if (file == File())
                return;
            auto vals = safe->p.values();
            auto samples = safe->p.copySamples();
            int rates[] = {44100, 48000, 96000}, bits[] = {16, 24, 32};
            int sr = rates[safe->rate.getSelectedId() - 1],
                bit = bits[safe->format.getSelectedId() - 1];
            double secs = safe->duration.getValue(), hr = safe->headroom.getValue();
            bool norm = safe->normalize.getToggleState();
            auto locks = safe->locked;
            safe->lastExport = many ? file.getChildFile("Peerk_01.wav") : file;
            safe->setStatus(safe->tr("Rendering offline..."));
            const bool spanish=safe->look.spanish;
            safe->exportJob = std::async(
                std::launch::async,
                [=]()
                {
                    try
                    {
                        std::array<const peerk::Sample *, 5> ptrs{};
                        for (int i = 0; i < 5; ++i)
                            ptrs[i] = samples[i].get();
                        for (int i = 0; i < (many ? 8 : 1); ++i)
                        {
                            auto v = i ? peerk::mutate(vals, uint32_t(810 + i), locks) : vals;
                            auto audio =
                                peerk::render(peerk::settingsOf(v), sr, secs, norm, hr, ptrs);
                            auto target = many ? file.getNonexistentChildFile(
                                                     "Peerk_" + String(i + 1).paddedLeft('0', 2),
                                                     ".wav", false)
                                               : file;
                            peerk::writeWav(target.getFullPathName().toStdString(), audio, sr, bit);
                        }
                        return peerkui::translate("Export completed: ",spanish) + file.getFullPathName();
                    }
                    catch (const std::exception &e)
                    {
                        return peerkui::translate("Export failed: ",spanish) + e.what();
                    }
                });
        });
}
void PeerkEditor::timerCallback()
{
    bool stateSpanish=bool(p.state.state.getProperty("uiSpanish",look.spanish));
    bool stateLight=bool(p.state.state.getProperty("uiLight",look.light));
    bool stateMetal=bool(p.state.state.getProperty("uiMetal",false));
    if(stateSpanish!=look.spanish||stateLight!=look.light||stateMetal!=look.metal){
        look.spanish=stateSpanish;look.metal=stateMetal;look.updateTheme(stateLight);
        skin.setSelectedId(look.metal?2:1,dontSendNotification);
        language.setSelectedId(look.spanish?1:2,dontSendNotification);refreshInterface();
    }
    updateEqControls();
    p.collectSamples();
    int a, n, b, m;
    p.fifo.prepareToRead(p.fifo.getNumReady(), a, n, b, m);
    auto consume = [&](int start, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            float x = p.scope[size_t(start + i)];
            fftRing[size_t(fftPos++)] = x;
            if (fftPos == 2048)
            {
                fftPos = 0;
                for (int j = 0; j < 2048; ++j)
                    fftData[size_t(j)] =
                        fftRing[size_t(j)] * float(.5 - .5 * cos(twopi * j / 2047));
                std::fill(fftData.begin() + 2048, fftData.end(), 0);
                fft.performFrequencyOnlyForwardTransform(fftData.data());
                for (int j = 0; j < 1024; ++j)
                    envelope.spectrum[size_t(j)] = float(peerk::toDb(fftData[size_t(j)] / 512));
                for (int y = 0; y < 128; ++y)
                {
                    int bin = jlimit(1, 1023, int(pow(1024., double(127 - y) / 127)));
                    float v = jlimit(0.f, 1.f, (envelope.spectrum[size_t(bin)] + 90) / 90);
                    spectrogram.setPixelAt(spectrumColumn, y,
                                           Colour::fromFloatRGBA(v * .95f, v * .60f, v * .33f, 1));
                }
                spectrumColumn = (spectrumColumn + 1) % 512;
            }
            // four-phase windowed-sinc intersample estimate, message thread only
            if (fftPos >= 16)
            {
                for (int phase = 0; phase < 4; ++phase)
                {
                    double sum = 0, norm = 0;
                    for (int k = -7; k <= 8; ++k)
                    {
                        double d = k - phase * .25, w = .5 + .5 * cos(peerk::pi * d / 9),
                               h = std::abs(d) < 1.e-9 ? 1 : sin(peerk::pi * d) / (peerk::pi * d);
                        double c = h * w;
                        sum += fftRing[size_t(fftPos - 9 + k)] * c;
                        norm += c;
                    }
                    truePeak = std::max(truePeak, float(std::abs(sum / std::max(.1, norm))));
                }
            }
        }
    };
    consume(a, n);
    consume(b, m);
    p.fifo.finishedRead(n + m);
    meters.setText(String(look.spanish?"PICO  ":"PEAK  ") + String(peerk::toDb(p.peak.load()), 1) + " dBFS   /   RMS  " +
                       String(peerk::toDb(p.rms.load()), 1) + " dBFS   /   GR  " +
                       String(p.gr.load(), 1) + " dB",
                   dontSendNotification);
    if (previewJob.valid() &&
        previewJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        envelope.wave = previewJob.get();
        auto &w = envelope.wave;
        double best = -1;
        int lagBest = 0;
        size_t start = std::min(w.size() / 2, size_t(2400)),
               count = std::min(size_t(2400),
                                w.size() > start + 960 ? w.size() - start - 960 : size_t(0));
        for (int lag = 160; lag <= 960 && count > 0; ++lag)
        {
            double xy = 0, xx = 0, yy = 0;
            for (size_t i = 0; i < count; ++i)
            {
                double a = w[start + i][0], b = w[start + i + size_t(lag)][0];
                xy += a * b;
                xx += a * a;
                yy += b * b;
            }
            double c = xy / sqrt(xx * yy + 1.e-20);
            if (c > best)
            {
                best = c;
                lagBest = lag;
            }
        }
        measuredFundamental = best > .2f ? 24000.f / float(std::max(1, lagBest)) : 0;
        double high = 0, env = 0;
        size_t peakAt = 0, endAt = 0;
        for (size_t i = 0; i < std::min(w.size(), size_t(4800)); ++i)
        {
            env = .95 * env + .05 * std::abs(w[i][0]);
            if (env > high)
            {
                high = env;
                peakAt = i;
            }
        }
        env = high;
        for (size_t i = peakAt; i < std::min(w.size(), size_t(4800)); ++i)
        {
            env = .95 * env + .05 * std::abs(w[i][0]);
            if (env < high * .5)
            {
                endAt = i;
                break;
            }
        }
        transientMs = endAt > peakAt ? float(endAt - peakAt) / 24.f : 0;
        envelope.repaint();
    }
    if (!previewJob.valid())
    {
        auto v = p.values();
        if (v != lastPreview)
        {
            lastPreview = v;
            auto samples = p.copySamples();
            previewJob = std::async(std::launch::async,
                                    [v, samples]
                                    {
                                        std::array<const peerk::Sample *, 5> ptrs{};
                                        for (int i = 0; i < 5; ++i)
                                            ptrs[i] = samples[i].get();
                                        auto s = peerk::settingsOf(v);
                                        return peerk::render(s, 24000, s.decay * .001 + 0.05, false,
                                                             -1, ptrs);
                                    });
        }
    }
    if (exportJob.valid() &&
        exportJob.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        setStatus(exportJob.get());
    repaint();
}
void PeerkEditor::resized()
{
    if(bool(getProperties()["pvlseDock"])){
        // The original attachments and waveform remain live in both views.
        for(int i=0;i<getNumChildComponents();++i)getChildComponent(i)->setBounds(0,0,0,0);
        previousPreset.setBounds(6,5,28,26);preset.setBounds(38,5,206,26);nextPreset.setBounds(248,5,28,26);
        amp.setBounds(287,5,119,26);pitch.setBounds(410,5,83,26);
        audition.setBounds(501,5,129,26);generate.setBounds(635,5,95,26);ab.setBounds(735,5,63,26);
        envelope.setBounds(6,36,792,103);
        for(size_t n=0;n<shape.size();++n)shape[n]->setBounds(3+int(n)*89,143,88,117);
        if(!master.empty())master[0]->setBounds(715,143,86,117);
        return;
    }
    if(renameDialog)renameDialog->setBounds(getLocalBounds());
    float sx=getWidth()/1120.f,sy=getHeight()/850.f;
    auto set=[&](Component&c,int x,int y,int w,int h){c.setBounds(roundToInt(x*sx),roundToInt(y*sy),roundToInt(w*sx),roundToInt(h*sy));};
    set(brand,36,12,224,53);set(language,276,56,118,23);set(theme,400,56,86,23);set(skin,492,56,128,23);
    set(previousPreset,276,22,30,30);set(preset,310,22,208,30);set(nextPreset,522,22,30,30);set(load,562,22,58,30);set(save,626,22,58,30);
    set(rename,690,22,92,30);set(remove,788,22,68,30);set(ab,1022,22,78,30);
    set(amp,36,94,126,28);set(pitch,168,94,94,28);set(eq,268,94,66,28);
    set(curve,574,94,138,28);set(zoomH,750,94,64,28);set(zoomV,840,94,48,28);
    const bool eqMode=envelope.mode==2;
    curve.setVisible(!eqMode);zoomH.setVisible(!eqMode);zoomV.setVisible(!eqMode);
    lowCut.setVisible(eqMode);highCut.setVisible(eqMode);eqPower.setVisible(eqMode);
    set(eqPower,342,94,64,28);set(lowCut,414,94,124,28);set(highCut,546,94,124,28);
    for(int i=0;i<6;++i){bandPower[i].setVisible(eqMode);set(bandPower[i],684+i*34,94,29,28);}
    set(envelope,36,136,852,142);
    for(size_t i=0;i<shape.size();++i)set(*shape[i],32+int(i)*108,330,106,128);
    if(master.size()==2){set(*master[0],946,114,128,144);set(*master[1],1008,270,80,104);}
    set(audition,936,420,148,30);
    set(meters,36,286,852,18);
    set(tab,20,480,1080,34);
    const int t=tab.getSelectedId();
    const int columns=(t==5?7:8);
    const int usable=(t==2||t==7?910:1056);
    const int cell=usable/columns;
    for(size_t i=0;i<secondary.size();++i){int row=int(i)/columns,col=int(i)%columns;set(*secondary[i],32+col*cell,530+row*94,cell-4,90);}
    if(t==7)for(size_t i=0;i<secondary.size();++i){
        if(i<6)set(*secondary[i],32+int(i)*150,530,146,90);
        else set(*secondary[i],32+int(i-6)*117,624,113,90);
    }
    set(layer,958,558,128,30);set(eqBand,958,558,128,30);
    set(format,40,554,170,30);set(rate,228,554,160,30);set(duration,412,552,218,34);
    set(normalize,656,554,125,30);set(headroom,806,552,270,34);
    set(exportButton,40,630,180,36);set(batch,234,630,170,36);set(dragWav,418,630,170,36);
    set(style,20,742,190,30);set(generate,222,742,102,30);set(mutate,332,742,86,30);set(random,426,742,86,30);
    set(lockButton,520,742,102,30);set(undo,634,742,64,30);set(redo,704,742,64,30);
    set(presetName,830,742,270,30);set(description,20,784,1080,30);set(status,20,822,1080,20);
}
void PeerkEditor::paint(Graphics&g)
{
    const auto [bg,panel,border,acid,ink,muted,screen]=paletteFor(*this);
    g.fillAll(bg);if(bool(getProperties()["pvlseDock"]))return;
    Graphics::ScopedSaveState scoped(g);g.addTransform(AffineTransform::scale(getWidth()/1120.f,getHeight()/850.f));
    g.setGradientFill(ColourGradient(panel.brighter(.1f),0,0,bg,0,850,false));g.fillAll();
    if(look.metal)peerkui::grain(g,{0,0,1120,850},.85f);
    g.setColour(panel.withAlpha(.65f));g.fillRect(0,0,1120,70);g.setColour(border);g.drawHorizontalLine(69,0,1120);
    g.setColour(acid);g.fillRect(20,18,4,44);
    g.setColour(muted);g.setFont(brandFont(16));g.drawText("PEERK",36,12,224,21,Justification::left);
    g.setColour(ink);g.setFont(brandFont(32));g.drawText("KICK ENGINE",36,31,224,34,Justification::left);
    g.setColour(muted);g.setFont(uiFont(10));
    g.drawText(tr("PURE SYNTH"),858,22,142,30,Justification::centredRight);
    box(g,{20,82,884,228},"",look.colours,look.metal);box(g,{20,318,884,148},"",look.colours,look.metal);box(g,{920,82,180,384},tr("OUTPUT"),look.colours,look.metal);
    box(g,{20,514,1080,214},"",look.colours,look.metal);
    g.setFont(uiFont(10));g.setColour(muted);if(envelope.mode!=2){g.drawText("X",732,94,18,28,Justification::centred);g.drawText("Y",822,94,18,28,Justification::centred);}
    g.drawText(tr("NAME"),778,742,46,30,Justification::centred);
    auto meter=[&](int x,float db){
        g.setColour(screen);g.fillRect(x,272,16,116);
        float amount=jlimit(0.f,1.f,(db+60.f)/60.f);int h=roundToInt(amount*116);
        g.setColour(db>=0?Colour(0xffee6262):acid);g.fillRect(x,388-h,16,h);
        g.setColour(border);g.drawRect(x,272,16,116,1);
    };
    meter(940,float(peerk::toDb(p.peak.load())));meter(962,float(peerk::toDb(p.rms.load())));
    g.setFont(uiFont(9));g.setColour(muted);
    for(int i=0;i<=4;++i)g.drawText(String(-15*i),982,266+i*29,24,13,Justification::left);
    g.drawText("PK",938,391,20,16,Justification::centred);g.drawText("RMS",960,391,25,16,Justification::centred);
    g.setColour(p.peak.load()>=1.f?Colour(0xffee6262):muted);g.drawText(p.peak.load()>=1.f?"CLIP":"dBFS",1010,387,76,18,Justification::centred);
    const int t=tab.getSelectedId();
    if(t==2||t==7){g.setColour(muted);g.setFont(uiFont(10));g.drawText(t==2?tr("LAYER"):tr("EQ BAND"),958,534,128,20,Justification::centredLeft);}
    if(t==8){
        g.setColour(ink);g.setFont(uiFont(12));
        g.drawText(tr("FUNDAMENTAL  ")+String(measuredFundamental,1)+tr(" Hz     /     TRANSIENT  ")+String(transientMs,1)+tr(" ms     /     CORRELATION  ")+String(p.correlation.load(),2)+tr("     /     PEAK EST.  ")+String(peerk::toDb(truePeak),1)+" dBFS",40,534,1036,24,Justification::left);
        g.drawImage(spectrogram,40,586,620,116,0,0,512,128);Path path;
        for(int i=0;i<400;++i){float y=644-fftRing[size_t((fftPos+i*4)%2048)]*52;if(i==0)path.startNewSubPath(680,y);else path.lineTo(680+i,y);}
        g.setColour(acid);g.strokePath(path,PathStrokeType(1.5f));
    }
    if(t==9){g.setColour(muted);g.setFont(uiFont(10));g.drawText(tr("BIT DEPTH"),40,528,170,20,Justification::left);g.drawText(tr("SAMPLE RATE"),228,528,160,20,Justification::left);g.drawText(tr("DURATION"),412,528,218,20,Justification::left);g.drawText(tr("EXPORT HEADROOM"),806,528,270,20,Justification::left);g.drawText(tr("Render the current kick or export eight variations."),40,690,1000,20,Justification::left);}
}

void PeerkEditor::refreshInterface()
{
    sendLookAndFeelChange();
    const bool es=look.spanish;
    const auto [bg,panel,border,acid,ink,muted,screen]=look.colours;
    auto say=[es](const char*en,const char*sp){return String::fromUTF8(es?sp:en);};
    auto describe=[](Component& c,const String& text){c.setDescription(text);};
    struct Action {TextButton*button;const char*name,*en,*sp;};
    const Action actions[]={
        {&amp,"AMPLITUDE","Edit amplitude over time. Drag nodes; double-click empty space to add one; right-click an inner node to remove it.","Edita el nivel a lo largo del tiempo. Arrastra nodos; doble clic en un espacio vacío añade uno; clic derecho en un nodo interior lo elimina."},
        {&pitch,"PITCH","Edit the downward pitch sweep. The depth and time knobs set its range and duration.","Edita la caída tonal. Los controles de recorrido y tiempo ajustan su amplitud y duración."},
        {&eq,"EQ","View the six-band EQ. Drag nodes to change frequency and gain; the wheel adjusts Q.","Muestra el ecualizador de seis bandas. Arrastra nodos para cambiar frecuencia y ganancia; la rueda ajusta la Q."},
        {&audition,"AUDITION","Play the current kick at full velocity using the root note.","Escucha el bombo actual con velocidad máxima en la nota raíz."},
        {&generate,"GENERATE","Load the selected Peerk Kick and apply the description rules, respecting locked parameters.","Carga el Peerk Kick seleccionado y aplica las reglas de la descripción, respetando los parámetros bloqueados."},
        {&mutate,"MUTATE","Make a small random variation of the current kick. Locked parameters remain fixed.","Crea una pequeña variación aleatoria del bombo actual. Los parámetros bloqueados se mantienen."},
        {&random,"RANDOM","Choose another Peerk Kick starting point while respecting locks.","Elige otro punto de partida Peerk Kicks respetando los bloqueos."},
        {&undo,"UNDO","Return to the previous generator change. Manual DAW automation is not part of this history.","Vuelve al cambio anterior del generador. La automatización manual del DAW no forma parte de este historial."},
        {&redo,"REDO","Reapply the next generator change in the history.","Reaplica el siguiente cambio del generador en el historial."},
        {&load,"LOAD","Load the selected saved preset.","Carga el preset guardado seleccionado."},
        {&save,"SAVE","Save the current settings using the name field. Existing files are kept.","Guarda los ajustes actuales con el campo de nombre. Los archivos existentes se conservan."},
        {&rename,"RENAME","Open the name editor for the selected preset. Confirm with Enter or cancel with Escape.","Abre la edición de nombre del preset seleccionado. Confirma con Intro o cancela con Escape."},
        {&remove,"DELETE","Delete the selected preset after confirmation.","Borra el preset seleccionado tras confirmarlo."},
        {&exportButton,"EXPORT WAV","Render the current synthesised kick to a WAV file using the export settings.","Genera un archivo WAV del bombo sintetizado con los ajustes de exportación."},
        {&batch,"BATCH x8","Export the current kick and seven parameter variations to a folder.","Exporta el bombo actual y siete variaciones de parámetros a una carpeta."},
        {&dragWav,"DRAG WAV","Drag the most recently exported WAV to your DAW.","Arrastra el último WAV exportado a tu DAW."}
    };
    for(auto&a:actions){a.button->setButtonText(tr(a.name));describe(*a.button,say(a.en,a.sp));}
    lockButton.setButtonText(tr(locked.empty()?"LOCK ALL":"UNLOCK ALL"));
    describe(lockButton,say("Lock or unlock every parameter for generator changes. Click a parameter name to lock it individually.","Bloquea o desbloquea todos los parámetros para el generador. Pulsa un nombre para bloquearlo individualmente."));
    ab.setButtonText(isB?tr("B active"):"A / B");describe(ab,say("Switch between two temporary snapshots. Switching stores your current edits in the active slot.","Alterna entre dos ajustes temporales. Al cambiar se guardan tus ediciones en el espacio activo."));
    skin.changeItemText(1,say("Classic","Clásico"));skin.changeItemText(2,say("Metal","Metálico"));
    describe(skin,say("Choose the classic or brushed metal finish. Light and dark are independent. The choice is saved with the session.","Elige el acabado clásico o de metal cepillado. Claro y oscuro son independientes. La elección se guarda con la sesión."));
    theme.setButtonText(tr(look.light?"DARK":"LIGHT"));describe(theme,say("Switch between light and dark themes.","Alterna entre los temas claro y oscuro."));
    describe(language,say("Choose the interface language.","Elige el idioma de la interfaz."));
    brand.setMouseCursor(MouseCursor::PointingHandCursor);
    describe(brand,say("Open Peerk's Instagram in your browser. Internet is only needed for the website.","Abre el Instagram de Peerk en el navegador. Solo la web necesita conexión a Internet."));
    describe(preset,say("Choose a saved preset. Peerk Kicks contain synthesis parameters, not recordings.","Selecciona un preset guardado. Peerk Kicks contiene parámetros de síntesis, no grabaciones."));
    describe(style,say("Choose one of twenty Peerk Kicks as the starting point for Generate.","Elige uno de los veinte Peerk Kicks como punto de partida de Generar."));
    describe(presetName,say("Name used when saving a preset.","Nombre usado al guardar un preset."));
    describe(previousPreset,say("Load the previous preset. Wraps from the first to the last.","Carga el preset anterior. Desde el primero vuelve al último."));
    describe(nextPreset,say("Load the next preset. Wraps from the last to the first.","Carga el preset siguiente. Desde el último vuelve al primero."));
    describe(layer,say("Choose the layer to edit: sub, body, punch, click or texture. Click and texture contain synthesised noise.","Elige la capa que quieres editar: sub, cuerpo, golpe, clic o textura. Clic y textura contienen ruido sintetizado."));
    lowCut.setButtonText(tr("LOW CUT"));highCut.setButtonText(tr("HIGH CUT"));
    describe(lowCut,say("Band 1: low-cut on/off. Switching from another filter type starts at 48 dB/oct. Adjust frequency and slope below.","Banda 1: activa o desactiva el corte de graves. Al cambiar desde otro tipo de filtro comienza en 48 dB/oct. Ajusta frecuencia y pendiente abajo."));
    describe(highCut,say("Band 6: high-cut on/off. Switching from another filter type starts at 48 dB/oct. Adjust frequency and slope below.","Banda 6: activa o desactiva el corte de agudos. Al cambiar desde otro tipo de filtro comienza en 48 dB/oct. Ajusta frecuencia y pendiente abajo."));
    describe(eqPower,say("Bypass the entire stereo equaliser without changing its settings.","Activa o desactiva el ecualizador estéreo completo conservando sus ajustes."));
    for(int i=0;i<6;++i)describe(bandPower[i],say("Enable or bypass band ","Activa o desactiva la banda ")+String(i+1));
    describe(eqBand,say("Choose which of the six EQ bands these controls edit.","Elige cuál de las seis bandas de EQ editan estos controles."));
    describe(curve,say("Curve for all envelope segments: linear, exponential or Bezier. Use the wheel on a node to adjust curvature.","Curva para todos los segmentos de envolvente: lineal, exponencial o Bézier. Usa la rueda sobre un nodo para ajustar la curvatura."));
    describe(envelope,say("Amplitude and pitch: drag nodes; double-click to add; right-click an inner node to delete; wheel adjusts curve. EQ: drag a band, wheel adjusts Q.","Amplitud y tono: arrastra nodos; doble clic añade; clic derecho en uno interior borra; rueda ajusta curva. EQ: arrastra una banda; rueda ajusta Q."));
    describe(zoomH,say("Zoom the envelope time axis without changing sound.","Amplía el eje temporal de la envolvente sin cambiar el sonido."));
    describe(zoomV,say("Zoom the envelope value axis without changing sound.","Amplía el eje de valores de la envolvente sin cambiar el sonido."));
    describe(format,say("WAV resolution: 16 or 24-bit PCM, or 32-bit floating point.","Resolución WAV: PCM de 16 o 24 bits, o coma flotante de 32 bits."));
    describe(rate,say("Sample rate for the exported WAV. Independent of the host sample rate.","Frecuencia de muestreo del WAV exportado. Independiente de la frecuencia del DAW."));
    describe(duration,say("Rendered file length in seconds. Allow enough time for the tail and rumble.","Duración del archivo en segundos. Deja tiempo suficiente para la cola y el retumbe."));
    describe(headroom,say("Peak target for export normalisation. Applied only when Normalise is enabled.","Nivel de pico objetivo para normalizar la exportación. Solo se aplica al activar Normalizar."));
    describe(normalize,say("Scale the exported audio to the chosen peak target. Does not change live playback.","Escala el audio exportado al pico objetivo. No modifica la reproducción en directo."));
    describe(description,say("Local description rules: BPM, deep, dry, short, long, analog and rumble. Unknown words are ignored.","Reglas locales de descripción: BPM, profundo, seco, corta, larga, analógico y rumble. Las palabras desconocidas se ignoran."));
    description.setTextToShowWhenEmpty(say("140 BPM, deep bass, dry attack, short tail","140 BPM, grave profundo, ataque seco, cola corta"),muted);
    normalize.setButtonText(tr("Normalize"));
    auto items=[this](ComboBox& box,const StringArray& list){int selected=box.getSelectedId();for(int i=0;i<list.size();++i)box.changeItemText(i+1,tr(list[i]));box.setSelectedId(selected,dontSendNotification);};
    items(layer,{"SUB","BODY","PUNCH","CLICK","TEXTURE"});items(curve,{"Linear","Exponential","Bezier"});
    const StringArray sections={"SYNTH","LAYERS","TRANSIENT","DISTORTION","DYNAMICS","MODULATION","EQ / FX","ANALYZER","EXPORT"};
    const char* sectionEn[]={"Oscillators, note response and synthesis quality.","Five synthesised layers. Select a layer to edit its level, pitch and envelope.","The transient is the first impact. Adjust punch, click and texture separately.","Distortion adds harmonics and density by reshaping the waveform.","Compression, expansion and clipping control the level envelope and peaks.","Pitch modulation and envelope-driven distortion.","Rumble delay, stereo width, mono controls and six-band equalisation.","Live spectrum, waveform, correlation and estimated pitch and peak. Peak estimation is not a certified true-peak measurement.","Render WAV audio from the synthesis engine. No source WAV files are stored in the plugin."};
    const char* sectionEs[]={"Osciladores, respuesta a notas y calidad de síntesis.","Cinco capas sintetizadas. Elige una capa para editar su nivel, tono y envolvente.","El transitorio es el primer impacto. Ajusta por separado golpe, clic y textura.","La distorsión añade armónicos y densidad al modificar la forma de onda.","Compresión, expansión y recorte controlan la envolvente de nivel y los picos.","Modulación tonal y distorsión controlada por la envolvente.","Retardo de retumbe, anchura estéreo, controles mono y ecualización de seis bandas.","Espectro, onda, correlación y estimación de tono y pico. La estimación de pico no es una medición certificada de pico real.","Genera audio WAV con el motor de síntesis. El plugin no almacena archivos WAV de origen."};
    for(int i=0;i<sections.size();++i){tab.setTabName(i,tr(sections[i]));if(auto*b=tab.getTabButton(i))describe(*b,say(sectionEn[i],sectionEs[i]));}
    describe(meters,say("Live sample peak, RMS energy and compressor gain reduction.","Pico de muestra, energía RMS y reducción del compresor en directo."));
    for(auto* vec:{&shape,&master,&compress,&drive})for(auto& c:*vec)c->refresh(es);
    rebuildSecondary();
    for(auto*c:{&description,&presetName}){c->setColour(TextEditor::backgroundColourId,screen);c->setColour(TextEditor::textColourId,ink);c->applyColourToAllText(ink);}
    duration.setColour(Slider::textBoxTextColourId,ink);headroom.setColour(Slider::textBoxTextColourId,ink);
    audition.setColour(TextButton::textColourOffId,bg);
    resized();repaint();
}
void PeerkEditor::updateEqControls() {
    const auto s=p.currentSettings();
    lowCut.setToggleState(s.bands[0].enabled && s.bands[0].type==1,dontSendNotification);
    highCut.setToggleState(s.bands[5].enabled && s.bands[5].type==2,dontSendNotification);
    eqPower.setButtonText(look.spanish?(s.eqOn?"EQ ACT.":"EQ INACT."):(s.eqOn?"EQ ON":"EQ OFF"));
    for(auto& c:secondary) {
        if(c->id.rfind("eq",0)!=0||c->id.size()<4||!std::isdigit(c->id[2])) continue;
        const auto& b=s.bands[size_t(c->id[2]-'0')];
        if(c->id.substr(3)=="gain")c->setEnabled(peerk::usesGain(b));
        if(c->id.substr(3)=="slope")c->setEnabled(peerk::isCut(b));
    }
}
