#include "ClipWaveform.h"
// PVLSE integration of the SoundCraft adaptations and native Tracktion clip controls.
void Main::refreshEditing(){navigator.repaint();resized();}

namespace {
int audioSourceKey(te::WaveAudioClip& clip) {
    const int root = clip.getLoopInfo().getRootNote();
    const int source = int(clip.state.getProperty("pvlseSourceKey", root >= 0 ? root % 12 : -1));
    return isPositiveAndBelow(source, 12) ? source : -1;
}

double audioPitch(te::WaveAudioClip& clip) {
    return clip.getAutoPitch() && clip.getLoopInfo().getRootNote() >= 0
        ? double(clip.getTransposeSemiTones(true)) : double(clip.getPitchChange());
}
}

void ClipEditor::refreshPitch(te::WaveAudioClip& clip) {
    const int origin = audioSourceKey(clip);
    const double semitones = audioPitch(clip);
    pitch.setValue(semitones, dontSendNotification);
    sourceKey.setSelectedId(origin + 1, dontSendNotification);
    destinationKey.setEnabled(origin >= 0);
    destinationKey.setSelectedId(origin < 0 ? 0 : clipTonality::soundingKey(origin, semitones) + 1,
                                 dontSendNotification);
}

void ClipEditor::setPitch(te::WaveAudioClip& clip, double semitones) {
    if (clip.getTimeStretchMode() == te::TimeStretcher::disabled)
        clip.setTimeStretchMode(te::TimeStretcher::soundtouchBetter);
    clip.setAutoPitch(false);
    clip.setPitchChange(float(semitones));
    refreshPitch(clip);
    app.timeline.repaint();
    repaint();
}

ClipEditor::ClipEditor(Main& owner):app(owner){
    setWantsKeyboardFocus(true);
    Slider* controls[]{&gain,&pan,&pitch,&fadeIn,&fadeOut};const char* names[]{"GANANCIA / dB","PANORAMA","TONO / semitonos","FADE IN / ms","FADE OUT / ms"};
    for(int i=0;i<5;++i){auto* slider=controls[i];addAndMakeVisible(slider);slider->setSliderStyle(Slider::LinearHorizontal);slider->setTextBoxStyle(Slider::TextBoxRight,false,66,24);slider->setNumDecimalPlacesToDisplay(i==1?2:1);
        auto* label=labels.add(new Label);label->setText(names[i],dontSendNotification);label->setFont(Font(11));addAndMakeVisible(label);slider->onDragStart=[this]{if(keep)app.transaction();};}
    gain.setRange(-60,24,.1);pan.setRange(-1,1,.01);pitch.setRange(-48,48,.01);fadeIn.setRange(0,60000);fadeOut.setRange(0,60000);
    pitch.setNumDecimalPlacesToDisplay(2);
    pitch.setDoubleClickReturnValue(true, 0);
    pitch.setTooltip(String::fromUTF8("Transposición manual en semitonos. 0,01 equivale a un cent. Doble clic para volver a cero."));
    for (auto* box : { &sourceKey, &destinationKey }) {
        addAndMakeVisible(box);
        for (int n = 0; n < 12; ++n)
            box->addItem(MidiMessage::getMidiNoteName(n, true, false, 3), n + 1);
    }
    sourceKey.setTextWhenNothingSelected("Sin indicar");
    destinationKey.setTextWhenNothingSelected("-");
    sourceKey.setTooltip(String::fromUTF8("Tónica de la muestra a cero semitonos. Indicar el origen conserva el sonido."));
    destinationKey.setTooltip(String::fromUTF8("Transponer a esta tónica manteniendo el tempo y la afinación fina."));
    auto label = [this](Label& field, const String& title) {
        field.setText(title, dontSendNotification);
        field.setFont(Font(11));
        addAndMakeVisible(field);
    };
    label(shapeLabel, "CURVA DE FADE");
    label(sourceLabel, String::fromUTF8("TÓNICA DE ORIGEN"));
    label(destinationLabel, String::fromUTF8("TÓNICA DE DESTINO"));
    sourceKey.onChange = [this] {
        auto* clip = dynamic_cast<te::WaveAudioClip*>(keep.get());
        const int chosen = sourceKey.getSelectedId() - 1;
        if (!clip || updating || chosen < 0 || !isEnabled()) return;
        app.transaction("Indicar tonica de origen");
        clip->state.setProperty("pvlseSourceKey", chosen, &app.edit->getUndoManager());
        refreshPitch(*clip);
    };
    destinationKey.onChange = [this] {
        auto* clip = dynamic_cast<te::WaveAudioClip*>(keep.get());
        if (!clip || updating || !isEnabled()) return;
        const double current = audioPitch(*clip);
        const auto next = clipTonality::targetPitch(audioSourceKey(*clip), destinationKey.getSelectedId() - 1,
                                                    current, -48, 48);
        if (!next || *next == current) { refreshPitch(*clip); return; }
        app.transaction("Cambiar tonalidad del clip de audio");
        setPitch(*clip, *next);
    };
    auto change=[this](int which){if(updating)return;auto* c=dynamic_cast<te::WaveAudioClip*>(keep.get());if(!c)return;
        if(which==0)c->setGainDB(float(gain.getValue()));if(which==1)c->setPan(float(pan.getValue()));
        if(which==2){if(pitch.getThumbBeingDragged()<0)app.transaction("Afinar clip de audio");setPitch(*c,pitch.getValue());return;}
        if(which==3){c->setAutoCrossfade(false);c->setFadeIn(TD(fadeIn.getValue()/1000.));}
        if(which==4){c->setAutoCrossfade(false);c->setFadeOut(TD(fadeOut.getValue()/1000.));}app.timeline.repaint();repaint();};
    for(int i=0;i<5;++i)controls[i]->onValueChange=[change,i]{change(i);};
    for(auto* c:std::initializer_list<Component*>{&shape,&reverse,&warp,&tools,&crossfade,&locate,&markers})addAndMakeVisible(c);
    shape.addItemList({"Lineal","Potencia constante","Concava","Curva S"},1);
    shape.onChange=[this]{if(updating)return;if(auto* c=dynamic_cast<te::WaveAudioClip*>(keep.get())){app.transaction();auto type=te::AudioFadeCurve::Type(shape.getSelectedId());c->setFadeInType(type);c->setFadeOutType(type);app.timeline.repaint();repaint();}};
    reverse.onClick=[this]{if(auto* c=dynamic_cast<te::WaveAudioClip*>(keep.get())){app.transaction();c->setIsReversed(reverse.getToggleState());app.timeline.repaint();}};
    warp.onClick=[this]{if(auto* c=dynamic_cast<te::WaveAudioClip*>(keep.get())){app.transaction();if(!warp.getToggleState())c->setAutoTempo(false);else{
        AlertWindow dialog("BPM del sample","Indica el tempo original de la muestra.",AlertWindow::NoIcon);dialog.addTextEditor("bpm",String(app.bpm(),2),"BPM");dialog.addButton("Aplicar",1);dialog.addButton("Cancelar",0);
        if(dialog.runModalLoop()==1)app.stretchClip(*c,dialog.getTextEditorContents("bpm").getDoubleValue());}refresh(c);app.timeline.repaint();}};
    markers.onClick=[this]{app.openWarp();};tools.onClick=[this]{app.audioToolsMenu();};crossfade.onClick=[this]{app.crossfadeSelection();};locate.onClick=[this]{if(auto* c=dynamic_cast<te::WaveAudioClip*>(keep.get()))c->getSourceFileReference().getFile().revealToUser();};
    tools.setTooltip("Normalizar, quitar DC, dividir silencios o transitorios y cuantizar audio mediante cortes");
    crossfade.setTooltip("Crea un crossfade entre dos clips de audio solapados de la misma pista");
}
void ClipEditor::refresh(te::WaveAudioClip* c){
    ScopedValueSetter<bool> guard(updating,true);
    const auto duration = c ? c->getPosition().getLength().inSeconds() : 0.0;
    if (keep.get() != c)
    {
        selection = {};
        zoomHistory.clear();
        drag = Drag::none;
        pausedFollow = false;
        playX = -1;
        view = {0.0, duration};
    }
    keep=c;
    if(c) setView(view.getStart(),view.getLength());setEnabled(c!=nullptr&&!app.isFrozen(c?dynamic_cast<te::AudioTrack*>(c->getTrack()):nullptr));if(!c){repaint();return;}
    gain.setValue(c->getGainDB(),dontSendNotification);pan.setValue(c->getPan(),dontSendNotification);refreshPitch(*c);
    double max=jmax(.1,c->getPosition().getLength().inSeconds()*1000.);fadeIn.setRange(0,max);fadeOut.setRange(0,max);
    fadeIn.setValue(c->getFadeIn().inSeconds()*1000.,dontSendNotification);fadeOut.setValue(c->getFadeOut().inSeconds()*1000.,dontSendNotification);
    if(c->getFadeInType()==c->getFadeOutType())shape.setSelectedId(int(c->getFadeInType()),dontSendNotification);else{shape.setSelectedId(0,dontSendNotification);shape.setText("Formas distintas",dontSendNotification);}reverse.setToggleState(c->getIsReversed(),dontSendNotification);warp.setToggleState(c->getAutoTempo(),dontSendNotification);repaint();
}
void ClipEditor::resized(){
    int w=getWidth();tools.setBounds(10,7,142,26);crossfade.setBounds(160,7,110,26);locate.setBounds(278,7,88,26);
    markers.setBounds(374,7,150,26);reverse.setBounds(w-220,7,95,26);warp.setBounds(w-122,7,114,26);
    const int y = jmax(38, getHeight() - 116);
    const int usable = jmax(0, w - 20);
    const std::array<Component*, 3> upper{ &gain, &pan, &pitch };
    for (int i = 0; i < 3; ++i) {
        const int x = 10 + usable * i / 3, width = usable * (i + 1) / 3 + 10 - x - 8;
        labels[i]->setBounds(x, y, width, 16);
        upper[i]->setBounds(x, y + 18, width, 28);
    }
    const std::array<Component*, 5> lower{ &fadeIn, &fadeOut, &shape, &sourceKey, &destinationKey };
    const std::array<Label*, 5> captions{ labels[3], labels[4], &shapeLabel, &sourceLabel, &destinationLabel };
    for (int i = 0; i < 5; ++i) {
        const int x = 10 + usable * i / 5, width = usable * (i + 1) / 5 + 10 - x - 8;
        captions[i]->setBounds(x, y + 54, width, 16);
        lower[i]->setBounds(x, y + 73, width, 27);
    }
}
#include "ClipWaveEditor.cpp.h"

// Memory locations follow SoundCraft's point/selection model; stored in the PVLSE edit for undo/save.
ValueTree Main::locatorRoot(bool create){auto root=edit->state.getChildWithName("PVLSE_LOCATORS");if(!root.isValid()&&create){root=ValueTree("PVLSE_LOCATORS");edit->state.addChild(root,-1,&edit->getUndoManager());}return root;}
ValueTree Main::addLocator(String name,double start,double end){
    if(!std::isfinite(start)||!std::isfinite(end))return {};transaction();auto root=locatorRoot();ValueTree location("LOCATION");
    location.setProperty("id",Uuid().toString(),nullptr);location.setProperty("name",name.trim().isEmpty()?"Localizador "+String(root.getNumChildren()+1):name,nullptr);
    location.setProperty("beat",jmax(0.,start),nullptr);location.setProperty("end",end>start?end:-1.,nullptr);root.addChild(location,-1,&edit->getUndoManager());navigator.repaint();return location;
}
void Main::recallLocator(ValueTree location){if(!location.isValid())return;marker=jmax(0.,double(location["beat"]));edit->getTransport().setPosition(TP(seconds(marker)));
    if(double(location["end"])>marker){selA=marker;selB=double(location["end"]);edit->getTransport().setLoopRange({TP(seconds(selA)),TP(seconds(selB))});}
    if(marker<leftBeat||marker>leftBeat+contentWidth()/pxBeat)leftBeat=jmax(0.,marker-1);timeline.repaint();navigator.repaint();}
void Main::stepLocator(int direction){auto root=locatorRoot(false);ValueTree choice;double current=beats(edit->getTransport().getPosition()),best=direction>0?1.e100:-1.;
    for(auto location:root){double b=location["beat"];if(direction>0?b>current+1.e-5&&b<best:b<current-1.e-5&&b>best){best=b;choice=location;}}
    if(choice.isValid())recallLocator(choice);}
void Main::locatorMenu(ValueTree target){
    PopupMenu menu;menu.addItem(1,"Crear localizador aqui");menu.addItem(2,"Guardar seleccion temporal",selB>selA);menu.addItem(3,"Renombrar",target.isValid());menu.addItem(4,"Eliminar",target.isValid());menu.addSeparator();
    auto root=locatorRoot(false);int index=0;for(auto location:root)menu.addItem(100+index++,location["name"].toString()+" / "+String(double(location["beat"])/4.+1,2));
    int action=pvlseui::showMenu(menu);if(action==1||action==2||action==3){AlertWindow dialog("Localizador","Nombre",AlertWindow::NoIcon);dialog.addTextEditor("name",action==3?target["name"].toString():String("Localizador ")+String(root.getNumChildren()+1));dialog.addButton("Guardar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));
        if(dialog.runModalLoop()==1){if(action==3){transaction();target.setProperty("name",dialog.getTextEditorContents("name"),&edit->getUndoManager());}else addLocator(dialog.getTextEditorContents("name"),action==2?selA:marker,action==2?selB:-1.);}}
    if(action==4){transaction();root.removeChild(target,&edit->getUndoManager());}if(action>=100&&action<100+root.getNumChildren())recallLocator(root.getChild(action-100));navigator.repaint();
}
ArrangementNavigator::ArrangementNavigator(Main& owner):app(owner){for(auto* b:{&previous,&next,&add,&list}){addAndMakeVisible(b);b->setWantsKeyboardFocus(false);}previous.onClick=[this]{app.stepLocator(-1);};next.onClick=[this]{app.stepLocator(1);};add.onClick=[this]{app.addLocator({},app.beats(app.edit->getTransport().getPosition()));};list.onClick=[this]{app.locatorMenu();};}
double ArrangementNavigator::endBeat()const{double end=32;if(!app.edit)return end;for(auto* t:app.tracksList())for(auto* c:t->getClips())end=jmax(end,app.beats(c->getPosition().getEnd())+4.);for(auto loc:app.locatorRoot(false))end=jmax(end,double(loc["beat"])+4.);return jmax(end,app.leftBeat+app.contentWidth()/app.pxBeat);}
void ArrangementNavigator::resized(){int x=getWidth()-app.controlsWidth;previous.setBounds(x+8,7,28,27);next.setBounds(x+40,7,28,27);add.setBounds(x+73,7,61,27);list.setBounds(x+139,7,115,27);}
void ArrangementNavigator::paint(Graphics& g){g.fillAll(palette::bg);if(!app.edit)return;int cw=app.contentWidth();double total=endBeat();
    g.setColour(palette::line);g.fillRect(0,0,cw,17);auto tracks=app.tracksList();int rows=jmax(1,tracks.size());
    for(int row=0;row<tracks.size();++row){auto colour=tracks[row]->getColour();if(colour.isTransparent())colour=palette::accent;g.setColour(colour.withAlpha(.8f));for(auto* c:tracks[row]->getClips())g.fillRect(Rectangle<float>(float(app.beats(c->getPosition().getStart())/total*cw),float(row)*16/rows,jmax(1.f,float(app.beats(c->getPosition().getEnd())-app.beats(c->getPosition().getStart()))/float(total)*cw),jmax(1.f,16.f/rows)));}
    float left=float(app.leftBeat/total*cw),width=float((cw/app.pxBeat)/total*cw);g.setColour(palette::text.withAlpha(.14f));g.fillRect(Rectangle<float>(left,0,width,17));g.setColour(palette::text);g.drawRect(Rectangle<float>(left,0,width,17),1);
    Graphics::ScopedSaveState save(g);g.reduceClipRegion(0,18,cw,24);g.setColour(palette::panel);g.fillRect(0,18,cw,24);for(auto location:app.locatorRoot(false)){float x=app.xAt(double(location["beat"]));if(x<-130||x>cw)continue;g.setColour(palette::accent);Path flag;flag.addTriangle(x,20,x+7,20,x,27);g.fillPath(flag);g.drawVerticalLine(int(x),19,42);g.setFont(11);g.drawText(location["name"].toString(),int(x)+9,21,116,19,Justification::centredLeft,true);}
}
ValueTree ArrangementNavigator::hit(float x)const{ValueTree result;double distance=130;for(auto location:app.locatorRoot(false)){double dx=x-app.xAt(double(location["beat"]));if(dx>=-5&&dx<distance){distance=dx;result=location;}}return result;}
void ArrangementNavigator::mouseMove(const MouseEvent& e){if(e.y<18&&e.x<app.contentWidth())setMouseCursor(palette::zoomCursor());else setMouseCursor(MouseCursor::NormalCursor);}
void ArrangementNavigator::mouseDown(const MouseEvent& event){if(event.x>=app.contentWidth())return;downX=event.position.x;overview=event.y<18;dragging={};
    if(overview){downY=event.y;overviewLeft=app.leftBeat;overviewScale=app.pxBeat;overviewEnd=endBeat();app.followPaused=true;double beat=double(event.x)/jmax(1,app.contentWidth())*overviewEnd;if(beat<app.leftBeat||beat>app.leftBeat+app.contentWidth()/app.pxBeat){app.leftBeat=jmax(0.,beat-app.contentWidth()/app.pxBeat*.5);overviewLeft=app.leftBeat;}app.timeline.repaint();repaint();return;}
    dragging=hit(event.position.x);if(event.mods.isPopupMenu()){app.marker=jmax(0.,app.arrangementGrid.quantize(app.beatAt(event.position.x),app.pxBeat));app.locatorMenu(dragging);dragging={};return;}
    if(dragging.isValid()){app.transaction();originalBeat=double(dragging["beat"]);app.recallLocator(dragging);}else{app.marker=jmax(0.,app.beatAt(event.position.x));app.edit->getTransport().setPosition(TP(app.seconds(app.marker)));app.timeline.repaint();}}
void ArrangementNavigator::mouseDrag(const MouseEvent& event){if(overview){double factor=std::pow(2.,(event.y-downY)/80.);app.pxBeat=jlimit(1.,Main::arrangementMaxZoom,overviewScale*factor);double centre=overviewLeft+app.contentWidth()/overviewScale*.5;app.leftBeat=jmax(0.,centre-app.contentWidth()/app.pxBeat*.5+(event.x-downX)*overviewEnd/jmax(1,app.contentWidth()));app.timeline.repaint();repaint();return;}if(dragging.isValid()){
    double next=jmax(0.,app.arrangementGrid.quantize(originalBeat+(event.x-downX)/app.pxBeat,app.pxBeat,event.mods.isAltDown())),old=double(dragging["beat"]),end=double(dragging["end"]);
    dragging.setProperty("beat",next,&app.edit->getUndoManager());if(end>old)dragging.setProperty("end",end+next-old,&app.edit->getUndoManager());repaint();}}
void ArrangementNavigator::mouseUp(const MouseEvent&){dragging={};overview=false;}
void ArrangementNavigator::mouseDoubleClick(const MouseEvent& event){if(event.x>=app.contentWidth())return;if(event.y<18){app.fit();repaint();return;}auto target=hit(event.position.x);if(target.isValid())app.locatorMenu(target);else app.addLocator({},jmax(0.,app.arrangementGrid.quantize(app.beatAt(event.position.x),app.pxBeat)));}

void Main::previewFile(const File& source){
 if(!preview)return;if(preview->original==source&&(preview->transport.isPlaying()||preview->pending)){preview->stop();setStatus("PREESCUCHA DETENIDA / "+source.getFileName());return;}
 preview->stop();preview->original=source;preview->sourceTempo=0;preview->tempoUsed=bpm();preview->loopBeats=0;
 std::unique_ptr<AudioFormatReader> info(format.createReaderFor(source));if(!info||info->lengthInSamples<=0){setStatus("Audio no compatible para preescucha");return;}
 double target=bpm();
 auto analysis=previewSync?sampletempo::analyse(engine,format,source,target):sampletempo::Analysis{};
 if(!analysis.bpm){preview->load(source,format);setStatus("PREESCUCHA ORIGINAL / "+source.getFileName());return;}
 const double beats=analysis.beats,sourceBpm=analysis.bpm;
 const double grid=quantizeImport?arrangementGrid.quantum(pxBeat):0;
 preview->sourceTempo=sourceBpm;preview->loopBeats=beats;
 auto cache=File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/PreviewCache");cache.createDirectory();
 auto key=String::toHexString((source.getFullPathName()+String(source.getSize())+String(source.getLastModificationTime().toMilliseconds())+String(target,5)+String(sourceBpm,5)+String(grid,7)+"sync24").hashCode64());auto output=cache.getChildFile(key+".wav");
 auto start=[this,source,output,target,beats]{if(!preview||preview->original!=source)return;preview->pending=false;if(!preview->load(output,format)){setStatus("No se pudo abrir la preescucha adaptada");return;}preview->setLooping(true);preview->tempoUsed=target;
  if(edit->getTransport().isPlaying()){double beat=this->beats(edit->getTransport().getPosition());preview->transport.setPosition(std::fmod(beat,beats)*60/target);}setStatus("PREESCUCHA / "+String(target,2)+" BPM / "+source.getFileName());};
 if(output.existsAsFile()){start();return;}
 preview->cancelled=std::make_shared<std::atomic<bool>>(false);auto cancel=preview->cancelled;preview->pending=true;setStatus("Adaptando preescucha al tempo...");
 Component::SafePointer<Main> safe(this);
 preview->workers.addJob([source,output,analysis=std::move(analysis),target,grid,cancel,safe,start]{
  bool ok=sampletempo::render(source,output,analysis,grid,target,[cancel]{return cancel->load();});
  if(cancel->load())return;MessageManager::callAsync([safe,cancel,ok,start]{if(!safe||cancel->load())return;if(ok)start();else{safe->preview->pending=false;safe->setStatus("No se pudo adaptar la preescucha");}});});
}


bool Main::crossfadeSelection(){if(!clipsEditable())return false;
    if(selected.size()!=2){setStatus("Selecciona dos clips de audio solapados en una pista");return false;}
    auto* a=dynamic_cast<te::WaveAudioClip*>(selected[0].get());auto* b=dynamic_cast<te::WaveAudioClip*>(selected[1].get());
    if(!a||!b||a->getTrack()!=b->getTrack())return false;if(a->getPosition().getStart()>b->getPosition().getStart())std::swap(a,b);
    double begin=b->getPosition().getStart().inSeconds(),end=a->getPosition().getEnd().inSeconds();
    if(end<=begin||end>b->getPosition().getEnd().inSeconds()||a->getPosition().getStart()>=b->getPosition().getStart()){setStatus("El final del primer clip debe solaparse con el inicio del segundo");return false;}
    transaction();a->setAutoCrossfade(false);b->setAutoCrossfade(false);a->setFadeOut(TD(end-begin));b->setFadeIn(TD(end-begin));a->setFadeOutType(te::AudioFadeCurve::convex);b->setFadeInType(te::AudioFadeCurve::convex);refreshEditing();timeline.repaint();setStatus("Crossfade de potencia constante: "+String((end-begin)*1000,1)+" ms");return true;
}

namespace editing {
struct PreparedAudio {te::Clip::Ptr original;File rendered,processed;double rate=48000;int64_t frames=0;std::vector<std::pair<int64_t,int64_t>> regions;};
class AudioJob {
    ThreadWithProgressWindow* window=nullptr;
public:
    std::function<void(AudioJob&)> operation;String error;bool success=false;
    explicit AudioJob(std::function<void(AudioJob&)> fn):operation(std::move(fn)){}
    bool threadShouldExit()const{return window&&window->threadShouldExit();}
    void setProgress(double p){if(window)window->setProgress(p);}
    void setStatusMessage(const String& text){if(window)window->setStatusMessage(text);}
    void run(){try{operation(*this);}catch(const std::exception& e){error=String("No se pudo procesar: ")+e.what();}catch(...){error="No se pudo procesar el audio";}}
    bool runThread(){
        if(JUCEApplication::getCommandLineParameters().startsWith("--qa-headless ")){run();return true;}
        struct Worker:ThreadWithProgressWindow{AudioJob& job;explicit Worker(AudioJob& j):ThreadWithProgressWindow("Procesando audio",true,true),job(j){}void run()override{job.run();}} worker(*this);
        window=&worker;bool complete=worker.runThread();window=nullptr;return complete;
    }
};

bool read(const File& file,AudioBuffer<float>& samples,double& rate,String& error){
    AudioFormatManager formats;formats.registerBasicFormats();std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
    if(!reader||reader->sampleRate<=0||!std::isfinite(reader->sampleRate)||reader->lengthInSamples<=0||reader->numChannels<1||reader->numChannels>16){error="Audio vacio, no compatible o con canales invalidos";return false;}
    // Limit the complete allocation to 256 MiB; reject before narrowing the sample count.
    if(reader->lengthInSamples>int64_t(1<<26)/reader->numChannels){error="El procesado admite hasta 256 MiB de audio decodificado por clip; divide este clip";return false;}
    rate=reader->sampleRate;samples.setSize(int(reader->numChannels),int(reader->lengthInSamples));if(!reader->read(&samples,0,samples.getNumSamples(),0,true,true)){error="No se pudo leer el audio completo";return false;}return true;
}
bool write(const File& file,const AudioBuffer<float>& samples,double rate){WavAudioFormat wav;auto stream=file.createOutputStream();if(!stream)return false;
    // JUCE WAV 32-bit is IEEE float: processing never clips peaks to an integer file range.
    std::unique_ptr<AudioFormatWriter> writer(wav.createWriterFor(stream.release(),rate,unsigned(samples.getNumChannels()),32,{},0));return writer&&writer->writeFromAudioSampleBuffer(samples,0,samples.getNumSamples());}
}

bool Main::processAudio(const AudioToolOptions& options){if(!clipsEditable())return false;
    if(edit->getTransport().isRecording()){setStatus("Deten la grabacion antes de procesar clips");return false;}
    if(options.action<AudioToolOptions::normalize||options.action>AudioToolOptions::invert)return false;
    auto selection=selected;std::vector<editing::PreparedAudio> ready;String error;
    auto media=project.getParentDirectory().getChildFile(project.getFileNameWithoutExtension()+"_Media");if(media.createDirectory().failed()){setStatus("No se pudo crear la carpeta de audio del proyecto");return false;}
    auto clean=[&]{for(auto& p:ready){p.rendered.deleteFile();if(p.processed!=p.rendered)p.processed.deleteFile();}};
    if(preview)preview->stop();edit->getTransport().stop(false,false);
    for(auto item:selection){auto* original=dynamic_cast<te::WaveAudioClip*>(item.get());if(!original)continue;
        if(original->getPosition().getLength().inSeconds()*48000.>double(1<<25)){clean();setStatus("Divide el clip antes de procesarlo: supera el limite de memoria");return false;}
        editing::PreparedAudio p;p.original=original;p.rendered=media.getNonexistentChildFile("Procesado",".wav",true);p.processed=p.rendered;
        // An isolated edit renders only the clip. Bus gain, channel FX and the Master cannot be baked twice.
        auto isolated=te::createEmptyEdit(engine,project);for(auto* t:te::getAudioTracks(*isolated))isolated->deleteTrack(t);
        isolated->tempoSequence.getTempo(0)->setBpm(bpm());isolated->getMasterVolumePlugin()->setVolumeDb(0);
        auto target=isolated->insertNewAudioTrack(te::TrackInsertPoint::getEndOfTracks(*isolated),nullptr);target->getVolumePlugin()->setVolumeDb(0);
        auto state=original->state.createCopy();te::EditItemID::remapIDs(state,nullptr,*isolated);auto* cloned=dynamic_cast<te::WaveAudioClip*>(target->insertClipWithState(state));
        if(!cloned){clean();setStatus("No se pudo preparar el clip");return false;}
        cloned->getSourceFileReference().setToDirectFileReference(original->getSourceFileReference().getFile(),false);cloned->setMuted(false);
        WavAudioFormat wav;te::Renderer::Parameters parameters(*isolated);parameters.allowedClips.add(cloned);parameters.tracksToDo.setRange(0,te::getAllTracks(*isolated).size(),true);
        parameters.audioFormat=&wav;parameters.destFile=p.rendered;parameters.sampleRateForAudio=48000;parameters.bitDepth=32;parameters.canRenderInMono=false;
        parameters.time=cloned->getPosition().time;parameters.endAllowance=TD(0);parameters.usePlugins=false;parameters.useMasterPlugins=false;
        auto result=renderDetached("Preparando clip",parameters);if(!result.existsAsFile()){p.rendered.deleteFile();clean();setStatus("No se pudo consolidar el clip para procesarlo");return false;}ready.push_back(std::move(p));
    }
    if(ready.empty()){setStatus("Selecciona un clip de audio");return false;}
    editing::AudioJob job([&](editing::AudioJob& task){
        for(size_t item=0;item<ready.size();++item){auto& p=ready[item];AudioBuffer<float> samples;if(task.threadShouldExit())return;
            if(!editing::read(p.rendered,samples,p.rate,task.error))return;p.frames=samples.getNumSamples();soundcraft::sanitize(samples);
            task.setStatusMessage("Clip "+String(int(item)+1)+" / "+String(int(ready.size())));
            if(options.action==AudioToolOptions::normalize)soundcraft::normalize(samples,options.targetDb);
            if(options.action==AudioToolOptions::removeDC)soundcraft::removeDC(samples);
            if(options.action==AudioToolOptions::invert)samples.applyGain(-1.f);
            if(options.action==AudioToolOptions::stripSilence){soundcraft::SilenceScan scan(options.thresholdDb,int64_t(jlimit(0.,10000.,options.gapMs)*p.rate/1000.));scan.push(samples);int64_t padding=int64_t(jlimit(0.,1000.,options.padMs)*p.rate/1000.);p.regions=scan.finish(padding,padding);}
            else if(options.action==AudioToolOptions::splitTransients||options.action==AudioToolOptions::quantizeTransients){auto hits=soundcraft::detectTransients(samples,p.rate,options.sensitivity,[&](double amount){task.setProgress((item+amount)/ready.size());return !task.threadShouldExit();});
                if(task.threadShouldExit())return;if(hits.empty()){task.error="No se han encontrado transitorios; no se han modificado los clips";return;}
                std::vector<int64_t> starts{0};for(int hit:hits)if(hit>0&&hit<samples.getNumSamples())starts.push_back(hit);starts.push_back(samples.getNumSamples());
                for(size_t i=1;i<starts.size();++i)if(starts[i]>starts[i-1])p.regions.emplace_back(starts[i-1],starts[i]);
            }else p.regions.emplace_back(0,samples.getNumSamples());
            if(p.regions.empty()){task.error="No hay regiones por encima del umbral; se conserva el clip original";return;}
            if(p.regions.size()>4096){task.error="Mas de 4096 cortes: reduce la sensibilidad o aumenta el silencio minimo";return;}
            if(options.action==AudioToolOptions::normalize||options.action==AudioToolOptions::removeDC||options.action==AudioToolOptions::invert){p.processed=media.getNonexistentChildFile("Audio_editado",".wav",true);if(!editing::write(p.processed,samples,p.rate)){task.error="No se pudo escribir el archivo procesado";return;}}
            task.setProgress(double(item+1)/ready.size());
        }task.success=!task.threadShouldExit();
    });
    bool completed=job.runThread();if(!completed||!job.success){clean();setStatus(job.error.isNotEmpty()?job.error:"Procesado cancelado; se conservan los clips originales");return false;}
    for(auto& p:ready)if(!p.original||!dynamic_cast<te::AudioTrack*>(p.original->getTrack())){clean();setStatus("La pista de origen ya no esta disponible");return false;}
    transaction();Array<te::Clip::Ptr> results;
    for(auto& p:ready){auto* original=dynamic_cast<te::WaveAudioClip*>(p.original.get());auto* owner=dynamic_cast<te::AudioTrack*>(original->getTrack());if(!owner)continue;
        double start=original->getPosition().getStart().inSeconds();int index=0;for(auto [a,b]:p.regions){double position=start+double(a)/p.rate,length=double(b-a)/p.rate;
            if(options.action==AudioToolOptions::quantizeTransients){double beat=beats(TP(position)),target=arrangementGrid.quantize(beat,pxBeat);position=seconds(jmax(0.,beat+(target-beat)*soundcraft::unit(options.strength)));}
            auto clip=owner->insertWaveClip(original->getName()+(p.regions.size()>1?" / "+String(++index):String()),p.processed,{{TP(position),TP(position+length)},TD(double(a)/p.rate)},false);
            if(!clip){for(auto& inserted:results)inserted->removeFromParent();clean();setStatus("No se pudo insertar el procesado; se conservan los clips originales");return false;}
            if(clip){clip->setAutoTempo(false);clip->setGainDB(0);clip->setPan(0);clip->setMuted(original->isMuted());clip->setColour(original->getColour());
                if(p.regions.size()>1){clip->setFadeIn(TD(jmin(.001,length*.25)));clip->setFadeOut(TD(jmin(.001,length*.25)));}results.add(clip);}}
    }
    for(auto& p:ready){p.original->removeFromParent();if(p.rendered!=p.processed)p.rendered.deleteFile();}
    selected=results;piano.selection.clear();piano.active=nullptr;detailMidi=true;showDetail=true;thumbs.clear();refreshEditing();timeline.repaint();
    setStatus("Procesado aplicado: "+String(results.size())+" clips. Los archivos originales se conservan.");return !results.isEmpty();
}

void Main::audioToolsMenu(){
    PopupMenu menu;menu.addItem(1,"Normalizar pico...");menu.addItem(2,"Eliminar offset DC");menu.addItem(3,"Separar por silencios...");menu.addItem(4,"Dividir en transitorios...");menu.addItem(5,"Cuantizar audio mediante cortes...");menu.addItem(6,"Invertir polaridad");int action=pvlseui::showMenu(menu);if(!action)return;
    AudioToolOptions options;options.action=action;if(action==1||action==3||action==4||action==5){
        AlertWindow dialog("Procesar audio","Crea audio nuevo para los clips seleccionados. Conserva los originales y permite Deshacer.",AlertWindow::NoIcon);
        if(action==1)dialog.addTextEditor("peak","-1","Pico objetivo / dBFS");
        if(action==3){dialog.addTextEditor("threshold","-48","Umbral / dBFS");dialog.addTextEditor("gap","80","Silencio minimo / ms");dialog.addTextEditor("padding","3","Margen antes y despues / ms");}
        if(action==4||action==5)dialog.addTextEditor("sensitivity","50","Sensibilidad / %");
        if(action==5){dialog.addTextEditor("strength","100","Cantidad / %");dialog.addComboBox("grid",{"1/4","1/8","1/16","1/32","1/64","1/8 T","1/16 T"});dialog.getComboBoxComponent("grid")->setSelectedId(3);}
        dialog.addButton("Aplicar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()!=1)return;
        if(action==1)options.targetDb=jlimit(-144.f,0.f,dialog.getTextEditorContents("peak").getFloatValue());
        if(action==3){options.thresholdDb=jlimit(-144.f,0.f,dialog.getTextEditorContents("threshold").getFloatValue());options.gapMs=jlimit(0.,10000.,dialog.getTextEditorContents("gap").getDoubleValue());options.padMs=jlimit(0.,1000.,dialog.getTextEditorContents("padding").getDoubleValue());}
        if(action==4||action==5)options.sensitivity=soundcraft::unit(dialog.getTextEditorContents("sensitivity").getDoubleValue()/100.);
        if(action==5){options.strength=soundcraft::unit(dialog.getTextEditorContents("strength").getDoubleValue()/100.);double values[]{1,.5,.25,.125,.0625,1./3.,1./6.};arrangementGrid.step=values[jlimit(0,6,dialog.getComboBoxComponent("grid")->getSelectedId()-1)];arrangementGrid.adaptive=false;arrangementGrid.triplet=false;arrangementGrid.snap=true;saveUI();}
    }processAudio(options);
}

void Main::applyMidiTool(int action,double amount,int from,int to,uint64_t seed){
    auto* clip=midiClip();if(!clip)return;std::vector<soundcraft::Note> values;Array<ValueTree> states;
    for(auto* note:clip->getSequence().getNotes())if(piano.selection.isEmpty()||piano.selection.contains(note->state)){
        values.push_back({note->getStartBeat().inBeats(),note->getLengthBeats().inBeats(),note->getNoteNumber(),note->getVelocity(),clip->getMidiChannel().getChannelNumber()});states.add(note->state);}
    if(values.empty())return;
    if(action==1)soundcraft::humanize(values,amount,from,seed);
    if(action==2)soundcraft::velocityRamp(values,from,to);
    if(action==3)soundcraft::legato(values,amount);
    if(action==4)soundcraft::removeOverlaps(values);
    if(action==5||action==6)for(auto& note:values)note.length=jmax(GridSettings::minimum,note.length*(action==5?.5:2.));
    if(action==7){double start=1.e100,end=0;for(const auto& n:values){start=jmin(start,n.start);end=jmax(end,n.start+n.length);}for(auto& n:values)n.start=start+end-n.start-n.length;}
    transaction();for(int i=0;i<states.size();++i)if(auto* note=clip->getSequence().getNoteFor(states[i])){auto& value=values[size_t(i)];note->setStartAndLength(BP(value.start),BD(value.length),&edit->getUndoManager());note->setVelocity(value.velocity,&edit->getUndoManager());}
    piano.active=nullptr;piano.repaint();timeline.repaint();setStatus("Transformacion MIDI aplicada a "+String(states.size())+" notas");
}
void Main::advancedMidiTools(int action){
    if(!midiClip()){setStatus("Selecciona un clip MIDI");return;}
    if(action==0){PopupMenu menu;menu.addItem(1,"Humanizar tiempo y velocidad...");menu.addItem(2,"Rampa de velocidad...");menu.addItem(3,"Legato...");menu.addItem(4,"Eliminar solapamientos del mismo tono");menu.addItem(5,"Duracion x 0.5");menu.addItem(6,"Duracion x 2");menu.addItem(7,"Invertir orden temporal");action=pvlseui::showMenu(menu);}
    if(action==0)return;double amount=0;int from=12,to=110;uint64_t seed=uint64_t(Random::getSystemRandom().nextInt64());
    if(action<=3){AlertWindow dialog("Transformar MIDI","Notas seleccionadas; sin seleccion se aplica a todo el clip.",AlertWindow::NoIcon);
        if(action==1){dialog.addTextEditor("time","8","Desviacion maxima / ms");dialog.addTextEditor("velocity","12","Desviacion maxima de velocidad");dialog.addTextEditor("seed",String((juce::int64)(seed&0x7fffffff)),"Semilla reproducible");}
        if(action==2){dialog.addTextEditor("from","70","Velocidad inicial");dialog.addTextEditor("to","110","Velocidad final");}
        if(action==3)dialog.addTextEditor("gap","0","Separacion entre notas / ms");dialog.addButton("Aplicar",1,KeyPress(KeyPress::returnKey));dialog.addButton("Cancelar",0,KeyPress(KeyPress::escapeKey));if(dialog.runModalLoop()!=1)return;
        if(action==1){amount=jlimit(0.,500.,dialog.getTextEditorContents("time").getDoubleValue())*bpm()/60000.;from=jlimit(0,126,dialog.getTextEditorContents("velocity").getIntValue());seed=uint64_t(dialog.getTextEditorContents("seed").getLargeIntValue());}
        if(action==2){from=jlimit(1,127,dialog.getTextEditorContents("from").getIntValue());to=jlimit(1,127,dialog.getTextEditorContents("to").getIntValue());}
        if(action==3)amount=jlimit(0.,1000.,dialog.getTextEditorContents("gap").getDoubleValue())*bpm()/60000.;
    }applyMidiTool(action,amount,from,to,seed);
}

// Adapted from crates/engine/src/cmd/health.rs. PVLSE checks disk files and plugin availability too.
std::vector<MediaIssue> Main::inspectMedia(){
    std::vector<MediaIssue> issues;std::map<String,std::pair<double,int64_t>> metadata;
    auto readInfo=[&](const File& file){auto key=file.getFullPathName();auto found=metadata.find(key);if(found!=metadata.end())return found->second;
        std::pair<double,int64_t> info{};std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(file));if(reader&&reader->sampleRate>0&&std::isfinite(reader->sampleRate))info={reader->sampleRate,reader->lengthInSamples};metadata[key]=info;return info;};
    auto add=[&](String code,String track,String clip,String message,File file={},bool missing=false){issues.push_back({code,track,clip,message,file,missing});};
    auto checkPlugins=[&](te::PluginList& plugins,const String& track){for(auto* plugin:plugins){if(auto* external=dynamic_cast<te::ExternalPlugin*>(plugin))if(external->isMissing()||!external->getAudioPluginInstance())add("plugin_missing",track,external->getName(),"VST3 no disponible. Revisa su instalacion y repite el escaneo.");
        if(auto* sampler=dynamic_cast<te::SamplerPlugin*>(plugin))for(int i=0;i<sampler->getNumSounds();++i){auto file=sampler->getSoundFile(i).getFile();if(!file.existsAsFile())add("sample_missing",track,sampler->getSoundName(i),"Falta la muestra del Sampler.",file,true);else{auto [rate,frames]=readInfo(file);if(rate<=0||frames<=0)add("sample_invalid",track,sampler->getSoundName(i),"Muestra vacia o no compatible.",file);}}}};
    for(auto* track:tracksList()){
        checkPlugins(track->pluginList,track->getName());
        for(auto* item:track->getClips())if(auto* clip=dynamic_cast<te::WaveAudioClip*>(item)){
            File file=clip->getSourceFileReference().getFile();if(!file.existsAsFile()){add("audio_missing",track->getName(),clip->getName(),"Archivo ausente. Localizalo para recuperar este clip.",file,true);continue;}
            auto [rate,frames]=readInfo(file);if(rate<=0||frames<=0){add("audio_invalid",track->getName(),clip->getName(),"No contiene audio legible.",file);continue;}
            double offset=clip->getPosition().getOffset().inSeconds(),length=clip->getPosition().getLength().inSeconds(),speed=clip->getSpeedRatio();
            if(!std::isfinite(length)||length<=0||!std::isfinite(offset)||!std::isfinite(speed)||speed<=0){add("invalid_clip",track->getName(),clip->getName(),"Duracion, offset o velocidad invalidos.",file);continue;}
            if(!clip->getAutoTempo()&&!clip->isLooping()&&(offset<0||(offset+length)*speed>double(frames)/rate+2./rate))add("source_bounds",track->getName(),clip->getName(),"El clip sobrepasa su archivo; una parte puede quedar en silencio.",file);
        }
    }for(auto state:archivedAudioStates()){auto file=te::SourceFileReference::findFileFromString(*edit,state[te::IDs::source].toString());if(!file.existsAsFile())add("archived_audio_missing","TOMAS / FREEZE",state[te::IDs::name].toString(),"Falta el audio de una toma o del original congelado.",file,true);}checkPlugins(edit->getMasterPluginList(),"MASTER");return issues;
}
int Main::relinkMedia(const File& missing,const File& replacement){
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(replacement));if(!reader||reader->lengthInSamples<=0){setStatus("El archivo elegido no contiene audio compatible");return 0;}transaction();int count=0;
    auto plugins=[&](te::PluginList& list){for(auto* plugin:list)if(auto* sampler=dynamic_cast<te::SamplerPlugin*>(plugin))for(int i=0;i<sampler->getNumSounds();++i)if(sampler->getSoundFile(i).getFile()==missing){sampler->setSoundMedia(i,replacement.getFullPathName());++count;}};
    for(auto* track:tracksList()){plugins(track->pluginList);for(auto* item:track->getClips())if(auto* audio=dynamic_cast<te::WaveAudioClip*>(item))if(audio->getSourceFileReference().getFile()==missing){audio->getSourceFileReference().setToDirectFileReference(replacement,true);++count;}}
    for(auto state:archivedAudioStates())if(te::SourceFileReference::findFileFromString(*edit,state[te::IDs::source].toString())==missing){state.setProperty(te::IDs::source,replacement.getFullPathName(),&edit->getUndoManager());++count;}plugins(edit->getMasterPluginList());thumbs.clear();takeThumbs.clear();refreshEditing();timeline.repaint();setStatus("Archivo localizado para "+String(count)+" referencias");return count;
}
void Main::showMediaHealth(){windows.add(new FloatWindow("Archivos y plugins del proyecto",new MediaHealthPanel(*this)));}
MediaHealthPanel::MediaHealthPanel(Main& owner):app(owner){setSize(900,550);list.setModel(this);list.setRowHeight(33);detail.setMultiLine(true);detail.setReadOnly(true);for(auto* c:std::initializer_list<Component*>{&list,&detail,&refreshButton,&relink,&summary})addAndMakeVisible(c);
    refreshButton.onClick=[this]{refresh();};relink.onClick=[this]{int row=list.getSelectedRow();if(!isPositiveAndBelow(row,int(issues.size()))||!issues[size_t(row)].missing)return;auto file=issues[size_t(row)].file;
        FileChooser chooser("Localiza "+file.getFileName(),app.project.getParentDirectory(),"*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");if(chooser.browseForFileToOpen()){app.relinkMedia(file,chooser.getResult());refresh();}};refresh();}
void MediaHealthPanel::refresh(){issues=app.inspectMedia();summary.setText(issues.empty()?"Sin incidencias en clips de audio, Sampler y VST3 cargados":String(int(issues.size()))+" incidencias. Selecciona una fila para ver el detalle.",dontSendNotification);list.updateContent();detail.clear();relink.setEnabled(false);repaint();}
void MediaHealthPanel::resized(){summary.setBounds(14,10,getWidth()-28,30);refreshButton.setBounds(14,45,100,29);relink.setBounds(123,45,190,29);list.setBounds(14,85,getWidth()-28,getHeight()-245);detail.setBounds(14,getHeight()-148,getWidth()-28,134);}
void MediaHealthPanel::paintListBoxItem(int row,Graphics& g,int w,int h,bool selected){if(!isPositiveAndBelow(row,int(issues.size())))return;const auto& issue=issues[size_t(row)];g.fillAll(selected?palette::line:palette::panel);g.setColour(issue.missing?palette::orange:palette::text);g.setFont(13);g.drawText(issue.track+" / "+issue.clip+" / "+issue.code,8,0,w-16,h,Justification::centredLeft,true);}
void MediaHealthPanel::selectedRowsChanged(int row){if(!isPositiveAndBelow(row,int(issues.size())))return;const auto& issue=issues[size_t(row)];detail.setText(issue.message+"\n\n"+issue.file.getFullPathName(),false);relink.setEnabled(issue.missing);}

bool Main::copyDevice(){auto& list=currentPlugins();int index=chain.getSelectedItemIndex();if(!isPositiveAndBelow(index,list.size()))return false;auto* plugin=list[index];
    if(dynamic_cast<te::VolumeAndPanPlugin*>(plugin)||dynamic_cast<te::LevelMeterPlugin*>(plugin)||dynamic_cast<te::AuxReturnPlugin*>(plugin)||dynamic_cast<te::AuxSendPlugin*>(plugin)){setStatus("Este control interno no se puede copiar como efecto");return false;}
    plugin->flushPluginStateToValueTree();deviceClipboard=plugin->state.createCopy();deviceClipboard.setProperty("pvlseClipboardSynth",plugin->isSynth(),nullptr);clipboardDevices=true;clipboardTracks=false;setStatus("Dispositivo copiado: "+plugin->getName());return true;
}
bool Main::pasteDevice(){if(!masterSelected&&isFrozen(track())){setStatus("Descongela la pista antes de pegar dispositivos");return false;}if(!deviceClipboard.isValid())return false;if(masterSelected&&bool(deviceClipboard["pvlseClipboardSynth"])){setStatus("El Master acepta efectos de audio");return false;}
    transaction();auto state=cloned(deviceClipboard);state.removeProperty("pvlseClipboardSynth",nullptr);auto plugin=edit->getPluginCache().createNewPlugin(state);if(!plugin){setStatus("No se pudo recuperar el dispositivo");return false;}
    if(masterSelected&&plugin->takesMidiInput()&&!plugin->takesAudioInput()){setStatus("El Master acepta efectos de audio");return false;}
    auto& list=currentPlugins();int index=chain.getSelectedItemIndex()+1;if(plugin->isSynth())index=0;else if(!masterSelected){index=jmax(0,jmin(index,list.size()));for(int i=0;i<list.size();++i)if(dynamic_cast<te::VolumeAndPanPlugin*>(list[i])){index=jmin(index,i);break;}}
    list.insertPlugin(plugin,index,nullptr);focus=device;detailMidi=false;showDetail=true;refreshChain(index);setStatus("Dispositivo pegado: "+plugin->getName());return true;
}
void Main::duplicateDevice(){auto previous=deviceClipboard;bool wasDevice=clipboardDevices,wasTrack=clipboardTracks;if(copyDevice())pasteDevice();deviceClipboard=previous;clipboardDevices=wasDevice;clipboardTracks=wasTrack;}
