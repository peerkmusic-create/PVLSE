#pragma once
namespace pvlseui { inline int showMenu(juce::PopupMenu& menu){static bool open=false;if(open)return 0;juce::ScopedValueSetter<bool> guard(open,true);return menu.show();} }
class Main;
class LibraryPanel:public juce::Component,private juce::FileBrowserListener,public juce::FileDragAndDropTarget{
public:
 Main& app;std::unique_ptr<juce::FileChooser> chooser;juce::TimeSliceThread worker{"PVLSE Files"};juce::WildcardFileFilter filter{"*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.mid;*.midi;*.adg;*.adv;*.als;*.alc;*.alp;*.amxd;*.vstpreset","*","Audio / MIDI / Ableton"};juce::DirectoryContentsList contents{&filter,worker};struct SampleTree : juce::FileTreeComponent {
     using juce::FileTreeComponent::FileTreeComponent;
     // JUCE TreeView claims every external file drop. Let LibraryPanel receive directory drops.
     bool isInterestedInFileDrag(const juce::StringArray&)override{return false;}
 };SampleTree tree{contents};juce::ComboBox places;juce::TextButton add{juce::String::fromUTF8("Añadir carpeta")},remove{"Quitar"},listen{"ESCUCHAR"},stopPreview{"STOP"};juce::ToggleButton autoPreview{"AUTO"},syncPreview{"TEMPO"};juce::StringArray pins,hiddenFolders;
 explicit LibraryPanel(Main&); void rebuildPlaces(int); void chooseFolders(); void pinFolders(const juce::Array<juce::File>&); void restoreLibraries(const juce::XmlElement&);~LibraryPanel()override;void resized()override;void paint(juce::Graphics&)override;void pin(const juce::File&);void mergePins(const juce::Array<juce::File>&);void selectRoot(int);void restore(const juce::XmlElement*);void save(juce::XmlElement&)const;
 bool isInterestedInFileDrag(const juce::StringArray&)override;void filesDropped(const juce::StringArray&,int,int)override;
 juce::StringArray selectedFiles()const;
 void selectionChanged()override;void fileClicked(const juce::File&,const juce::MouseEvent&)override;void fileDoubleClicked(const juce::File&)override;void browserRootChanged(const juce::File&)override{};
};
class DeviceViewport:public juce::Viewport,public juce::DragAndDropTarget,public juce::FileDragAndDropTarget{
public:Main& app;explicit DeviceViewport(Main& a):app(a){}bool isInterestedInDragSource(const SourceDetails&)override;void itemDropped(const SourceDetails&)override;bool isInterestedInFileDrag(const juce::StringArray&)override{return true;}void filesDropped(const juce::StringArray&,int,int)override;
};
class PluginStrip:public juce::Component,public juce::DragAndDropTarget,private juce::Timer{
 juce::String dragID;bool dragging=false;int dropSlot=-1,lastDragX=0;void timerCallback()override;void updateDrop(int);
public:Main& app;int offset=0;explicit PluginStrip(Main& a):app(a){}void cancelDrag(){stopTimer();dragging=false;dragID={};dropSlot=-1;repaint();}
 void paint(juce::Graphics&)override;void mouseDown(const juce::MouseEvent&)override;void mouseDrag(const juce::MouseEvent&)override;void mouseUp(const juce::MouseEvent&)override;void mouseDoubleClick(const juce::MouseEvent&)override;void mouseWheelMove(const juce::MouseEvent&,const juce::MouseWheelDetails&)override;bool isInterestedInDragSource(const SourceDetails&)override;void itemDropped(const SourceDetails&)override;
};
#include "SamplerPanel.h"
class ResizeGrip:public juce::Component{public:Main& app;int kind;int initial=0,dragScreenX=0,dragScreenY=0,restoreOnCollapse=280;ResizeGrip(Main& a,int k):app(a),kind(k){setMouseCursor(k==3?juce::MouseCursor::UpDownResizeCursor:juce::MouseCursor::LeftRightResizeCursor);}void paint(juce::Graphics&)override;void mouseDown(const juce::MouseEvent&)override;void mouseDrag(const juce::MouseEvent&)override;void mouseUp(const juce::MouseEvent&)override;void mouseDoubleClick(const juce::MouseEvent&)override;};
