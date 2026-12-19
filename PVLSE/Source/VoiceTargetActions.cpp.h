namespace voiceTargets {
static std::string nameKey(const String& name){
    auto tokens=pvlseVoice::words::tokenize(name.toStdString());
    std::string result;
    for(const auto& token:tokens){
        if(token=="|"||token=="?")continue;
        auto number=pvlseVoice::parseNumberText(token,true);
        if(!number)number=pvlseVoice::parseNumberText(token,false);
        if(number&&*number==std::floor(*number)&&*number<=99999&&*number>=0)result+=std::to_string(int(*number));
        else result+=token;
    }
    return result;
}
// Duplicate names (including two instances of one plug-in) require an explicit slot.
template<class ReadName> static int uniqueIndex(int count,const std::string& phrase,ReadName name) {
    const auto key=nameKey(String::fromUTF8(phrase.c_str()));
    if(key.empty())return -1;
    int match=-1;
    for(int i=0;i<count;++i)if(key==nameKey(name(i))){
        if(match>=0)return -1;
        match=i;
    }
    return match;
}
static String canonicalUnit(String u){
    u=u.toLowerCase().trim();
    if(u=="kilohertz"||u=="kilohercios")return "khz";
    if(u=="hertz"||u=="hercios")return "hz";
    if(u=="decibels"||u=="decibelios")return "db";
    if(u=="milliseconds"||u=="milisegundos")return "ms";
    return u;
}
static std::optional<float> parameterValue(te::AutomatableParameter& param,const Request& r) {
    const auto range=param.valueRange;
    if(r.percent)return range.convertFrom0to1(float(r.value/100.));
    float result=float(r.value);
    if(!r.unit.empty()){
        const auto unit=canonicalUnit(String(r.unit));
        const auto text=String(r.value,5)+" "+unit;
        result=param.stringToValue(text);
        if(!std::isfinite(result)||result<range.start||result>range.end)return {};
        auto displayed=param.valueToString(result).trim().toLowerCase().replaceCharacter(',','.');
        if(displayed.isEmpty()||!displayed.substring(0,1).containsAnyOf("0123456789-+."))return {};
        const auto suffix=canonicalUnit(displayed.removeCharacters("0123456789-+. ").trim());
        auto echoedUnit=suffix.isEmpty()?canonicalUnit(param.getLabel()):suffix;
        if(echoedUnit.isEmpty()){
            const auto name=param.getParameterName().toLowerCase();
            for(const auto* u:{"khz","hz","db","ms"})
                if(name.endsWith(String(" ")+u)||name.endsWith(String("(")+u+")")){echoedUnit=u;break;}
        }
        auto family=[](const String& u){return u=="khz"?String("hz"):u;};
        if(family(echoedUnit)!=family(unit))return {};
        const double wanted=r.value*(unit=="khz"?1000.:1.);
        const double echoed=displayed.getDoubleValue()*(echoedUnit=="khz"?1000.:1.);
        if(std::abs(echoed-wanted)>jmax(.001,std::abs(wanted)*.01))return {};
    }
    if(!std::isfinite(result)||result<range.start||result>range.end)return {};
    return range.snapToLegalValue(result);
}
}

bool Main::performVoiceTarget(const voiceTargets::Request& r) {
    using namespace voiceTargets;
    auto fail=[this](const char* en,const char* es){setStatus(String::fromUTF8(voiceEnglish()?en:es));return false;};
    const auto ts=tracksList();
    const auto trackByName=[&]{
        if(r.index>0)return isPositiveAndBelow(r.index-1,ts.size())?r.index-1:-1;
        const int exact=uniqueIndex(ts.size(),r.target,[&](int i){return ts[i]->getName();});
        if(exact>=0)return exact;
        return uniqueIndex(ts.size(),r.target,[&](int i){return ts[i]->getName().trimCharactersAtStart("0123456789 .-_");});
    };
    if(r.action==Action::selectTrack){
        if(r.target=="master"||r.target=="main"){selectMaster();return true;}
        const int i=trackByName();
        if(i<0)return fail("Track not found or name ambiguous","Pista inexistente o nombre ambiguo");
        selectHeader(i,{});return true;
    }
    if(r.action==Action::bar){
        if(edit->getTransport().isRecording())return fail("Stop recording before seeking","Detén la grabación antes de mover el cursor");
        te::tempo::BarsAndBeats position;position.bars=r.index-1;
        auto time=edit->tempoSequence.toTime(position);
        edit->getTransport().setPosition(time);marker=beats(time);timeline.repaint();return true;
    }
    if(r.action==Action::volume||r.action==Action::pan){
        auto* channel=channelVolume();
        if(!channel)return fail("No active channel","Sin canal activo");
        auto parameter=r.action==Action::pan?channel->panParam:channel->volParam;
        const float previous=parameter->getCurrentValue();
        transaction("Voice mix");
        parameter->parameterChangeGestureBegin();
        if(r.action==Action::pan){channel->setPan(float(r.value/100.));pan.setValue(channel->getPan(),dontSendNotification);}
        else {channel->setVolumeDb(float(r.value));volume.setValue(channel->getVolumeDb(),dontSendNotification);}
        parameter->parameterChangeGestureEnd();
        if(previous!=parameter->getCurrentValue())
            edit->getUndoManager().perform(new DeviceParameterAction(*edit,{{parameter->getOwnerID(),parameter->paramID,previous,parameter->getCurrentValue()}}));
        timeline.repaint();return true;
    }
    if(r.action==Action::send){
        auto* source=track();
        if(!source||source->state.hasProperty("pvlseReturn"))return fail("Select a source track","Selecciona una pista de origen");
        const auto requested=String(r.target);
        te::AudioTrack* ret=nullptr;
        for(auto* t:ts)if(t->state.hasProperty("pvlseReturn")
            &&(channelui::letter(int(t->state["pvlseReturn"])).equalsIgnoreCase(requested)
            ||nameKey(t->getName())==nameKey(requested))){if(ret)return fail("Ambiguous return","Retorno ambiguo");ret=t;}
        if(!ret&&requested.equalsIgnoreCase("a")&&r.value>0)ret=createReturn(false);
        if(!ret)return fail("Return not found","Retorno inexistente");
        auto* send=source->getAuxSendPlugin(int(ret->state["pvlseReturn"]));
        transaction("Voice send");
        if(send)send->setGainDb(channelui::decibels(float(r.value)));
        else if(r.value>0&&!setSend(source,ret,channelui::decibels(float(r.value)),false))return fail("Send unavailable","Envío no disponible");
        if(mixer)mixer->refresh();
        timeline.repaint();return true;
    }
    if(r.action==Action::mute||r.action==Action::solo||r.action==Action::arm){
        auto* dest=track();
        if(!r.target.empty()){const int found=trackByName();dest=found>=0?ts[found]:nullptr;}
        if(!dest)return fail("Select a track or use its number","Selecciona una pista o indica su número");
        if(r.action==Action::arm){
            if(isFrozen(dest))return fail("Unfreeze the track first","Descongela la pista primero");
            bool found=false;
            for(auto* input:edit->getAllInputDevices())if(input->getTargets().contains(dest->itemID)) {
                input->setRecordingEnabled(dest->itemID,r.enabled);found=true;
            }
            if(r.enabled&&!found)return fail("Assign a recording input first","Asigna primero una entrada de grabación");
            dest->state.setProperty("pvlseArmed",r.enabled,&edit->getUndoManager());
        }else if(r.action==Action::solo)dest->setSolo(r.enabled);
        else dest->setMute(r.enabled);
        timeline.repaint();return true;
    }
    auto& chainList=currentPlugins();
    if(r.action==Action::addDevice){
        if(browser.dirty)browser.refresh();
        const int idx=uniqueIndex(browser.items.size(),r.target,[&](int i){
            const auto& item=browser.items.getReference(i);return item.type.startsWith("file:")?String():item.name;
        });
        if(idx<0)return fail("Device not found or name ambiguous","Dispositivo inexistente o nombre ambiguo");
        const auto item=browser.items.getReference(idx);
        if(masteringCheck.running()&&MasteringLoadCheck::applies(item.description))
            return fail("A mastering plug-in is already being checked","Ya hay un plugin de mastering en comprobación");
        const auto count=chainList.size(),tracksBefore=ts.size();
        addDevice(item);
        return tracksList().size()>tracksBefore||chainList.size()>count||masteringCheck.running();
    }
    const auto& pluginName=r.action==Action::openDevice?r.target:r.device;
    int slot=chain.getSelectedItemIndex();
    if(!pluginName.empty()){
        auto number=pluginName;
        if(pvlseVoice::words::stripStart(number,{"slot","ranura"})){
            const auto idx=pvlseVoice::parseNumberText(number,voiceEnglish());
            const auto visible=deviceOrder();
            slot=idx&&*idx>=1&&std::floor(*idx)==*idx&&*idx<=visible.size()?visible[int(*idx)-1]:-1;
        }else{
            slot=uniqueIndex(chainList.size(),pluginName,[&](int i){
                auto name=chainList[i]->getName();
                if(name.startsWithIgnoreCase("PVLSE ")&&!String(pluginName).startsWithIgnoreCase("PVLSE "))name=name.substring(6);
                return name;
            });
        }
    }
    if(!isPositiveAndBelow(slot,chainList.size()))return fail("Choose a device in the active channel","Elige un dispositivo de la cadena activa");
    auto* plugin=chainList[slot];
    if(r.action==Action::openDevice){
        detailMidi=false;reopenDetail();chain.setSelectedItemIndex(slot,sendNotificationSync);
        resized();openDevice();return true;
    }
    if(r.action!=Action::parameter)return false;
    if(!masterSelected&&isFrozen(track()))return fail("Unfreeze the track first","Descongela la pista primero");
    int n=uniqueIndex(plugin->getNumAutomatableParameters(),r.target,[&](int i){return plugin->getAutomatableParameter(i)->getParameterName();});
    if(n<0)n=uniqueIndex(plugin->getNumAutomatableParameters(),r.target,[&](int i){return plugin->getAutomatableParameter(i)->paramID;});
    if(n<0)return fail("Parameter not exposed or name ambiguous","Parámetro sin exponer o nombre ambiguo");
    auto par=plugin->getAutomatableParameter(n);
    auto value=parameterValue(*par,r);
    if(!value)return fail("Value or unit unsupported; try a percentage","Valor o unidad incompatible. Prueba con un porcentaje");
    auto original=par->getCurrentValue();
    if(original!=*value){
        transaction("Voice parameter");
        par->parameterChangeGestureBegin();par->setParameter(*value,sendNotification);par->parameterChangeGestureEnd();
        edit->getUndoManager().perform(new DeviceParameterAction(*edit,{{par->getOwnerID(),par->paramID,original,par->getCurrentValue()}}));
    }
    return true;
}
