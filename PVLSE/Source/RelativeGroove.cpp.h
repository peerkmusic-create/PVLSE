namespace relativeGroove {
struct Edge { String from,to; double delay; bool beats; };
}
void Main::relativeGrooveMenu(){
    if(!edit||edit->getTransport().isRecording())return;
    auto tx=[&](const char* es,const char* en){return String::fromUTF8(voiceEnglish()?en:es);};
    auto links=edit->state.getChildWithName("PVLSE_GROOVE");
    PopupMenu menu;menu.addItem(1,tx("Relacionar dos clips…","Link two clips…"),selected.size()==2);
    menu.addItem(2,tx("Aplicar relaciones","Apply relationships"),links.getNumChildren()>0);
    menu.addItem(3,tx("Proteger o liberar los clips seleccionados","Toggle protection of selected clips"),!selected.isEmpty());
    menu.addItem(4,tx("Desvincular los clips seleccionados","Unlink selected clips"),!selected.isEmpty()&&links.isValid());
    int op=pvlseui::showMenu(menu);if(!op)return;
    auto& undo=edit->getUndoManager();
    if(op==3){bool protect=false;for(auto c:selected)protect|=!bool(c->state["pvlseGrooveProtect"]);
        transaction(tx("Protección de groove","Groove protection"));for(auto c:selected)c->state.setProperty("pvlseGrooveProtect",protect,&undo);return;}
    if(op==4){transaction(tx("Desvincular groove","Unlink groove"));
        for(int i=links.getNumChildren();--i>=0;){auto link=links.getChild(i);for(auto c:selected)
            if(c->itemID.toString()==link["from"].toString()||c->itemID.toString()==link["to"].toString()){links.removeChild(i,&undo);break;}}
        return;}
    std::map<String,relativeGroove::Edge> inputs;
    for(auto l:links){relativeGroove::Edge e{l["from"].toString(),l["to"].toString(),double(l["delay"]),bool(l["beats"])};
        if(!inputs.emplace(e.to,e).second || !std::isfinite(e.delay)){setStatus(tx("Relaciones incompatibles","Conflicting relationships"));return;}}
    relativeGroove::Edge newEdge;
    if(op==1){
        if(selected.size()!=2)return;
        auto a=selected[0], b=selected[1];AlertWindow d(tx("Relación rítmica","Rhythmic relationship"),tx("El destino sigue el impacto de la referencia","The target follows the reference impact"),AlertWindow::NoIcon);
        StringArray names;for(auto c:selected)names.add(c->getTrack()->getName()+" / "+c->getName()+" ["+c->itemID.toString()+"]");
        d.addComboBox("reference",names,tx("Referencia","Reference"));d.addComboBox("units",{"ms",tx("Negras","Quarter notes")},tx("Unidad","Unit"));
        d.addTextEditor("delay","0",tx("Desplazamiento (+ / −)","Offset (+ / −)"));
        d.addButton(tx("Aplicar","Apply"),1,KeyPress(KeyPress::returnKey));d.addButton(tx("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
        if(d.runModalLoop()!=1)return;
        if(d.getComboBoxComponent("reference")->getSelectedItemIndex()==1)std::swap(a,b);
        double value;if(!impactEdit::number(d.getTextEditorContents("delay"),value))return;
        newEdge={a->itemID.toString(),b->itemID.toString(),value,d.getComboBoxComponent("units")->getSelectedItemIndex()==1};
        inputs[newEdge.to]=newEdge;
    }
    std::map<String,te::Clip*> clips;for(auto* t:tracksList())for(auto* c:t->getClips())clips[c->itemID.toString()]=c;
    std::map<String,double> positions;std::set<String> visiting;
    auto anchor=[](te::Clip* c){return double(c->state.getProperty("pvlseImpactSec",0.0));};
    std::function<bool(const String&)> solve=[&](const String& id){
        if(positions.count(id))return true;
        if(!clips.count(id)||!visiting.insert(id).second)return false;
        auto* clip=clips[id];double start=clip->getPosition().getStart().inSeconds();
        if(auto it=inputs.find(id);it!=inputs.end()){
            const auto& e=it->second;if(!solve(e.from))return false;
            const double reference=positions[e.from]+anchor(clips[e.from]);
            double target=(e.beats?seconds(beats(TP(reference))+e.delay):reference+.001*e.delay)-anchor(clip);
            if(!std::isfinite(target)||target<0||target+clip->getPosition().getLength().inSeconds()>te::Edit::getMaximumLength().inSeconds())return false;
            if((bool(clip->state["pvlseGrooveProtect"])||isFrozen(dynamic_cast<te::AudioTrack*>(clip->getTrack())))&&std::abs(start-target)>1.e-8)return false;
            start=target;
        }
        visiting.erase(id);positions[id]=start;return true;
    };
    for(auto& input:inputs)if(!solve(input.first)){setStatus(tx("Revisa ciclos, clips ausentes, protegidos o fuera del proyecto","Check for cycles, missing or protected clips, and project bounds"));return;}
    transaction(tx("Relaciones de groove","Groove relationships"));
    if(op==1){links=edit->state.getOrCreateChildWithName("PVLSE_GROOVE",&undo);
        for(int i=links.getNumChildren();--i>=0;)if(links.getChild(i)["to"].toString()==newEdge.to)links.removeChild(i,&undo);
        ValueTree l("LINK");l.setProperty("from",newEdge.from,nullptr);l.setProperty("to",newEdge.to,nullptr);
        l.setProperty("beats",newEdge.beats,nullptr);l.setProperty("delay",newEdge.delay,nullptr);links.addChild(l,-1,&undo);}
    for(auto& [id,e]:inputs)clips[id]->setStart(TP(positions[id]),false,true);
    refreshEditing();
}
