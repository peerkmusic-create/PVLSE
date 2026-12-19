#pragma once
void Main::runVoiceTargetTests(const File&,std::function<void(bool,String)> check){
    const auto originalLang=voiceLanguage.getSelectedId();
    auto command=[&](const char* commandText,bool english){
        const auto tokens=pvlseVoice::words::tokenize(commandText);
        auto request=voiceTargets::parse(pvlseVoice::words::join(tokens,0,tokens.size()),english);
        return request&&performVoiceTarget(*request);
    };
    newProject(false);
    const auto tracks=tracksList();
    tracks[0]->setName("Kick");tracks[1]->setName("Bass");
    check(command("selecciona la pista dos",false)&&track()==tracks[1],"Seleccionar pista por numero hablado");
    check(command("select track Kick",true)&&track()==tracks[0],"Seleccionar pista por nombre");
    check(command("silencia la pista dos",false)&&tracks[1]->isMuted(false)&&!tracks[0]->isMuted(false),
          "El mute de una pista nombrada conserva el foco del canal");
    check(command("unmute track two",true)&&!tracks[1]->isMuted(false)&&command("solo track two",true)
          &&tracks[1]->isSolo(false)&&command("unsolo track two",true)&&!tracks[1]->isSolo(false),
          "Mute y solo aceptan estados explicitos de pista");
    check(!command("select track absent",true)&&!command("mute track ninety",true)&&track()==tracks[0],
          "Pistas inexistentes no cambian el foco ni el mezclador");

    check(command("select master",true)&&masterSelected&&command("set volume to minus six dB",true)
          &&std::abs(channelVolume()->getVolumeDb()+6)<.02,"El fader del master admite decibelios hablados en ingles");
    check(command("panorama a cincuenta por ciento a la izquierda",false)&&std::abs(channelVolume()->getPan()+.5)<.001,
          "El panorama del master admite porcentaje y lado");
    check(edit->getUndoManager().undo()&&std::abs(channelVolume()->getPan())<.001&&std::abs(channelVolume()->getVolumeDb()+6)<.02,
          "Deshacer recupera solo el ultimo control de mezcla editado por voz");
    check(command("add plugin Utility",true),"Insertar un plugin del catalogo en la cadena del master");
    Utility* utility=nullptr;for(auto* p:currentPlugins())if(auto* u=dynamic_cast<Utility*>(p))utility=u;
    if(utility){
        check(command("set parameter gain of utility to 25 percent",true)
              &&std::abs(utility->params[0]->parameter->getCurrentNormalisedValue()-.25f)<.002f,
              "El parametro expuesto por el plugin usa todo su rango normalizado");
        check(command("parametro gain de utility a menos seis",false)
              &&std::abs(utility->params[0]->parameter->getCurrentValue()+6)<.02,
              "El valor nativo se asigna al parametro indicado por nombre");
        const auto before=utility->params[0]->parameter->getCurrentValue();
        check(!command("set parameter unknown of utility to 100 percent",true)
              &&!command("set parameter gain of utility to 300",true)&&utility->params[0]->parameter->getCurrentValue()==before,
              "Parametros ausentes o valores fuera de rango conservan el estado del plugin");
        check(command("abre el plugin utility",false)&&windows.size()>0,"Abrir la interfaz real del plugin por nombre");
        windows.clear();refreshDevicePanel();
    }else check(false,"Utility insertado en el master");
    check(command("select track one",true)&&command("envio A al cincuenta por ciento",false)
          &&track()->getAuxSendPlugin(0)&&std::abs(channelui::percent(track()->getAuxSendPlugin(0)->getGainDb())-50)<.1,
          "La orden de envio escribe la ganancia real de la ruta A");
    check(command("go to bar four",true)&&std::abs(marker-12)<.0001
          &&std::abs(beats(edit->getTransport().getPosition())-12)<.001,
          "El cursor y el transporte se colocan al inicio del compas solicitado");
    voiceLanguage.setSelectedId(originalLang,sendNotificationSync);
    newProject(true);
}
