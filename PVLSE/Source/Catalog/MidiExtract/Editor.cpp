#include "Editor.h"
#include <cmath>

using namespace juce;
using namespace extract;
namespace {
const Colour paper(0xffe6e5df),panel(0xfff3f2ed),ink(0xff191b1a),muted(0xff606460),line(0xffb7bab1);
const Colour orange(0xffff6039),graph(0xff1c201f),light(0xffe5e9dd),pale(0xff9fa79f);
String u(const char* s){return String::fromUTF8(s);}
Font face(float size,bool bold=false){return Font(Font::getDefaultSansSerifFontName(),size,bold?Font::bold:Font::plain);}
Font code(float size){return Font(Font::getDefaultMonospacedFontName(),size,Font::plain);}
void label(Graphics& g,String s,Rectangle<int> r,Colour c,Font f,Justification a=Justification::centredLeft) {
    g.setColour(c);g.setFont(f);g.drawText(s,r,a,true);
}
String stamp(double t){int ms=int(std::lround(1000*t));return String(ms/60000).paddedLeft('0',2)+":"+String((ms/1000)%60).paddedLeft('0',2)+"."+String((ms/10)%100).paddedLeft('0',2);}
String keyName(int n,bool drum){
    if(drum){if(n==36)return "KICK";if(n==38)return "SNARE";if(n==42)return "CHH";if(n==46)return "OHH";}
    return MidiMessage::getMidiNoteName(n,true,true,3);
}
void buttonStyle(TextButton& b,int style){b.getProperties().set("skin",style);b.repaint();}
String modeName(Mode m) {return m==Mode::melody?u("Melodía"):m==Mode::chords?"Acordes":u("Batería");}
}
ExtractEditor::Skin::Skin(){
    setColour(ComboBox::backgroundColourId,panel);setColour(ComboBox::textColourId,ink);
    setColour(ComboBox::outlineColourId,line);setColour(ComboBox::arrowColourId,ink);
    setColour(PopupMenu::backgroundColourId,panel);setColour(PopupMenu::textColourId,ink);
    setColour(PopupMenu::highlightedBackgroundColourId,ink);setColour(PopupMenu::highlightedTextColourId,panel);
    setColour(Slider::textBoxTextColourId,ink);setColour(Slider::textBoxBackgroundColourId,panel);
    setColour(Slider::textBoxOutlineColourId,line);setColour(Slider::textBoxHighlightColourId,orange);
}
void ExtractEditor::Skin::drawButtonBackground(Graphics& g,Button& b,const Colour&,bool over,bool down) {
    int style=b.getProperties().getWithDefault("skin",0);
    Colour bg=style==2?orange:style==1?ink:panel;
    if(!b.isEnabled()) bg=paper.interpolatedWith(line,.23f);
    else if(over||down) bg=bg.interpolatedWith(style==1?paper:ink,down?.22f:.09f);
    g.setColour(bg);g.fillRect(b.getLocalBounds());
    g.setColour(b.isEnabled() && style?bg:line);g.drawRect(b.getLocalBounds(),1);
    if(b.hasKeyboardFocus(false)){g.setColour(style==1?paper:ink);g.drawRect(b.getLocalBounds().reduced(3),1);}
}
void ExtractEditor::Skin::drawButtonText(Graphics& g,TextButton& b,bool,bool) {
    int style=b.getProperties().getWithDefault("skin",0);
    label(g,b.getButtonText(),b.getLocalBounds().reduced(4,0),
          !b.isEnabled()?muted.withAlpha(.66f):style==1?panel:ink,face(13.f,true),Justification::centred);
}
void ExtractEditor::Skin::drawLinearSlider(Graphics& g,int x,int y,int w,int h,float pos,float,float,Slider::SliderStyle,Slider&) {
    float mid=y+h*.5f;
    g.setColour(line);g.fillRect(float(x),mid-2,float(w),4.f);
    g.setColour(ink);g.fillRect(float(x),mid-2,std::max(0.f,pos-x),4.f);
    g.setColour(orange);g.fillRect(pos-3,mid-7,6.f,14.f);
}
ExtractEditor::ExtractEditor(ExtractProcessor& p):AudioProcessorEditor(p),proc(p) {
    setLookAndFeel(&skin);setWantsKeyboardFocus(true);
    for(auto* b:std::initializer_list<TextButton*>{&openButton,&mono,&poly,&drums,&run,&host,&manual,&raw,&edited,&shrink,&grow,&fit,&snap,&back,&del,&save,&drag})
        addAndMakeVisible(*b);
    for(Component* c:std::initializer_list<Component*>{&threshold,&tempo,&division})addAndMakeVisible(*c);
    threshold.setSliderStyle(Slider::LinearHorizontal);threshold.setTextBoxStyle(Slider::NoTextBox,false,0,0);
    threshold.setRange(0,100,1);threshold.setValue(50,dontSendNotification);
    threshold.onValueChange=[this]{repaint();};
    tempo.setSliderStyle(Slider::LinearHorizontal);tempo.setTextBoxStyle(Slider::TextBoxRight,false,60,24);
    tempo.setRange(20,400,.01);tempo.setNumDecimalPlacesToDisplay(2);
    tempo.setTooltip(u("Tempo manual. Haz doble clic en el valor para escribir los BPM."));
    tempo.onValueChange=[this]{if(!refreshing && !proc.follow.load()){proc.manual=tempo.getValue();proc.changed();repaint();}};
    division.addItem("Libre",1);division.addItem("1/8",8);division.addItem("1/16",16);division.addItem("1/32",32);
    division.onChange=[this]{if(!refreshing){proc.grid=division.getSelectedId()==1?0:division.getSelectedId();proc.changed();refresh();}};
    openButton.onClick=[this]{open();};
    auto setMode=[this](Mode m){wanted=m;refresh();};
    mono.onClick=[setMode]{setMode(Mode::melody);};poly.onClick=[setMode]{setMode(Mode::chords);};drums.onClick=[setMode]{setMode(Mode::drums);};
    run.onClick=[this]{if(doc.path.isNotEmpty()){feedbackUntil=0;proc.analyse(File(doc.path),wanted,float(threshold.getValue()/100.),doc.sourceStart,doc.sourceLength);refresh();}else open();};
    auto setTempo=[this](bool b){proc.follow=b;proc.changed();refresh();};
    host.onClick=[setTempo]{setTempo(true);};manual.onClick=[setTempo]{setTempo(false);};
    raw.onClick=[this]{original=true;selected=-1;refresh();};edited.onClick=[this]{original=false;selected=-1;refresh();};
    grow.onClick=[this]{zoom(.5,left+span*.5);};shrink.onClick=[this]{zoom(2,left+span*.5);};
    fit.onClick=[this]{resetRange();repaint();};
    snap.onClick=[this]{const auto prior=doc.edited;quantise(doc.edited,proc.bpm(),proc.grid,doc.seconds);saveEdit(prior);};
    back.onClick=[this]{undo();};del.onClick=[this]{erase();};
    save.onClick=[this]{exportFile(false);};drag.exportDrag=[this]{exportFile(true);};
    buttonStyle(openButton,1);buttonStyle(run,1);buttonStyle(drag,2);
    threshold.setTooltip(u("Aumenta la detección de notas o golpes débiles. Pulsa Extraer para aplicar."));
    raw.setTooltip(u("Ver la extracción inicial."));edited.setTooltip(u("Ver y corregir las notas que se exportan."));
    fit.setTooltip(u("Ajustar todo el archivo a la vista."));snap.setTooltip(u("Ajustar los inicios a la rejilla y conservar la duración."));
    drag.setTooltip(u("Arrastra a una pista MIDI del DAW."));del.setTooltip(u("Borrar la nota seleccionada (Supr)."));
    setResizable(true,true);setResizeLimits(850,590,1540,1020);
    setSize(980,630);refresh();startTimerHz(8);
}
ExtractEditor::~ExtractEditor(){stopTimer();setLookAndFeel(nullptr);}
Rectangle<int> ExtractEditor::overview() const{return {rail+14,88,getWidth()-rail-36,71};}
Rectangle<int> ExtractEditor::plot() const {return {rail+73,224,getWidth()-rail-95,getHeight()-325};}
void ExtractEditor::resized(){
    const int w=getWidth(),h=getHeight();rail=std::clamp(w/5,178,228);const int pad=19,inner=rail-2*pad;
    openButton.setBounds(pad,108,inner,35);
    const int a=(inner-3)/2;
    mono.setBounds(pad,214,a,30);poly.setBounds(pad+a+3,214,inner-a-3,30);
    drums.setBounds(pad,249,inner,29);
    threshold.setBounds(pad,312,inner,24);run.setBounds(pad,347,inner,32);
    host.setBounds(pad,429,a,27);manual.setBounds(pad+a+3,429,inner-a-3,27);
    tempo.setBounds(pad,462,inner,28);
    division.setBounds(pad,529,65,29);snap.setBounds(pad+70,529,inner-70,29);
    int rx=rail+15;raw.setBounds(rx,175,75,27);edited.setBounds(rx+76,175,75,27);
    fit.setBounds(w-172,175,76,27);shrink.setBounds(w-92,175,32,27);grow.setBounds(w-58,175,36,27);
    back.setBounds(rx,h-72,78,33);del.setBounds(rx+80,h-72,66,33);
    save.setBounds(w-315,h-72,127,33);drag.setBounds(w-183,h-72,161,33);
}
void ExtractEditor::refresh(){
    refreshing=true;
    if(proc.revision()!=version) {
        doc=proc.snapshot(version);wanted=doc.mode;threshold.setValue(doc.sensitivity*100,dontSendNotification);
        selected=-1;history.clear();tracking=false;original=false;resetRange();
    }
    const bool ready=proc.progress()<0;
    for(auto pair:std::initializer_list<std::pair<TextButton*,bool>>{{&mono,wanted==Mode::melody},{&poly,wanted==Mode::chords},
        {&drums,wanted==Mode::drums},{&host,proc.follow},{&manual,!proc.follow},{&raw,original},{&edited,!original}})
        buttonStyle(*pair.first,pair.second?1:0);
    tempo.setEnabled(!proc.follow);tempo.setValue(proc.bpm(),dontSendNotification);
    division.setSelectedId(proc.grid==0?1:proc.grid.load(),dontSendNotification);
    const bool editable=ready && !original;
    back.setEnabled(editable && !history.empty());del.setEnabled(editable && selected>=0);
    snap.setEnabled(editable && proc.grid>0 && !doc.edited.empty());
    save.setEnabled(ready && !doc.edited.empty());drag.setEnabled(save.isEnabled());
    run.setEnabled(ready);refreshing=false;repaint();
}
void ExtractEditor::timerCallback(){if(!tracking)refresh();else repaint();}
void ExtractEditor::resetRange(){
    left=0;span=doc.seconds>0?doc.seconds:4.;
    const bool drumsMode=doc.mode==Mode::drums;
    int lo=128,hi=0;
    for(auto* seq:{&doc.raw,&doc.edited})for(auto n:*seq){lo=std::min(lo,n.key);hi=std::max(hi,n.key);}
    if(lo>hi){lo=drumsMode?36:48;hi=drumsMode?46:72;}
    const int middle=(lo+hi)/2,rows=std::min(128,std::max(hi-lo+5,drumsMode?16:23));
    low=std::clamp(middle-rows/2,0,128-rows);high=low+rows-1;
}
void ExtractEditor::zoom(double fac,double anchor){
    if(doc.seconds<=0)return;
    const double newSpan=std::clamp(span*fac,std::min(.15,doc.seconds),doc.seconds);
    const double fraction=(anchor-left)/span;left=std::clamp(anchor-newSpan*fraction,0.,std::max(0.,doc.seconds-newSpan));
    span=newSpan;repaint();
}
void ExtractEditor::navigate(double t){left=std::clamp(t-span*.5,0.,std::max(0.,doc.seconds-span));repaint();}
float ExtractEditor::xFor(double t)const {auto r=plot();return float(r.getX()+(t-left)/span*r.getWidth());}
double ExtractEditor::timeAt(float x)const{auto r=plot();return left+(x-r.getX())/r.getWidth()*span;}
int ExtractEditor::pitchAt(float y)const{auto r=plot();return std::clamp(high-int(std::floor((y-r.getY())/r.getHeight()*(high-low+1))),0,127);}
Rectangle<float> ExtractEditor::noteBox(const Note& n)const{
    const auto r=plot();const float row=float(r.getHeight())/(high-low+1);
    return {xFor(n.start),r.getY()+(high-n.key)*row+1,std::max(2.f,xFor(n.end)-xFor(n.start)),std::max(2.f,row-2)};
}
int ExtractEditor::hit(Point<float> p)const{
    if(!plot().toFloat().contains(p))return -1;
    const auto& notes=original?doc.raw:doc.edited;
    for(int i=int(notes.size())-1;i>=0;--i)if(noteBox(notes[i]).contains(p))return i;
    return -1;
}
void ExtractEditor::paint(Graphics& g){
    const int w=getWidth(),h=getHeight();g.fillAll(paper);
    g.setColour(ink);g.fillRect(0,0,w,70);
    // Offset parallel bars form the product's graphic mark at plugin scale.
    g.setColour(orange);
    for(int i=0;i<3;++i){Path p;float x=20.f+i*10;p.startNewSubPath(x,46);p.lineTo(x+10,22);p.lineTo(x+16,22);p.lineTo(x+6,46);p.closeSubPath();g.fillPath(p);}
    label(g,"PEERK",{62,12,105,46},panel,face(26,true));
    g.setColour(Colour(0xff545956));g.drawVerticalLine(166,17,53);
    label(g,"MIDI EXTRACT",{183,4,w-410,59},panel,face(43,true));
    label(g,u("AUDIO → MIDI"),{w-174,16,150,20},orange,code(14),Justification::centredRight);
    label(g,"VST3  /  0.1.0",{w-174,36,150,17},pale,code(11),Justification::centredRight);
    g.setColour(panel);g.fillRect(0,70,rail,h-70);g.setColour(line);g.drawVerticalLine(rail-1,70,float(h));
    auto section=[&](int y,String s){label(g,s,{19,y,rail-36,19},muted,code(12));};
    section(83,"FUENTE");section(186,u("ANÁLISIS"));section(286,"SENSIBILIDAD");
    label(g,String(int(threshold.getValue()))+" %",{rail-71,286,52,19},ink,code(12),Justification::centredRight);
    section(403,"TEMPO");section(504,"REJILLA");
    if(proc.follow && proc.hostTempo<=0)
        label(g,"SIN HOST",{rail-89,403,70,19},muted,code(10),Justification::centredRight);
    g.setColour(line);for(int y:{167,390,496})g.fillRect(19,y,rail-38,1);
    auto wave=overview();
    g.setColour(hoverFile?orange.interpolatedWith(panel,.72f):panel);g.fillRect(wave);
    g.setColour(hoverFile?orange:line);g.drawRect(wave);
    const int wx=wave.getX()+12;const int ww=wave.getWidth()-24;
    label(g,doc.path.isEmpty()?u("Arrastra un archivo de audio"):File(doc.path).getFileName(),{wx,wave.getY()+3,ww-125,22},ink,face(16,true));
    label(g,stamp(doc.seconds),{wave.getRight()-121,wave.getY()+3,108,22},muted,code(12),Justification::centredRight);
    auto area=Rectangle<int>(wx,wave.getY()+28,ww,34);
    g.setColour(line);g.fillRect(area.getX(),area.getCentreY(),area.getWidth(),1);
    if(!doc.peaks.empty()){
        g.setColour(ink);
        for(int i=0;i<ww;++i){
            size_t a=size_t(double(i)/ww*doc.peaks.size()),b=std::min(doc.peaks.size(),std::max(a+1,size_t(double(i+1)/ww*doc.peaks.size())));
            float peak=*std::max_element(doc.peaks.begin()+a,doc.peaks.begin()+b);
            float amp=std::sqrt(peak)*area.getHeight()*.46f;
            g.drawVerticalLine(wx+i,area.getCentreY()-amp,area.getCentreY()+amp+1);
        }
        if(span<doc.seconds-.0001){
            auto view=Rectangle<float>(float(wx+ww*left/doc.seconds),float(area.getY()),float(ww*span/doc.seconds),float(area.getHeight()));
            g.setColour(orange.withAlpha(.18f));g.fillRect(view);g.setColour(orange);g.drawRect(view,1);
        }
    }else{
        g.setColour(panel);g.fillRect(wx,area.getY(),226,area.getHeight());
        label(g,"WAV / AIFF / FLAC / MP3",area,muted,code(12));
    }
    auto progress=proc.progress();if(progress>=0){g.setColour(orange);g.fillRect(wave.getX(),wave.getBottom()-3,int(wave.getWidth()*progress),3);}
    drawRoll(g);
    const auto info=proc.status();String s;
    if(juce::Time::currentTimeMillis()<feedbackUntil)s=feedback;
    else if(info.isNotEmpty())s=info;
    else if(selected>=0 && selected<int(doc.edited.size())){const auto n=doc.edited[selected];s=keyName(n.key,doc.mode==Mode::drums)+"   "+stamp(n.start)+u(" – ")+stamp(n.end)+"   VEL "+String(n.velocity);}
    else if(doc.seconds>0)s=modeName(doc.mode)+u("  ·  ")+String(int((original?doc.raw:doc.edited).size()))+u(" notas  ·  ")+stamp(left)+u(" – ")+stamp(left+span);
    else s=u("Audio mono o estéreo · hasta 10 minutos");
    label(g,s,{rail+15,h-33,w-rail-38,22},muted,code(12));
}
void ExtractEditor::drawRoll(Graphics& g){
    const auto r=plot();auto panelArea=Rectangle<int>(rail+14,r.getY()-19,r.getRight()-(rail+14),r.getHeight()+19);
    g.setColour(graph);g.fillRect(panelArea);
    float rh=float(r.getHeight())/(high-low+1);
    bool isDrum=doc.mode==Mode::drums;
    for(int k=low;k<=high;++k){
        int y=int(std::round(r.getY()+(high-k)*rh));
        int bottom=int(std::round(r.getY()+(high-k+1)*rh));
        if(MidiMessage::isMidiNoteBlack(k)){g.setColour(Colour(0xff242927));g.fillRect(r.getX(),y,r.getWidth(),bottom-y);}
        g.setColour(Colour(0xff333936));g.drawHorizontalLine(y,float(panelArea.getX()),float(r.getRight()));
        bool drumKey=isDrum && (k==36||k==38||k==42||k==46);
        if(drumKey || (!isDrum && (k%12==0 || (rh>=17 && !MidiMessage::isMidiNoteBlack(k))))){
            label(g,keyName(k,isDrum),{panelArea.getX()+4,y,r.getX()-panelArea.getX()-10,std::max(8,bottom-y)},drumKey?light:pale,code(std::min(12.f,rh)),Justification::centredRight);
        }
    }
    const double beat=60./proc.bpm();
    double stride=beat;
    while(stride/span*r.getWidth()<32)stride*=2;
    while(stride/span*r.getWidth()>135)stride/=2;
    for(int64 j=int64(std::ceil((left-1e-8)/stride));j*stride<left+span+1e-7;++j){
        auto t=j*stride;int x=int(xFor(t));if(x>=r.getRight())continue;
        bool whole=std::abs(t/(4*beat)-std::round(t/(4*beat)))<1e-4;
        g.setColour(whole?Colour(0xff59625a):Colour(0xff39413d));g.drawVerticalLine(x,float(r.getY()),float(r.getBottom()));
        if(whole && x+20<r.getRight())label(g,String(int(std::llround(t/(4*beat)))+1),{x+3,r.getY()-18,std::min(46,r.getRight()-x-3),16},pale,code(11));
    }
    g.saveState();g.reduceClipRegion(r);
    const auto& ns=original?doc.raw:doc.edited;
    for(int i=0;i<int(ns.size());++i){
        auto n=ns[i];if(n.end<left||n.start>left+span||n.key<low||n.key>high)continue;
        auto box=noteBox(n);
        g.setColour(i==selected && !original?panel:original?Colour(0xffaeb9a6):orange.withMultipliedBrightness(.80f+.20f*n.velocity/127.f));g.fillRect(box);
        if(box.getWidth()>27 && box.getHeight()>12)
            label(g,keyName(n.key,isDrum),box.toNearestInt().reduced(4,0),ink,code(11));
    }
    if(doc.path.isEmpty()){
        label(g,"PIANO ROLL",r.withHeight(40).withCentre(r.getCentre()),pale,face(22,true),Justification::centred);
    }
    g.restoreState();
}
bool ExtractEditor::isInterestedInFileDrag(const StringArray& f){return f.size()==1 && File(f[0]).hasFileExtension("wav;bwf;aif;aiff;flac;mp3");}
void ExtractEditor::filesDropped(const StringArray& f,int,int){hoverFile=false;if(isInterestedInFileDrag(f))import(File(f[0]));repaint();}
void ExtractEditor::fileDragEnter(const StringArray&,int,int){hoverFile=true;repaint();}
void ExtractEditor::fileDragExit(const StringArray&){hoverFile=false;repaint();}
void ExtractEditor::import(const File& f){feedbackUntil=0;proc.analyse(f,wanted,float(threshold.getValue()/100.));refresh();}
void ExtractEditor::open(){
    chooser=std::make_unique<FileChooser>(u("Abrir audio"),doc.path.isEmpty()?File():File(doc.path).getParentDirectory(),"*.wav;*.bwf;*.aif;*.aiff;*.flac;*.mp3");
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[safe=Component::SafePointer<ExtractEditor>(this)](const FileChooser& fc){
        if(safe && fc.getResult().existsAsFile())safe->import(fc.getResult());
    });
}
void ExtractEditor::exportFile(bool external){
    if(doc.edited.empty())return;
    const String name=File(doc.path).getFileNameWithoutExtension()+" - Peerk.mid";
    auto bytes=extract::midi(doc.edited,proc.bpm(),doc.mode==Mode::drums,doc.seconds);
    if(external){
        // Keep a unique copy available after the drop because hosts may import asynchronously.
        auto dir=File::getSpecialLocation(File::tempDirectory).getChildFile("Peerk MIDI Extract");
        if(dir.createDirectory().failed()){toast(u("No se pudo crear el MIDI temporal."));return;}
        for(const auto& entry:RangedDirectoryIterator(dir,false,"*.mid",File::findFiles))
            if(entry.getFile().getLastModificationTime()<Time::getCurrentTime()-RelativeTime::days(7))entry.getFile().deleteFile();
        auto f=dir.getChildFile(Uuid().toString().substring(0,10)+" "+name);
        if(!f.replaceWithData(bytes.data(),bytes.size()) || !DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()},false,&drag))
            toast(u("No se ha podido iniciar el arrastre. Usa Guardar .mid."));
    } else{
        chooser=std::make_unique<FileChooser>("Guardar MIDI",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(name),"*.mid");
        chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,
           [safe=Component::SafePointer<ExtractEditor>(this),data=std::move(bytes)](const FileChooser& fc){
            if(!safe || fc.getResult()==File())return;
            auto f=fc.getResult();if(f.getFileExtension().isEmpty())f=f.withFileExtension("mid");
            safe->toast(f.replaceWithData(data.data(),data.size())?"MIDI guardado":u("No se pudo escribir el MIDI."));
        });
    }
}
void ExtractEditor::toast(String s){feedback=std::move(s);feedbackUntil=Time::currentTimeMillis()+4500;repaint();}
void ExtractEditor::saveEdit(const Notes& before){
    if(proc.edit(version,doc.edited,version)){
        history.push_back(before);if(history.size()>16)history.pop_front();
    }else {version=0;}
    refresh();
}
void ExtractEditor::undo(){
    if(original||history.empty())return;
    auto restored=std::move(history.back());history.pop_back();doc.edited=std::move(restored);
    if(!proc.edit(version,doc.edited,version))version=0;
    selected=-1;refresh();
}
void ExtractEditor::erase(){
    if(original || selected<0 || selected>=int(doc.edited.size()))return;
    auto prior=doc.edited;doc.edited.erase(doc.edited.begin()+selected);selected=-1;saveEdit(prior);
}
void ExtractEditor::mouseDown(const MouseEvent& e){
    auto pt=e.position;grabKeyboardFocus();
    if(overview().contains(pt.toInt()) && doc.seconds>0){nav=true;navigate(std::clamp((pt.x-overview().getX()-12)/(overview().getWidth()-24),0.f,1.f)*doc.seconds);return;}
    if(!plot().contains(pt.toInt())||original||proc.progress()>=0)return;
    selected=hit(pt);
    if(e.mods.isPopupMenu()){erase();return;}
    if(selected>=0){initial=doc.edited[selected];press=pt;resizingNote=pt.x>noteBox(initial).getRight()-std::min(7.f,noteBox(initial).getWidth()*.30f);beforeGesture=doc.edited;tracking=true;}
    refresh();
}
void ExtractEditor::mouseDrag(const MouseEvent& e){
    if(nav){navigate(std::clamp((e.position.x-overview().getX()-12)/(overview().getWidth()-24),0.f,1.f)*doc.seconds);return;}
    if(!tracking||selected<0)return;
    auto& n=doc.edited[selected];const double dx=timeAt(e.position.x)-timeAt(press.x);
    if(resizingNote){n.end=std::clamp(initial.end+dx,std::min(doc.seconds,initial.start+.01),doc.seconds);}
    else{const double len=initial.end-initial.start;n.start=std::clamp(initial.start+dx,0.,std::max(0.,doc.seconds-len));n.end=n.start+len;n.key=std::clamp(initial.key+pitchAt(e.position.y)-pitchAt(press.y),0,127);}
    repaint();
}
void ExtractEditor::mouseUp(const MouseEvent&){
    nav=false;if(!tracking)return;tracking=false;
    if(selected>=0){const auto& n=doc.edited[selected];if(n.start!=initial.start||n.end!=initial.end||n.key!=initial.key)saveEdit(beforeGesture);}
    beforeGesture.clear();refresh();
}
void ExtractEditor::mouseDoubleClick(const MouseEvent& e){
    if(!plot().contains(e.position.toInt())||original||doc.seconds<=0||proc.progress()>=0||hit(e.position)>=0)return;
    const auto prior=doc.edited;
    const double start=std::clamp(timeAt(e.position.x),0.,std::max(0.,doc.seconds-.01));
    double len=proc.grid>0?240./(proc.bpm()*proc.grid):.12;
    doc.edited.push_back({start,std::min(doc.seconds,start+len),pitchAt(e.position.y),95});selected=int(doc.edited.size())-1;saveEdit(prior);
}
void ExtractEditor::mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& wh){
    if(!plot().contains(e.position.toInt()))return;
    if(e.mods.isAltDown() && !original && proc.progress()<0){
        const int i=hit(e.position);if(i<0)return;
        auto prior=doc.edited;selected=i;auto& note=doc.edited[i];
        note.velocity=std::clamp(note.velocity+(wh.deltaY>0?4:-4),1,127);saveEdit(prior);return;
    }
    if(e.mods.isCtrlDown()||e.mods.isCommandDown()){zoom(wh.deltaY>0?.77:1.3,timeAt(e.position.x));return;}
    if(e.mods.isShiftDown()){int d=wh.deltaY>0?3:-3;d=std::clamp(d,-low,127-high);low+=d;high+=d;repaint();return;}
    navigate(left+span*(.5-(wh.deltaY+wh.deltaX)*.6));
}
bool ExtractEditor::keyPressed(const KeyPress& k){
    if(k==KeyPress::deleteKey||k==KeyPress::backspaceKey){erase();return true;}
    if(k.getModifiers().isCommandDown() && (k.getKeyCode()=='Z'||k.getKeyCode()=='z')){undo();return true;}return false;
}
