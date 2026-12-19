#pragma once
// Resolve every reference against the *old* edit before changing its location.
// Work on managed sources only. A plug-in's private state is opaque to the host.
namespace projectMedia {
static File folder(const File& f){return f.getSiblingFile(f.getFileNameWithoutExtension()+"_Media");}
struct Collection {
    te::Edit& edit;
    const File previous,target,media;
    struct Change {ValueTree node;Identifier field;var oldValue;String newValue;};
    std::vector<Change> changes;
    std::map<String,File> copies;
    StringArray missing;
    String failure;
    Collection(te::Edit& e,const File& from,const File& to):edit(e),previous(from),target(to),media(folder(to)){}
    void change(ValueTree node,const Identifier& key,const String& v){
        if(node[key].toString()!=v)changes.push_back({node,key,node[key],v});
    }
    void apply(bool forward){
        for(auto& c:changes){
            if(forward)c.node.setProperty(c.field,c.newValue,nullptr);
            else if(c.oldValue.isVoid())c.node.removeProperty(c.field,nullptr);
            else c.node.setProperty(c.field,c.oldValue,nullptr);
        }
    }
    String relative(const File& f)const{
        return f.getRelativePathFrom(target.getParentDirectory()).replaceCharacter('\\','/');
    }
    File copy(const File& src,const String& subfolder={}){
        if(!src.existsAsFile()||failure.isNotEmpty())return {};
        if(src.isAChildOf(media))return src;
        const auto key=src.getFullPathName();
        if(auto it=copies.find(key);it!=copies.end())return it->second;
        auto dir=subfolder.isEmpty()?media:media.getChildFile(subfolder);
        if(!dir.createDirectory()){failure=dir.getFullPathName();return {};}
        auto dest=dir.getChildFile(src.getFileName());
        if(dest.exists()&&(!dest.existsAsFile()||!dest.hasIdenticalContentTo(src)))
            dest=dir.getNonexistentChildFile(src.getFileNameWithoutExtension(),src.getFileExtension(),false);
        if(!dest.existsAsFile()){
            TemporaryFile temp(dest);
            if(!src.copyFileTo(temp.getFile())||temp.getFile().getSize()!=src.getSize()
                ||!temp.overwriteTargetFileWithTemporary()){
                failure=src.getFileName();return {};
            }
        }
        copies[key]=dest;return dest;
    }
    void reference(ValueTree node,Identifier field,String group={}){
        const auto path=node[field].toString();
        if(path.isEmpty())return;
        auto src=te::SourceFileReference::findFileFromString(edit,path);
        // Some earlier projects stored absolute paths to already collected takes.
        if(!src.existsAsFile()&&File::isAbsolutePath(path)){
            const auto leaf=folder(previous).getChildFile(src.getFileName());
            if(src.getParentDirectory().getFileName()==folder(previous).getFileName()&&leaf.existsAsFile())src=leaf;
        }
        if(!src.existsAsFile()){
            missing.addIfNotAlreadyThere(path);
            if(src!=File()&&target.getParentDirectory()!=previous.getParentDirectory())
                change(node,field,src.getFullPathName());
            return;
        }
        auto dest=copy(src,group);
        if(dest!=File())change(node,field,relative(dest));
    }
    void collectRack(ValueTree node){
        auto xml=parseXML(node["adgXML"].toString());if(!xml)return;
        auto base=previous.getSiblingFile(node["adgBase"].toString());
        bool any=false;
        auto walk=[&](auto&& self,XmlElement* x,bool samples)->void{
            samples|=x->hasTagName("SampleParts");
            if(samples&&x->hasTagName("FileRef")){
                auto* path=x->getChildByName("Path");auto* rel=x->getChildByName("RelativePath");
                String abs=path?path->getStringAttribute("Value"):String();
                String ref=rel?rel->getStringAttribute("Value"):String();
                if(abs.isEmpty()&&ref.isEmpty())return;
                auto src=base.getChildFile(ref);
                if(!src.existsAsFile()&&File::isAbsolutePath(abs))src=File(abs);
                if(!src.existsAsFile())src=base.getChildFile(abs.replaceCharacter('\\','/').fromLastOccurrenceOf("/",false,false));
                if(!src.existsAsFile()){missing.addIfNotAlreadyThere(abs.isEmpty()?ref:abs);return;}
                auto dest=copy(src,"Racks");if(dest==File())return;
                if(!rel)rel=x->createNewChildElement("RelativePath");
                auto local=dest.getRelativePathFrom(media).replaceCharacter('\\','/');
                if(rel->getStringAttribute("Value")!=local||abs.isNotEmpty()){
                    rel->setAttribute("Value",local);if(path)path->setAttribute("Value","");any=true;
                }
                if(base!=media)any=true;
                return;
            }
            for(auto* c:x->getChildIterator())self(self,c,samples);
        };
        walk(walk,xml.get(),false);
        if(any){change(node,"adgBase",relative(media));change(node,"adgXML",xml->toString());}
    }
    void scan(ValueTree node,bool flSampler=false){
        if(failure.isNotEmpty())return;
        if(node.hasType(te::IDs::PLUGIN))flSampler=bool(node["flPanInput"]);
        if(node.hasType(te::IDs::AUDIOCLIP)||node.getParent().hasType(te::IDs::TAKES))
            reference(node,te::IDs::source);
        if(node.hasType(te::IDs::SOUND))reference(node,te::IDs::source,flSampler?"F Loops":"Sampler");
        if(node.hasType("PVLSE_LINKED_PRINT")||node.hasType("PVLSE_FREEZE"))reference(node,"file");
        if(node.hasProperty("adgXML"))collectRack(node);
        if(node.hasProperty("pvlseUnquantizedMedia")){
            auto name=node["pvlseUnquantizedMedia"].toString();
            if(name.isNotEmpty()){
                auto src=folder(previous).getChildFile(name);
                auto dest=copy(src);
                if(dest!=File())change(node,"pvlseUnquantizedMedia",dest.getRelativePathFrom(media).replaceCharacter('\\','/'));
                else missing.addIfNotAlreadyThere(name);
            }
        }
        if(node.hasType(te::IDs::SEQUENCE))return;
        for(auto child:node)scan(child,flSampler);
    }
};
}

bool Main::saveCollected(const File& target){
    if(!edit||target==File()||target.isDirectory()||!target.hasWriteAccess()){
        setStatus("No se puede escribir el proyecto en esa ubicación");return false;
    }
    if(deck){deck->stopTakes();if(deck->capture)deck->finishCapture();}
    edit->flushState();
    projectMedia::Collection bundle(*edit,project,target);
    bundle.scan(edit->state);
    if(bundle.failure.isNotEmpty()){
        setStatus("No se ha guardado. Error al copiar "+bundle.failure);return false;
    }
    const auto oldRetriever=edit->editFileRetriever;
    edit->editFileRetriever=[target]{return target;};
    bundle.apply(true);
    if(!te::EditFileOperations(*edit).save(false,true,false)){
        edit->editFileRetriever=oldRetriever;bundle.apply(false);
        edit->markAsChanged();setStatus("Error al guardar "+target.getFileName());return false;
    }
    project=target;everSaved=true;recoveredSession=false;
    backupEdit(true);
    if(fl)fl->hint.clear();
    if(bundle.missing.isEmpty()){
        setStatus("Recopilado y guardado   /   "+project.getFileName());
    }else{
        String msg="Guardado incompleto. Faltan "+String(bundle.missing.size())+" archivos. Revisa los medios antes de compartir.";
        setStatus(msg);
        if(isShowing())AlertWindow::showMessageBoxAsync(AlertWindow::WarningIcon,"PVLSE",msg+"\n\n"+bundle.missing.joinIntoString("\n").substring(0,1200));
    }
    return true;
}
bool Main::save(bool as){
    File target=project;
    if(as||!everSaved){
        auto suggested=recoveredSession?project.getParentDirectory().getNonexistentChildFile(project.getFileNameWithoutExtension()+"_recuperado",".pvlse"):project;
        FileChooser fc("Recopilar todo y guardar",suggested,"*.pvlse");
        if(!fc.browseForFileToSave(true))return false;
        target=fc.getResult().withFileExtension(".pvlse");
    }
    return saveCollected(target);
}
