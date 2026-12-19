#pragma once
class Piano;
class PianoOverview final : public Component, public SettableTooltipClient, private ValueTree::Listener {
public:
    explicit PianoOverview(Piano& p):piano(p){
        setMouseClickGrabsKeyboardFocus(false);
        setTitle("Vista general del clip MIDI");
        setTooltip("Arrastra la ventana para desplazarte, sus bordes para ampliar o reducir. Doble clic para encuadrar el clip.");
    }
    ~PianoOverview() override { detach(); }
    void detach();
    void updatePlayback(double beat);
    void paint(Graphics&) override;
    void mouseMove(const MouseEvent&) override;
    void mouseDown(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    void mouseDoubleClick(const MouseEvent&) override;
private:
    Piano& piano;
    ValueTree source;
    Image thumbnail;
    Range<double> noteSpan,renderedSpan,dragSpan;
    double initialStart=0,initialWidth=0;
    int dragging=0,playbackPixel=-1;
    bool changed=true;
    void observe(te::MidiClip&);
    Range<double> extent(te::MidiClip&) const;
    int handleAt(double x,Range<double> world) const;
    void invalidate(){changed=true;repaint();}
    void valueTreePropertyChanged(ValueTree&,const Identifier&) override {invalidate();}
    void valueTreeChildAdded(ValueTree&,ValueTree&) override {invalidate();}
    void valueTreeChildRemoved(ValueTree&,ValueTree&,int) override {invalidate();}
    void valueTreeChildOrderChanged(ValueTree&,int,int) override {invalidate();}
};
