#include <tracktion_engine/tracktion_engine.h>
#include "Theme.h"
#include "ClipTonality.h"
#include "VoiceTranscription.h"
#include "ChannelControls.h"
#include "EngineUI.h"
#include "SampleTempo.h"
#include "AudioBehaviour.h"
#include "PvlseBrand.h"
#include "InstrumentBridge.h"
#include "Catalog.h"
#include "Catalog/MidiExtract/Processor.h"
#include "MidiDevices.h"
#include "MidiFX/Devices.h"
static bool midiKind(const juce::String& type){return type==MidiTools::xmlTypeName||pmidi::find(type)!=nullptr;}
static bool midiPlugin(tracktion::Plugin* p){return dynamic_cast<MidiTools*>(p)||dynamic_cast<pmidi::Device*>(p);}
#include "NativeRack.h"
#include "RackInstrument.h"
#include "Discovery.h"
#include "GridSettings.h"
#include "WorkflowUI.h"
#include "SamplerPreloader.h"
#include "MeterTap.h"
#include "EditingTools.h"
namespace editing {
    bool read(const juce::File&, juce::AudioBuffer<float>&, double&, juce::String&);
    bool write(const juce::File&, const juce::AudioBuffer<float>&, double);
}

#include "WarpRender.h"
#include "Loudness.h"
#include "NativeDevices.h"
#include "ML/ML.h"
#include "PVLSEFX/Native.h"
#include "MusicTables.h"
#include "DeviceEditorHost.h"
#include "MasteringLoadCheck.h"
#include "SessionDiagnostics.h"
#include "PlaybackWatchdog.h"
#include "SessionRecovery.h"
#include <complex>
#include <thread>
#include "../Tests/RackTests.h"
#include "../Tests/DiscoveryTests.h"
#include "../Tests/QADiagnostics.h"
#include <map>
#include <set>
using namespace juce;
#include "SpanDock.h"
namespace te=tracktion;
#include "ArrangementOverwrite.h"
#include "RackSurface.h"
template<class T>T* raw(T* p){return p;}template<class T>auto raw(const T& p)->decltype(p.get()){return p.get();}
static te::TimePosition TP(double s){return te::TimePosition::fromSeconds(s);}static te::TimeDuration TD(double s){return te::TimeDuration::fromSeconds(s);}static te::BeatPosition BP(double b){return te::BeatPosition::fromBeats(b);}static te::BeatDuration BD(double b){return te::BeatDuration::fromBeats(b);}
#include "AudioExport.h"
#include "AudioExportPanel.h"
static File renderDetached(const String& title,te::Renderer::Parameters& p){auto& transport=p.edit->getTransport();te::TransportControl::ScopedContextAllocator restore(transport);te::Edit::ScopedRenderStatus rendering(*p.edit,true);transport.stop(false,true);transport.freePlaybackContext();return te::Renderer::renderToFile(title,p);}
static bool consolidateDetached(const File& f,te::Edit& edit,te::TimeRange range,const BigInteger& bits,const Array<te::Clip*>& clips){auto& transport=edit.getTransport();te::TransportControl::ScopedContextAllocator restore(transport);te::Edit::ScopedRenderStatus rendering(edit,true);transport.stop(false,true);transport.freePlaybackContext();return te::Renderer::renderToFile("Consolidando",f,edit,range,bits,false,false,clips);}
static Array<te::AudioTrack*> withGroupChildren(const Array<te::AudioTrack*>&,const Array<te::AudioTrack*>&);
struct AutomationArea{te::AutomatableParameter::Ptr parameter;Rectangle<float> bounds;int track=-1,lane=-1;};
struct TakeArea{int track=-1,lane=-1;Rectangle<float> bounds;};
class Main;
struct SessionDeck;
struct FLoops;
#include "ChannelMixer.h"
#include "MixConsole.h"
#include "VoiceInput.h"
#include "VoiceCapture.h"
#include "VoiceCommands.h"
#include "VoiceTargets.h"
#include "VoiceCatalog.h"
#include "PianoNoteSlice.h"
#include "PianoOverview.h"
#include "ArrangementClock.h"
#include "ArrangementGuides.h"
#include "ProjectWindow.h"
class Timeline:public Component,public FileDragAndDropTarget,public DragAndDropTarget{public:Main& app;Timeline(Main& a):app(a){setWantsKeyboardFocus(true);}void paint(Graphics&)override;void paintTimeRuler(Graphics&);void mouseDown(const MouseEvent&)override;void mouseDrag(const MouseEvent&)override;void mouseUp(const MouseEvent&)override;void mouseDoubleClick(const MouseEvent&)override;void mouseWheelMove(const MouseEvent&,const MouseWheelDetails&)override;bool isInterestedInFileDrag(const StringArray&)override{return true;}void filesDropped(const StringArray&,int,int)override;bool isInterestedInDragSource(const SourceDetails&)override;void itemDropped(const SourceDetails&)override;te::AutomatableParameter::Ptr automationDrag;Rectangle<float> automationBounds;int automationPoint=-1;bool automationCurve=false,automationRange=false;float originalCurve=0;double automationStart=0;Point<float> down;double navLeft=0,navScale=32,navVertical=0;te::AudioTrack::Ptr sendTarget;Array<std::pair<int,int>> resizeHeights;void mouseMove(const MouseEvent&)override;enum class HeaderRoute {none,input,output,sends};HeaderRoute headerRouteAt(int,int)const;void paintChannelControls(Graphics&,int,int,int);int resizeHit(int)const;int sendHit(int,int,int)const;int resizeTrack=-1,resizeStart=0,navigationDrag=0,headerDrag=-1,controlDrag=0,rangeTrack=0,loopDrag=0,fadeDrag=0;te::Clip::Ptr fadeClip;double loopA=0,loopB=0;float controlStart=0;struct MovePosition{te::EditItemID destination;double start,end;};
 Array<MovePosition> movePreview;
 bool freshLane=false,sliceDrag=false,stretchDrag=false;
 void mouseExit(const MouseEvent&)override{if(!stretchDrag&&stretchMark>=0){stretchMark=-1;repaint();}}
 double sliceStart=0,sliceEnd=0,stretchPoint=-1;
 int stretchMark=-1,markY=0;
 void drawStretch(Graphics&);
 void previewStretch(const MouseEvent&);
 void applyStretch();
 void modifierKeysChanged(const ModifierKeys&)override;
 void previewMove(const MouseEvent&);void paintMove(Graphics&);void commitMove();void cancelMove();
 bool dragCopy=false;Array<int> sourceTracks;double origStart=0,origEnd=0,origBeat=0,grabBeatOffset=0;int edge=0,originalTrack=0;bool rangeDrag=false;te::EditItemID pendingClipToggle;bool collapseClipSelection=false;Array<te::Clip::Ptr> dragging;};
class Piano:public Component{public:Main& app;explicit Piano(Main&);
 void resized() override;
 void visibilityChanged() override { if (!isShowing()) stopAudition(); }
 void focusLost(FocusChangeType) override { stopAudition(); }
 void paint(Graphics&)override;void mouseDown(const MouseEvent&)override;void mouseDrag(const MouseEvent&)override;void mouseDoubleClick(const MouseEvent&)override;void mouseWheelMove(const MouseEvent&,const MouseWheelDetails&)override;void mouseUp(const MouseEvent&)override;struct ZoomState{double start,beats;int base,rows;};std::vector<ZoomState> zoomHistory;std::optional<ZoomState> widthFit,heightFit;
 void chopNotes(int direction=0, bool powersOfTwo=false);
 Range<double> layerRange() const;
 double minimumViewStart() const;
 String pianoLayerTitle(const te::MidiClip&) const;
 void paintLayers(Graphics&);
 bool focusLayerAt(Point<float>);
 void setLayerFocus(te::MidiClip&,double projectBeat,double targetOrigin,te::MidiNote*);
 void showLayerMenu();
 te::EditItemID layerReferenceClip;
 double layerReferenceBeat=0;
 Array<ValueTree> chopSources, chopPieces;
 Array<int> chopCounts;
 bool handleNoteKey(const KeyPress&);
 void selectByArrow(bool forward, bool samePitch, bool extend);
 void moveInsertMarker(te::MidiClip&, double);
 te::EditItemID loopEndCursorClip;
 std::optional<double> loopEndCursorMarker;
 double insertBeat(const te::MidiClip&) const;
 bool velocityLaneFocused=false;
 String velocityDigits;
 int lastPlayheadPixel=-1;
 std::optional<double> rangeAnchor;
 te::EditItemID rangeClipID;
 bool timeRangeFocused=false;
 enum class TimeAction { insert=1, copy, cut, paste, duplicate, erase };
 struct TimeBuffer { Array<ValueTree> events; double duration=0; } timeBuffer;
 bool timeSelection(const te::MidiClip&, double&, double&) const;
 bool handleTimeKey(const KeyPress&);
 void editClipTime(TimeAction);
 void mouseMove(const MouseEvent&) override;
 struct DragOrigin { ValueTree state; double beat, duration; int pitch, velocity; };
 ValueTree gestureNote;
 Array<ValueTree> marqueeBase;
 bool drawing=false, paintingVelocity=false, movedNotes=false, createdNote=false, snapEngaged=false, altVelocity=false;
 double drawStep=.25, drawOffset=0, marqueeStart=0;
 int drawOriginCell=0, drawLastCell=0, drawFirstPitch=60, drawLastPitch=60, lastVelocity=100, pointerVelocity=-1, lastVelocityMotion=0;
 Point<float> lastStroke;
 struct DrawnStep { int cell; ValueTree state; };
 std::vector<DrawnStep> drawnSteps;
 void beginNoteDrag(te::MidiClip&,te::MidiNote&,int);
 void drawNotesTo(te::MidiClip&,Point<float>,bool,bool);
 void drawVelocityTo(te::MidiClip&,Point<float>);
 bool splitStroke=false;
 struct CutSource { ValueTree left, right, original; };
 std::vector<CutSource> strokeCuts;
 void splitNotesTo(te::MidiClip&,Point<float>,bool);
 void finishOverlaps(te::MidiClip&);
 enum class StretchHandle {none,left,right,interior};
 StretchHandle stretching=StretchHandle::none;
 double stretchStart=0,stretchEnd=0,stretchPivot=0,stretchTarget=0;
 int stretchHover=-1;
 bool stretchTime=false,stretchForward=false;
 struct StretchPoint {ValueTree state; double beat,first,last; bool noteExpression;};
 std::vector<StretchPoint> stretchPoints;
 bool stretchBounds(te::MidiClip&,double&,double&) const;
 StretchHandle stretchAt(te::MidiClip&,Point<float>) const;
 bool beginStretch(te::MidiClip&,Point<float>);
 void moveStretch(te::MidiClip&,Point<float>,bool);
 void paintStretch(Graphics&,te::MidiClip&);

 double gesturePosition(double,double,bool);
 double pointerBeat(float,bool) const;
 int pointerPitch(float) const;
 std::vector<DragOrigin> dragOrigins;
 bool copiedDrag=false;
 void duplicateDragNotes(te::MidiClip&);
 Array<int> candidatePitches() const;
 void dragNavigation(const MouseEvent&);
 void mouseMagnify(const MouseEvent&,float) override;
 void zoomTimeAt(double width,double anchor,double fraction);
 void zoomPitchAt(int initialBase,int initialRows,int targetRows,double oldFraction,double newFraction);
 void zoomPitchSelection();
 void zoomTimeSelection();
 Range<double> noteTimeRange(bool selectedOnly) const;
 Range<double> clipViewRange(const te::MidiClip&) const;
 void fitClipWidth(const te::MidiClip&);
 void pauseFollowForEdit();
 void toggleFollow();
 void rememberZoom();
 void resetNavigation();
 bool noteFollowPaused=false;
 double pitchWheelRemainder=0, pitchZoomRemainder=0;
 static double sourceBeatAt(const te::MidiClip&, te::TimePosition);
 static te::TimePosition timeAtSourceBeat(const te::MidiClip&,double,te::TimePosition);
 static constexpr double minimumWidth=GridSettings::minimum*4;
 void zoomSelection();void zoomBack();void zoomBy(double);void zoomFit(bool);double playbackBeat()const;void updatePlayback();bool followPlayback=true;int auditionTicks=0;int navigationDrag=0;double navStart=0,navBeats=16;int navBase=36,navRows=18;
 double viewStart=0,viewBeats=16;double pixels()const{return jmax(1,getWidth()-56)/jmax(minimumWidth,viewBeats);}Array<int> pitches;void updatePitches();int pitchAt(float)const;int pitchRow(int)const;int scaleKey()const;int scaleType()const;bool setting(const char*)const;void setSetting(const char*,var);void scaleMenu();void harmonicTool(int,int=0);void stopAudition();
 void audition(int pitch, int velocity=100);
 void auditionSelection(te::MidiClip&, int durationTicks=6);
 void setPreviewEnabled(bool);
 void togglePreview();
 bool previewEnabled=true;
 ComboBox keySelector, scaleSelector; TextButton guideMode; void ensureMidiEnd(te::MidiClip&,double);void duplicateNotes(te::MidiClip&,bool whole=false);
 void refreshKeySelector();
 void transposeToKey(int);
 TextButton previewButton{"PREESCUCHA"};
 TextButton laneButton{"VEL"};
 bool chanceLane=false;
 void setChanceLane(bool);
 int laneValue(const te::MidiNote&) const;
 void setLaneValue(te::MidiNote&, int, juce::UndoManager*);
 int laneMin() const { return chanceLane ? 0 : 1; }
 int laneMax() const { return chanceLane ? 100 : 127; }
 float laneY(const te::MidiNote& n) const { return velocityBottom()-6.f-48.f*laneValue(n)/laneMax(); }
 
 static constexpr int overviewHeight=14;
 PianoOverview overview{*this};
 te::AudioTrack::Ptr auditionTrack;
 int auditionPitch=-1, auditionChannel=1;
 Array<int> soundingPitches;
 void startAuditionNote(te::MidiClip&, int pitch, int velocity);
 float noteHeight()const{return float(jmax(1,velocityTop()-51))/jmax(1,pitches.size());}int velocityBottom()const{return getHeight()-overviewHeight;}int velocityTop()const{return velocityBottom()-64;}bool marquee=false,velocityDrag=false;Rectangle<float> selectionRect;int startVelocity=100;Array<ValueTree> selection;te::MidiNote* hit(Point<float>);Point<float> down;int baseNote=48,rows=18,previousGridHeight=0; double preferredPitchHeight=24.;double startBeat=0,length=0;int pitch=0;int resizeNote=0;te::MidiNote* active=nullptr;};
class Browser:public ListBoxModel,private ChangeListener{public:struct Item{String name,type;PluginDescription description;bool synth=false;File asset;int patch=-1;};Main& app;Array<Item> items,shown;
 std::set<String> favourites;
 static String identity(const Item&);
 bool favourite(const Item& i)const{return favourites.count(identity(i))!=0;}
 void toggleFavourite(const Item&);
 ListBox list;struct Node;struct FolderTree:TreeView{std::function<void()> onReturn;bool keyPressed(const KeyPress& key)override{if(key==KeyPress::returnKey&&onReturn){onReturn();return true;}return TreeView::keyPressed(key);}};FolderTree tree;std::unique_ptr<Node> root;void rebuildFolders();TextEditor search;Browser(Main&);~Browser()override;KnownPluginList& appEngineList();bool dirty=true;uint64_t libraryRevision=0;void changeListenerCallback(ChangeBroadcaster*)override{dirty=true;}int getNumRows()override{return shown.size();}void paintListBoxItem(int,Graphics&,int,int,bool)override;void listBoxItemDoubleClicked(int,const MouseEvent&)override;void returnKeyPressed(int)override;void refresh();var getDragSourceDescription(const SparseSet<int>&)override;};
#include "Orbit104.h"
class Params:public Component,private Timer{public:te::Plugin::Ptr plugin;OwnedArray<Slider> sliders;OwnedArray<Label> labels;std::function<void(te::AutomatableParameter::Ptr)> onParam;bool graphical=false;int maxControls=0,first=0,knownTotal=-1;TextButton previous{"<"},next{">"};Label page;static constexpr int pageSize=8;
 bool paged()const{return !maxControls&&!graphical&&plugin->getNumAutomatableParameters()>pageSize;}
 void showPage(int);Params(te::Plugin::Ptr,bool=false,int=0);void resized()override;void timerCallback()override{
 if(!isShowing())return;
 if(!graphical&&knownTotal!=plugin->getNumAutomatableParameters()&&!isMouseButtonDown(true)){showPage(first);return;}
 for(int i=0;i<sliders.size();++i)if(!sliders[i]->isMouseButtonDown()&&!sliders[i]->hasKeyboardFocus(true))if(auto parameter=plugin->getAutomatableParameter(first+i))sliders[i]->setValue(parameter->getCurrentValue(),dontSendNotification);}};
class FloatWindow:public DocumentWindow{public:te::Plugin::Ptr keep;FloatWindow(String title,Component* c,te::Plugin::Ptr p={}):DocumentWindow(title,palette::bg,closeButton),keep(p){setUsingNativeTitleBar(true);setContentOwned(c,true);setResizable(true,false);if(Desktop::getInstance().getDisplays().getPrimaryDisplay()!=nullptr)centreWithSize(jmax(420,c->getWidth()),jmax(240,c->getHeight()));else setSize(jmax(420,c->getWidth()),jmax(240,c->getHeight()));setVisible(true);}~FloatWindow()override{clearContentComponent();}std::function<void()> onHide;void closeButtonPressed()override{setVisible(false);if(onHide)onHide();}};
struct LivePiano;
class Main:public Component,private Timer,public KeyListener,public DragAndDropContainer,private ScrollBar::Listener,private te::TransportControl::Listener,private te::ParameterChangeHandler::Listener{
public:
 Theme theme;ClipDetailTheme detailTheme;PlaylistDetailTheme playlistDetailTheme;te::Engine engine{"PVLSE",std::make_unique<EngineUI>(),std::make_unique<AudioBehaviour>()};std::unique_ptr<PlaybackWatchdog> playbackWatchdog;std::unique_ptr<Discovery> discovery;MasteringLoadCheck masteringCheck;std::unique_ptr<te::Edit> edit;File project;bool everSaved=false;Timeline timeline{*this};ClipEditor clipEditor{*this};ArrangementNavigator navigator{*this};std::unique_ptr<PreviewAudio> preview;Piano piano{*this};std::unique_ptr<LivePiano> livePiano;int midiPanelHeight=0;int voiceLibrarySide=0;Browser browser{*this};DeviceViewport devices{*this};PluginStrip pluginStrip{*this};std::unique_ptr<LibraryPanel> rightLibrary;ComboBox browserSection;TextButton gridButton{"REJILLA"},rightButton{"SAMPLES"},busButton{"+ BUS"};std::map<String,std::unique_ptr<MeterTap>> meters;MeterTap masterMeter;ResizeGrip leftGrip{*this,1},rightGrip{*this,2},detailGrip{*this,3};ScrollBar horizontalScroll{false},verticalScroll{true};void scrollBarMoved(ScrollBar*,double)override;Component::SafePointer<Params> parameters;
 Component::SafePointer<DeviceEditorHost> devicePanel;
 std::unique_ptr<Component> deviceRow;std::set<String> foldedDevices;
 void fitDeviceRow();bool showDeviceParameters=false;TextButton parameterView{"PARAMETROS"};ComboBox chain;TextButton play{"PLAY"},stop{"STOP"},record{"REC"},loop{"LOOP"},click{"CLICK"},fileButton{"PROYECTO"},importButton{"IMPORTAR"},audioButton{"AUDIO"},scanButton{"ESCANEAR"},addAudio{"+ AUDIO"},addMidi{"+ MIDI"},viewButton{"CLIP / FX"},pluginOpen{"VENTANA"},removeFx{"QUITAR"},bypassFx{"ON"},midiTools{"MIDI"};Label tempoLabel,posLabel;Slider tempo,volume,pan;std::unique_ptr<ChannelMixer> mixer;
 Orbit104 ambient104;
 ImageButton brandLink{"PVLSE Instagram"};
 std::unique_ptr<MixConsole> mixConsole;TextButton mixToggle{"MEZCLADOR"};
 bool showConsole=false;int consoleHeight=270;
 void toggleConsole(){showConsole=!showConsole;resized();if(showConsole&&mixConsole)mixConsole->refresh();saveUI();}
 void closeTrackWindows(te::AudioTrack* t){for(int i=windows.size();--i>=0;)if(!windows[i]->keep || windows[i]->keep->getOwnerTrack()==t)windows.remove(i);}
 void setEditorOwners(Component* owner){for(auto* w:windows)if(dynamic_cast<te::ExternalPlugin*>(w->keep.get()))setPluginOwner(*w,owner);}
 OwnedArray<FloatWindow> windows;std::map<String,std::unique_ptr<AudioThumbnail>> thumbs;AudioFormatManager format;AudioThumbnailCache thumbCache{64};
 Array<te::Clip::Ptr> selected;Array<ValueTree> clipboard;Array<te::EditItemID> selectedTracks;Array<ValueTree> trackClipboard;ValueTree deviceClipboard,timeClipboard,automationClipboard;int autoPoint=-1;bool selectionIsRange=false;int rangeFirst=0,rangeLast=0;bool loopFocused=false;std::vector<std::pair<double,double>> zoomHistory;bool clipboardDevices=false;bool clipboardTracks=false;bool showReturns=true,showOverview=true,showIO=true,showSends=true;Array<Component::SafePointer<FloatWindow>> hiddenPluginWindows;bool masterSelected=false,showRightLibrary=false;int browserWidth=360,rightWidth=240,detailHeight=246,detailRestoreHeight=246;GridSettings arrangementGrid,noteGrid;NoteQuantization quantization;double& grid=arrangementGrid.step;bool& snap=arrangementGrid.snap;bool& triplet=arrangementGrid.triplet;bool previewSync=true;bool restoringUI=false,quantizeImport=true,warpLoops=true;int trackIndex=0,trackScroll=0,verticalOffset=0,rowHeight=104;double leftBeat=0,pxBeat=32,marker=0,selA=0,selB=16;bool automationKeyHeld=false;bool draw=false,automation=false,showBrowser=true,showDetail=true,detailMidi=true,follow=false,followPaused=false;te::AutomatableParameter::Ptr autoParam;String status="PVLSE / 1.5.3  ";int tick=0;bool updatingUI=false;std::function<void()> onToggleFullscreen;std::unique_ptr<SessionRecovery> recovery;bool restoringBackup=false,recoveredSession=false;bool backupNeedsStoppedFlush=false;double backupTime=0,recoveryBootTime=0;int64_t backupRevision=-1;std::atomic<uint64_t> recoveryParameterChanges{0};uint64_t backedUpParameters=0;String backupView;
 void backupEdit(bool);void newBackupSeries();void restoreSnapshot(ValueTree,bool);void startRecovery(const File&);void runRecoveryEQTests(const File&,std::function<void(bool,String)>);bool syncing=false;bool computerMidi=false;int keyOctave=3,keyVelocity=100;std::map<int,std::pair<te::AudioTrack::Ptr,int>> heldKeys;bool keyStateChanged(bool,Component*)override;enum Focus{arrangement,notes,tracks,device,envelopes,takeLane} focus=arrangement;
 std::atomic<uint64_t> touchedOwner{0};std::atomic<te::AutomatableParameter*> pendingTouchedParameter{nullptr};void pluginParameterChanged(te::AutomatableParameter&,bool)override;void followTouchedParameter();void setAutomationVisible(bool);void chooseAutomationParameter(te::AutomatableParameter::Ptr);void runArrangementHeightTests(const File&,std::function<void(bool,String)>);void runMasteringLoadTests(const File&,std::function<void(bool,String)>);void runExternalAutomationTests(const File&,std::function<void(bool,String)>);void runMasterPluginTests(const File&,std::function<void(bool,String)>);
 struct TrackLayout {
     Array<te::AudioTrack*> tracks;
     Array<int> visible, returns, top, baseHeight, totalHeight, takesHeight;
     int contentHeight = 0, returnHeight = 0;
 };
 TrackLayout buildTrackLayout() const;
 const TrackLayout* paintLayout = nullptr;
 int lastTransportX = -1;
 int64_t lastClockSecond = -1;
 void updateTransportDisplay(double beat, bool playing, bool recording);
 void updateScrollRanges();
 std::unique_ptr<DocumentWindow> stemWindow;
 void openStems(File,te::WaveAudioClip*,te::SamplerPlugin*,int,bool);
 void stemFileMenu(File);void runStemTests(const File&,std::function<void(bool,String)>);
 VoiceInput voiceInput;
 enum class VoiceState { off, starting, listening };
 VoiceState voiceState=VoiceState::off;
 String lastVoiceError, voiceDeviceKey;
 int voiceChannel=-2; // -2 follows an active SSL, -1 selects the Windows default.
 std::shared_ptr<VoiceCapture> voiceCapture;
 TextButton voiceMicButton;
 Label voiceSignal,voiceTranscript;
 float heldVoiceLevel=0;
 void chooseVoiceInput(); int resolvedVoiceChannel() const;
 void updateMicCaption(); void releaseVoiceCapture(); void updateVoiceLevel();

 uint64_t voiceGeneration=0;
 TextButton voiceButton,voiceGuideButton{"?"};
 std::unique_ptr<DocumentWindow> voiceGuideWindow;
 void showVoiceGuide();
 bool performCatalogCommand(int); bool performVoiceTarget(const voiceTargets::Request&);
 std::optional<bool> tryVoiceControl(const String&);
 void runVoiceTargetTests(const File&,std::function<void(bool,String)>);
 void runVoiceCatalogTests(const File&,std::function<void(bool,String)>);
 void runVoiceControlsTests(const File&,std::function<void(bool,String)>);
 ComboBox voiceLanguage;
 bool voiceEnglish() const { return voiceLanguage.getSelectedId()==2; }
 void setupVoice(); void updateVoiceButton(); void setVoiceEnabled(bool);
 void receiveVoiceEvent(const VoiceInput::Event&); bool handleVoicePhrase(const String&);
 bool performVoiceCommand(const pvlseVoice::Command&);
 void runVoiceActionTests(const File&,std::function<void(bool,String)>);
 void runVoiceUITests(const File&,std::function<void(bool,String)>);
 void runPianoParityTests(const File&,std::function<void(bool,String)>);
 void runChannelDockTests(const File&,std::function<void(bool,String)>);
 void runGuideTests(const File&,std::function<void(bool,String)>);
 void runRulerTests(const File&,std::function<void(bool,String)>);
 void runPaintTests(const File&, std::function<void(bool,String)>);
 std::unique_ptr<SessionDeck> deck;std::unique_ptr<FLoops> fl;void showFLoops();
 Main();~Main()override;void paint(Graphics&)override;void resized()override;void timerCallback()override;bool keyPressed(const KeyPress&,Component*)override;bool keyPressed(const KeyPress& k)override{return keyPressed(k,this);}void setStatus(String s){if(status!=s){status=std::move(s);repaint(0,getHeight()-27,getWidth(),27);}}
 auto tracksList()const{return edit?te::getAudioTracks(*edit):Array<te::AudioTrack*>();}te::AudioTrack* track()const{auto t=tracksList();return masterSelected||t.isEmpty()?nullptr:t[jlimit(0,t.size()-1,trackIndex)];}te::PluginList& currentPlugins()const{return masterSelected||!track()?edit->getMasterPluginList():track()->pluginList;}te::VolumeAndPanPlugin* channelVolume()const{return masterSelected||!track()?edit->getMasterVolumePlugin().get():track()->getVolumePlugin();}te::MidiClip* midiClip()const{return selected.isEmpty()?nullptr:dynamic_cast<te::MidiClip*>(selected[0].get());}
 double bpm()const{return edit->tempoSequence.getTempo(0)->getBpm();}double seconds(double b)const{return edit->tempoSequence.toTime(BP(b)).inSeconds();}double beats(te::TimePosition t)const{return edit->tempoSequence.toBeats(t).inBeats();}GridSettings& activeGrid(){return focus==notes?noteGrid:arrangementGrid;}double quantum()const{return focus==notes?noteGrid.quantum(piano.pixels()):arrangementGrid.quantum(pxBeat);}double quant(double b,bool invert=false)const{return focus==notes?noteGrid.quantize(b,piano.pixels(),invert):arrangementGrid.quantize(b,pxBeat,invert);}
 te::WaveAudioClip* audioClip()const{return selected.isEmpty()?nullptr:dynamic_cast<te::WaveAudioClip*>(selected[0].get());}
 static constexpr int barRulerHeight=36, timeRulerHeight=23, horizontalBarHeight=11;
 static constexpr int foldedHeight=25,dropHeight=36;
 int returnScroll=0,sendPage=0;
 Array<int> returnRows()const;bool rowFolded(te::AudioTrack&)const;void foldRows(int,bool);
 int returnContentHeight()const;int returnDockHeight()const;int returnDockCapacity()const;int returnRowTop(int)const;int returnScrollPosition()const;void revealReturn(int);
 int returnDockTop()const{return masterTop()-returnDockHeight();}
 int timeRulerTop()const{return returnDockTop()-horizontalBarHeight-timeRulerHeight;}
 int trackAreaBottom()const{return timeRulerTop()-(flLayout?20:dropHeight);}
 bool onDropArea(int y)const{return y>=trackAreaBottom()&&y<timeRulerTop();}
 bool onReturnDock(int y)const{return y>=returnDockTop()&&y<masterTop();}
 te::TrackInsertPoint lastRegularTrack()const;void installDefaultReturns();
 bool onTimeStrip(int y) const {return y>=timeRulerTop() && y<returnDockTop();}
 CategoryRail categoryRail{browserSection};
 ResizeGrip categoryGrip{*this,4};
 int categoryWidth=134, browserRestoreWidth=360, rightRestoreWidth=240;
 bool twoBrowserColumns()const{return showBrowser&&browserWidth>=232;}
 int maxSidebar(int kind)const{
    const int other=kind==1?(showRightLibrary?rightWidth:0):(showBrowser?browserWidth:0);
    return jmax(48,getWidth()-other-headerWidth-210);
 }
 bool resizingPanels=false;
 void dropSurfaceFiles(const StringArray&,bool,double,bool);
 void requestExternalWindow(te::Plugin::Ptr);
 Array<te::EditItemID> pendingExternalWindows;
 static constexpr int nameWidth=94, controlsWidth=264, headerWidth=nameWidth+controlsWidth;
 int channelControlsLeft()const{return contentWidth()+nameWidth;}int masterHeight=61;
 bool flLayout=false;
 int defaultLaneHeight()const{return flLayout?64:rowHeight;}
 int maximumDetailHeight()const{if(flLayout)return jmax(0,getHeight()-28-79-354);return jmax(0,getHeight()-28-(showOverview?155:113)-barRulerHeight-masterHeight-timeRulerHeight-horizontalBarHeight-dropHeight-(showReturns?jmin(3,returnRows().size())*foldedHeight:0)-12);}
 int visibleDetailHeight()const{return showConsole?jlimit(0,maximumDetailHeight(),consoleHeight):(showDetail?jlimit(0,maximumDetailHeight(),!flLayout&&detailMidi&&midiClip()&&midiPanelHeight>0?midiPanelHeight:detailHeight):0);}
 void frameMidi(te::MidiClip&);void reopenDetail(){showDetail=true;if(detailHeight<=0)detailHeight=jmax(1,detailRestoreHeight);}
static constexpr double arrangementMaxZoom = 131072.0;
 double editSampleRate() {
     const double hz=engine.getDeviceManager().getSampleRate();
     return hz>0 && std::isfinite(hz) ? hz : 48000.;
 }
 double selectionBeat(float x,bool invert) {
     const auto beat=jmax(0.,beatAt(x));
     if(arrangementGrid.snap!=invert)return arrangementGrid.quantize(beat,pxBeat,invert);
     const auto rate=editSampleRate();
     return beats(TP(std::round(seconds(beat)*rate)/rate));
 }
 int masterTop()const{return timeline.getHeight()-(flLayout&&!automation?0:masterHeight);}double beatAt(float x)const{return leftBeat+x/pxBeat;}float xAt(double b)const{return float((b-leftBeat)*pxBeat);}int contentWidth()const{return timeline.getWidth()-(flLayout?0:headerWidth);}
 void transaction(const String& name={}){edit->getUndoManager().beginNewTransaction(name);}ValueTree cloned(ValueTree v){v=v.createCopy();te::EditItemID::remapIDs(v,nullptr,*edit);return v;}void releaseHeldNotes();void cancelClipInteraction();void removeDevice(int);void disconnectDeviceUI(te::Plugin::Ptr);int placeInstrument(te::Plugin::Ptr,bool);void resetSelection(){releaseHeldNotes();cancelClipInteraction();autoPoint=-1;selectionIsRange=false;loopFocused=false;selected.clear();autoParam=nullptr;clearDevicePanel();}
 void newProject(bool demo=false,bool defaultReturns=true);void open();bool save(bool as=false);bool saveCollected(const File&);bool confirmDiscard();void exportAudio();Result writeAudioExport(const audioExport::Settings&,te::TimeRange,const Array<te::AudioTrack*>&,const File&,String&);void runAudioExportTests(const File&,std::function<void(bool,String)>);void exportSelectedMidi();void importFiles(const StringArray&,int,double);void chooseImport();void importRack(const File&,int,bool dropped=false);void installRack(String,const File&,int,bool dropped=false);void newPortableRack(bool);void addTrack(bool midi);void addDevice(const Browser::Item&,bool dropped=false);void insertDevice(const Browser::Item&,bool dropped=false);void openDevice();void clearDevicePanel();void refreshDevicePanel();std::unique_ptr<Component> makeDeviceEditor(te::Plugin::Ptr,bool explicitWindow=false);void refreshChain(int selectedDevice=0);void selectTrack(int);void selectClip(te::Clip*,bool=false);void createMidi(double,double);void togglePlay(bool resume=false);void toggleRecord();void arm();void chooseInput();bool canPrint(te::AudioTrack&,te::AudioTrack&);bool assignRecordingInput(te::AudioTrack&,te::InputDevice&,bool);te::AudioTrack* newPrintTrack(te::AudioTrack&);Component::SafePointer<FloatWindow> performanceWindow; void showAudioPerformance();void replaceKeepingImpact();void localVersionMenu();void controlledMixTest();void relativeGrooveMenu();void linkedPrintAction();void runPerformanceChecks(const File&,std::function<void(bool,String)>); void audioSettings();void scan();void managePlugins();void rename();void copy();void paste();void duplicate();void erase();void split();void consolidate();void consolidateArrangement();void midiTransform(int);void fileMenu();void setLoop();void fit();bool requestClose();AudioThumbnail* thumbnail(te::WaveAudioClip&);te::Clip* clipAt(Point<float>);Rectangle<float> clipRect(te::Clip&,int);void showMidiTools();void load(File,ValueTree restored={});void configureInputs();void runFactoryTempoChecks(const File&,std::function<void(bool,String)>);int runQA(const File&);int runLiveQA(const File&);
 std::unique_ptr<Component> undoHistoryPanel;void toggleUndoHistory();void positionUndoHistory();void historyTo(int);void applyHistorySteps(bool,int);void history(bool);double verticalPosition()const;void scrollVertical(double);Array<int> visibleTracks()const;int trackAtY(int)const;int trackY(int)const;void selectHeader(int,const ModifierKeys&);void selectMaster(bool openDetail=true);Array<te::AudioTrack*> selectedTrackObjects()const;
 bool copyDevice();bool pasteDevice();void duplicateDevice();void pasteTracks();void duplicateTracks();void deleteTracks();void moveSelectedTracks(int);te::AudioTrack* createBus(bool group);te::AudioTrack* createReturn(bool selectNew=true);bool routeTrack(te::AudioTrack*,te::AudioTrack*);bool setSend(te::AudioTrack*,te::AudioTrack*,float,bool);void ungroup();bool matchGroupToMaster(te::EditItemID);void trackMenu(int);void channelOutputMenu();void sendMenu();void openInstrument();void openChannelDevice(bool floatingOnly=false);void openSamplerExtract(te::SamplerPlugin&,int);void pluginMenu(int);void moveDevice(int,int);Array<int> deviceOrder()const;bool reorderDevice(int,int);void runDeviceOrderTests(const File&,std::function<void(bool,String)>);void gridMenu(bool);void quantizeSettings();void quantizeNotes();void clipMenu();void pianoMenu();void importOptions();
 void dropFilesNew(const StringArray&,double);void handleDrop(const var&,bool,double=0,bool=false);void loadSampleInstrument(const File&);void installSampler(const File&,const String&,double,SamplerPreloader::Audio*,double=0); SamplerPreloader sampleLoads;bool stretchClip(te::WaveAudioClip&,double);File prepareSample(const File&,const File&,double,sampletempo::Analysis&,bool=false);double importBeat(double)const;void saveUI();void restoreUI();bool browserMatches(const Browser::Item&)const;var itemDescription(const Browser::Item&)const;void runWorkflowTests(const File&,std::function<void(bool,String)>);
 bool processAudio(const AudioToolOptions&);void audioToolsMenu();bool crossfadeSelection();void advancedMidiTools(int=0);void applyMidiTool(int,double,int,int,uint64_t);
 ValueTree locatorRoot(bool create=true);ValueTree addLocator(String,double,double=-1);void recallLocator(ValueTree);void stepLocator(int);void locatorMenu(ValueTree={});
 std::vector<MediaIssue> inspectMedia();int relinkMedia(const File&,const File&);void showMediaHealth();void previewFile(const File&);void refreshEditing();
 bool editTime(int,bool=false);void timeMenu();void selectTimeRange(double,double,int,int);void shiftLocators(double,double,bool);bool arrangementSelection(double&,double&)const;void zoomSelection();void zoomBack();void zoomBy(double);void loopCommand(int);void runShortcutRegressionTests(const File&,std::function<void(bool,String)>);void runArrangementSafetyTests(const File&,std::function<void(bool,String)>);void runClipTrimTests(const File&,std::function<void(bool,String)>);void runTimeTests(const File&,std::function<void(bool,String)>);
 Array<te::AutomatableParameter::Ptr> automationLanes(int)const;int trackHeight(int)const;int trackBaseHeight(int)const;void setTrackBaseHeight(int,int);String trackBadge(int)const;void fitHeight();void fitWidth();std::map<String,int> heightBeforeFit;double widthBeforeFit=-1,widthScaleBeforeFit=32;void addAutomationLane(int,te::AutomatableParameter::Ptr);void removeAutomationLane(int,int);void automationMenu(int);AutomationArea automationAt(Point<float>)const;void paintAutomation(Graphics&,AutomationArea);void automationEdit(int);void runAutomationTests(const File&,std::function<void(bool,String)>);void runHarmonyTests(const File&,std::function<void(bool,String)>);
 void runChannelNavigationTests(const File&,std::function<void(bool,String)>);void runEditingTests(const File&,std::function<void(bool,String)>);
 bool isFrozen(te::AudioTrack*) const;bool clipsEditable();File renderTrackAudio(te::AudioTrack&,bool,String);bool freezeTrack(te::AudioTrack&);bool unfreezeTrack(te::AudioTrack&);bool flattenTrack(te::AudioTrack&);bool bounceTrack(te::AudioTrack&);bool bounceTrackInPlace(te::AudioTrack&);void freezeSelected();
 te::EditItemID activeTakeTrack;String activeTakeKey;double takeFrom=0,takeTo=0,takeOrigin=0;bool takeDragging=false;std::map<String,std::unique_ptr<AudioThumbnail>> takeThumbs;
 Array<ValueTree> archivedAudioStates()const;int takeHeight(int)const;ValueTree takeByKey(te::AudioTrack&,String)const;ValueTree storeTake(te::AudioTrack&,ValueTree,String);ValueTree captureTake(te::AudioTrack&,te::Clip&);void captureTrackTakes();void toggleTakes();void addTakeLane();bool compTake(te::AudioTrack&,ValueTree,double,double);void takeCommand(int);TakeArea takeAt(Point<float>)const;bool takeMouseDown(const MouseEvent&);bool takeMouseDrag(const MouseEvent&);bool takeMouseUp();void paintTakes(Graphics&);void recordSettings();int registerRecordedTakes(const Array<te::EditItemID>&);void recordingFinished(te::InputDeviceInstance&,te::EditItemID,const ReferenceCountedArray<te::Clip>&)override;void runDeviceEditorTests(const File&,std::function<void(bool,String)>);void runTakeTests(const File&,std::function<void(bool,String)>);
 bool enableWarp(te::WaveAudioClip&);bool insertWarpMarker(te::WaveAudioClip&,double,double);void openWarp();void runRenderWarpTests(const File&,std::function<void(bool,String)>);
};
#include "PluginBrowser.cpp.h"
KnownPluginList& Browser::appEngineList(){return app.engine.getPluginManager().knownPluginList;}
Browser::Browser(Main& a):app(a){appEngineList().addChangeListener(this);tree.setRootItemVisible(false);tree.setDefaultOpenness(false);tree.setColour(TreeView::backgroundColourId,palette::panel);tree.onReturn=[this]{if(auto* n=dynamic_cast<Node*>(tree.getSelectedItem(0)))n->openItem();};list.setModel(this);list.setRowHeight(29);search.setTextToShowWhenEmpty("Buscar  Ctrl+F",palette::dim);search.onTextChange=[this]{refresh();};search.onReturnKey=[this]{if(auto* n=dynamic_cast<Node*>(tree.getSelectedItem(0)))n->openItem();else returnKeyPressed(0);};}
void Browser::refresh(){dirty=false;if(app.discovery)libraryRevision=app.discovery->revision();items.clear();items.add({"Peerk Kick Engine",KickInstrument::xmlTypeName,{},true});items.add({"Peerk Kick Builder 2.2",BuilderInstrument::xmlTypeName,{},true});items.add({"Peerk Acid Engine",AcidInstrument::xmlTypeName,{},true});for(auto& e:catalogEntries)if(String(e.type)!="pvlse_circuit338"&&String(e.type)!="pvlse_doom")items.add({e.name,e.type,{},e.synth});for(const auto& e:factoryDevices::devices)if(String(e.type)==voxSpan::type||factoryDevices::module(e).exists())items.add({e.name,e.type,{},e.instrument});items.add({"MIDI Tools",MidiTools::xmlTypeName});
 for(auto& d:pmidi::bank()){
    items.add({d.title,d.id});
    if(app.browserSection.getSelectedId()==1||search.getText().trim().isNotEmpty())
     for(int n=0;n<int(d.patches.size());++n)items.add({d.patches[n].name,d.id,{},false,{},n});
 }
 items.add({"EQ Eight",EQ8::xmlTypeName});
 items.add({"Sampler",te::SamplerPlugin::xmlTypeName,{},true});
 items.add({"External Audio Effect",te::InsertPlugin::xmlTypeName});
 for(const auto& def:pvfx::list())items.add({String::fromUTF8(def.title),def.id});
 for(auto& d:app.engine.getPluginManager().knownPluginList.getTypes())if(!app.engine.getPluginManager().knownPluginList.getBlacklistedFiles().contains(d.fileOrIdentifier))items.add({d.name,"vst",d,d.isInstrument});items.add({"Loudness / LUFS",Loudness::xmlTypeName});items.add({mltools::title,mltools::type});shown.clear();std::set<String> identities;for(auto& i:items){if(!identities.insert(identity(i)).second)continue;
 const auto query=search.getText().trim();
 if(app.browserMatches(i)&&(i.name.containsIgnoreCase(query)||pluginCompany(i).containsIgnoreCase(query)||(i.type.startsWith("pvlse_factory_relic_")&&String("PEERK AUDIO").containsIgnoreCase(query))))shown.add(i);}
 const bool byVendor=app.browserSection.getSelectedId()==5;
 std::stable_sort(shown.begin(),shown.end(),[byVendor](const Item& a,const Item& b){
     if(byVendor){auto cmp=pluginCompany(a).compareIgnoreCase(pluginCompany(b));if(cmp!=0)return cmp<0;}
     return a.name.compareNatural(b.name)<0;
 });
 list.updateContent();list.repaint();rebuildFolders();}
void Browser::paintListBoxItem(int row,Graphics& g,int w,int h,bool s){if(!isPositiveAndBelow(row,shown.size()))return;if(s)g.fillAll(palette::line);g.setColour(shown[row].synth?palette::accent:palette::dim);g.setFont(10);g.drawText(shown[row].type.startsWith("file:")?shown[row].asset.getFileExtension().substring(1).toUpperCase().substring(0,3):shown[row].type=="vst"?"V3":shown[row].synth?"IN":"FX",8,0,24,h,Justification::centredLeft);g.setColour(palette::text);g.setFont(12);g.drawText(shown[row].name,39,0,w-43,h,Justification::centredLeft);}
void Main::stemFileMenu(File file){PopupMenu menu;menu.addItem(1,voiceEnglish()?"Extract vocals":"Extraer vocal");menu.addItem(2,voiceEnglish()?"Separate stems":"Separar stems");auto n=pvlseui::showMenu(menu);if(n)openStems(file,nullptr,nullptr,0,n==1);}
void Browser::returnKeyPressed(int i){if(isPositiveAndBelow(i,shown.size())){const auto item=shown[i];app.addDevice(item);}}void Browser::listBoxItemDoubleClicked(int i,const MouseEvent&){returnKeyPressed(i);}
Params::Params(te::Plugin::Ptr p,bool graphics,int limit):plugin(p),graphical(graphics),maxControls(limit){
 for(Component* c:std::initializer_list<Component*>{&previous,&next,&page})addChildComponent(c);
 previous.onClick=[this]{showPage(first-pageSize);};next.onClick=[this]{showPage(first+pageSize);};
 showPage(0);startTimerHz(15);
}
void Params::showPage(int offset){
 sliders.clear();labels.clear();const int total=knownTotal=plugin->getNumAutomatableParameters();
 first=paged()?jlimit(0,((total-1)/pageSize)*pageSize,offset):0;
 const int limit=paged()?jmin(first+pageSize,total):maxControls?jmin(total,maxControls):total;
 for(auto* c:std::initializer_list<Component*>{&previous,&next,&page})c->setVisible(paged());
 previous.setEnabled(first>0);next.setEnabled(limit<total);
 page.setText(String(first+1)+String::fromUTF8("–")+String(limit)+" / "+String(total),dontSendNotification);
 int n=0;for(int i=first;i<limit;++i){auto par=plugin->getAutomatableParameter(i);auto* l=labels.add(new Label);l->setText(par->getParameterName(),dontSendNotification);addAndMakeVisible(l);auto* s=sliders.add(new Slider(graphical?Slider::RotaryHorizontalVerticalDrag:Slider::LinearHorizontal,graphical?Slider::TextBoxBelow:Slider::TextBoxRight));auto r=par->valueRange;s->setNormalisableRange(juce::NormalisableRange<double>(double(r.start),double(r.end),[r](double,double,double t){return double(r.convertFrom0to1(float(t)));},[r](double,double,double value){return double(r.convertTo0to1(float(value)));},[r](double,double,double value){return double(r.snapToLegalValue(float(value)));}));s->textFromValueFunction=[par](double v){return par->valueToString((float)v);};s->valueFromTextFunction=[par](const String& text){return par->stringToValue(text);};s->setValue(par->getCurrentValue(),dontSendNotification);s->updateText();auto initial=std::make_shared<float>(par->getCurrentValue());s->onDragStart=[this,par,initial]{*initial=par->getCurrentValue();if(onParam)onParam(par);plugin->edit.getUndoManager().beginNewTransaction();par->parameterChangeGestureBegin();};s->onDragEnd=[this,par,initial]{par->parameterChangeGestureEnd();if(par->getCurrentValue()!=*initial)plugin->edit.getUndoManager().perform(new DeviceParameterAction(plugin->edit,{{par->getOwnerID(),par->paramID,*initial,par->getCurrentValue()}}));};s->onValueChange=[s,par]{par->setParameter((float)s->getValue(),sendNotification);};addAndMakeVisible(s);n++;}setSize(getWidth()>0?getWidth():(graphical?960:800),jmax(graphical?120:160,((n+(graphical?7:3))/(graphical?8:4))*(graphical?118:65)+10+(paged()?34:0)));resized();}
void Params::resized(){if(paged()){previous.setBounds(5,2,40,28);page.setBounds(50,2,160,28);next.setBounds(216,2,40,28);}int columns=graphical?8:4,height=graphical?118:65,w=getWidth()/columns;for(int i=0;i<sliders.size();i++){int x=(i%columns)*w,y=(i/columns)*height+(paged()?34:0);labels[i]->setBounds(x+5,y,w-10,22);labels[i]->setJustificationType(graphical?Justification::centred:Justification::centredLeft);sliders[i]->setBounds(x+10,y+24,w-20,graphical?88:35);}}

#include "SessionDeck.h"
#include "FLoops/FLoops.h"
#include "LivePiano.h"
void Main::frameMidi(te::MidiClip& c){if(livePiano&&!flLayout)livePiano->frame(c);else piano.fitClipWidth(c);}
Main::Main(){RackEngine::makeInstrument=[](const String& type)->std::unique_ptr<RackEngine::Instrument>{
   if(type=="PeerkKick")return std::make_unique<RackInstrument>(makeKick());
   if(type=="PeerkAcid")return std::make_unique<RackInstrument>(makeAcid());
   return {};
 };
 livePiano=std::make_unique<LivePiano>(*this);addChildComponent(*livePiano);
 pvfx::mapping::learn.status=[this](String s){setStatus(s);};
 pvfx::mapping::learn.resetTouches=[this]{pendingTouchedParameter.exchange(nullptr);};
 setLookAndFeel(&theme);piano.setLookAndFeel(&detailTheme);clipEditor.setLookAndFeel(&detailTheme);format.registerBasicFormats();auto& pm=engine.getPluginManager();pm.createBuiltInType<NativeRack>();mltools::install(pm);pm.createBuiltInType<EQ8>();pm.createBuiltInType<MidiTools>();pmidi::registerTypes(pm);pm.createBuiltInType<Saturator>();pm.createBuiltInType<PeakLimiter>();pm.createBuiltInType<Utility>();pm.createBuiltInType<Loudness>();pvfx::registerTypes(pm);pm.createBuiltInType<KickInstrument>();pm.createBuiltInType<BuilderInstrument>();pm.createBuiltInType<AcidInstrument>();registerCatalog(pm);factoryDevices::registerTypes(pm);pm.setUsesSeparateProcessForScanning(true);discovery=std::make_unique<Discovery>(pm.knownPluginList,File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE"));engine.getDeviceManager().initialise(2,2);playbackWatchdog=std::make_unique<PlaybackWatchdog>(engine.getDeviceManager());preview=std::make_unique<PreviewAudio>(engine.getDeviceManager().deviceManager);
 for(auto* c:std::initializer_list<Component*>{&timeline,&clipEditor,&navigator,&piano,&browser.tree,&browser.search,&devices,&chain,&play,&stop,&record,&loop,&click,&fileButton,&importButton,&audioButton,&scanButton,&addAudio,&addMidi,&viewButton,&pluginOpen,&parameterView,&removeFx,&bypassFx,&midiTools,&tempo,&tempoLabel,&posLabel,&volume,&pan})addAndMakeVisible(c);
 setWantsKeyboardFocus(true);addKeyListener(this);for(auto* b:std::initializer_list<TextButton*>{&play,&stop,&record,&loop,&click,&fileButton,&importButton,&audioButton,&scanButton,&addAudio,&addMidi,&viewButton,&pluginOpen,&parameterView,&removeFx,&bypassFx,&midiTools})b->setWantsKeyboardFocus(false);
 for(auto* fader:{&volume,&pan})fader->onDragStart=[this]{transaction();};tempo.setRange(20,300,.01);tempo.setSliderStyle(Slider::LinearBar);tempo.setTextBoxStyle(Slider::TextBoxLeft,false,78,28);tempo.setValue(140);tempo.onValueChange=[this]{if(edit&&!syncing){transaction();edit->tempoSequence.getTempo(0)->setBpm(tempo.getValue());timeline.repaint();}};tempoLabel.setText("BPM",dontSendNotification);tempoLabel.setFont(Font(10));volume.setRange(-60,6,.1);volume.setTextBoxStyle(Slider::TextBoxRight,false,58,24);pan.setRange(-1,1,.01);pan.setTextBoxStyle(Slider::TextBoxRight,false,55,24);volume.onValueChange=[this]{if(edit&&!syncing){channelVolume()->setVolumeDb((float)volume.getValue());}};pan.onValueChange=[this]{if(edit&&!syncing){channelVolume()->setPan((float)pan.getValue());}};
 play.setTriggeredOnMouseDown(true);
 play.onClick=[this]{togglePlay();};stop.onClick=[this]{edit->getTransport().stop(false,false);};record.onClick=[this]{toggleRecord();};loop.onClick=[this]{auto& t=edit->getTransport();t.looping=!t.looping;timeline.repaint();};click.onClick=[this]{edit->clickTrackEnabled=!edit->clickTrackEnabled;};fileButton.onClick=[this]{fileMenu();};importButton.onClick=[this]{chooseImport();};audioButton.onClick=[this]{audioSettings();};scanButton.onClick=[this]{scan();};addAudio.onClick=[this]{addTrack(false);};addMidi.onClick=[this]{addTrack(true);};viewButton.onClick=[this]{if(showConsole){showConsole=false;}else if(visibleDetailHeight()>0)detailMidi=!detailMidi;reopenDetail();resized();saveUI();};pluginOpen.onClick=[this]{openDevice();};midiTools.onClick=[this]{showMidiTools();};parameterView.setClickingTogglesState(true);parameterView.onClick=[this]{showDeviceParameters=parameterView.getToggleState();refreshDevicePanel();};chain.onChange=[this]{showDeviceParameters=false;refreshDevicePanel();};removeFx.onClick=[this]{removeDevice(chain.getSelectedItemIndex());};bypassFx.onClick=[this]{int n=chain.getSelectedItemIndex();if(edit&&isPositiveAndBelow(n,currentPlugins().size())){auto p=currentPlugins()[n];if(p->canBeDisabled()){transaction();if(bool(p->state["recoveryParked"])){backupEdit(true);p->state.removeProperty("recoveryParked",nullptr);p->setEnabled(true);p->setProcessingEnabled(true);}else p->setEnabled(!p->isEnabled());bypassFx.setToggleState(p->isEnabled(),dontSendNotification);pluginStrip.repaint();if(deviceRow)deviceRow->repaint();}}};
 const auto logo = ImageCache::getFromMemory(PvlseBrand::PVLSE_Logo_png, PvlseBrand::PVLSE_Logo_pngSize);
 brandLink.setImages(false, true, true, logo, 1.f, Colours::transparentBlack,
                     {}, 1.f, Colours::transparentBlack, {}, .82f, Colours::transparentBlack);
 brandLink.setTitle("PVLSE · Instagram @peerk_pvlse");
 brandLink.setTooltip("Instagram · @peerk_pvlse   /   Alt + clic: partículas");
 brandLink.setMouseCursor(MouseCursor::PointingHandCursor);
 brandLink.setMouseClickGrabsKeyboardFocus(false);
 brandLink.onClick=[this] { if(ModifierKeys::getCurrentModifiers().isAltDown()){Orbit104::toggle();brandLink.setTooltip(Orbit104::enabled()?"Partículas ON / Alt + clic":"Partículas OFF / Alt + clic");return;} URL("https://www.instagram.com/peerk_pvlse/").launchInDefaultBrowser(); };
 addAndMakeVisible(ambient104);addAndMakeVisible(brandLink);
 navigator.setWantsKeyboardFocus(true);
 mixConsole=std::make_unique<MixConsole>(*this);addAndMakeVisible(*mixConsole);addAndMakeVisible(mixToggle);mixToggle.setWantsKeyboardFocus(false);mixToggle.onClick=[this]{toggleConsole();};rightLibrary=std::make_unique<LibraryPanel>(*this);mixer=std::make_unique<ChannelMixer>(*this);timeline.addAndMakeVisible(*mixer);
 for(auto* c:std::initializer_list<Component*>{rightLibrary.get(),&browserSection,&gridButton,&rightButton,&busButton,&pluginStrip,&leftGrip,&rightGrip,&detailGrip,&horizontalScroll,&verticalScroll})addAndMakeVisible(c);
 horizontalScroll.addListener(this);verticalScroll.addListener(this);horizontalScroll.setAutoHide(false);verticalScroll.setAutoHide(false);
 browserSection.addItemList({"Favoritos","Instrumentos","Efectos de audio","Efectos MIDI","VST3 externos"},1);browserSection.setSelectedId(2,dontSendNotification);addAndMakeVisible(categoryRail);addAndMakeVisible(categoryGrip);categoryRail.updateContent();categoryRail.selectRow(1);browserSection.onChange=[this]{categoryRail.selectRow(browserSection.getSelectedItemIndex());browser.refresh();};gridButton.onClick=[this]{gridMenu(focus==notes);};rightButton.onClick=[this]{showRightLibrary=!showRightLibrary;resized();saveUI();};busButton.onClick=[this]{PopupMenu m;m.addItem(1,"Crear bus");m.addItem(2,"Agrupar seleccion   Ctrl+G");m.addItem(3,"Crear retorno   Ctrl+Alt+T");auto n=pvlseui::showMenu(m);if(n==1)createBus(false);if(n==2)createBus(true);if(n==3)createReturn();};
 for(auto* keyTarget:std::initializer_list<Component*>{&browser.search,&browser.tree,&rightLibrary->tree})keyTarget->addKeyListener(this);
 deck=std::make_unique<SessionDeck>(*this);addAndMakeVisible(*deck);fl=std::make_unique<FLoops>(*this);addChildComponent(*fl);setupVoice();newProject(true);restoreUI();updateVoiceButton();discovery->onLibraryFolders=[this](const Array<File>& folders){if(rightLibrary)rightLibrary->mergePins(folders);};if(rightLibrary)rightLibrary->mergePins(discovery->snapshot({},0).folders);browser.refresh();setSize(1600,1000);startTimerHz(30);}
Main::~Main(){pvfx::mapping::learn.cancel();pvfx::mapping::learn.status={};pvfx::mapping::learn.resetTouches={};fl.reset();deck.reset();stemWindow.reset();voiceInput.stop();releaseVoiceCapture();voiceGuideWindow.reset();masteringCheck.cancel();undoHistoryPanel.reset();sampleLoads.cancelAll();playbackWatchdog.reset();preview.reset();clipEditor.refresh(nullptr);Logger::writeToLog("MAIN CLOSE");stopTimer();saveUI();rightLibrary.reset();discovery.reset();engine.getPluginManager().scanCompletedCallback={};windows.clear();clearDevicePanel();resetSelection();Logger::writeToLog("EDIT CLOSE");pendingExternalWindows.clear();meters.clear();masterMeter.attach(nullptr);if(edit){edit->getParameterChangeHandler().removeListener(*this);edit->getTransport().removeListener(this);}pendingTouchedParameter.store(nullptr);takeThumbs.clear();activeTakeKey={};takeDragging=false;edit.reset();Logger::writeToLog("EDIT CLOSED");piano.setLookAndFeel(nullptr);clipEditor.setLookAndFeel(nullptr);setLookAndFeel(nullptr);}
void Main::configureInputs(){auto& dm=engine.getDeviceManager();for(auto& m:dm.getMidiInDevices()){m->mergeRecordings=bool(edit->state.getProperty("pvlseOverdub",true));m->replaceExistingClips=false;m->setEnabled(true);m->setMonitorMode(te::InputDevice::MonitorMode::automatic);}for(int i=0;i<dm.getNumWaveInDevices();i++){auto* d=dm.getWaveInDevice(i);d->setMergeMode(d->getMergeModes()[0]);d->setEnabled(true);d->setMonitorMode(te::InputDevice::MonitorMode::automatic);}edit->getTransport().ensureContextAllocated();edit->getTransport().addListener(this);edit->getParameterChangeHandler().addListener(*this);}
void Main::newProject(bool demo,bool defaultReturns){pvfx::mapping::learn.cancel();automation=false;focus=arrangement;stemWindow.reset();returnScroll=0;sendPage=0;if(recovery)recovery->observe({});recoveredSession=false;masteringCheck.cancel();undoHistoryPanel.reset();sampleLoads.cancelAll();heightBeforeFit.clear();widthBeforeFit=-1;piano.resetNavigation();Logger::writeToLog("NEW PROJECT");if(preview)preview->stop();pendingExternalWindows.clear();meters.clear();masterMeter.attach(nullptr);masterMeter.reset();masterSelected=false;selectedTracks.clear();releaseHeldNotes();windows.clear();resetSelection();foldedDevices.clear();thumbs.clear();if(edit){edit->getParameterChangeHandler().removeListener(*this);edit->getTransport().removeListener(this);}pendingTouchedParameter.store(nullptr);takeThumbs.clear();activeTakeKey={};takeDragging=false;edit.reset();auto dir=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/Projects");dir.createDirectory();project=dir.getNonexistentChildFile("Sin_titulo",".pvlse",true);edit=te::createEmptyEdit(engine,project);for(auto* existing:tracksList())edit->deleteTrack(existing);edit->tempoSequence.getTempo(0)->setBpm(140);tempo.setValue(bpm(),dontSendNotification);status.clear();edit->playInStopEnabled=true;everSaved=false;selectionIsRange=false;loopFocused=false;zoomHistory.clear();timeClipboard={};trackIndex=0;leftBeat=0;trackScroll=0;verticalOffset=0;marker=0;selA=0;selB=16;
 if(demo){addTrack(true);track()->setName("01  PEERK KICK");track()->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(KickInstrument::xmlTypeName,{}),0,nullptr);createMidi(0,16);auto* m=midiClip();for(int i=0;i<16;i++)m->getSequence().addNote(36,BP(i),BD(.20),110,0,&edit->getUndoManager());addTrack(true);track()->setName("02  PEERK ACID");track()->pluginList.insertPlugin(edit->getPluginCache().createNewPlugin(AcidInstrument::xmlTypeName,{}),0,nullptr);createMidi(0,16);for(int i=0;i<16;i+=2)midiClip()->getSequence().addNote(36+(i%6==0?7:0),BP(i),BD(.5),100,0,&edit->getUndoManager());addTrack(false);track()->setName("03  AUDIO");addTrack(false);track()->setName("04  AUDIO");}else{addTrack(false);addTrack(true);}if(defaultReturns)installDefaultReturns();trackScroll=0;verticalOffset=0;piano.viewStart=0;piano.viewBeats=16;configureInputs();deck->attach();if(fl)fl->attach();edit->getTransport().setLoopRange({TP(0),TP(seconds(16))});selectTrack(0);selected.clear();if(track()&&track()->getClips().size())selectClip(track()->getClips()[0]);edit->getUndoManager().clearUndoHistory();refreshChain();resized();newBackupSeries();}
bool Main::confirmDiscard(){if(deck&&edit){deck->stopTakes();if(deck->capture)deck->finishCapture();}if(!edit||!edit->hasChangedSinceSaved())return true;int r=AlertWindow::showYesNoCancelBox(AlertWindow::QuestionIcon,"Proyecto modificado","Guardar los cambios antes de continuar?","Guardar","Descartar","Cancelar",this);return r==1?save():r==2;}
bool Main::requestClose(){if(!confirmDiscard())return false;if(recovery)recovery->clean();return true;}
void Main::load(File f,ValueTree restored){pvfx::mapping::learn.cancel();automation=false;focus=arrangement;stemWindow.reset();if(recovery)recovery->observe({});recoveredSession=false;masteringCheck.cancel();undoHistoryPanel.reset();sampleLoads.cancelAll();heightBeforeFit.clear();widthBeforeFit=-1;piano.resetNavigation();Logger::writeToLog("OPEN PROJECT");if(preview)preview->stop();pendingExternalWindows.clear();meters.clear();masterMeter.attach(nullptr);masterMeter.reset();masterSelected=false;selectedTracks.clear();releaseHeldNotes();windows.clear();resetSelection();foldedDevices.clear();thumbs.clear();if(edit){edit->getParameterChangeHandler().removeListener(*this);edit->getTransport().removeListener(this);}pendingTouchedParameter.store(nullptr);takeThumbs.clear();activeTakeKey={};takeDragging=false;edit.reset();project=f;
 if(restored.isValid()){
    auto id=te::ProjectItemID::fromProperty(restored,te::IDs::projectID);if(!id.isValid())id=te::ProjectItemID::createNewID(0);
    edit=te::Edit::createEdit(te::Edit::Options{engine,restored,id,te::Edit::forEditing,nullptr,te::Edit::getDefaultNumUndoLevels(),[f]{return f;},{}});
 }else edit=te::loadEditFromFile(engine,f);
 if(!edit){newProject();setStatus("Error al abrir "+f.getFileName());return;}everSaved=true;trackIndex=0;trackScroll=0;verticalOffset=0;marker=0;leftBeat=0;configureInputs();deck->attach();if(fl)fl->attach();resized();refreshChain();syncing=true;tempo.setValue(bpm(),dontSendNotification);syncing=false;fit();setStatus("Proyecto abierto: "+f.getFileName());newBackupSeries();}
void Main::open(){if(!confirmDiscard())return;FileChooser fc("Abrir proyecto",project.getParentDirectory(),"*.pvlse;*.tracktionedit");if(fc.browseForFileToOpen())load(fc.getResult());}
#include "CollectProject.cpp.h"
void Main::newPortableRack(bool instrument){
 XmlElement doc("PVLSERack");doc.setAttribute("version",1);doc.setAttribute("kind",instrument?"InstrumentGroupDevice":"AudioEffectGroupDevice");doc.setAttribute("name","Rack");
 auto* ms=doc.createNewChildElement("Macros");for(int i=1;i<=16;++i){auto* m=ms->createNewChildElement("Macro");m->setAttribute("slot",i);m->setAttribute("name","Macro "+String(i));m->setAttribute("value",0);}
 doc.createNewChildElement("Variations");doc.createNewChildElement("Chain")->setAttribute("name","Cadena 1");
 if(instrument||!track()||masterSelected)addTrack(instrument);
 if(track()&&isFrozen(track())){setStatus("Descongela la pista antes de insertar un rack");return;}
 installRack(doc.toString(),File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Rack.pvlserack"),trackIndex);
}
void Main::fileMenu(){PopupMenu m;PopupMenu view;PopupMenu racks;
 racks.addItem(22,voiceEnglish()?"Instrument rack":"Rack de instrumentos");racks.addItem(23,voiceEnglish()?"Audio effect rack":"Rack de efectos");m.addSubMenu(voiceEnglish()?"New rack":"Nuevo rack",racks);
 Array<File> rackFiles;PopupMenu banks;
 auto folders=pvlseRack::bankDirectory().findChildFiles(File::findDirectories,false);folders.sort();
 for(const auto& folder:folders){PopupMenu menu;auto files=folder.findChildFiles(File::findFiles,true,"*.pvlserack");files.sort();
     for(const auto& file:files){rackFiles.add(file);menu.addItem(1000+rackFiles.size(),file.getFileNameWithoutExtension());}
     if(menu.getNumItems())banks.addSubMenu(folder.getFileName(),menu);}
 if(banks.getNumItems())m.addSubMenu("Racks",banks);
 view.addItem(21,voiceEnglish()?"Mixer":"Mezclador",true,showConsole);m.addSubMenu(voiceEnglish()?"View":"Ver",view);
 m.addItem(20,voiceEnglish()?"Create or regenerate linked print":"Crear o regenerar impresión vinculada",track()!=nullptr&&!masterSelected);
 m.addItem(19,voiceEnglish()?"Groove relationships...":"Relaciones de groove...");
 m.addItem(18,voiceEnglish()?"Controlled mix test...":"Prueba de mezcla A/A/B...");
 m.addItem(16,voiceEnglish()?"Local versions...":"Versiones locales...");
 m.addItem(17,voiceEnglish()?"Replace sample keeping impact...":"Sustituir sample conservando el impacto...",selected.size()==1&&audioClip()!=nullptr);m.addItem(15,voiceEnglish()?"Audio performance...":"Rendimiento de audio...");m.addItem(14,"Historial de deshacer   Ctrl+Alt+Z",true,undoHistoryPanel&&undoHistoryPanel->isVisible());m.addItem(13,"Exportar clip MIDI...   Ctrl+Shift+E",selected.size()==1 && midiClip()!=nullptr);m.addItem(12,"Abrir registros de diagnostico...");m.addItem(11,"Grabacion: punch, pre/post-roll y overdub...");m.addItem(8,"Revisar archivos del proyecto...");m.addItem(9,"Localizadores y selecciones...");m.addItem(10,"Editar tiempo en todas las pistas...");m.addSeparator();m.addItem(1,"Nuevo   Ctrl+N");m.addItem(2,"Abrir   Ctrl+O");m.addItem(3,"Recopilar todo y guardar   Ctrl+S");m.addItem(4,"Recopilar todo y guardar como   Ctrl+Shift+S");m.addItem(5,String::fromUTF8("Exportar audio…   Ctrl+Shift+R"));m.addItem(7,"Recuperar autoguardado");int r=pvlseui::showMenu(m);if(isPositiveAndBelow(r-1001,rackFiles.size())){auto file=rackFiles[r-1001];if(masterSelected||!track()||track()->state.hasProperty("pvlseReturn"))addTrack(true);importRack(file,trackIndex);return;}if(r==22||r==23)newPortableRack(r==22);if(r==21)toggleConsole();if(r==20)linkedPrintAction();if(r==19)relativeGrooveMenu();if(r==18)controlledMixTest();if(r==16)localVersionMenu();if(r==17)replaceKeepingImpact();if(r==15)showAudioPerformance();if(r==14)toggleUndoHistory();if(r==13)exportSelectedMidi();if(r==12){auto folder=sessionDiagnostics::directory();folder.createDirectory();folder.revealToUser();}if(r==11)recordSettings();if(r==8)showMediaHealth();if(r==9)locatorMenu();if(r==10)timeMenu();if(r==1&&confirmDiscard())newProject();if(r==2)open();if(r==3)save();if(r==4)save(true);if(r==5)exportAudio();if(r==7){auto snap=recovery?recovery->latest():ValueTree{};if(snap.isValid()){if(confirmDiscard()){restoreSnapshot(snap,false);newBackupSeries();}return;}auto f=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/recovery.pvlse");if(f.existsAsFile()&&confirmDiscard())load(f);}}
void Main::addTrack(bool midi){transaction("Crear pista");auto created=edit->insertNewAudioTrack(lastRegularTrack(),nullptr);if(!created)return;created->setName(midi?"MIDI":"Audio");created->state.setProperty("pvlseMidi",midi,&edit->getUndoManager());int sameType=0;for(auto* t:tracksList())if(t!=created.get()&&!t->state.hasProperty("pvlseReturn")&&!bool(t->state["pvlseBus"])&&bool(t->state["pvlseMidi"])==midi)++sameType;
 created->setColour(palette::trackColour(midi,sameType));selected.clear();selectedTracks.clear();selectedTracks.add(created->itemID);selectTrack(tracksList().indexOf(created.get()));focus=tracks;auto visible=visibleTracks();int row=visible.indexOf(trackIndex);int capacity=jmax(1,(trackAreaBottom()-barRulerHeight)/rowHeight);if(timeline.getHeight()>150&&row>=trackScroll+capacity)trackScroll=jmax(0,row-capacity+1);}
void Main::selectTrack(int n){sessionDiagnostics::Action uiAction{"select track"};bool changed=masterSelected||trackIndex!=jlimit(0,jmax(0,tracksList().size()-1),n);if(changed){piano.stopAudition();autoParam=nullptr;autoPoint=-1;}masterSelected=false;trackIndex=jlimit(0,jmax(0,tracksList().size()-1),n);syncing=true;if(track()){volume.setValue(track()->getVolumePlugin()->getVolumeDb(),dontSendNotification);pan.setValue(track()->getVolumePlugin()->getPan(),dontSendNotification);}syncing=false;selectedTracks.clear();if(track())selectedTracks.add(track()->itemID);if(track()&&track()->state.hasProperty("pvlseReturn"))revealReturn(trackIndex);if(changed||chain.getNumItems()!=currentPlugins().size())refreshChain();if(mixer)mixer->refresh();timeline.repaint();}
void Main::selectClip(te::Clip* clip,bool multi){
 sessionDiagnostics::Action uiAction{"select clip"};
 auto previousID=midiClip()?midiClip()->itemID:te::EditItemID();
 selectionIsRange=false;
 if(!multi)selected.clear();
 if(clip){
     if(multi&&selected.contains(clip))selected.removeFirstMatchingValue(clip);
     else selected.addIfNotAlreadyThere(clip);
 }
 auto* current=midiClip();
 const bool changed=previousID!=(current?current->itemID:te::EditItemID());
 if(!multi||changed){piano.stopAudition();piano.selection.clear();piano.active=nullptr;}
 if(changed){if(livePiano){livePiano->tab=0;livePiano->loopDrag=0;livePiano->editing=false;livePiano->target={};livePiano->scroll=0;livePiano->repaint();piano.resized();}piano.resetNavigation();piano.layerReferenceClip={};}
 if(!selected.isEmpty()){
     auto* owner=dynamic_cast<te::AudioTrack*>(selected[0]->getTrack());
     const auto index=tracksList().indexOf(owner);
     if(index>=0&&(masterSelected||index!=trackIndex))selectTrack(index);
 }
 if(current&&multi){
     const auto range=piano.layerRange();
     if(!range.isEmpty()){
         piano.viewStart=range.getStart();piano.viewBeats=jmax(Piano::minimumWidth,range.getLength());
     }
 }
 if(detailMidi&&showDetail)refreshEditing();else navigator.repaint();piano.repaint();timeline.repaint();
}
void Main::refreshChain(int selectedDevice){pluginStrip.cancelDrag();showDeviceParameters=false;chain.clear(dontSendNotification);if(edit){int n=1;for(auto p:currentPlugins())chain.addItem(p->getName(),n++);auto order=deviceOrder();chain.setSelectedItemIndex(order.contains(selectedDevice)?selectedDevice:order.isEmpty()?-1:order.getFirst(),dontSendNotification);refreshDevicePanel();}pluginStrip.offset=0;pluginStrip.repaint();resized();}
void Main::addDevice(const Browser::Item& item,bool dropped){
#if JUCE_WINDOWS
 if(item.type==voxSpan::type){
    if(!edit || (!masterSelected && !track())){setStatus("Selecciona una pista o el Master para SPAN");return;}
    if(!masterSelected&&isFrozen(track())){setStatus("Descongela la pista antes de insertar SPAN");return;}
    if(voxSpan::registry().resolve(engine.getPluginManager().knownPluginList)==File()){
        const bool master=masterSelected;
        const auto target=master?edit->getMasterTrack()->itemID:track()->itemID;
        voxSpan::offerInstaller([safe=Component::SafePointer<Main>(this),master,target,item,dropped]{
            if(!safe||!safe->edit)return;
            if(safe->masterSelected!=master || (master?safe->edit->getMasterTrack()->itemID!=target:
               !safe->track()||safe->track()->itemID!=target)){
                safe->setStatus("Ha cambiado el destino. Vuelve a insertar SPAN.");return;
            }
            safe->addDevice(item,dropped);
        });
        return;
    }
    backupEdit(true);
 }
#endif
 if(item.type!=te::ExternalPlugin::xmlTypeName || !MasteringLoadCheck::applies(item.description)){insertDevice(item,dropped);return;}
 if(masteringCheck.running()){setStatus(juce::String::fromUTF8("Hay una comprobación de T-RackS en curso"));return;}
 const bool master=masterSelected;
 if(!master&&!track()){setStatus("Selecciona una pista antes de insertar el efecto");return;}
 const auto destination=master?edit->getMasterTrack()->itemID:track()->itemID;
 auto& dm=engine.getDeviceManager();auto rate=dm.getSampleRate();auto block=dm.getBlockSize();
 setStatus("Comprobando "+item.name+juce::String::fromUTF8(" antes de insertarlo…"));
 Logger::writeToLog("VST3 PREFLIGHT "+item.name+" / "+item.description.fileOrIdentifier+" / "+String(rate)+" Hz / "+String(block));
 masteringCheck.start(item.description,rate>0?rate:44100.,block>0?block:512,
   [safe=Component::SafePointer<Main>(this),item,master,destination,dropped](bool ok,String error){
    if(!safe||!safe->edit)return;
    if(!ok){Logger::writeToLog("VST3 PREFLIGHT FAILED "+item.name+" / "+error);safe->setStatus(item.name+juce::String::fromUTF8(" · ")+error);return;}
    if(safe->masterSelected!=master || (master?safe->edit->getMasterTrack()->itemID!=destination:
       !safe->track()||safe->track()->itemID!=destination)){safe->setStatus(juce::String::fromUTF8("Inserción cancelada al cambiar de canal"));return;}
    Logger::writeToLog("VST3 PREFLIGHT OK "+item.name);safe->insertDevice(item,dropped);
   });
}
void Main::insertDevice(const Browser::Item& item,bool dropped){if(item.type==te::ExternalPlugin::xmlTypeName)backupEdit(true);sessionDiagnostics::Action uiAction{"add device"};ScopedValueSetter<bool> mutationGuard(updatingUI,true);Logger::writeToLog("ADD DEVICE ["+String(masterSelected?"MASTER":"TRACK")+"] "+item.name+" / "+item.type);if(!masterSelected&&isFrozen(track())){setStatus("Descongela la pista antes de insertar dispositivos");return;}if(item.type.startsWith("file:")){auto kind=item.type.substring(5);if(kind=="rack"||kind=="device")importRack(item.asset,trackIndex,dropped);else if(kind=="audio"||kind=="midi")dropFilesNew({item.asset.getFullPathName()},marker);else setStatus("Formato catalogado sin importador: "+item.asset.getFileExtension());return;}if((masterSelected||(track()&&track()->state.hasProperty("pvlseReturn")))&&(item.synth||midiKind(item.type))){setStatus("Carga el instrumento o efecto MIDI en una pista MIDI.");return;}if(!masterSelected&&!track())addTrack(item.synth||midiKind(item.type));
 if(!masterSelected&&track()&&midiKind(item.type)&&!bool(track()->state["pvlseMidi"])){
    bool instrument=false;for(auto* p:track()->pluginList)instrument|=p->isSynth();
    if(!instrument&&!track()->getClips().isEmpty())addTrack(true);
    track()->state.setProperty("pvlseMidi",true,&edit->getUndoManager());
 }
 if(!item.synth)transaction();
 auto plugin=edit->getPluginCache().createNewPlugin(item.type,item.description);if(!plugin){setStatus("No se pudo cargar "+item.name);return;}if(item.patch>=0)if(auto* fx=dynamic_cast<pmidi::Device*>(plugin.get()))fx->patch(item.patch);
 if(auto* ins=dynamic_cast<te::InsertPlugin*>(plugin.get())){ins->name="External Audio Effect";ins->setEnabled(false);}if(item.type==te::ExternalPlugin::xmlTypeName && MasteringLoadCheck::applies(item.description))plugin->state.setProperty("pvlseSeparateEditor",true,nullptr);
 int index=-1;
 if(item.synth){
    index=placeInstrument(plugin,dropped);
    if(index<0)return;
 }else{
    auto& list=currentPlugins();index=list.size();
    if(!masterSelected){
        if(midiKind(item.type)){
            index=0;
            while(index<list.size()&&midiPlugin(list[index]))++index;
        }else for(int i=0;i<list.size();i++)
            if(dynamic_cast<te::VolumeAndPanPlugin*>(list[i])||dynamic_cast<te::AuxSendPlugin*>(list[i])){index=i;break;}
    }
    list.insertPlugin(plugin,index,nullptr);
 }
 Logger::writeToLog("DEVICE INSERTED");
 detailMidi=false;showConsole=false;reopenDetail();if(!flLayout&&detailHeight<130)detailHeight=246;refreshChain(index);
 if(item.type==voxSpan::type||item.type.startsWith("pvlse_factory_relic_")||item.type.startsWith("pvlse_factory_mw_"))requestExternalWindow(plugin);
 Logger::writeToLog("DEVICE EDITOR READY");setStatus(juce::String::fromUTF8("Añadido a ")+String(masterSelected?"Master":track()->getName())+": "+item.name);}

void Main::createMidi(double a,double b){if(!clipsEditable())return;if(track()&&bool(track()->state["pvlseGroupBus"])){setStatus("Crea el clip en una pista MIDI del grupo");return;}if(!track())addTrack(true);transaction("Crear clip MIDI");auto c=track()->insertMIDIClip("MIDI",{TP(seconds(a)),TP(seconds(jmax(a+quantum(),b)))},nullptr);if(c)arrangementClips::overwrite({c.get()});selectClip(c.get());detailMidi=true;resized();}
void Main::chooseImport(){FileChooser chooser("Importar en pistas nuevas",File::getSpecialLocation(File::userDocumentsDirectory),"*.pvlserack;*.adg;*.adv;*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.mid;*.midi");if(chooser.browseForMultipleFilesToOpen()){StringArray paths;for(auto& file:chooser.getResults())paths.add(file.getFullPathName());dropFilesNew(paths,marker);}}
void Main::importFiles(const StringArray& paths,int target,double position){transaction("Importar archivos");double beat=importBeat(position);for(auto path:paths){File source(path);if(source.hasFileExtension("pvlserack;adg;adv")){importRack(source,target++);continue;}if(!source.existsAsFile())continue;edit->ensureNumberOfAudioTracks(target+1);auto* destination=tracksList()[target++];if(isFrozen(destination)){setStatus("Descongela la pista antes de importar audio");continue;}auto media=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");media.createDirectory();auto copy=media.getNonexistentChildFile(source.getFileNameWithoutExtension(),source.getFileExtension(),false);if(!source.copyFileTo(copy)){setStatus("No se pudo recoger "+source.getFileName());continue;}if(source.hasFileExtension("mid;midi")){FileInputStream in(copy);MidiFile file;if(!file.readFrom(in))continue;int timeFormat=file.getTimeFormat();bool ticks=timeFormat>0;if(!ticks)file.convertTimestampTicksToSeconds();bool first=true;for(int sequence=0;sequence<file.getNumTracks();sequence++){auto* original=file.getTrack(sequence);for(int channel=1;channel<=16;channel++){MidiMessageSequence extracted;original->extractMidiChannelMessages(channel,extracted,true);bool hasNotes=false;for(int event=0;event<extracted.getNumEvents();event++)hasNotes|=extracted.getEventPointer(event)->message.isNoteOn();if(!hasNotes)continue;if(!first){auto added=edit->insertNewAudioTrack(lastRegularTrack(),nullptr);destination=added.get();destination->setName(source.getFileNameWithoutExtension()+" / MIDI "+String(channel));}first=false;destination->state.setProperty("pvlseMidi",true,&edit->getUndoManager());double end=0;for(int event=0;event<extracted.getNumEvents();event++){auto& message=extracted.getEventPointer(event)->message;double local=ticks?message.getTimeStamp()/timeFormat:beats(TP(message.getTimeStamp()));end=jmax(end,local);message.setTimeStamp(seconds(beat+local));}extracted.updateMatchedPairs();auto clip=destination->insertMIDIClip(source.getFileNameWithoutExtension(),{TP(seconds(beat)),TP(seconds(beat+jmax(4.,std::ceil(end/4)*4)))},nullptr);clip->setMidiChannel(te::MidiChannel(channel));clip->getSequence().importMidiSequence(extracted,edit.get(),TP(seconds(beat)),&edit->getUndoManager());arrangementClips::overwrite({raw(clip)});selectClip(raw(clip));}}}else{te::AudioFile audio(engine,copy);if(!audio.isValid()){setStatus("Formato de audio no compatible");continue;}sampletempo::Analysis analysis;
auto mediaFile=prepareSample(source,copy,60.*edit->tempoSequence.getBeatsPerSecondAt(TP(seconds(beat))),analysis,true);
auto clip=destination->insertWaveClip(source.getFileNameWithoutExtension(),mediaFile,{{TP(seconds(beat)),TP(seconds(beat)+(mediaFile==copy?audio.getLength():te::AudioFile(engine,mediaFile).getLength()))},TD(0)},false);
if(clip){clip->setAutoTempo(false);
if(analysis.bpm>0 && stretchClip(*clip,analysis.renderedBpm>0?analysis.renderedBpm:analysis.bpm)) {
    if(analysis.hits.size()>=3 && quantizeImport)clip->setTimeStretchMode(te::TimeStretcher::soundtouchPercussion);
    clip->state.setProperty("pvlseImportedTempo",analysis.bpm,&edit->getUndoManager());
    clip->state.setProperty("pvlseTempoMethod",analysis.method,&edit->getUndoManager());
    if(mediaFile!=copy)clip->state.setProperty("pvlseUnquantizedMedia",copy.getFileName(),&edit->getUndoManager());
}
arrangementClips::overwrite({raw(clip)});selectClip(raw(clip));}}}timeline.repaint();piano.repaint();}
void Main::togglePlay(bool resume){
    followPaused=false;
    piano.noteFollowPaused=false;
    sessionDiagnostics::Action uiAction{"transport"};
    if(playbackWatchdog){
        playbackWatchdog->heartbeat(true);
        playbackWatchdog->phase(PlaybackWatchdog::transport);
    }
    if(preview)preview->stopForTransport();
    auto& transport=edit->getTransport();
    if(transport.isPlaying()){
        transport.stop(false,false);
    }else{
        if(!resume)transport.setPosition(TP(seconds(marker)));
        transport.play(false);
    }
    if(playbackWatchdog){
        playbackWatchdog->heartbeat(transport.isPlaying());
        playbackWatchdog->phase(PlaybackWatchdog::idle);
    }
}
void Main::toggleRecord(){auto& t=edit->getTransport();if(t.isRecording()){t.stop(false,false);return;}if(edit->recordingPunchInOut){t.looping=false;auto range=t.getLoopRange();if(range.isEmpty()){range={TP(seconds(marker)),TP(seconds(marker+16))};t.setLoopRange(range);}if(!t.isPlaying())t.setPosition(TP(seconds(jmax(0.,beats(range.getStart())-int(edit->state.getProperty("pvlsePreRoll",0))))));}t.record(false);}
#include "TrackRecording.cpp.h"
#include "AudioPerformance.cpp.h"
#include "ImpactEdit.cpp.h"
#include "RelativeGroove.cpp.h"
#include "LocalVersions.cpp.h"
#include "MixTest.cpp.h"
void Main::audioSettings(){auto* c=new AudioDeviceSelectorComponent(engine.getDeviceManager().deviceManager,0,16,0,16,true,true,true,false);c->setSize(560,520);windows.add(new FloatWindow("Ajustes de audio / MIDI",c));}
void Main::managePlugins(){auto& p=engine.getPluginManager();auto dead=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/failed-plugins.txt");auto* c=new PluginListComponent(p.pluginFormatManager,p.knownPluginList,dead,nullptr,true);c->setSize(720,500);windows.add(new FloatWindow("Plugins VST3",c));p.scanCompletedCallback=[safe=Component::SafePointer<Main>(this)]{MessageManager::callAsync([safe]{if(safe)safe->browser.refresh();});};}
void Main::setLoop(){
 auto& t=edit->getTransport();double a=0,b=0;
 if(!loopFocused&&arrangementSelection(a,b)){
  const te::TimeRange next(TP(seconds(a)),TP(seconds(b)));
  const auto previous=t.getLoopRange();
  const bool same=std::abs((next.getStart()-previous.getStart()).inSeconds())<1.e-7
               && std::abs((next.getEnd()-previous.getEnd()).inSeconds())<1.e-7;
  const bool enable=!(t.looping&&same);
  t.setLoopRange(next);t.looping=enable;
 }else t.looping=!t.looping;
 timeline.repaint();navigator.repaint();
}
void Main::fit(){double len=beats(TP(edit->getLength().inSeconds()));pxBeat=jlimit(3.0,100.0,contentWidth()/jmax(32.0,len+4));leftBeat=0;timeline.repaint();}
void Main::rename(){if(masterSelected||!track()||(!selected.isEmpty()&&!clipsEditable()))return;AlertWindow a("Renombrar","",AlertWindow::NoIcon);a.addTextEditor("name",selected.isEmpty()?track()->getName():selected[0]->getName());a.addButton("Aceptar",1,KeyPress(KeyPress::returnKey));a.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(a.runModalLoop()==1){transaction("Renombrar");if(selected.isEmpty())track()->setName(a.getTextEditorContents("name"));else selected[0]->setName(a.getTextEditorContents("name"));timeline.repaint();}}
void Main::copy(){if(focus==arrangement&&selectionIsRange&&selB>selA){auto old=timeClipboard;if(editTime(2)){clipboard.clear();clipboardDevices=clipboardTracks=false;for(auto row:timeClipboard)if(row.hasType("ROW")){auto* t=te::findAudioTrackForID(*edit,te::EditItemID::fromString(row["track"].toString()));int index=tracksList().indexOf(t);if(index<rangeFirst||index>rangeLast)continue;for(auto item:row){auto state=item.getChild(0).createCopy();state.setProperty("pvlseClipboardTrack",index-rangeFirst,nullptr);state.setProperty("pvlseClipboardOrigin",seconds(selA),nullptr);state.setProperty("pvlseClipboardLength",selB-selA,nullptr);clipboard.add(state);}}}timeClipboard=old;return;}if(focus==device){copyDevice();return;}clipboardDevices=false;clipboardTracks=focus==tracks;if(clipboardTracks){trackClipboard.clear();edit->flushState();for(auto* t:withGroupChildren(selectedTrackObjects(),tracksList())){auto state=t->state.createCopy();state.setProperty("pvlseClipboardID",t->itemID.toString(),nullptr);state.setProperty("pvlseClipboardOutput",t->getOutput().getDestinationTrack()?t->getOutput().getDestinationTrack()->itemID.toString():String(),nullptr);trackClipboard.add(state);}return;}clipboard.clear();if(focus==notes&&midiClip()){
    const bool range = piano.timeRangeFocused && piano.rangeAnchor && piano.rangeClipID == midiClip()->itemID;
    for (auto v : piano.selection) {
        if (!midiClip()->getSequence().getNoteFor(v)) continue;
        auto state = v.createCopy();
        if (range) state.setProperty("pvlseNoteCopyOrigin", jmin(*piano.rangeAnchor,piano.insertBeat(*midiClip())),nullptr);
        clipboard.add(state);
    }
}else{int base=tracksList().size();for(auto c:selected)base=jmin(base,tracksList().indexOf(dynamic_cast<te::AudioTrack*>(c->getTrack())));for(auto c:selected){auto state=c->state.createCopy();state.setProperty("pvlseClipboardTrack",tracksList().indexOf(dynamic_cast<te::AudioTrack*>(c->getTrack()))-base,nullptr);clipboard.add(state);}}}
void Main::paste(){
 if(focus==notes&&(!midiClip()||clipboardTracks||clipboardDevices||clipboard.isEmpty()||!clipboard[0].hasType(te::IDs::NOTE)))return;
 if(!masterSelected&&!clipboardTracks&&isFrozen(track())){setStatus("Descongela la pista antes de pegar");return;}if(clipboardDevices){pasteDevice();return;}if(clipboardTracks){pasteTracks();return;}if(!track()||clipboard.isEmpty())return;
 if(clipboard[0].hasType(te::IDs::NOTE) && (focus!=notes||!midiClip()||!clipsEditable()))return;
 transaction("Pegar");if(focus==notes&&midiClip()){auto* clip=midiClip();
 if(!clipboard[0].hasType(te::IDs::NOTE))return;
 double first=std::numeric_limits<double>::max();for(auto state:clipboard)first=jmin(first,double(state[te::IDs::b]));
 first=clipboard[0].getProperty("pvlseNoteCopyOrigin",first);
 double destination=jmax(0.,piano.insertBeat(*clip));
 if(piano.timeRangeFocused && piano.rangeAnchor && piano.rangeClipID==clip->itemID)destination=jmin(destination,*piano.rangeAnchor);
 piano.selection.clear();
 for(auto state:clipboard){state=state.createCopy();state.removeProperty("pvlseNoteCopyOrigin",nullptr);te::MidiNote source(state);auto* note=clip->getSequence().addNote(source,&edit->getUndoManager());
 note->setStartAndLength(BP(destination+source.getStartBeat().inBeats()-first),note->getLengthBeats(),&edit->getUndoManager());piano.selection.add(note->state);}
 piano.finishOverlaps(*clip);piano.rangeAnchor.reset();piano.timeRangeFocused=false;
}else{for(auto v:clipboard){int at=trackIndex+jmax(0,int(v.getProperty("pvlseClipboardTrack",0)));if(isPositiveAndBelow(at,tracksList().size())&&isFrozen(tracksList()[at])){setStatus("Descongela las pistas de destino antes de pegar");return;}}selected.clear();double first=1e9;for(auto v:clipboard)first=jmin(first,(double)v.getProperty("pvlseClipboardOrigin",v.getProperty(te::IDs::start)));for(auto v:clipboard){int offset=jmax(0,int(v.getProperty("pvlseClipboardTrack",0)));edit->ensureNumberOfAudioTracks(trackIndex+offset+1);v=v.createCopy();v.removeProperty("pvlseClipboardTrack",nullptr);v.removeProperty("pvlseClipboardOrigin",nullptr);v.removeProperty("pvlseClipboardLength",nullptr);auto* c=tracksList()[trackIndex+offset]->insertClipWithState(cloned(v));if(c){c->setStart(TP(seconds(marker)+(c->getPosition().getStart().inSeconds()-first)),false,true);selected.add(c);}}arrangementClips::overwrite(selected);selected.removeIf([](auto c){return !c->getTrack();});}timeline.repaint();piano.repaint();}
void Main::duplicate(){if(focus!=tracks&&focus!=device&&!clipsEditable())return;if(focus==arrangement&&selectionIsRange&&selB>selA){double start=selA,end=selB;int destination=rangeFirst,last=rangeLast;clipboard.clear();copy();if(clipboard.isEmpty())return;
 marker=end;selectTrack(destination);focus=arrangement;paste();selectTimeRange(end,end+(end-start),destination,last);return;}if(focus==device){duplicateDevice();return;}if(focus==tracks){duplicateTracks();return;}transaction("Duplicar");if(focus==notes&&midiClip()){piano.duplicateNotes(*midiClip());
}else{auto old=selected;double a=1e9,b=0;for(auto c:old){a=jmin(a,c->getPosition().getStart().inSeconds());b=jmax(b,c->getPosition().getEnd().inSeconds());}selected.clear();for(auto c:old){auto* t=dynamic_cast<te::ClipTrack*>(c->getTrack());if(t){auto* d=t->insertClipWithState(cloned(c->state));if(!d)continue;d->setStart(TP(c->getPosition().getStart().inSeconds()+b-a),false,true);selected.add(d);}}arrangementClips::overwrite(selected);selected.removeIf([](auto c){return !c->getTrack();});}timeline.repaint();piano.repaint();}

void Main::split(){if(!clipsEditable())return;transaction("Dividir");if(focus==notes&&midiClip()){piano.chopNotes();}else{auto s=selected;if(selectionIsRange&&selB>selA){for(auto c:s)if(auto* t=dynamic_cast<te::ClipTrack*>(c->getTrack()))t->splitClip(*c,TP(seconds(selB)));for(auto c:s)if(auto* t=dynamic_cast<te::ClipTrack*>(c->getTrack()))t->splitClip(*c,TP(seconds(selA)));selectTimeRange(selA,selB,rangeFirst,rangeLast);}else for(auto c:s)if(auto* t=dynamic_cast<te::ClipTrack*>(c->getTrack()))t->splitClip(*c,TP(seconds(marker)));}timeline.repaint();piano.repaint();}
void Main::consolidate(){if(!clipsEditable())return;
 if((selected.size()>1||selectionIsRange)&&!(focus==notes&&piano.hasKeyboardFocus(true)&&!piano.selection.isEmpty())){
    focus=arrangement;consolidateArrangement();return;
 }
 if(focus==notes&&midiClip()&&piano.selection.isEmpty()&&midiClip()->getTrack()){focus=arrangement;consolidateArrangement();return;}
 if(focus==notes&&midiClip()){transaction("Unir notas");
    auto& seq=midiClip()->getSequence(); auto& undo=edit->getUndoManager();
    std::map<int,std::vector<te::MidiNote*>> groups;
    for(auto state:piano.selection) if(auto* n=seq.getNoteFor(state)) groups[n->getNoteNumber()].push_back(n);
    piano.active=nullptr; piano.selection.clear();
    for(auto& entry:groups){
        auto& notes=entry.second;
        std::stable_sort(notes.begin(),notes.end(),[](auto* a,auto* b){return a->getStartBeat()<b->getStartBeat();});
        auto* first=notes.front(); const auto start=first->getStartBeat(); auto end=first->getEndBeat();
        const bool mpe=std::any_of(notes.begin(),notes.end(),[](auto* n){return n->state.getNumChildren()>0 || n->state.hasProperty(te::IDs::bend) || n->state.hasProperty(te::IDs::timb) || n->state.hasProperty(te::IDs::pres);});
        for(size_t i=1;i<notes.size();++i){auto* n=notes[i]; end=jmax(end,n->getEndBeat());
            if(mpe)pianoNoteEdits::appendExpression(first->state,*n,(n->getStartBeat()-start).inBeats(),undo);
            seq.removeNote(*n,&undo);
        }
        first->setStartAndLength(start,end-start,&undo); piano.selection.add(first->state);
    }
    piano.repaint();timeline.repaint();return;}consolidateArrangement();}

void Main::showMidiTools(){PopupMenu m;m.addItem(1,"Cuantizar  Ctrl+U");m.addItem(2,"Escala menor / Do");m.addItem(3,"Acorde menor (+3, +7)");m.addItem(4,"Arpegio 1/16");m.addItem(5,"Velocidad 100");m.addItem(6,"Octava arriba");m.addItem(7,"Humanizar, legato y mas...");int r=pvlseui::showMenu(m);if(r==7)advancedMidiTools();else if(r)midiTransform(r);}
void Main::midiTransform(int action){if(action==1){quantizeNotes();return;}auto* m=midiClip();if(!m)return;transaction();auto ns=m->getSequence().getNotes();bool all=piano.selection.isEmpty();for(auto* n:ns){if(!all&&!piano.selection.contains(n->state))continue;double b=n->getStartBeat().inBeats(),len=n->getLengthBeats().inBeats();int p=n->getNoteNumber(),v=n->getVelocity();if(action==1)n->setStartAndLength(BP(jmax(0.0,std::round(b/quantum())*quantum())),BD(len),&edit->getUndoManager());if(action==2){int scale[]={0,2,3,5,7,8,10};int nearest=scale[0];for(int s:scale)if(abs(s-p%12)<abs(nearest-p%12))nearest=s;n->setNoteNumber(p-p%12+nearest,&edit->getUndoManager());}if(action==3)for(int off:{3,7})if(p+off<=127)m->getSequence().addNote(p+off,BP(b),BD(len),v,0,&edit->getUndoManager());if(action==4){m->getSequence().removeNote(*n,&edit->getUndoManager());for(double x=b;x<b+len-1e-8;x+=.25)m->getSequence().addNote(p,BP(x),BD(jmin(.20,b+len-x)),v,0,&edit->getUndoManager());}if(action==5)n->setVelocity(100,&edit->getUndoManager());if(action==6)n->setNoteNumber(jmin(127,p+12),&edit->getUndoManager());}piano.selection.clear();piano.active=nullptr;piano.repaint();timeline.repaint();}
void Main::resized(){positionUndoHistory();sessionDiagnostics::Action uiAction{"layout"};int w=getWidth(),h=getHeight();if(showBrowser)browserWidth=jlimit(1,maxSidebar(1),browserWidth);
 if(showRightLibrary)rightWidth=jlimit(1,maxSidebar(2),rightWidth);
 int bw=showBrowser?browserWidth:0,rw=showRightLibrary?rightWidth:0,mw=jmax(1,w-bw-rw),dh=visibleDetailHeight();
 const int lift=deck&&!deck->tools?52:0;
 const int dockTop=h-dh-28,sideHeight=jmax(0,dockTop-113+lift);
 fileButton.setBounds(18,69,100,28);importButton.setBounds(124,69,94,28);addAudio.setBounds(226,69,82,28);addMidi.setBounds(314,69,80,28);busButton.setBounds(400,69,76,28);viewButton.setBounds(484,69,104,28);midiTools.setBounds(594,69,58,28);gridButton.setBounds(660,69,112,28);rightButton.setBounds(780,69,110,28);voiceButton.setBounds(897,69,137,28);voiceLanguage.setBounds(1039,69,94,28);voiceGuideButton.setBounds(1138,69,31,28);audioButton.setBounds(w-96,69,78,28);scanButton.setBounds(bw-88,110-lift,78,25);scanButton.setVisible(showBrowser);
 brandLink.setBounds((w-168)/2, 6, 168, 56);ambient104.setBounds(brandLink.getBounds());
 play.setBounds(18,18,64,31); stop.setBounds(88,18,58,31); record.setBounds(152,18,55,31);
 loop.setBounds(213,18,62,31); click.setBounds(281,18,64,31);
 tempo.setBounds(353,18,90,31); tempoLabel.setBounds(446,18,32,31);
 posLabel.setBounds(482,18,jlimit(0,170,brandLink.getX()-490),31);
 voiceTranscript.setBounds(18,49,jmax(0,brandLink.getX()-26),18);
 const int micLeft=jmax(brandLink.getRight()+18,jmin(897,w-510));
 const int micWidth=jlimit(0,270,w-255-micLeft);
 voiceMicButton.setBounds(micLeft,10,micWidth,27); voiceSignal.setBounds(micLeft,38,micWidth,21);
 leftGrip.setVisible(true);rightGrip.setVisible(true);detailGrip.setVisible(true);
 leftGrip.setBounds(showBrowser?bw-4:0,113-lift,8,sideHeight);rightGrip.setBounds(showRightLibrary?w-rw-4:w-8,113-lift,8,sideHeight);
 detailGrip.setBounds(0,dockTop-4,w,9);
 for(auto* c:std::initializer_list<Component*>{&fileButton,&importButton,&addAudio,&addMidi,&busButton,&viewButton,&midiTools,&gridButton,&rightButton,&voiceButton,&voiceLanguage,&voiceGuideButton,&audioButton,&voiceMicButton})c->setVisible(!lift);
 bool split=twoBrowserColumns();
 int cat=split?jlimit(48,jmax(48,bw-78),categoryWidth):0;
 categoryRail.setVisible(split);categoryGrip.setVisible(split);
 categoryRail.setBounds(3,174-lift,jmax(0,cat-5),jmax(0,dockTop-177+lift));
 categoryGrip.setBounds(cat-3,174-lift,7,jmax(0,dockTop-177+lift));
 browser.search.setVisible(showBrowser&&bw>=86);browser.tree.setVisible(showBrowser&&bw>22);
 browserSection.setVisible(showBrowser&&!split&&bw>=90);
 browser.search.setBounds(6,140-lift,jmax(0,bw-14),27);
 browserSection.setBounds(5,172-lift,jmax(0,bw-12),27);
 const int treeTop=(split?174:bw>=90?203:140)-lift;
 browser.tree.setBounds(cat+4,treeTop,jmax(0,bw-cat-9),jmax(0,dockTop-treeTop-3));
 scanButton.setVisible(showBrowser&&bw>=160);
 if(rightLibrary){rightLibrary->setVisible(showRightLibrary);rightLibrary->setBounds(w-rw+4,113-lift,jmax(0,rw-8),sideHeight);}
 rightButton.setToggleState(showRightLibrary,dontSendNotification);navigator.setVisible(showOverview);navigator.setBounds(bw,113-lift,mw,42);const int timelineTop=(showOverview?155:113)-lift;timeline.setBounds(bw,timelineTop,mw,h-timelineTop-28-dh);horizontalScroll.setBounds(bw,timelineTop+timeRulerTop()+timeRulerHeight,contentWidth(),horizontalBarHeight);verticalScroll.setBounds(bw+mw-10,timelineTop+barRulerHeight,10,jmax(0,trackAreaBottom()-barRulerHeight));const int strip=(!flLayout&&!showConsole&&detailMidi&&midiClip()&&dh>=90&&w>=804)?176:0;
 if(livePiano){livePiano->setVisible(strip>0);livePiano->setBounds(0,h-dh-28,strip,dh);}
 piano.setBounds(strip,h-dh-28,w-strip,dh);piano.resized();clipEditor.setBounds(0,h-dh-28,w,dh);clipEditor.setVisible(dh>=32&&detailMidi&&audioClip());piano.setVisible(dh>=32&&detailMidi&&!audioClip());if(!resizingPanels){piano.refreshKeySelector();clipEditor.refresh(audioClip());}int top=h-dh-28;chain.setVisible(false);
 const int buttons=w-306;
 pluginOpen.setBounds(buttons,top+6,73,24);bypassFx.setBounds(buttons+77,top+6,39,24);
 removeFx.setBounds(buttons+120,top+6,65,24);parameterView.setBounds(buttons+189,top+6,110,24);
 pluginStrip.setBounds(5,top+3,buttons-10,jlimit(0,30,dh-3));
 const bool compact=!flLayout&&!detailMidi&&dh>60;
 devices.setBounds(5,top+(compact?5:34),w-10,jmax(0,dh-(compact?7:36)));
 devices.setVisible(dh>60&&!detailMidi);pluginStrip.setVisible(dh>=20&&!detailMidi&&!compact);
 for(auto* c:std::initializer_list<Component*>{&pluginOpen,&parameterView,&bypassFx,&removeFx})c->setVisible(dh>=32&&!detailMidi&&!compact);
 leftGrip.toFront(false);rightGrip.toFront(false);categoryGrip.toFront(false);detailGrip.toFront(false);
 mixToggle.setBounds(12,h-26,92,24);mixToggle.setToggleState(showConsole,dontSendNotification);
 if(mixConsole){mixConsole->setVisible(showConsole&&dh>0);mixConsole->setBounds(0,top+5,w,jmax(0,dh-6));
 if(showConsole){for(auto* control:std::initializer_list<Component*>{&clipEditor,&piano,&devices,&pluginStrip,&chain,&pluginOpen,&parameterView,&bypassFx,&removeFx})control->setVisible(false);}}
 if(mixer){mixer->setBounds(0,masterTop()+1,contentWidth()-1,masterHeight-2);if(!resizingPanels)mixer->refresh();}fitDeviceRow();if(deck&&edit)deck->layout();if(fl&&edit)fl->layout();repaint();}
void Main::paint(Graphics& g){g.fillAll(palette::bg);if(int dh=visibleDetailHeight()){g.setColour(palette::dock(flLayout).panel);g.fillRect(0,getHeight()-28-dh,getWidth(),dh);
 if(!detailMidi&&!showConsole&&!deviceRow&&dh>75){g.setColour(palette::dim);g.setFont(13);
 g.drawText(track()&&bool(track()->state["pvlseMidi"])?String::fromUTF8("Suelta aquí un instrumento o una muestra"):String::fromUTF8("Deposita aquí los efectos de audio"),0,getHeight()-28-dh+30,getWidth(),dh-32,Justification::centred);}}g.setColour(palette::line);g.fillRect(0,105,getWidth(),1);g.setColour(palette::dim);g.setFont(11);g.drawText("4/4     "+arrangementGrid.label(pxBeat)+(draw?"   DRAW":"")+(automation?"   AUTO":""),getWidth()-245,24,228,18,Justification::centredRight);if(showBrowser){g.setFont(Font(11,Font::bold));g.drawText("BIBLIOTECA",13,deck&&!deck->tools?61:113,200,22,Justification::centredLeft);g.setColour(palette::line);g.drawVerticalLine(browserWidth-1,108.f,float(getHeight()-visibleDetailHeight()-28));}g.setColour(palette::panel);g.fillRect(0,getHeight()-27,getWidth(),27);g.setColour(palette::dim);g.setFont(11);g.drawText(status,115,getHeight()-27,getWidth()-565,27,Justification::centredLeft);g.drawText("CPU "+String(engine.getDeviceManager().getCpuUsage()*100,1)+"%  /  "+project.getFileName(),getWidth()-450,getHeight()-27,435,27,Justification::centredRight);}
void Main::timerCallback(){
 if(automationKeyHeld&&!KeyPress::isKeyCurrentlyDown('A'))automationKeyHeld=false;
 if(!edit||updatingUI)return;
 if(deck)deck->tick();if(fl)fl->pulse();
 if(preview)preview->detachIfStopped();
 for(int i=pendingExternalWindows.size();--i>=0;){
    auto pending=te::findPluginForID(*edit,pendingExternalWindows[i]);
    auto* ext=dynamic_cast<te::ExternalPlugin*>(pending.get());
    if(!ext||!ext->isInitialisingAsync()){pendingExternalWindows.remove(i);if(ext&&ext->getAudioPluginInstance())requestExternalWindow(pending);}
 }
 ScopedValueSetter<bool> update(updatingUI,true);updateVoiceLevel();if(voiceState!=VoiceState::off)for(const auto& event:voiceInput.drain()){
 auto self=Component::SafePointer<Main>(this);auto generation=voiceGeneration;
 MessageManager::callAsync([self,event,generation]{if(self&&self->voiceGeneration==generation)self->receiveVoiceEvent(event);});
}followTouchedParameter();auto& t=edit->getTransport();if(playbackWatchdog){playbackWatchdog->heartbeat(t.isPlaying());playbackWatchdog->phase(PlaybackWatchdog::meters);}if(t.isRecording()&&edit->recordingPunchInOut&&beats(t.getPosition())>=beats(t.getLoopRange().getEnd())+int(edit->state.getProperty("pvlsePostRoll",0)))t.stop(false,false);play.setToggleState(t.isPlaying(),dontSendNotification);record.setToggleState(t.isRecording(),dontSendNotification);loop.setToggleState(t.looping,dontSendNotification);click.setToggleState(edit->clickTrackEnabled,dontSendNotification);double b=beats(t.getPosition());posLabel.setText(String(int(b)/4+1)+" . "+String(int(b)%4+1)+" . "+String(int(fmod(b,1)*4)+1),dontSendNotification);updateTransportDisplay(b,t.isPlaying(),t.isRecording());
 piano.updatePlayback();
 clipEditor.updatePlayback();
 bool meterChanged = false;
 const double meterNow=Time::getMillisecondCounterHiRes();
 const int meterRate=jmax(1,roundToInt(engine.getDeviceManager().getSampleRate()));
 const auto inputs=edit->getAllInputDevices();
 for(auto* track : tracksList()) {
     auto& tap = meters[track->itemID.toString()];
     if(!tap) tap=std::make_unique<MeterTap>();
     auto* meter = track->getLevelMeterPlugin();
     auto* source=meter?&meter->measurer:nullptr;
     if(!bool(track->state["pvlseMidi"]))for(auto* input:inputs)
         if(dynamic_cast<te::WaveInputDevice*>(&input->getInputDevice())&&input->isLivePlayEnabled(*track)){
             source=&input->getInputDevice().levelMeasurer;break;
         }
     tap->attach(source);if(source)source->mixerFeed.sampleRate.store(meterRate,std::memory_order_relaxed);
     meterChanged |= tap->update(meterNow);
 }
 auto* context=t.getCurrentPlaybackContext();
 masterMeter.attach(context ? &context->masterLevels : nullptr);
 if(context)context->masterLevels.mixerFeed.sampleRate.store(meterRate,std::memory_order_relaxed);
 meterChanged |= masterMeter.update(meterNow);
 if(meterChanged)
     timeline.repaint(timeline.getWidth()-124,0,112,timeline.getHeight());
 if(mixConsole&&showConsole){if(tick%2==0)mixConsole->refresh();else mixConsole->updateMeters();}
 if(mixer&&tick%3==0)mixer->refresh();
 if(tick%6==0) updateScrollRanges();
 if(tick%15==0) {
     // Catch async thumbnail, plugin and external automation changes, even when stopped.
     timeline.repaint();
     navigator.repaint();
     if(pluginStrip.isVisible()) pluginStrip.repaint();
     if(clipEditor.isVisible()) clipEditor.repaint(clipEditor.waveArea());
 }
 if(preview&&previewSync&&preview->transport.isPlaying()&&preview->sourceTempo>0&&std::abs(preview->tempoUsed-bpm())>.001){auto source=preview->original;preview->stop();previewFile(source);}if(++tick%30==0&&!t.isPlaying()&&!t.isRecording()){
 if(playbackWatchdog)playbackWatchdog->phase(PlaybackWatchdog::browser);
 if(browser.dirty||(discovery&&browser.libraryRevision!=discovery->revision()))browser.refresh();if(discovery&&discovery->running())setStatus(discovery->snapshot({},0).status);repaint(0,getHeight()-27,getWidth(),27);
 }if(recovery && tick%10==0){
   backupEdit(false);
   if(recoveryBootTime>0 && Time::getMillisecondCounterHiRes()-recoveryBootTime>20000){recovery->file("restore-attempt").deleteFile();recoveryBootTime=0;}
 }if(playbackWatchdog)playbackWatchdog->phase(PlaybackWatchdog::idle);}
Rectangle<float> Main::clipRect(te::Clip& c,int ti){auto p=c.getPosition();const float x=xAt(beats(p.getStart())),e=xAt(beats(p.getEnd()));
    return{x,float(trackY(ti)+2),jmax(2.f,e-x),float(trackBaseHeight(ti)-6)};}
te::Clip* Main::clipAt(Point<float> p){auto all=tracksList();int index=trackAtY(int(p.y));if(p.x>=contentWidth()||!isPositiveAndBelow(index,all.size()))return nullptr;auto clips=all[index]->getClips();for(int i=clips.size();--i>=0;)if(clipRect(*clips[i],index).contains(p))return clips[i];return nullptr;}
AudioThumbnail* Main::thumbnail(te::WaveAudioClip& c){auto f=c.getAudioFile().getFile();auto k=f.getFullPathName();auto it=thumbs.find(k);if(it!=thumbs.end())return it->second.get();auto th=std::make_unique<AudioThumbnail>(512,format,thumbCache);if(!th->setSource(new FileInputSource(f,true)))return nullptr;auto* p=th.get();thumbs[k]=std::move(th);return p;}







static double midiLength(te::MidiClip* c,Main& a){return c?jmax(4.,a.beats(c->getPosition().getEnd())-a.beats(c->getPosition().getStart())):16;}






#include "ArrangementKeys.h"

bool Main::keyPressed(const KeyPress& k,Component* source){sessionDiagnostics::Action uiAction{"keyboard"};if(k==KeyPress::escapeKey&&pvfx::mapping::learn.edit.load()){pvfx::mapping::learn.cancel();setStatus("MAP cancelado");return true;}
 if(k==KeyPress::escapeKey&&!timeline.dragging.isEmpty()&&(!timeline.edge||timeline.stretchDrag)){timeline.cancelMove();return true;}
 const auto mods=k.getModifiers().withoutMouseButtons();
 const bool ctrl=mods.isCtrlDown(),shift=mods.isShiftDown(),alt=mods.isAltDown();
 const int key=k.getKeyCode();
 const int ch=CharacterFunctions::toLowerCase((juce_wchar)key);
 auto* focused=source && source!=this ? source : Component::getCurrentlyFocusedComponent();
 const bool inText=dynamic_cast<TextEditor*>(focused)!=nullptr;
 if(fl&&fl->isVisible()&&!inText){
    const bool native=fl->nativeKeys(focused);
    if(fl->key(k,native,focused))return true;
    if(!native&&!computerMidi&&!ctrl&&!alt&&key!=KeyPress::spaceKey&&key!=KeyPress::escapeKey)return false;
 }else if(deck&&!inText&&deck->key(k,focused))return true;
 const bool saveKey=ctrl&&!alt&&ch=='s';
 if(focused==&browser.search && !mods.isAnyModifierKeyDown() && (key==KeyPress::downKey||key==KeyPress::returnKey)){
     arrangementKeys::focusSearchResults(browser);return true;
 }
 if(inText && !saveKey)return false;
 if(arrangementKeys::viewKey(*this,k))return true;
 const bool browserFocus=arrangementKeys::belongsTo(focused,browser.tree)
     ||(rightLibrary&&arrangementKeys::belongsTo(focused,*rightLibrary));
 if(browserFocus && arrangementKeys::browserItemKey(*this,focused,k))return true;
 const bool pluginFocus=arrangementKeys::belongsTo(focused,devices);
 if((browserFocus||pluginFocus) && !(saveKey||key==KeyPress::F11Key||(ctrl&&!alt&&!shift&&ch=='f')||(ctrl&&alt&&!shift&&ch=='b')))return false;
 const bool audioEditor=showDetail&&detailMidi&&audioClip()&&arrangementKeys::belongsTo(focused,clipEditor);
 if(ch=='a'&&!mods.isAnyModifierKeyDown()){
     const bool inArrangement = arrangementKeys::belongsTo(focused,timeline)
                             || arrangementKeys::belongsTo(focused,navigator);
     if(inArrangement){
         if(!automationKeyHeld)setAutomationVisible(!automation);
         automationKeyHeld=KeyPress::isKeyCurrentlyDown('A');
         return true;
     }
 }
 if(audioEditor && clipEditor.navigationKey(k))return true;
 if(audioEditor && ctrl && !alt && (ch=='i'||ch=='u'))return false;
 if(focus==notes&&midiClip()&&!flLayout&&ctrl&&!alt&&livePiano){
    if(shift&&ch=='j'){livePiano->command(8);return true;}
    if(!shift&&(key==KeyPress::F9Key||key==KeyPress::F10Key)){livePiano->command(key==KeyPress::F9Key?12:13);return true;}
    if(!shift&&ch=='l'){livePiano->setLoop();return true;}
 }
 if(focus==notes&&midiClip()&&ctrl&&!shift&&!alt&&ch=='d'){duplicate();return true;}
 if(focus==notes&&midiClip()&&(piano.handleTimeKey(k)||piano.handleNoteKey(k)))return true;
 if(!ctrl&&!alt&&key==KeyPress::spaceKey){togglePlay(shift);return true;}
 if(arrangementKeys::trackKey(*this,k))return true;
 auto done=[this]{timeline.repaint();piano.repaint();navigator.repaint();return true;};
 if(ctrl&&alt&&!shift&&ch=='z'){toggleUndoHistory();return true;}
 if(ctrl&&alt&&!shift&&ch=='f')return arrangementKeys::fadeKey(*this,false);
 if(ctrl&&alt&&!shift&&key==KeyPress::backspaceKey)return arrangementKeys::fadeKey(*this,true);
 if(ctrl&&!alt&&!shift&&(key==KeyPress::F10Key||key==KeyPress::F11Key)&&focus==arrangement && !audioEditor){
     auto& transport=edit->getTransport();
     auto range=transport.getLoopRange();
     const auto at=transport.isPlaying()?transport.getPosition():TP(seconds(marker));
     if(key==KeyPress::F10Key&&at<range.getEnd())transport.setLoopRange({at,range.getEnd()});
     if(key==KeyPress::F11Key&&at>range.getStart())transport.setLoopRange({range.getStart(),at});
     return done();
 }
 if(focus==envelopes&&autoParam&&ctrl&&!alt&&!shift&&key==KeyPress::deleteKey){
     if(!edit->getTransport().isRecording()){transaction();autoParam->getCurve().clear();autoPoint=-1;}
     return done();
 }
 if(!ctrl&&alt&&shift&&ch=='f'){follow=!follow;followPaused=false;return done();}
 if(focus==envelopes&&autoParam&&!alt&&!shift){if(ctrl&&(ch=='c'||ch=='x'||ch=='v'||ch=='d')){automationEdit(ch=='c'?1:ch=='x'?2:ch=='v'?3:4);return done();}if(key==KeyPress::deleteKey||key==KeyPress::backspaceKey){automationEdit(5);return done();}}
 if(loopFocused&&focus==arrangement&&!audioEditor&&!alt&&!shift&&(key==KeyPress::leftKey||key==KeyPress::rightKey||key==KeyPress::upKey||key==KeyPress::downKey)){int command=key==KeyPress::leftKey?(ctrl?7:1):key==KeyPress::rightKey?(ctrl?8:2):key==KeyPress::upKey?(ctrl?6:3):(ctrl?5:4);loopCommand(command);return done();}
 if(ctrl&&alt&&!shift&&ch=='u'){toggleTakes();return done();}
 if(!ctrl&&alt&&shift&&ch=='t'){addTakeLane();return done();}
 if(focus==takeLane&&!alt&&!shift){if(!ctrl&&key==KeyPress::returnKey){takeCommand(1);return done();}if(ctrl&&ch=='d'){takeCommand(3);return done();}if(ctrl&&ch=='r'){takeCommand(5);return done();}if(!ctrl&&(key==KeyPress::deleteKey||key==KeyPress::backspaceKey)){takeCommand(4);return done();}}
 if(ctrl&&alt&&shift&&ch=='f'){freezeSelected();return done();}
 if(ctrl&&!alt&&!shift&&ch=='b'){if(!masterSelected&&track())bounceTrack(*track());return done();}
 if(ctrl&&!alt){
  if(ch=='e'&&shift&&!audioEditor){
      if(focus==notes&&midiClip()){
          auto* clip=midiClip();auto* owner=dynamic_cast<te::ClipTrack*>(clip->getTrack());
          if(!owner || !clipsEditable()) return true;
          double first=0,last=0;
          auto left=TP(seconds(selA)),right=TP(seconds(selB));
          if(piano.timeSelection(*clip,first,last)){
              const auto reference=TP(seconds(marker));
              const auto cursor=piano.insertBeat(*clip);
              const double source=clip->getContentBeatAtTime(reference).inBeats();
              if(clip->isLooping()){
                  left=clip->getTimeOfContentBeat(BP(source+first-cursor));
                  right=clip->getTimeOfContentBeat(BP(source+last-cursor));
              }else{
                  left=clip->getTimeOfContentBeat(BP(first));right=clip->getTimeOfContentBeat(BP(last));
              }
          }else if(!selectionIsRange || selB<=selA) return true;
          if(right>left && right>clip->getPosition().getStart() && left<clip->getPosition().getEnd()){
              transaction("Dividir clip desde el editor MIDI");
              if(right<clip->getPosition().getEnd()) owner->splitClip(*clip,right);
              if(left>clip->getPosition().getStart()) owner->splitClip(*clip,left);
              refreshEditing();
          }
          return true;
      }
      if(focus==arrangement||focus==tracks){exportSelectedMidi();return true;}
  }
  if(focus==arrangement||focus==tracks){if(ch=='i'&&!shift){editTime(1,true);return done();}if(shift){int action=ch=='c'?2:ch=='x'?3:ch=='v'?4:ch=='d'?5:(key==KeyPress::deleteKey||key==KeyPress::backspaceKey)?6:0;if(action){editTime(action);return done();}if(ch=='l'){loopCommand(9);return done();}}}
  if(ch=='t'){addTrack(shift);return true;}if(ch=='n'&&!shift){if(confirmDiscard())newProject();return true;}if(ch=='o'&&!shift){open();return true;}if(ch=='s'){save(shift);return true;}if(ch=='q'&&!shift){JUCEApplication::getInstance()->systemRequestedQuit();return true;}
  if(ch=='r'){if(shift)exportAudio();else rename();return true;}if(key==','&&!shift){audioSettings();return true;}if(ch=='f'&&!shift){showBrowser=true;resized();browser.search.grabKeyboardFocus();browser.search.selectAll();return true;}if(ch=='f'&&shift){if(focus==notes)piano.toggleFollow();else{follow=!follow;followPaused=false;}return done();}
  if(ch=='u'&&shift){quantizeSettings();return true;}if(ch=='g'&&(focus==arrangement||focus==tracks)){if(shift)ungroup();else createBus(true);return true;}if(ch=='m'&&shift){createMidi(selA,selB>selA?selB:selA+4);if(!flLayout&&midiClip()){showDetail=true;showConsole=false;if(!midiPanelHeight)midiPanelHeight=getHeight()*2/3;frameMidi(*midiClip());resized();}return true;}
  if(ch=='z'&&!shift){history(false);return done();}if(ch=='y'&&!shift){history(true);return done();}
  if(!shift){if(ch=='c'){copy();return true;}if(ch=='x'){copy();erase();return true;}if(ch=='v'){paste();return true;}if(ch=='d'){duplicate();return true;}if(ch=='e'){split();return true;}if(ch=='j'){consolidate();return true;}if(ch=='u'){midiTransform(1);return true;}if(ch=='l'){setLoop();return true;}}
  if(ch=='a'&&!shift){if(focus==tracks){selectedTracks.clear();for(auto* t:tracksList())selectedTracks.add(t->itemID);return done();}if(focus==notes&&midiClip()){piano.selection.clear();for(auto* n:midiClip()->getSequence().getNotes())piano.selection.add(n->state);}else{selected.clear();for(auto* t:tracksList())for(auto* c:t->getClips())selected.add(c);}return done();}
  if(ch=='1'&&!shift){activeGrid().narrower();saveUI();return done();}if(ch=='2'&&!shift){activeGrid().wider();saveUI();return done();}if(ch=='3'&&!shift){activeGrid().triplet=!activeGrid().triplet;saveUI();return done();}if(ch=='4'&&!shift){activeGrid().snap=!activeGrid().snap;saveUI();return done();}if(ch=='5'&&!shift){activeGrid().adaptive=!activeGrid().adaptive;saveUI();return done();}
  if(key==KeyPress::spaceKey){
      auto& t=edit->getTransport();
      if(shift){marker=beats(t.getPosition());return done();}
      if(t.isPlaying()){t.stop(false,false);return true;}
      double from=0,to=0;
      if(arrangementSelection(from,to)){
          if(marker>=from&&marker<to)from=marker;
          if(preview)preview->stopForTransport();
          followPaused=false;t.playSectionAndReset({TP(seconds(from)),TP(seconds(to))});
      }else togglePlay();
      return true;
  }
  if(focus==notes&&midiClip()&&(key==KeyPress::upKey||key==KeyPress::downKey)){transaction();for(auto v:piano.selection)if(auto* n=midiClip()->getSequence().getNoteFor(v))n->setVelocity(jlimit(1,127,n->getVelocity()+(key==KeyPress::upKey?1:-1)*(shift?1:10)),&edit->getUndoManager());return done();}
 }
 if(ctrl&&alt&&!shift){if(ch=='t'){createReturn();return true;}if(ch=='b'||ch=='5'){showBrowser=!showBrowser;resized();return true;}if(ch=='p'){
      if(!hiddenPluginWindows.isEmpty()){
          for(auto w:hiddenPluginWindows)if(w&&w->keep)w->setVisible(true);
          hiddenPluginWindows.clear();
      }else for(auto* w:windows)if(w->keep&&w->isVisible()){hiddenPluginWindows.add(w);w->setVisible(false);}
      return true;
  }}
 if(!ctrl&&!alt){if(ch=='m'&&!shift){computerMidi=!computerMidi;if(!computerMidi){for(auto& [code,held]:heldKeys)held.first->injectLiveMidiMessage(MidiMessage::noteOff(1,held.second),te::notMPE);heldKeys.clear();}setStatus(computerMidi?"Teclado MIDI activado: A-W-S-E-D-F-T-G-Y-H-U-J-K / Z-X octava / C-V velocidad":"Teclado MIDI desactivado");return true;}if(computerMidi&&!shift){if(ch=='z'){keyOctave=jmax(0,keyOctave-1);return true;}if(ch=='x'){keyOctave=jmin(8,keyOctave+1);return true;}if(ch=='c'){keyVelocity=jmax(1,keyVelocity-20);return true;}if(ch=='v'){keyVelocity=jmin(127,keyVelocity+20);return true;}String mapping="awsedftgyhujkolp;";int offset=mapping.indexOfChar(ch);if(offset>=0&&track()){int note=jmin(127,keyOctave*12+offset);if(!heldKeys.count(key)){heldKeys[key]={track(),note};track()->injectLiveMidiMessage(MidiMessage::noteOn(1,note,(uint8)keyVelocity),te::notMPE);}return true;}}if(key==KeyPress::F9Key&&!shift){toggleRecord();return true;}if(key>=KeyPress::F1Key&&key<=KeyPress::F8Key&&!shift){int n=key-KeyPress::F1Key;if(n<tracksList().size())tracksList()[n]->setMute(!tracksList()[n]->isMuted(false));return done();}if(key==KeyPress::F11Key&&!shift){if(onToggleFullscreen)onToggleFullscreen();return true;}
  
  if(key==KeyPress::homeKey&&!shift){marker=0;leftBeat=0;edit->getTransport().setPosition(TP(0));return done();}if((key==KeyPress::deleteKey||key==KeyPress::backspaceKey)&&!shift){erase();return true;}if(key==KeyPress::escapeKey){selected.clear();piano.selection.clear();piano.active=nullptr;focus=tracks;return done();}
  const bool letter=arrangementKeys::letterCommand(k,computerMidi);
  if(ch=='r'&&letter&&focus==arrangement&&!selected.isEmpty()){
      if(!clipsEditable())return true;
      transaction();for(auto clip:selected)if(auto* audio=dynamic_cast<te::WaveAudioClip*>(clip.get()))audio->setIsReversed(!audio->getIsReversed());
      clipEditor.refresh(audioClip());return done();
  }
  if(ch=='b'&&letter){draw=!draw;return done();}if(ch=='o'&&letter){edit->clickTrackEnabled=!edit->clickTrackEnabled;return done();}if(ch=='c'&&letter){arm();return done();}if(ch=='s'&&letter&&!masterSelected&&track()){
      const bool solo=!track()->isSolo(false);for(auto* t:selectedTrackObjects())t->setSolo(solo);
      return done();}
  if(ch=='0'&&!shift){if(focus==tracks&&track()&&!masterSelected){
      const bool mute=!track()->isMuted(false);for(auto* t:selectedTrackObjects())t->setMute(mute);
      return done();
  }if(!selected.isEmpty()&&!clipsEditable())return done();transaction();if(focus==notes&&midiClip()){for(auto v:piano.selection)if(auto* n=midiClip()->getSequence().getNoteFor(v))n->setMute(!n->isMute(),&edit->getUndoManager());}else if(!selected.isEmpty())for(auto c:selected)c->setMuted(!c->isMuted());else if(track())track()->setMute(!track()->isMuted(false));return done();}
  if(ch=='w'&&letter){if(focus==notes)piano.zoomFit(false);else fitWidth();return true;}if(ch=='h'&&letter){if(focus==notes)piano.zoomFit(true);else fitHeight();return done();}if(ch=='z'&&letter){if(focus==notes)piano.zoomSelection();else zoomSelection();return done();}if(ch=='x'&&letter){if(focus==notes)piano.zoomBack();else zoomBack();return done();}if(ch=='+'||ch=='='||k.getTextCharacter()=='+'||key==KeyPress::numberPadAdd){if(focus==notes)piano.zoomBy(1.25);else zoomBy(1.25);return done();}if(ch=='-'||k.getTextCharacter()=='-'||key==KeyPress::numberPadSubtract){if(focus==notes)piano.zoomBy(1./1.25);else zoomBy(1./1.25);return done();}
  if(key==KeyPress::leftKey||key==KeyPress::rightKey||key==KeyPress::upKey||key==KeyPress::downKey){if(!selected.isEmpty()&&!clipsEditable())return done();transaction();int dir=(key==KeyPress::leftKey||key==KeyPress::downKey)?-1:1;if(focus==notes&&midiClip()){for(auto v:piano.selection)if(auto* n=midiClip()->getSequence().getNoteFor(v)){if(key==KeyPress::upKey||key==KeyPress::downKey)n->setNoteNumber(jlimit(0,127,n->getNoteNumber()+dir*(shift?12:1)),&edit->getUndoManager());else if(shift)n->setStartAndLength(n->getStartBeat(),BD(jmax(GridSettings::minimum,n->getLengthBeats().inBeats()+dir*quantum())),&edit->getUndoManager());else n->setStartAndLength(BP(jmax(0.,n->getStartBeat().inBeats()+dir*quantum())),n->getLengthBeats(),&edit->getUndoManager());}}else if(key==KeyPress::leftKey||key==KeyPress::rightKey){for(auto c:selected)c->setStart(TP(seconds(jmax(0.,beats(c->getPosition().getStart())+dir*quantum()))),false,true);arrangementClips::overwrite(selected);}else selectTrack(trackIndex+(key==KeyPress::downKey?1:-1));return done();}
 }
 return false;
}

#include "../Tests/LiveInteractionTests.h"
class App:public JUCEApplication{public:std::unique_ptr<FileLogger> sessionLog;std::unique_ptr<ProjectWindow> window;std::unique_ptr<Main> headlessMain;Main* main=nullptr;const String getApplicationName()override{return "PVLSE";}const String getApplicationVersion()override{return "1.5.3";}bool moreThanOneInstanceAllowed()override{auto c=getCommandLineParameters();return c.startsWith("--scan-vst ")||c.startsWith("--check-master-vst ")||c.contains("PluginScan");}void initialise(const String& incoming)override{String cmd=incoming;bool headless=cmd.startsWith("--qa-headless ");if(headless)cmd="--qa "+cmd.substring(14);if(cmd.startsWith("--check-master-vst ")){auto request=File(cmd.fromFirstOccurrenceOf(" ",false,false).trim().unquoted());MessageManager::callAsync([this,request]{setApplicationReturnValue(MasteringLoadCheck::run(request));quit();});return;}if(cmd.startsWith("--scan-vst ")){auto request=File(cmd.substring(11).unquoted());MessageManager::callAsync([this,request]{setApplicationReturnValue(Discovery::runPluginProbe(request));quit();});return;}if(cmd.startsWith("--qa"))installQADiagnostics();if(te::PluginManager::startChildProcessPluginScan(cmd))return;if(!cmd.startsWith("--qa "))sessionLog=sessionDiagnostics::start();if(headless){headlessMain=std::make_unique<Main>();main=headlessMain.get();main->setSize(1600,1000);}else{window=std::make_unique<ProjectWindow>(palette::bg,ImageCache::getFromMemory(PvlseBrand::PVLSE_Logo_png,PvlseBrand::PVLSE_Logo_pngSize));main=new Main;window->rebindEditors=[this](bool attach){main->setEditorOwners(attach?window.get():nullptr);};main->onToggleFullscreen=[this]{window->togglePresentation();};window->setContentOwned(main,true);window->centreWithSize(1600,1000);window->setResizeLimits(1280,800,3840,2160);window->setVisible(true);main->timeline.grabKeyboardFocus();}if(!cmd.startsWith("--qa"))main->startRecovery(File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/Recovery"));if(!cmd.startsWith("--qa")&&main->discovery->automatic())main->discovery->start(false,{},true);if(cmd.startsWith("--qa-live ")){auto out=File(cmd.substring(10).unquoted());MessageManager::callAsync([this,out]{int code=main->runLiveQA(out);setApplicationReturnValue(code);quit();});}if(cmd.startsWith("--qa ")){auto out=File(cmd.substring(5).unquoted());MessageManager::callAsync([this,out]{int code=main->runQA(out);Logger::writeToLog("QA DONE");startQAExitWatchdog();setApplicationReturnValue(code);quit();});}}void systemRequestedQuit()override{if(!main||main->requestClose())quit();}void shutdown()override{Logger::writeToLog("SHUTDOWN BEGIN");window.reset();headlessMain.reset();main=nullptr;Logger::writeToLog("SHUTDOWN END");if(sessionLog){Logger::setCurrentLogger(nullptr);sessionLog.reset();}}};
START_JUCE_APPLICATION(App)
#include "../Tests/VoiceCaptureTests.h"
int Main::runQA(const File& dir){
 dir.createDirectory();StringArray report;int fails=0;auto check=[&](bool pass,String text){report.add((pass?"PASS ":"FAIL ")+text);if(!pass)fails++;dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));};
 stopTimer();edit->getTransport().stop(false,false);grabKeyboardFocus();
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_153","")=="1"){
#include "../Tests/Update153.h"
    return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_045","").isNotEmpty()){
#include "../Tests/Map045.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_043","").isNotEmpty()){
#include "../Tests/FLoops043.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_042","").isNotEmpty()){
#include "../Tests/FLoops042.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_041","").isNotEmpty()){
#include "../Tests/InstrumentDrop041.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_040","").isNotEmpty()){
#include "../Tests/Live040.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_039","").isNotEmpty()){
#include "../Tests/Midi039.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_037","").isNotEmpty()){
#include "../Tests/Release037.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_035","").isNotEmpty()){
#include "../Tests/Release035.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_RACK_BANK","").isNotEmpty()){
#include "../Tests/RackBankAndPlacement.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_PORTABLE_RACK","").isNotEmpty()){
#include "../Tests/PortableRackChecks.h"
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_PLAY_START","")=="1"){
#include "../Tests/PlayStartChecks.h"
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_GROUP_PEAK","")=="1"){
#include "../Tests/GroupMasterPeakChecks.h"
   report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_MIXER","")=="1"){
#include "../Tests/MixConsoleChecks.h"
   report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_PERFORMANCE","")=="1"){
   runPerformanceChecks(dir,check);
   report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_WORKSPACE","")=="1"){
#include "../Tests/WorkspaceGestureChecks.h"
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_SAMPLE_SYNC","")=="1"){
#include "../Tests/SampleImportSyncChecks.h"
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_FACTORY_TEMPO","")=="1"){
   runFactoryTempoChecks(dir,check);
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_RECORD_ONLY","")=="1"){
#include "../Tests/TrackRecordingChecks.h"
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_CIRCUIT_ONLY","")=="1"){
#include "../Tests/Circuit338NativeChecks.h"
   return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_STEMS_ONLY","")=="1"){
   runStemTests(dir,check);report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_EXTRACT_ONLY","")=="1"){
#include "../Tests/MidiExtractChecks.h"
   report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_RULERS_ONLY","")=="1"){
   runRulerTests(dir,check);runGuideTests(dir,check);runChannelDockTests(dir,check);report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_VOICE_ONLY","")=="1"){
   runVoiceCaptureTests(check);runVoiceUITests(dir,check);runVoiceActionTests(dir,check);runVoiceTargetTests(dir,check);runVoiceCatalogTests(dir,check);runVoiceControlsTests(dir,check);report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_PIANO_ONLY","")=="1"){
   runPianoParityTests(dir,check);report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_EQ_ONLY","")=="1"){
   runRecoveryEQTests(dir,check);if(SystemStats::getEnvironmentVariable("PVLSE_QA_CRASH_STAGE","").isEmpty()){runDeviceEditorTests(dir,check);runChannelNavigationTests(dir,check);}
   report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
 }
 runAudioExportTests(dir,check);
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_EXPORT_ONLY","")=="1"){report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;}
 runRulerTests(dir,check);runGuideTests(dir,check);runChannelDockTests(dir,check);runVoiceCaptureTests(check);runVoiceUITests(dir,check);runVoiceActionTests(dir,check);runVoiceTargetTests(dir,check);runVoiceCatalogTests(dir,check);runVoiceControlsTests(dir,check);runPianoParityTests(dir,check);runRecoveryEQTests(dir,check);runRackTests(dir,check);runDiscoveryTests(dir,check);runWorkflowTests(dir,check);runEditingTests(dir,check);runTimeTests(dir,check);runAutomationTests(dir,check);runHarmonyTests(dir,check);runRenderWarpTests(dir,check);runTakeTests(dir,check);runDeviceEditorTests(dir,check);runArrangementSafetyTests(dir,check);runClipTrimTests(dir,check);runShortcutRegressionTests(dir,check);runChannelNavigationTests(dir,check);runExternalAutomationTests(dir,check);runMasteringLoadTests(dir,check);runArrangementHeightTests(dir,check);runMasterPluginTests(dir,check);runDeviceOrderTests(dir,check);runPaintTests(dir,check);newProject(true);
 check(visibleTracks().size()==4,"Proyecto inicial con cuatro pistas");
 auto initial=tracksList().size();keyPressed(KeyPress('t',ModifierKeys::ctrlModifier,0));check(tracksList().size()==initial+1,"Ctrl+T crea pista de audio");keyPressed(KeyPress('t',ModifierKeys::ctrlModifier|ModifierKeys::shiftModifier,0));check(tracksList().size()==initial+2&&(bool)track()->state.getProperty("pvlseMidi"),"Ctrl+Shift+T crea pista MIDI");
 selA=4;selB=8;keyPressed(KeyPress('m',ModifierKeys::ctrlModifier|ModifierKeys::shiftModifier,0));check(midiClip()!=nullptr,"Ctrl+Shift+M inserta clip MIDI");
 focus=arrangement;int before=track()->getClips().size();keyPressed(KeyPress('d',ModifierKeys::ctrlModifier,0));check(track()->getClips().size()==before+1,"Ctrl+D duplica clip");marker=10;keyPressed(KeyPress('e',ModifierKeys::ctrlModifier,0));check(track()->getClips().size()==before+2,"Ctrl+E divide clip");
 keyPressed(KeyPress('4',ModifierKeys::ctrlModifier,0));check(!snap,"Ctrl+4 desactiva rejilla");keyPressed(KeyPress('4',ModifierKeys::ctrlModifier,0));
 selectTrack(0);selectClip(track()->getClips()[0]);focus=notes;piano.selection.clear();auto* note=midiClip()->getSequence().getNotes()[0];piano.selection.add(note->state);int pitch=note->getNoteNumber();keyPressed(KeyPress(KeyPress::upKey,ModifierKeys::shiftModifier,0));check(note->getNoteNumber()==pitch+12,"Shift+Arriba transpone una octava en piano roll");
 focus=arrangement;selectTimeRange(0,16,0,0);keyPressed(KeyPress('l',ModifierKeys::ctrlModifier,0));check(edit->getTransport().looping,"Ctrl+L activa loop");edit->getTransport().looping=false;
 focus=arrangement;selectTrack(0);selectClip(track()->getClips()[0]);duplicate();selected.clear();for(auto* c:track()->getClips())selected.add(c);keyPressed(KeyPress('j',ModifierKeys::ctrlModifier,0));check(track()->getClips().size()==1&&midiClip()&&midiClip()->getSequence().getNotes().size()==32,"Ctrl+J consolida clips MIDI conservando 32 notas");
 if(SystemStats::getEnvironmentVariable("PVLSE_QA_FAST","")!="1"){
 // Every compiled-in processor is created and run using the exact source used in the deliverable.
 struct PH:AudioPlayHead{Optional<PositionInfo> getPosition()const override{PositionInfo p;p.setBpm(140);p.setIsPlaying(true);p.setTimeInSeconds(0);p.setPpqPosition(0);return p;}} ph;
 auto probe=[&](String name,std::unique_ptr<AudioProcessor> p,bool synth){Logger::writeToLog("QA BEGIN "+name);
  p->setPlayConfigDetails(synth?0:2,2,48000,256);p->setPlayHead(&ph);p->prepareToPlay(48000,256);AudioBuffer<float> b(jmax(2,jmax(p->getTotalNumInputChannels(),p->getTotalNumOutputChannels())),256);MidiBuffer m;bool finite=true;float peak=0;for(int block=0;block<16;block++){b.clear();if(!synth)for(int ch=0;ch<2;ch++)for(int n=0;n<256;n++)b.setSample(ch,n,.1f*std::sin(float((block*256+n)*.057)));m.clear();if(block==0)m.addEvent(MidiMessage::noteOn(1,36,(uint8)100),0);if(block==12)m.addEvent(MidiMessage::noteOff(1,36),0);p->processBlock(b,m);for(int ch=0;ch<b.getNumChannels();ch++)for(int n=0;n<256;n++){float x=b.getSample(ch,n);finite&=std::isfinite(x);peak=jmax(peak,std::abs(x));}}
  MemoryBlock state;p->getStateInformation(state);p->setStateInformation(state.getData(),(int)state.getSize());check(finite&&state.getSize()>0,name+" DSP finito / estado " +String((int)state.getSize())+" bytes / pico "+String(peak,5));
  if(p->hasEditor()){std::unique_ptr<AudioProcessorEditor> ed(p->createEditorIfNeeded());check(ed&&ed->getWidth()>0&&ed->getHeight()>0,name+" interfaz original construida");if(ed&&(name=="Peerk Kick Engine"||name=="Peerk Acid Engine")){auto shot=ed->createComponentSnapshot(ed->getLocalBounds());FileOutputStream output(dir.getChildFile(name=="Peerk Kick Engine"?"Kick_Nativo.png":"Acid_Nativo.png"));PNGImageFormat png;png.writeImageToStream(shot,output);}}
  p->setPlayHead(nullptr);p->releaseResources();
 };
 probe("Peerk Kick Engine",makeKick(),true);probe("Peerk Acid Engine",makeAcid(),true);for(auto& e:catalogEntries)probe(e.name,e.factory(),e.synth);
 auto vst=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Peerk Snare Engine.vst3");if(vst.exists()){AudioPluginFormatManager manager;manager.addDefaultFormats();OwnedArray<PluginDescription> descriptions;for(auto* f:manager.getFormats())f->findAllTypesForFile(descriptions,vst.getFullPathName());check(!descriptions.isEmpty(),"Host VST3 identifica un plugin externo real");if(!descriptions.isEmpty()){String error;auto instance=manager.createPluginInstance(*descriptions[0],48000,256,error);check(instance!=nullptr,"Host VST3 carga plugin externo: "+error);if(instance)probe("VST3 externo / "+descriptions[0]->name,std::move(instance),descriptions[0]->isInstrument);}}

 }
 // Actual engine offline rendering and persisted native instrument restoration.
 newProject(true);edit->getTransport().stop(false,false);selectTrack(0);auto* native=dynamic_cast<InstrumentBridge*>(track()->pluginList[0]);check(native!=nullptr,"Kick integrado en pista sin VST3 externo");float changed=.37f;if(native&&native->params.size())native->params[0]->parameter->setParameter(changed,sendNotification);
 {String err;auto xml=RackEngine::readADG(dir.getChildFile("Test_Macro_Utility.adg"),err);ValueTree v(te::IDs::PLUGIN);v.setProperty(te::IDs::type,NativeRack::xmlTypeName,nullptr);v.setProperty("adgXML",xml,nullptr);v.setProperty("adgBase",dir.getFullPathName(),nullptr);v.setProperty("adgName","Utility Test",nullptr);auto p=edit->getPluginCache().createNewPlugin(v);if(auto* rack=dynamic_cast<NativeRack*>(raw(p))){rack->params[0]->parameter->setParameter(80,sendNotification);tracksList()[3]->pluginList.insertPlugin(p,0,nullptr);}check(dynamic_cast<NativeRack*>(tracksList()[3]->pluginList[0])!=nullptr,"ADG crea dispositivo nativo dentro de la pista");}
 project=dir.getChildFile("QA_project.pvlse");check(te::EditFileOperations(*edit).saveAs(project,true),"Guardar proyecto");everSaved=true;
 WavAudioFormat wav;te::Renderer::Parameters rp(*edit);rp.tracksToDo.setRange(0,te::getAllTracks(*edit).size(),true);rp.audioFormat=&wav;rp.destFile=dir.getChildFile("PVLSE_Demo_140_BPM.wav");rp.sampleRateForAudio=48000;rp.bitDepth=24;rp.canRenderInMono=false;rp.time={TP(0),TP(seconds(16))};rp.endAllowance=TD(.1);rp.useMasterPlugins=true;
 auto rendered=renderDetached("Validacion",rp);check(rendered.existsAsFile()&&rendered.getSize()>10000,"Exportacion offline WAV 48k / 24bit");if(rendered.existsAsFile()){std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(rendered));bool valid=reader&&reader->lengthInSamples>100;float peak=0;if(valid){AudioBuffer<float>b(2,4096);for(int64 pos=0;pos<reader->lengthInSamples;pos+=4096){int n=int(std::min<int64>(4096,reader->lengthInSamples-pos));reader->read(&b,0,n,pos,true,true);for(int ch=0;ch<2;ch++)for(int i=0;i<n;i++){float x=b.getSample(ch,i);valid&=std::isfinite(x);peak=jmax(peak,std::abs(x));}}}check(valid&&peak>.001&&peak<10,"Audio exportado finito y audible; pico "+String(peak,6));}
 load(project);check(visibleTracks().size()==4,"Reabrir conserva pistas");check(dynamic_cast<KickInstrument*>(tracksList()[0]->pluginList[0])!=nullptr,"Reabrir recupera Kick nativo");check(dynamic_cast<AcidInstrument*>(tracksList()[1]->pluginList[0])!=nullptr,"Reabrir recupera Acid nativo");if(auto* restored=dynamic_cast<InstrumentBridge*>(tracksList()[0]->pluginList[0]))check(std::abs(restored->val(0)-changed)<.001f,"Reabrir conserva el valor modificado del instrumento");
 if(auto* rack=dynamic_cast<NativeRack*>(tracksList()[3]->pluginList[0]))check(std::abs(rack->val(0)-80)<.001f&&rack->rack().originalXML.contains("StereoGain"),"Reabrir conserva XML y macros del rack");else check(false,"Reabrir recupera rack nativo");
 if(rendered.existsAsFile()){importFiles({rendered.getFullPathName()},2,0);check(tracksList()[2]->getClips().size()>0,"Importacion de audio real");}
 selectTrack(0);selectClip(track()->getClips()[0]);detailMidi=true;resized();timeline.repaint();piano.repaint();auto img=createComponentSnapshot(getLocalBounds());FileOutputStream imageFile(dir.getChildFile("PVLSE_1.0.1_Preview.png"));PNGImageFormat png;check(png.writeImageToStream(img,imageFile),"Captura de interfaz real");
 selectMaster();addDevice({"Utility",Utility::xmlTypeName});addDevice({"Saturator",Saturator::xmlTypeName});browserSection.setSelectedId(3,dontSendNotification);browser.refresh();if(chain.onChange)chain.onChange();setStatus("MASTER / cadena de efectos de audio");auto masterImage=createComponentSnapshot(getLocalBounds());FileOutputStream masterImageFile(dir.getChildFile("PVLSE_1.0.1_Master.png"));check(png.writeImageToStream(masterImage,masterImageFile),"Captura de Master y seccion de efectos");
 report.add("FAILURES "+String(fails));dir.getChildFile("validation.txt").replaceWithText(report.joinIntoString("\n"));return fails?1:0;
}

bool Main::keyStateChanged(bool,Component*){
 if(automationKeyHeld&&!KeyPress::isKeyCurrentlyDown('A'))automationKeyHeld=false;
 if(!ModifierKeys::getCurrentModifiers().isCtrlDown())piano.chopSources.clear();bool used=false;for(auto i=heldKeys.begin();i!=heldKeys.end();){if(!KeyPress::isKeyCurrentlyDown(i->first)){i->second.first->injectLiveMidiMessage(MidiMessage::noteOff(1,i->second.second),te::notMPE);i=heldKeys.erase(i);used=true;}else ++i;}return used;}

void Main::importRack(const File& file,int ti,bool dropped){if(!masterSelected&&isPositiveAndBelow(ti,tracksList().size())&&isFrozen(tracksList()[ti])){setStatus("Descongela la pista antes de insertar un rack");return;}String error;auto xml=RackEngine::readADG(file,error);if(xml.isEmpty()){setStatus("Preset: "+error);return;}installRack(xml,file,ti,dropped);}
void Main::installRack(String xml,const File& file,int ti,bool dropped){if(auto doc=parseXML(xml);doc&&doc->hasTagName("Ableton")&&(xml.contains("<Operator ")||xml.contains("<MidiChord ")||xml.contains("<DrumBuss ")||xml.contains("<StringStudio ")||xml.contains("<Drift ")||xml.contains("<InstrumentMeld ")||xml.contains("<InstrumentVector ")))if(auto native=pvlseRack::convert(*doc)){if(auto level=pvlseRack::bankTrim(xml))native->setAttribute("bankTrim",*level);if(native->getStringAttribute("name").isEmpty())native->setAttribute("name",file.getFileNameWithoutExtension());xml=native->toString();}RackEngine parsed;if(!parsed.load(xml,file.getParentDirectory())){setStatus(parsed.description());return;}if((masterSelected||(isPositiveAndBelow(ti,tracksList().size())&&tracksList()[ti]->state.hasProperty("pvlseReturn")))&&(parsed.synth||parsed.midiEffect)){setStatus("Este rack requiere una pista MIDI");return;}transaction();if(!masterSelected){edit->ensureNumberOfAudioTracks(ti+1);selectTrack(ti);}ValueTree state(te::IDs::PLUGIN);state.setProperty(te::IDs::type,NativeRack::xmlTypeName,nullptr);state.setProperty("adgXML",xml,nullptr);state.setProperty("adgBase",file.getParentDirectory().getFullPathName(),nullptr);state.setProperty("adgName",file.getFileNameWithoutExtension(),nullptr);auto p=edit->getPluginCache().createNewPlugin(state);if(!p){setStatus("No se pudo crear el rack");return;}
 int index=-1;
 if(parsed.synth){
    index=placeInstrument(p,dropped);
    if(index<0)return;
 }else{
    auto& list=currentPlugins();
    index=masterSelected?list.size():parsed.midiEffect?0:jmax(0,list.indexOf(track()->getVolumePlugin()));
    list.insertPlugin(p,index,nullptr);
 }
 detailMidi=false;reopenDetail();refreshChain(index);setStatus("Preset: "+String(parsed.approximated)+" emulados / "+String(parsed.blocked)+" pendientes; informe en el editor");}

void Main::scan(){if(!discovery)return;PopupMenu menu;bool busy=discovery->running();menu.addItem(1,"Buscar bibliotecas de Ableton y VST3 en todo el PC",!busy);menu.addItem(2,juce::String::fromUTF8("Añadir carpeta..."),!busy);menu.addItem(3,"Informe de deteccion");menu.addItem(4,"Gestionar plugins VST3...",!busy);menu.addItem(5,"Cancelar busqueda",busy);menu.addSeparator();menu.addItem(6,"Buscar automaticamente al abrir",true,discovery->automatic());menu.addItem(7,"Reintentar plugins descartados",!busy);auto action=pvlseui::showMenu(menu);if(action==1||action==7){discovery->start(action==7,{},true);setStatus("Buscando VST3 y contenido de Ableton...");}if(action==2){FileChooser chooser(juce::String::fromUTF8("Añadir carpeta de plugins, Packs o samples"),File::getSpecialLocation(File::userDocumentsDirectory));if(chooser.browseForDirectory()){discovery->addFolder(chooser.getResult());discovery->start();}}if(action==3){auto* info=new TextEditor;info->setReadOnly(true);info->setMultiLine(true);auto snapshot=discovery->snapshot({},0);info->setText(snapshot.report.isNotEmpty()?snapshot.report:snapshot.status);info->setSize(840,550);windows.add(new FloatWindow("Biblioteca / deteccion",info));}if(action==4)managePlugins();if(action==5){discovery->cancel();setStatus("Cancelando busqueda...");}if(action==6)discovery->setAutomatic(!discovery->automatic());}

#include "ArrangementChannels.cpp.h"
#include "GroupMasterPeak.cpp.h"
#include "Workflow.cpp.h"
#include "WorkflowUI.cpp.h"
#include "ChannelMixer.cpp.h"
#include "MixConsole.cpp.h"
#include "EditingTools.cpp.h"
#include "StemExtraction.cpp.h"
#include "../Tests/Stems/Integration.cpp.h"
#include "TimeEditing.cpp.h"
#include "TrackRender.cpp.h"
#include "LinkedPrint.cpp.h"
#include "AudioExport.cpp.h"
#include "../Tests/AudioExportTests.h"
#include "WarpTools.cpp.h"
#include "NativeGraphPanel.cpp.h"
#include "EqualiserPanel.cpp.h"
#include "RecoveryUI.cpp.h"
#include "DeviceEditors.cpp.h"
#include "Harmony.cpp.h"
#include "PianoRoll.cpp.h"
#include "PianoTime.cpp.h"
#include "History.cpp.h"
#include "EditingSafety.cpp.h"
#include "TakeTools.cpp.h"
#include "Automation.cpp.h"
#include "Timeline.cpp.h"
#include "ArrangementDisplay.cpp.h"
#include "../Tests/ArrangementRulerTests.h"
#include "../Tests/ArrangementGuideTests.h"
#include "../Tests/ChannelDockTests.h"
#include "MidiExport.cpp.h"
#include "../Tests/ArrangementPaintTests.h"
#include "../Tests/WorkflowTests.h"
#include "../Tests/EditingTests.h"

var Browser::getDragSourceDescription(const SparseSet<int>& rows){if(rows.size()&&isPositiveAndBelow(rows[0],shown.size()))return app.itemDescription(shown[rows[0]]);return{};}

#include "../Tests/TimeTests.h"


#include "../Tests/AutomationTests.h"

#include "../Tests/HarmonyTests.h"

#include "../Tests/RenderWarpTests.h"
#include "../Tests/FactoryTempoChecks.h"

#include "../Tests/TakeTests.h"

#include "../Tests/DeviceEditorTests.h"
#include "../Tests/RecoveryEQTests.h"

#include "../Tests/ArrangementSafetyTests.h"
#include "../Tests/ClipTrimTests.h"

#include "Consolidate.cpp.h"
#include "../Tests/ShortcutRegressionTests.h"

#include "../Tests/ChannelNavigationTests.h"

#include "../Tests/ExternalAutomationTests.h"
#include "../Tests/MasteringLoadTests.h"
#include "../Tests/ArrangementHeightTests.h"

#include "../Tests/MasterPluginTests.h"

#include "../Tests/DeviceOrderTests.h"

#include "../Tests/PianoParityTests.h"

#include "VoiceActions.cpp.h"
#include "VoiceUI.cpp.h"
#include "../Tests/VoiceActionsTests.h"
#include "../Tests/VoiceUITests.h"

#include "VoiceCatalogActions.cpp.h"
#include "VoiceTargetActions.cpp.h"
#include "VoiceControls.cpp.h"


#include "../Tests/VoiceTargetTests.h"
#include "../Tests/VoiceCatalogTests.h"
#include "../Tests/VoiceControlsTests.h"

void Main::runPerformanceChecks(const File& dir,std::function<void(bool,String)> check){
#include "../Tests/Performance/EngineChecks.h"
}
