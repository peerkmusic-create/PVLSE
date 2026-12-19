#pragma once

// Exercise the real transport and toolbar with synthetic recognizer events.
// This suite does not measure microphone startup or speech recognition accuracy.
void Main::runVoiceUITests(const File& dir, std::function<void(bool,String)> check) {
    const auto previousSize = getBounds();
    const int previousLanguage = voiceLanguage.getSelectedId();
    newProject(true);
    setVoiceEnabled(false);
    voiceLanguage.setSelectedId(1, sendNotificationSync);
    const auto send = [this](VoiceInput::Kind kind, const String& text) {
        receiveVoiceEvent({kind, text});
    };
    const auto phrase = [&](const char* text) { send(VoiceInput::Kind::phrase, String::fromUTF8(text)); };
    const auto pressVoice = [this] { if (voiceButton.onClick) voiceButton.onClick(); };
    const auto setTempo = [this](double value) { tempo.setValue(value, sendNotificationSync); };
    const auto nearTempo = [this](double value) { return std::abs(bpm() - value) < .001; };
    const auto layoutFits = [this] {
        auto button = voiceButton.getBounds(), languages = voiceLanguage.getBounds();
        return voiceButton.isVisible() && voiceLanguage.isVisible()
            && button.getWidth() > 60 && languages.getWidth() > 35
            && getLocalBounds().contains(button) && getLocalBounds().contains(languages)
            && !button.intersects(languages) && button.getBottom() <= 105 && languages.getBottom() <= 105
            && !button.intersects(audioButton.getBounds()) && !languages.intersects(audioButton.getBounds());
    };
    setSize(1280,800);
    const bool minWidthFits = layoutFits();
    setSize(1600,1000);
    check(minWidthFits && layoutFits(), "El modo voz y el selector de idioma caben en la barra superior a 1280 y 1600 px");
    setTempo(113.);
    send(VoiceInput::Kind::ready,"QA");
    phrase("pon el tempo a ciento cuarenta BPM");
    check(voiceState==VoiceState::off && !voiceButton.getToggleState() && nearTempo(113.),
          "El modo apagado ignora la apertura y las frases de una escucha anterior");

    pressVoice();
    phrase("pon el tempo a ciento cuarenta BPM");
    check(voiceState==VoiceState::starting && nearTempo(113.),
          "El interruptor queda en apertura sin ejecutar frases antes de recibir el micro listo");
    const auto startingLabel = voiceButton.getButtonText();
    send(VoiceInput::Kind::ready,"Micro QA");
    check(voiceState==VoiceState::listening && voiceButton.getToggleState()
          && startingLabel != voiceButton.getButtonText(),
          "La barra distingue apertura y escucha y mantiene encendido el interruptor");

    phrase("pon el tempo a ciento cuarenta BPM");
    check(nearTempo(140.),String::fromUTF8("En español la frase recibida cambia el tempo real del proyecto a 140 BPM"));
    phrase("cocina un arroz con verduras");
    check(nearTempo(140.) && !edit->getTransport().isPlaying(),
          "Una frase desconocida deja el transporte y el proyecto intactos");
    phrase("pon el tempo a noventa BPM y cocina un arroz");
    check(nearTempo(140.), "Una frase compuesta parcialmente desconocida no ejecuta su primer comando");

    const auto imageFile = dir.getChildFile("PVLSE_0.5.12_Modo_Voz.png");
    imageFile.deleteFile();
    {
        FileOutputStream out(imageFile);
        check(out.openedOk() && PNGImageFormat().writeImageToStream(createComponentSnapshot(getLocalBounds()),out),
              "Captura de la barra de voz con el evento de micro listo simulado");
    }

    voiceLanguage.setSelectedId(2,sendNotificationSync);
    phrase("set the tempo to one hundred twenty BPM");
    check(voiceState==VoiceState::starting && nearTempo(140.),
          "Cambiar el idioma durante la escucha espera al nuevo reconocedor");
    send(VoiceInput::Kind::ready,"QA microphone");
    phrase("set the tempo to one hundred twenty BPM and play");
    check(nearTempo(120.) && edit->getTransport().isPlaying(),
          String::fromUTF8("En inglés una sola frase ajusta el tempo y arranca el transporte"));
    phrase("stop");
    check(!edit->getTransport().isPlaying(),"La orden de parada detiene el transporte");
    send(VoiceInput::Kind::error,"Microphone disconnected");
    phrase("set the tempo to 180 bpm");
    check(voiceState==VoiceState::off && !voiceButton.getToggleState() && nearTempo(120.),
          "La desconexion del micro apaga la escucha y descarta frases posteriores");

    pressVoice();
    pressVoice();
    send(VoiceInput::Kind::ready,"Expired input");
    phrase("set the tempo to 180 bpm");
    check(voiceState==VoiceState::off && nearTempo(120.),
          "Cancelar la apertura descarta el evento de micro listo y la orden tardia");
    voiceLanguage.setSelectedId(previousLanguage,sendNotificationSync);
    setSize(previousSize.getWidth(),previousSize.getHeight());
    newProject(true);
}
