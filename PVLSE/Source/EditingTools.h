#pragma once
#include "SoundCraftAdapted.h"
class Main;

struct AudioToolOptions {
    enum Action { normalize=1, removeDC=2, stripSilence=3, splitTransients=4, quantizeTransients=5, invert=6 };
    int action=normalize;float targetDb=-1,thresholdDb=-48;double gapMs=80,padMs=3,sensitivity=.5,strength=1;
};
struct MediaIssue { juce::String code,track,clip,message;juce::File file;bool missing=false; };

class ClipEditor:public juce::Component {
public:
    Main& app;tracktion::Clip::Ptr keep;bool updating=false;
    juce::Slider gain,pan,pitch,fadeIn,fadeOut;
    juce::ComboBox sourceKey, destinationKey;
    juce::Label shapeLabel, sourceLabel, destinationLabel;
    void refreshPitch(tracktion::WaveAudioClip&);
    void setPitch(tracktion::WaveAudioClip&, double);
    juce::ComboBox shape;juce::ToggleButton reverse{"REVERSE"},warp{"AUTO TEMPO"};
    juce::TextButton tools{"PROCESAR AUDIO"},crossfade{"CROSSFADE"},locate{"ARCHIVO"},markers{"MARCADORES WARP"};
    juce::OwnedArray<juce::Label> labels;
    juce::Range<double> view, selection;
    bool navigationKey(const juce::KeyPress&);
    void updatePlayback();
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    juce::Rectangle<int> waveArea() const;
    void setView(double start, double length);
    double length() const;
private:
    enum class Drag { none, select, ruler, pan, overview };
    Drag drag = Drag::none;
    double anchor = 0;
    juce::Range<double> initialView;
    std::vector<juce::Range<double>> zoomHistory;
    int playX = -1;
    bool pausedFollow = false, wasPlaying = false;
    double relativeAt(float x) const;
    void zoomBy(double factor, double centre);
public:
    explicit ClipEditor(Main&);void refresh(tracktion::WaveAudioClip*);void paint(juce::Graphics&)override;void resized()override;
};

class ArrangementNavigator:public juce::Component {
    juce::ValueTree dragging;double originalBeat=0,overviewLeft=0,overviewScale=32,overviewEnd=32;float downY=0;float downX=0;bool overview=false;
public:
    Main& app;juce::TextButton previous{"<"},next{">"},add{"+ LOC"},list{"LOCALIZADORES"};
    explicit ArrangementNavigator(Main&);void resized()override;void paint(juce::Graphics&)override;
    void mouseMove(const juce::MouseEvent&)override;void mouseDown(const juce::MouseEvent&)override;void mouseDrag(const juce::MouseEvent&)override;
    void mouseUp(const juce::MouseEvent&)override;void mouseDoubleClick(const juce::MouseEvent&)override;
    double endBeat()const;juce::ValueTree hit(float)const;
};

class PreviewAudio : private juce::ChangeListener {
    bool attached=false;
    void detach(){if(attached){manager.removeAudioCallback(&player);attached=false;}}
    void changeListenerCallback(juce::ChangeBroadcaster*) override {
        detachIfStopped();
    }
    juce::AudioDeviceManager& manager;juce::AudioSourcePlayer player;
    juce::TimeSliceThread readerThread{"PVLSE Preview"};
    std::unique_ptr<juce::AudioFormatReaderSource> reader;
public:
    juce::ThreadPool workers{1};std::shared_ptr<std::atomic<bool>> cancelled=std::make_shared<std::atomic<bool>>(false);bool pending=false;double tempoUsed=0,sourceTempo=0,loopBeats=0;juce::File original;
    juce::AudioTransportSource transport;juce::File file;
    explicit PreviewAudio(juce::AudioDeviceManager& m):manager(m){readerThread.startThread();player.setSource(&transport);transport.addChangeListener(this);transport.setGain(.2f);}
    ~PreviewAudio(){cancelled->store(true);workers.removeAllJobs(true,5000);transport.removeChangeListener(this);transport.stop();detach();player.setSource(nullptr);transport.setSource(nullptr);reader.reset();readerThread.stopThread(3000);}
    bool load(const juce::File& f,juce::AudioFormatManager& format){
        if(file==f&&transport.isPlaying()){stop();return true;}
        std::unique_ptr<juce::AudioFormatReader> next(format.createReaderFor(f));if(!next||next->lengthInSamples<=0)return false;
        double sr=next->sampleRate;transport.stop();transport.setSource(nullptr);reader=std::make_unique<juce::AudioFormatReaderSource>(next.release(),true);
        transport.setSource(reader.get(),32768,&readerThread,sr);file=f;transport.setPosition(0);if(!attached){manager.addAudioCallback(&player);attached=true;}transport.start();return true;
    }
    void setLooping(bool loop){if(reader)reader->setLooping(loop);}
    void stopForTransport(){
        cancelled->store(true);
        pending=false;
        transport.requestStop();
    }
    void detachIfStopped(){
        if(attached && transport.hasStopped())detach();
    }
    void stop(){cancelled->store(true);pending=false;transport.stop();detach();}
};

class MediaHealthPanel:public juce::Component,private juce::ListBoxModel {
public:
    Main& app;std::vector<MediaIssue> issues;juce::ListBox list;juce::TextEditor detail;
    juce::TextButton refreshButton{"REVISAR"},relink{"LOCALIZAR ARCHIVO"};juce::Label summary;
    explicit MediaHealthPanel(Main&);void refresh();void resized()override;
    int getNumRows()override{return int(issues.size());}void paintListBoxItem(int,juce::Graphics&,int,int,bool)override;
    void selectedRowsChanged(int)override;
};
