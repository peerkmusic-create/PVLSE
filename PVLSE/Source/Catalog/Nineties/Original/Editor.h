#pragma once
#include "Processor.h"
class PeerkEditor final:public juce::AudioProcessorEditor,private juce::Timer,private juce::ListBoxModel,public juce::FileDragAndDropTarget {
public:explicit PeerkEditor(PeerkProcessor&);~PeerkEditor()override;void paint(juce::Graphics&)override;void resized()override;bool isInterestedInFileDrag(const juce::StringArray&)override;void filesDropped(const juce::StringArray&,int,int)override;
private:
 struct Look;struct Knob;struct Wave;struct Keyboard;PeerkProcessor&p;std::unique_ptr<Look>look;juce::Component canvas;juce::TextEditor search;juce::ComboBox category,presets;juce::ListBox browser;std::vector<int>filtered;std::set<int>favourites;
 std::array<juce::TextButton,16>slots;juce::TextButton preview{"AUDITION"},import{"IMPORT WAV"},save{"SAVE"},load{"LOAD"},reset{"INIT"},panic{"PANIC"},random{"RANDOM"},clear{"CLEAR"},favorite{"FAVOURITES"};
 std::array<juce::TextButton,3>layerTabs,fxTabs;std::array<juce::ToggleButton,4>switches;juce::ToggleButton pingpong{"PING PONG"},arp{"ARP ON"};juce::ComboBox quality,distMode,division,arpRate,arpMode;juce::Label footer,presetLabel;
 std::vector<std::unique_ptr<Knob>>layerKnobs,fxKnobs;std::unique_ptr<Knob>output;std::unique_ptr<Wave>wave;std::unique_ptr<Keyboard>keyboard;
 using BA=juce::AudioProcessorValueTreeState::ButtonAttachment;using CA=juce::AudioProcessorValueTreeState::ComboBoxAttachment;std::vector<std::unique_ptr<BA>>buttons;std::vector<std::unique_ptr<CA>>combos;std::unique_ptr<juce::FileChooser>chooser;juce::TooltipWindow tip;
 int layerPage=0,fxPage=0,lastRevision=-1,lastLayer=-1,auditionTicks=0;bool onlyFav=false,refreshing=false;juce::Random rng;
 void timerCallback()override;int getNumRows()override{return int(filtered.size());}void paintListBoxItem(int,juce::Graphics&,int,int,bool)override;void selectedRowsChanged(int)override;void listBoxItemClicked(int,const juce::MouseEvent&)override;void listBoxItemDoubleClicked(int,const juce::MouseEvent&)override;void filter();void bindLayer();void bindFX();void selectLayer(int);void audition();void dialog(int);
};
