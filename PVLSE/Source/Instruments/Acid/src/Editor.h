#pragma once
#include "Processor.h"
class PeerkLook:public juce::LookAndFeel_V4{
public:PeerkLook();juce::Label*createSliderTextBox(juce::Slider&)override;void drawButtonBackground(juce::Graphics&,juce::Button&,const juce::Colour&,bool,bool)override;void drawButtonText(juce::Graphics&,juce::TextButton&,bool,bool)override;juce::Font getComboBoxFont(juce::ComboBox&)override;void positionComboBoxText(juce::ComboBox&,juce::Label&)override;void drawComboBox(juce::Graphics&,int,int,bool,int,int,int,int,juce::ComboBox&)override;void drawRotarySlider(juce::Graphics&,int,int,int,int,float,float,float,juce::Slider&)override;
};
class PeerkEditor:public juce::AudioProcessorEditor,public juce::FileDragAndDropTarget,private juce::Timer{
public:explicit PeerkEditor(PeerkProcessor&);~PeerkEditor()override;void paint(juce::Graphics&)override;void resized()override;
 bool isInterestedInFileDrag(const juce::StringArray&)override;
 void filesDropped(const juce::StringArray&,int,int)override;
private:
 class MidiSteps;std::unique_ptr<MidiSteps>midiSteps;
 class Dial;class Face;class Sequence;PeerkProcessor&p;PeerkLook look;std::unique_ptr<Face>face;std::unique_ptr<Sequence>sequence;std::vector<std::unique_ptr<Dial>>dials,seqDials,bandDials;std::unique_ptr<Dial>intensity,output;
 class PresetSelector final : public juce::ComboBox {
 public:
  std::function<void(int)> step;
  bool keyPressed(const juce::KeyPress& key) override {
   if(step && (key==juce::KeyPress::leftKey || key==juce::KeyPress::rightKey)){
    step(key==juce::KeyPress::leftKey?-1:1);return true;
   }
   return juce::ComboBox::keyPressed(key);
  }
 };
 PresetSelector presets,trance;
 juce::TextButton trancePrev,tranceNext,closeClip;
 bool showingClip=false;
 void syncClip(bool openEditor=false);
 juce::Label clipDetails;std::weak_ptr<const pae::MidiClip> describedClip;
 juce::TextButton previousPreset,nextPreset,globalRandom;
 juce::String listedImportName;
 int displayedPresetId=-1;
 void selectFactoryPreset(int index);
 void syncFactorySelector();
 void rebuildPresetMenu();
 juce::ComboBox patterns,length,mode,pages,scaleRoot,bandTypes[3];juce::TextButton tabs[6],captureA,captureB,recallA,recallB,bake,preview,generate,mutate,undo,redo,save,load,midiIn,midiOut,wavOut,more,copy,paste,lockSound,lockPattern,waveMode,filterMode,retroMode,distGenerate,scaleSelect,scaleLock,drawNotes,distCompare;
 juce::Label info;juce::Component::SafePointer<juce::DialogWindow>settingsWindow,scaleWindow;std::unique_ptr<juce::FileChooser>chooser;int tab=0;int lastSyncedScaleRoot=-1;pae::Pattern clipboard{};bool hasClipboard=false;juce::Image metal;
 juce::TextButton acidLibraryButton,audition;
 void acidLibraryMenu();
 void timerCallback()override;void showTab(int);void fileAction(int);void advanced();void scaleMenu();void editScale();
};
