#pragma once

class SamplerPanel final : public juce::Component, public juce::FileDragAndDropTarget, public juce::DragAndDropTarget, private juce::Timer,
                           private juce::ChangeListener,
                           private juce::ValueTree::Listener,
                           private juce::AsyncUpdater
{
public:
    SamplerPanel(Main&, tracktion::SamplerPlugin&);
    ~SamplerPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&,int,int) override;
    bool isInterestedInDragSource(const SourceDetails& d)override{return d.description.toString()=="library:RIGHT";}
    void itemDropped(const SourceDetails&)override;
    void mouseMove(const juce::MouseEvent&) override;

private:
    friend class Main;
    Main& app;
    tracktion::Plugin::Ptr keep;
    tracktion::SamplerPlugin& sampler;
    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache{4};
    juce::AudioThumbnail thumbnail{64, formats, cache};
    juce::ComboBox layers;
    juce::TextButton load{"CARGAR"}, addLayer{"+ CAPA"}, audition{"ESCUCHAR"}, fit{"VER TODO"};
    juce::TextButton removeLayer{"- CAPA"}, sampleTools{"MUESTRA"};
    void sampleMenu();
    juce::Rectangle<int> keysBox() const{return {15,getHeight()-44,getWidth()-30,33};}
    juce::Rectangle<int> envBox() const{return {getWidth()-321,48,305,93};}
    juce::Rectangle<int> envParam(int j)const{return {getWidth()-321+(j%2)*154,151+32*(j/2),149,28};}
    void timerCallback()override{if(isShowing())repaint(getWidth()-326,43,317,240);}
    int playingKey=-1,activeParam=-1;
    float paramStart=0;
    void keyAt(int);
    juce::ToggleButton oneShot{"One-shot"};
    juce::Slider root, minKey, maxKey, gain, pan, start, end;
    juce::OwnedArray<juce::Label> labels;
    juce::ValueTree selectedSound;
    juce::File displayedFile;
    juce::Range<double> view, excerpt, dragRange;
    double total = 0, rate = 0, originalViewStart = 0;
    int selected = 0;
    bool updating = false, auditioning = false;
    enum class Drag { none, pan, start, end };
    Drag drag = Drag::none;

    void refresh();
    void stopAudition();
    void chooseSample(bool add);
    bool loadSample(const juce::File&, bool add);
    void commitExcerpt(double from, double to);
    void setView(double from, double span);
    juce::Rectangle<int> waveBounds() const;
    double timeAt(float x) const;
    float xAt(double t) const;
    double minimumLength() const;
    Drag hitMarker(float x) const;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { triggerAsyncUpdate(); }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { triggerAsyncUpdate(); }
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { refresh(); }
};
