// A version contains edit data. Media remains shared at the project-relative paths.
// A sibling branch can contribute its MIDI notes without replacing the live device chain.
namespace localVersions {
static ValueTree readVersion(const File& file){
    FileInputStream stream(file);if(!stream.openedOk())return {};
    auto node=ValueTree::readFromStream(stream);
    return node.hasType("PVLSE_VERSION")&&node.getChildWithName(te::IDs::EDIT).isValid()?node:ValueTree{};
}
static ValueTree findId(ValueTree root,const String& id,const Identifier& type){
    if(root.hasType(type)&&root[te::IDs::id].toString()==id)return root;
    for(auto child:root)if(auto result=findId(child,id,type);result.isValid())return result;
    return {};
}
static void ensureNoteIDs(ValueTree seq){
    std::set<String> used;
    for(auto note:seq)if(note.hasType(te::IDs::NOTE)){
        String id=note["pvlseEventID"];
        if(id.isEmpty()||!used.insert(id).second){id=Uuid().toString();note.setProperty("pvlseEventID",id,nullptr);used.insert(id);}
    }
}
using Notes=std::map<String,ValueTree>;
static Notes notes(ValueTree seq){
    Notes result;for(auto n:seq)if(n.hasType(te::IDs::NOTE))result.emplace(n["pvlseEventID"].toString(),n);return result;
}
static bool equal(ValueTree a,ValueTree b){return a.isValid()==b.isValid() && (!a.isValid()||a.isEquivalentTo(b));}
}
void Main::localVersionMenu(){
    auto tx=[&](const char* es,const char* en){return String::fromUTF8(voiceEnglish()?en:es);};
    if(!everSaved){setStatus(tx("Guarda el proyecto antes de crear versiones","Save the project before creating versions"));return;}
    if(edit->getTransport().isRecording()||edit->getTransport().isPlaying()){setStatus(tx("Detén el transporte para trabajar con versiones","Stop transport to work with versions"));return;}
    File folder=project.getSiblingFile(project.getFileNameWithoutExtension()+"_Versions");
    auto files=folder.findChildFiles(File::findFiles,false,"*.pvlsev");
    auto* clip=midiClip();PopupMenu menu, alternatives, restore;
    menu.addItem(1,tx("Guardar versión local","Save local version"));
    for(int i=0;i<files.size();++i){
        alternatives.addItem(100+i,files[i].getFileNameWithoutExtension());
        restore.addItem(100+files.size()+i,files[i].getFileNameWithoutExtension());
    }
    menu.addSubMenu(tx("Abrir versión como copia de trabajo","Open version as working copy"),restore,!files.isEmpty());
    menu.addSubMenu(tx("Incorporar notas de la versión al clip seleccionado","Merge version notes into selected clip"),alternatives,clip!=nullptr&&!files.isEmpty());
    const int answer=pvlseui::showMenu(menu);if(!answer)return;
    if(answer==1){
        AlertWindow dialog(tx("Guardar versión","Save version"),{},AlertWindow::NoIcon);
        dialog.addTextEditor("name",{},tx("Nombre","Name"));dialog.addButton(tx("Guardar","Save"),1,KeyPress(KeyPress::returnKey));dialog.addButton(tx("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
        if(dialog.runModalLoop()!=1)return;
        auto name=File::createLegalFileName(dialog.getTextEditorContents("name").trim());if(name.isEmpty()||folder.createDirectory().failed())return;
        for(auto* row:tracksList())for(auto* item:row->getClips())if(auto* mc=dynamic_cast<te::MidiClip*>(item))localVersions::ensureNoteIDs(mc->getSequence().state);
        edit->flushState();ValueTree version("PVLSE_VERSION");
        const auto id=Uuid().toString();
        version.setProperty("id",id,nullptr);version.setProperty("parent",edit->state["pvlseVersionHead"],nullptr);
        version.addChild(edit->state.createCopy(),-1,nullptr);
        auto file=folder.getNonexistentChildFile(name,".pvlsev");TemporaryFile temp(file);
        {FileOutputStream stream(temp.getFile());if(!stream.openedOk())return;version.writeToStream(stream);stream.flush();if(stream.getStatus().failed())return;}
        if(!localVersions::readVersion(temp.getFile()).isValid()||!temp.overwriteTargetFileWithTemporary()){setStatus(tx("No se pudo guardar la versión","Version write failed"));return;}
        edit->state.setProperty("pvlseVersionHead",id,nullptr);edit->markAsChanged();setStatus(file.getFileName());return;
    }
    int row=answer-100-files.size();
    if(isPositiveAndBelow(row,files.size())){
        auto version=localVersions::readVersion(files[row]);if(!version.isValid()||!confirmDiscard())return;
        auto work=version.getChildWithName(te::IDs::EDIT).createCopy();
        work.setProperty("pvlseVersionHead",version["id"],nullptr);
        auto originalPath=project;
        load(originalPath,work);everSaved=true;edit->markAsChanged();newBackupSeries();
        setStatus(tx("Versión abierta para editar","Version opened for editing"));return;
    }
    if(!clip||!isPositiveAndBelow(answer-100,files.size())||!clipsEditable())return;
    auto incoming=localVersions::readVersion(files[answer-100]);if(!incoming.isValid())return;
    std::map<String,File> byId;std::map<String,String> parents;
    // Load at most one snapshot at once while discovering the common ancestor.
    for(const auto& file:files)if(auto v=localVersions::readVersion(file);v.isValid()){
        String id=v["id"].toString();byId[id]=file;parents[id]=v["parent"].toString();
    }
    std::set<String> ours,seen;
    for(String id=edit->state["pvlseVersionHead"].toString();byId.count(id)&&ours.insert(id).second;id=parents[id]){}
    String common;
    for(String id=incoming["id"].toString();byId.count(id)&&seen.insert(id).second;id=parents[id]){
        if(ours.count(id)){common=id;break;}
    }
    if(common.isEmpty()){setStatus(tx("Las versiones carecen de un antepasado común","No common ancestor"));return;}
    auto getSequence=[&](ValueTree v){auto mc=localVersions::findId(v.getChildWithName(te::IDs::EDIT),clip->itemID.toString(),clip->state.getType());return mc.getChildWithName(clip->getSequence().state.getType());};
    auto base=getSequence(localVersions::readVersion(byId[common])),theirs=getSequence(incoming),live=clip->getSequence().state;
    if(!base.isValid()||!theirs.isValid()){setStatus(tx("El clip no existe en ambas versiones","Clip missing from a version"));return;}
    if(!base.isValid())return;
    localVersions::ensureNoteIDs(live);auto a=localVersions::notes(base),b=localVersions::notes(theirs),c=localVersions::notes(live);
    std::set<String> keys;for(auto& i:a)keys.insert(i.first);for(auto& i:b)keys.insert(i.first);
    struct Diff{String id;bool conflict;};std::vector<Diff> changes;int conflicts=0;
    for(auto& id:keys){if(localVersions::equal(a[id],b[id])||localVersions::equal(b[id],c[id]))continue;
        bool conflict=!localVersions::equal(a[id],c[id]);changes.push_back({id,conflict});conflicts+=conflict;}
    if(changes.empty()){setStatus(tx("Sin cambios de notas para incorporar","No note changes to merge"));return;}
    AlertWindow confirm(tx("Incorporar notas","Merge notes"),String(int(changes.size()))+tx(" cambios. Conflictos: "," changes. Conflicts: ")+String(conflicts),AlertWindow::NoIcon);
    confirm.addButton(tx("Conservar conflictos locales","Keep local conflicts"),1);
    if(conflicts)confirm.addButton(tx("Usar notas de la versión","Use version notes"),2);
    confirm.addButton(tx("Cancelar","Cancel"),0,KeyPress(KeyPress::escapeKey));
    const int choice=confirm.runModalLoop();if(!choice)return;
    transaction(tx("Incorporar notas de versión","Merge version notes"));auto& undo=edit->getUndoManager();
    for(auto& change:changes){if(change.conflict&&choice==1)continue;
        ValueTree old=c[change.id], next=b[change.id];
        if(old.isValid()&&next.isValid())old.copyPropertiesAndChildrenFrom(next,&undo);
        else if(old.isValid())live.removeChild(old,&undo);else if(next.isValid())live.addChild(next.createCopy(),-1,&undo);}
    refreshEditing();
}
