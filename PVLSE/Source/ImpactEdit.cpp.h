namespace impactEdit {
struct Scan {
    double anchor=0, duration=0;
    bool found=false;
};
// First sample to cross -24 dB relative to the strongest sample in the initial
// 250 ms. Treat stereo as one event and allow a manual override.
static Scan read(AudioFormatManager& format, const File& file) {
    std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(file));
    if(!reader||reader->sampleRate<=0 || reader->numChannels<1 || reader->numChannels>2)return {};
    const int n=int(std::min<int64>(reader->lengthInSamples, int64(std::ceil(reader->sampleRate*.25))));
    if(n<=0)return {};
    AudioBuffer<float> data(int(reader->numChannels),n);
    if(!reader->read(&data,0,n,0,true,true))return {};
    Scan r;r.duration=reader->lengthInSamples/reader->sampleRate;
    float peak=data.getMagnitude(0,n);
    if(peak<=1.e-6f)return r;
    for(int i=0;i<n;++i)for(int ch=0;ch<data.getNumChannels();++ch)
        if(std::abs(data.getSample(ch,i))>=peak*.063095734f){
            r.anchor=i/reader->sampleRate;r.found=true;return r;
        }
    return r;
}
static bool number(const String& text, double& value){
    auto s=text.trim().replaceCharacter(',','.');
    if(s.isEmpty()||!s.containsOnly("0123456789.-"))return false;
    char* end=nullptr;const char* start=s.toRawUTF8();value=std::strtod(start,&end);
    return end!=start&&*end=='\0'&&std::isfinite(value);
}
}
void Main::replaceKeepingImpact() {
    auto* wave=audioClip();
    auto label=[&](const char* es,const char* en){return String::fromUTF8(voiceEnglish()?en:es);};
    if(selected.size()!=1||!wave||!clipsEditable()||edit->getTransport().isRecording())return;
    if(wave->isLooping()||wave->getAutoTempo()||wave->getWarpTime()||wave->getIsReversed()
       ||wave->getPosition().getOffset()!=TD(0)||std::abs(wave->getSpeedRatio()-1)>1.e-8){
        setStatus(label("Selecciona un one-shot desde su inicio, a velocidad original","Select an untrimmed one-shot at its original speed"));return;
    }
    const auto previous=wave->getSourceFileReference().getFile();
    FileChooser chooser(label("Sustituir sonido","Replace sound"),previous.getParentDirectory(),"*.wav;*.aif;*.aiff;*.flac;*.ogg");
    if(!chooser.browseForFileToOpen())return;
    const auto next=chooser.getResult();
    auto a=impactEdit::read(format,previous), b=impactEdit::read(format,next);
    if(a.duration<=0||b.duration<=0){setStatus(label("No se pudo leer el audio","Could not read the audio"));return;}
    AlertWindow dialog(label("Conservar impacto","Keep impact"),label("Anclas en milisegundos desde el inicio de cada archivo","Anchors in milliseconds from each file start"),AlertWindow::NoIcon);
    dialog.addTextEditor("before",a.found?String(a.anchor*1000.,5):String(),label("Sonido original (ms)","Original sound (ms)"));
    dialog.addTextEditor("after",b.found?String(b.anchor*1000.,5):String(),label("Sonido nuevo (ms)","New sound (ms)"));
    dialog.addButton(label("Aplicar","Apply"),1,KeyPress(KeyPress::returnKey));dialog.addButton(label("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
    if(dialog.runModalLoop()!=1)return;
    double oldMs,newMs;
    if(!impactEdit::number(dialog.getTextEditorContents("before"),oldMs)||!impactEdit::number(dialog.getTextEditorContents("after"),newMs)
       ||oldMs<0||newMs<0||oldMs>=1000*std::min(a.duration,wave->getPosition().getLength().inSeconds())||newMs>=1000*b.duration){
        setStatus(label("Ancla fuera del audio","Anchor is outside the audio"));return;
    }
    double start=wave->getPosition().getStart().inSeconds()+(oldMs-newMs)*.001;
    if(start<0){setStatus(label("El nuevo ataque necesita espacio antes del proyecto","The new attack needs time before the project start"));return;}
    transaction(label("Sustituir conservando impacto","Replace keeping impact"));
    wave->getSourceFileReference().setToDirectFileReference(next,everSaved);
    wave->setPosition({{TP(start),TP(start+b.duration)},TD(0)});
    wave->state.setProperty("pvlseImpactSec",newMs*.001,&edit->getUndoManager());
    refreshEditing();setStatus(label("Desplazamiento de inicio","Start offset")+" "+String(oldMs-newMs,3)+" ms");
}
