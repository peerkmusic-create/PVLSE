#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
namespace palette {
// Dominant flat colours sampled from the 1920x1080 reference recording.
inline const juce::Colour bg(0xff2f1d4b), panel(0xff402b62), lane(0xff392657),
    line(0xff615079), text(0xffeee6fa), dim(0xffbeb1d4), accent(0xffbffa00),
    orange(0xfff56a02), returnYellow(0xfffeee33), blue(0xff81c6f6), yellow(0xfff6f37c), aqua(0xff5afde6),
    main(0xff85fe65), selectedLane(0xff4f3e79), selection(0xff415e7a), ink(0xff211331);
// Shared highlight for the MIDI and audio detail editors.
inline const juce::Colour clipHighlight = selectedLane.interpolatedWith(text, .63f);
inline juce::Colour trackColour(bool midi,int index){
    if(midi)return index%2?accent:blue;
    return index%2?aqua:yellow;
}
inline const juce::MouseCursor& zoomCursor(){
    static const juce::MouseCursor cursor=[]{
        juce::Image image(juce::Image::ARGB,24,24,true);juce::Graphics g(image);
        for(int pass=0;pass<2;++pass){
            g.setColour(pass?juce::Colours::white:ink);
            float width=pass?1.5f:3.5f;
            g.drawEllipse(3,3,12,12,width);g.drawLine(13,13,21,21,width);
        }
        return juce::MouseCursor(image,9,9);
    }();return cursor;
}
}
class CategoryRail final : public juce::ListBox, private juce::ListBoxModel {
public:
    explicit CategoryRail(juce::ComboBox& c):sections(c){setModel(this);setRowHeight(23);setColour(backgroundColourId,palette::panel);}
    ~CategoryRail() override {setModel(nullptr);}
    int getNumRows() override {return sections.getNumItems();}
    void selectedRowsChanged(int row) override {if(row>=0&&row<getNumRows())sections.setSelectedItemIndex(row,juce::sendNotificationSync);}
    void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool selected) override {
        if(selected)g.fillAll(palette::selection);
        g.setColour(palette::text);g.setFont(12.f);
        g.drawText(sections.getItemText(row),8,0,w-12,h,juce::Justification::centredLeft,true);
    }
private:
    juce::ComboBox& sections;
};
class Theme:public juce::LookAndFeel_V4{
public:
 Theme(){using namespace juce;setColour(TreeView::linesColourId,palette::line);setColour(TreeView::selectedItemBackgroundColourId,palette::selection);setColour(TreeView::backgroundColourId,palette::panel);setColour(ListBox::outlineColourId,palette::line);setColour(ResizableWindow::backgroundColourId,palette::bg);setColour(TextButton::buttonColourId,palette::panel);setColour(TextButton::buttonOnColourId,palette::accent);setColour(TextButton::textColourOffId,palette::text);setColour(TextButton::textColourOnId,palette::bg);setColour(Label::textColourId,palette::text);setColour(ListBox::backgroundColourId,palette::panel);setColour(ListBox::textColourId,palette::text);setColour(TextEditor::backgroundColourId,palette::bg);setColour(TextEditor::textColourId,palette::text);setColour(TextEditor::outlineColourId,palette::line);setColour(ComboBox::backgroundColourId,palette::panel);setColour(ComboBox::textColourId,palette::text);setColour(ScrollBar::thumbColourId,palette::dim);setColour(ScrollBar::backgroundColourId,palette::bg);setColour(Slider::thumbColourId,palette::accent);setColour(Slider::trackColourId,palette::accent);setColour(Slider::textBoxTextColourId,palette::text);setColour(Slider::textBoxBackgroundColourId,palette::bg);setColour(PopupMenu::backgroundColourId,palette::panel);setColour(PopupMenu::textColourId,palette::text);setColour(PopupMenu::highlightedBackgroundColourId,palette::accent);setColour(PopupMenu::highlightedTextColourId,palette::bg);}
 void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool over,bool down)override{auto r=b.getLocalBounds();g.setColour(b.getToggleState()?b.findColour(juce::TextButton::buttonOnColourId):over?palette::line:palette::panel);g.fillRect(r);g.setColour(down?b.findColour(juce::TextButton::buttonOnColourId):palette::line);g.drawRect(r);}
 juce::Font getTextButtonFont(juce::TextButton&,int h)override{return juce::Font(juce::jmin(13.f,h*.44f),juce::Font::bold);}
 void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float p,float,float,juce::Slider::SliderStyle style,juce::Slider& slider)override{if(style==juce::Slider::LinearVertical){
     int centre=x+w/2;
     g.setColour(palette::bg);g.fillRect(centre-3,y,6,h);
     g.setColour(palette::line);g.drawRect(centre-4,y,8,h);
     g.setColour(slider.findColour(juce::Slider::trackColourId));g.fillRect(centre-10,juce::roundToInt(p)-3,20,6);
     g.setColour(palette::ink);g.drawHorizontalLine(juce::roundToInt(p),float(centre-8),float(centre+8));return;
   }if(style==juce::Slider::LinearBar){g.setColour(palette::line);g.drawRect(x,y,w,h);g.setColour(slider.findColour(juce::Slider::trackColourId));g.fillRect(x,y+h-3,juce::jmax(0,int(p)-x),2);return;}g.setColour(palette::line);g.fillRect(x,y+h/2-2,w,4);g.setColour(slider.findColour(juce::Slider::trackColourId));g.fillRect(x,y+h/2-2,juce::jmax(0,int(p)-x),4);g.fillRect(int(p)-2,y+h/2-7,4,14);}
};

class ClipDetailTheme final : public Theme {
public:
    ClipDetailTheme() {
        using namespace juce;
        setColour(TextButton::buttonOnColourId, palette::clipHighlight);
        setColour(ToggleButton::tickColourId, palette::clipHighlight);
        setColour(Slider::trackColourId, palette::clipHighlight);
        setColour(Slider::thumbColourId, palette::clipHighlight);
        setColour(Slider::textBoxOutlineColourId, palette::line);
        setColour(ComboBox::outlineColourId, palette::line);
        setColour(ComboBox::arrowColourId, palette::dim);
        setColour(PopupMenu::highlightedBackgroundColourId, palette::selectedLane);
        setColour(PopupMenu::highlightedTextColourId, palette::text);
    }
};

// Contextual chrome for shared clip editors. Keep the look and feel of each
// instrument independent from the workspace surrounding its editor.
namespace palette {
struct DockColours {
    juce::Colour bg,panel,lane,line,text,dim,accent,blue,orange,ink,selectedLane,clipHighlight;
};
inline const DockColours& dock(bool inPlaylist){
    static const DockColours standard{bg,panel,lane,line,text,dim,accent,blue,orange,ink,selectedLane,clipHighlight};
    static const DockColours playlist{
        juce::Colour(0xff283135),juce::Colour(0xff3d464b),juce::Colour(0xff30393e),
        juce::Colour(0xff566268),juce::Colour(0xffe6edef),juce::Colour(0xffabb9bd),
        juce::Colour(0xffb3ee59),juce::Colour(0xff8ad4eb),juce::Colour(0xffffbb72),
        juce::Colour(0xff1d262b),juce::Colour(0xff68777e),juce::Colour(0xffb3ee59)};
    return inPlaylist?playlist:standard;
}
}
class PlaylistDetailTheme final : public Theme {
public:
    PlaylistDetailTheme(){
        using namespace juce;
        const auto& c=palette::dock(true);
        setColour(TextButton::buttonOnColourId,c.accent);
        setColour(TextButton::buttonColourId,c.panel);
        setColour(TextButton::textColourOffId,c.text);setColour(TextButton::textColourOnId,c.ink);
        setColour(Slider::trackColourId,c.accent);setColour(Slider::thumbColourId,c.accent);
        setColour(Slider::textBoxOutlineColourId,c.line);setColour(Slider::textBoxBackgroundColourId,c.bg);
        setColour(ComboBox::backgroundColourId,c.bg);setColour(ComboBox::outlineColourId,c.line);
        setColour(ComboBox::arrowColourId,c.dim);setColour(ComboBox::textColourId,c.text);
        setColour(TextEditor::backgroundColourId,c.bg);setColour(TextEditor::outlineColourId,c.line);
        setColour(ScrollBar::thumbColourId,c.line);setColour(ScrollBar::backgroundColourId,c.bg);
        setColour(PopupMenu::backgroundColourId,c.panel);setColour(PopupMenu::highlightedBackgroundColourId,c.line);
        setColour(PopupMenu::highlightedTextColourId,c.text);
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour&,bool over,bool down)override{
        const auto& c=palette::dock(true);
        auto r=b.getLocalBounds().toFloat();
        auto fill=b.getToggleState()?c.accent:over||down?c.line:c.panel;
        g.setColour(c.ink);g.fillRoundedRectangle(r,3);
        g.setGradientFill(juce::ColourGradient(fill.brighter(.11f),0,0,fill.darker(.14f),0,r.getHeight(),false));
        g.fillRoundedRectangle(r.reduced(1),2.5f);
    }
    void drawLinearSlider(juce::Graphics& g,int x,int y,int w,int h,float pos,float lo,float hi,
                          juce::Slider::SliderStyle style,juce::Slider& s)override{
        juce::LookAndFeel_V4::drawLinearSlider(g,x,y,w,h,pos,lo,hi,style,s);
    }
};
