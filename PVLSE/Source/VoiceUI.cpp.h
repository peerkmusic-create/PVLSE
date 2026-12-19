namespace {
String voiceDeviceIdentity(AudioIODevice& d) {return d.getTypeName()+"/"+d.getName();}
}
int Main::resolvedVoiceChannel() const {
    if (voiceChannel!=-2) return voiceChannel;
    auto* d=engine.getDeviceManager().deviceManager.getCurrentAudioDevice();
    if (!d) return -1;
    auto id=voiceDeviceIdentity(*d);
    if (!id.containsIgnoreCase("SSL") && !id.containsIgnoreCase("Solid State Logic")) return -1;
    return d->getActiveInputChannels().findNextSetBit(0);
}
void Main::updateMicCaption() {
    const int ch=resolvedVoiceChannel();
    auto label=ch<0 ? "MIC / Windows" : (voiceEnglish()?"MIC / Input ":"MIC / Entrada ")+String(ch+1);
    voiceMicButton.setButtonText(label);
    voiceMicButton.setTitle(label);
    voiceMicButton.setTooltip(voiceEnglish()?"Choose microphone input":String::fromUTF8("Elegir la entrada física del micrófono"));
}
void Main::chooseVoiceInput() {
    auto& manager=engine.getDeviceManager().deviceManager;
    PopupMenu menu;
    menu.addItem(1,voiceEnglish()?"Auto (SSL / Windows)":String::fromUTF8("Automático (SSL / Windows)"),true,voiceChannel==-2);
    menu.addItem(2,voiceEnglish()?"Default Windows microphone":String::fromUTF8("Micrófono predeterminado de Windows"),true,voiceChannel==-1);
    auto* d=manager.getCurrentAudioDevice();
    String key;
    if (d) {
        key=voiceDeviceIdentity(*d);
        menu.addSectionHeader(d->getName());
        auto names=d->getInputChannelNames();
        auto active=d->getActiveInputChannels();
        for (int i=0;i<names.size();++i) {
            auto line=(voiceEnglish()?"Input ":"Entrada ")+String(i+1)+"  /  "+names[i];
            if (!active[i]) line+=voiceEnglish()?"  (disabled)":"  (inactiva)";
            menu.addItem(100+i,line,active[i],voiceChannel==i && key==voiceDeviceKey);
        }
    }
    menu.addSeparator();
    menu.addItem(3,voiceEnglish()?String::fromUTF8("Audio settings…"):String::fromUTF8("Ajustes de audio…"));
    const int answer=pvlseui::showMenu(menu);
    if (answer==0) return;
    if (answer==3) { audioSettings();return; }
    voiceChannel=answer==1?-2:answer==2?-1:answer-100;
    voiceDeviceKey=voiceChannel>=0?key:String();
    updateMicCaption();
    if (voiceState!=VoiceState::off) setVoiceEnabled(true);
    saveUI();
}
void Main::releaseVoiceCapture() {
    if (!voiceCapture) return;
    voiceCapture->closed=true;
    engine.getDeviceManager().deviceManager.removeAudioCallback(voiceCapture.get());
    voiceCapture.reset();
}
void Main::updateVoiceLevel() {
    if (voiceState==VoiceState::off) return;
    const auto peak=voiceCapture?voiceCapture->peak.exchange(0):voiceInput.takeWindowsLevel()*0.01f;
    heldVoiceLevel=jmax(heldVoiceLevel*0.89f,peak);
    const auto signal=heldVoiceLevel<0.0001f ? (voiceEnglish()?"NO SIGNAL":String::fromUTF8("SIN SEÑAL")) :
        voiceCapture?String(Decibels::gainToDecibels(heldVoiceLevel),1)+" dBFS":String(roundToInt(heldVoiceLevel*100))+" %";
    voiceSignal.setText("MIC   "+signal,dontSendNotification);
}
void Main::setupVoice() {

    addAndMakeVisible(voiceMicButton);
    addAndMakeVisible(voiceSignal);
    addAndMakeVisible(voiceTranscript);
    voiceSignal.setFont(Font(12.0f));
    voiceTranscript.setFont(Font(12.0f));
    voiceMicButton.setWantsKeyboardFocus(false);
    voiceMicButton.onClick=[this]{chooseVoiceInput();};
    addAndMakeVisible(voiceButton);
    addAndMakeVisible(voiceLanguage);
    addAndMakeVisible(voiceGuideButton);
    voiceGuideButton.setTooltip("Ver las instrucciones de voz / Show voice commands");
    voiceGuideButton.setTitle("Comandos de voz");
    voiceGuideButton.setWantsKeyboardFocus(false);
    voiceGuideButton.onClick=[this]{ showVoiceGuide(); };
    voiceLanguage.addItem(String::fromUTF8("Español"),1);
    voiceLanguage.addItem("English",2);
    voiceLanguage.setSelectedId(1,dontSendNotification);
    voiceLanguage.setTitle("Idioma de las instrucciones / Command language");
    voiceButton.setWantsKeyboardFocus(false);
    voiceButton.onClick=[this] { setVoiceEnabled(voiceState==VoiceState::off); };
    voiceLanguage.onChange=[this] {
        if (voiceState!=VoiceState::off) {
            voiceInput.stop();
            setVoiceEnabled(true);
        } else updateVoiceButton();
        if(voiceGuideWindow && voiceGuideWindow->isVisible())showVoiceGuide();
        saveUI();
    };
    updateVoiceButton();
}

void Main::updateVoiceButton() {
    updateMicCaption();
    const bool en=voiceEnglish();
    String caption;
    switch(voiceState) {
        case VoiceState::off: caption=en?"VOICE OFF":"VOZ APAGADA"; break;
        case VoiceState::starting: caption=en?"OPENING MIC...":"ABRIENDO MICRO..."; break;
        case VoiceState::listening: caption=en?"VOICE LISTENING":"VOZ ESCUCHANDO"; break;
    }
    if (voiceState == VoiceState::off && lastVoiceError.isNotEmpty())
        caption = en ? "VOICE: RETRY" : "VOZ: REINTENTAR";
    voiceButton.setButtonText(caption);
    voiceButton.setToggleState(voiceState==VoiceState::listening,dontSendNotification);
    voiceButton.setTitle(caption);
    voiceButton.setTooltip(en?"Toggle microphone for DAW commands":String::fromUTF8("Activar o apagar el micrófono de órdenes"));
}

void Main::setVoiceEnabled(bool enabled) {
    voiceInput.stop();
    releaseVoiceCapture();
    heldVoiceLevel=0;
    voiceSignal.setText({},dontSendNotification);
    voiceTranscript.setText({},dontSendNotification);
    lastVoiceError.clear();
    ++voiceGeneration;
    if(enabled) {
        voiceState=VoiceState::starting;
        auto& manager=engine.getDeviceManager().deviceManager;
        const int ch=resolvedVoiceChannel();
        if (ch>=0) {
            auto* d=manager.getCurrentAudioDevice();
            if (!d || !d->getActiveInputChannels()[ch] || d->getCurrentSampleRate()<=0 ||
                (voiceChannel>=0 && voiceDeviceIdentity(*d)!=voiceDeviceKey)) {
                receiveVoiceEvent({VoiceInput::Kind::error,voiceEnglish()?"Selected input unavailable. Check MIC and Audio.":
                        String::fromUTF8("Entrada no disponible. Revisa MIC y activa el canal en AUDIO.")});
                return;
            }
            auto label=d->getName()+(voiceEnglish()?" / Input ":" / Entrada ")+String(ch+1);
            voiceCapture=std::make_shared<VoiceCapture>(ch,d->getCurrentSampleRate(),label);
            manager.addAudioCallback(voiceCapture.get());
        }
        voiceInput.start(voiceEnglish(),voiceCapture);
        setStatus((voiceEnglish()?"Opening microphone  ":String::fromUTF8("Abriendo micrófono  "))+
                  (voiceCapture?voiceCapture->name:String("Windows")));
    } else {
        voiceState=VoiceState::off;
        setStatus(voiceEnglish()?"Voice control off":"Control por voz apagado");
    }
    updateVoiceButton();
}

void Main::receiveVoiceEvent(const VoiceInput::Event& event) {
    if(voiceState==VoiceState::off)return;
    switch(event.kind) {
        case VoiceInput::Kind::ready:
            voiceState=VoiceState::listening;
            updateVoiceButton();
            voiceTranscript.setText((voiceEnglish()?"Listening  ":"Escuchando  ")+event.text,dontSendNotification);
            setStatus(voiceTranscript.getText());
            break;
        case VoiceInput::Kind::error:
            setVoiceEnabled(false);
            lastVoiceError = event.text;
            updateVoiceButton();
            voiceButton.setTooltip(lastVoiceError);
            Logger::writeToLog("VOICE: " + lastVoiceError);
            setStatus(lastVoiceError);
            if (getPeer() != nullptr && isShowing()) {
                auto options = MessageBoxOptions::makeOptionsOk(AlertWindow::WarningIcon,
                    voiceEnglish() ? "Voice control" : "Control por voz", lastVoiceError, "OK", this);
                AlertWindow::showAsync(options, [](int) {});
            }
            break;
        case VoiceInput::Kind::feedback:
            voiceTranscript.setText(event.text,dontSendNotification);
            setStatus(event.text);
            break;
        case VoiceInput::Kind::phrase:
            if(voiceState==VoiceState::listening) {
                voiceTranscript.setText((voiceEnglish()?"Heard  ":String::fromUTF8("He oído  "))+event.text,dontSendNotification);
                handleVoicePhrase(event.text);
            }
            break;
    }
}

bool Main::handleVoicePhrase(const String& phrase) {
    if(voiceState!=VoiceState::listening || phrase.trim().isEmpty())return false;
    auto spoken=phrase.trim().trimCharactersAtEnd(".!?").toLowerCase();
    if((voiceEnglish() && (spoken=="stop listening" || spoken=="turn off voice control" || spoken=="voice off")) ||
       (!voiceEnglish() && (spoken=="sal del modo voz" || spoken=="apaga el modo voz" || spoken=="deja de escuchar"))) {
        setVoiceEnabled(false);
        return true;
    }
    if(spoken=="extrae la vocal"||spoken=="extraer vocal"||spoken=="extract vocals"||spoken=="separa los stems"||spoken=="separate stems"){
        auto*c=audioClip();if(!c){setStatus(voiceEnglish()?"Select an audio clip":"Selecciona un clip de audio");return true;}
        openStems({},c,nullptr,0,spoken.contains("vocal"));return true;
    }
    if(auto control=tryVoiceControl(phrase))return *control;
    if(Component::getCurrentlyModalComponent()!=nullptr) {
        setStatus(voiceEnglish()?"Finish the open dialog first":String::fromUTF8("Completa primero el diálogo abierto"));
        return false;
    }
    const auto commands=pvlseVoice::parse(phrase.toStdString(),voiceEnglish()?pvlseVoice::Language::english:pvlseVoice::Language::spanish);
    if(commands.empty()) {
        setStatus((voiceEnglish()?"Unrecognised command  ":"Orden desconocida  ")+phrase);
        return false;
    }
    for(const auto& command : commands) {
        if(command.action==pvlseVoice::Action::catalog) {
            if(!performCatalogCommand(static_cast<int>(command.value)))return false;
        } else if(command.action==pvlseVoice::Action::target) {
            const auto request=voiceTargets::parse(command.text,voiceEnglish());
            if(!request||!performVoiceTarget(*request))return false;
        } else if(!performVoiceCommand(command))return false;
        if(command.action==pvlseVoice::Action::insertSelected && masteringCheck.running()){
            setStatus(voiceEnglish()?"Checking the mastering plugin. Wait for it to open.":
                  String::fromUTF8("Comprobando el plugin de máster. Espera a que se abra."));
            return true;
        }
    }
    setStatus((voiceEnglish()?"Voice  ":"Voz  ")+phrase);
    return true;
}

namespace voiceGuide {
class Panel final : public Component {
public:
    explicit Panel(bool en) {
        addAndMakeVisible(search); addAndMakeVisible(content);
        search.setTextToShowWhenEmpty(en?"Search commands":"Buscar una orden",palette::dim);
        content.setMultiLine(true,true); content.setReadOnly(true); content.setScrollbarsShown(true);
        const auto examples=en?
            "Set the tempo to one hundred and forty BPM\nInsert the selected sample from the browser\nAdd a bass in C1\nCut the highs at four kilohertz\n":
            "Pon el proyecto a ciento cuarenta BPM\nMete lo que tengo seleccionado en la librería\nAñade un bajo en do uno\nRecorta los agudos a cuatro kilohercios\n";
        lines.addLines(String::fromUTF8(examples));
        const auto targets=en?
            "Select track two  /  Select track Bass\nGo to bar eight\nSet volume to minus six dB\nSet send A to thirty percent\nAdd plugin [name]\nSet parameter [name] to [value]\nClick [button name]\nStop listening":
            "Selecciona la pista dos  /  Selecciona la pista Bajo\nVe al compás ocho\nPon el volumen a menos seis dB\nPon el envío A al treinta por ciento\nAñade el plugin [nombre]\nAjusta el parámetro [nombre] a [valor]\nPulsa [nombre del botón]\nSal del modo voz";
        lines.addLines(String::fromUTF8(targets));
        lines.addLines(String::fromUTF8(pvlseVoice::catalog::guide(en).c_str()));
        search.onTextChange=[this]{refresh();};refresh();
        setSize(600,485);
    }
    void resized() override { auto area=getLocalBounds().reduced(12);search.setBounds(area.removeFromTop(32));area.removeFromTop(8);content.setBounds(area); }
private:
    TextEditor search,content;StringArray lines;
    void refresh() {
        auto query=search.getText().trim();
        StringArray matches;
        for(auto& line:lines)if(query.isEmpty()||line.containsIgnoreCase(query))matches.add(line);
        content.setText(matches.joinIntoString("\n"),false);
        content.setCaretPosition(0);
    }
};
class Window final : public DocumentWindow {
public:
    explicit Window(bool en):DocumentWindow(en?"Voice commands":"Comandos de voz",palette::panel,DocumentWindow::closeButton) {
        setUsingNativeTitleBar(true);setResizable(true,false);setContentOwned(new Panel(en),true);
        centreWithSize(600,485);
    }
    void closeButtonPressed() override {setVisible(false);}
};
}
void Main::showVoiceGuide() {
    voiceGuideWindow=std::make_unique<voiceGuide::Window>(voiceEnglish());
    voiceGuideWindow->setVisible(true);voiceGuideWindow->toFront(true);
}
