    File defaultKit()const{
        auto f=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Presets").getChildFile("F Loops");
        return f.isDirectory()?f:File::getSpecialLocation(File::userMusicDirectory);
    }
    static bool audio(const File& f){return f.hasFileExtension("wav;aif;aiff;flac;ogg;mp3;m4a");}
    void rebuild(){
        files.clear();firstFile=0;
        auto append=[&](String label,File file={},Browser::Item item={},bool group=false){
            if(group||query.isEmpty()||label.containsIgnoreCase(query))files.push_back({label,file,item,group});
        };
        if(filter==0||filter==4){
            append("F Loops   /   Drums",defaultKit(),{},true);
            if(a.rightLibrary)for(auto path:a.rightLibrary->pins){
                auto f=File(path);if(f.isDirectory()&&f!=defaultKit())append(f.getFileName(),f,{},true);
            }
            if(folder.isDirectory()){
                if(folder!=defaultKit()&&folder.getParentDirectory()!=folder)
                    append("..   "+folder.getParentDirectory().getFileName(),folder.getParentDirectory(),{},true);
                auto list=folder.findChildFiles(File::findDirectories|File::ignoreHiddenFiles,false);
                list.sort();for(auto& file:list)append(file.getFileName(),file,{},true);
                auto children=folder.findChildFiles(File::findFiles|File::ignoreHiddenFiles,false);
                children.sort();for(auto& f:children)
                    if(audio(f)||f.hasFileExtension("mid;midi;adg;adv;pvlserack;flp;mls"))append(f.getFileName(),f);
            }
        }
        if(filter==0||filter==2||filter==3){
            for(auto& d:a.browser.items){
                if(d.type.startsWith("file:"))continue;
                bool effect=!d.synth;
                if((filter==2&&effect)||(filter==3&&!effect))continue;
                append(d.name,{},d);
            }
        }
        if(filter==1){
            for(auto* t:a.tracksList()){
                append(t->getName(),{},{"","track:"+id(t)});
                for(auto* c:t->getClips())append("    "+c->getName(),{},{"","clip:"+c->itemID.toString()});
            }
            for(auto i:patterns())append(patternName(i),{},{"","pattern:"+String(i)});
        }
        repaint();
    }
    void browse(const File& f){
        if(!f.isDirectory())return;
        filter=4;query.clear();folder=f;rebuild();
    }
    void addFolder(){
        FileChooser dialog("Carpeta de sonidos",folder);
        if(dialog.browseForDirectory()){
            auto folderChosen=dialog.getResult();
            if(a.rightLibrary)a.rightLibrary->pin(folderChosen);
            browse(folderChosen);
        }
    }
    void choose(Track* t){
        if(!t){a.selectMaster(false);fxID="main";return;}
        if(!a.tracksList().contains(t))return;
        a.selectTrack(a.tracksList().indexOf(t));fxID=id(t);
        if(rows().contains(t))selected=id(t);
    }
    void editDevice(Track* t,int idx=-1){
        choose(t);
        if(idx<0&&t&&synth(t))idx=t->pluginList.indexOf(synth(t));
        if(idx<0){a.openChannelDevice();return;}
        a.refreshChain(idx);a.openDevice();
    }
    void audition(Track* t,int pitch=-1){
        if(!t||!synth(t))return;
        auto key=id(t);auto note=pitch<0?root(t):pitch;
        t->injectLiveMidiMessage(MidiMessage::noteOn(1,note,(uint8)108),te::notMPE);
        Timer::callAfterDelay(155,[self=Component::SafePointer<FLoops>(this),key,note]{
            if(self&&self->a.edit)if(auto* trk=self->channel(key))
                trk->injectLiveMidiMessage(MidiMessage::noteOff(1,note),te::notMPE);
        });
    }
    Track* sample(const File& f,Track* t){
        if(!f.existsAsFile()||!audio(f)||(t&&!available(t)))return nullptr;
        te::AudioFile af(a.engine,f);
        if(!af.isValid()||af.getLength()<=0.){hint="Audio no compatible";return nullptr;}
        auto media=a.project.getParentDirectory().getChildFile(a.project.getFileNameWithoutExtension()+"_Media").getChildFile("F Loops");
        if(!media.createDirectory()){hint="No se pudo crear la carpeta de samples";return nullptr;}
        auto copy=media.getChildFile(f.getFileName());
        if(copy!=f){
            if(copy.existsAsFile()&&!copy.hasIdenticalContentTo(f))copy=media.getNonexistentChildFile(f.getFileNameWithoutExtension(),f.getFileExtension(),false);
            if(!copy.existsAsFile()&&!f.copyFileTo(copy)){hint="No se pudo copiar el sonido";return nullptr;}
        }
        auto p=edit().getPluginCache().createNewPlugin(te::SamplerPlugin::xmlTypeName,{});
        auto* sampler=dynamic_cast<te::SamplerPlugin*>(p.get());if(!sampler)return nullptr;
        sampler->state.setProperty("flPanInput",true,nullptr);
        auto err=sampler->addSound(copy.getFullPathName(),f.getFileNameWithoutExtension(),0.,af.getLength(),0.);
        if(err.isNotEmpty()){hint=err;return nullptr;}
        sampler->setSoundParams(0,60,0,127);sampler->setSoundOpenEnded(0,true);
        const bool fresh=!t;
        if(!t){auto before=a.tracksList().size();a.addTrack(true);if(a.tracksList().size()==before)return nullptr;t=a.track();}
        choose(t);int index=a.placeInstrument(p,true);if(index<0)return nullptr;
        if(fresh||t->getName()=="MIDI"||t->getName()==t->state["flSample"].toString())t->setName(f.getFileNameWithoutExtension());
        t->state.setProperty("flSample",f.getFileNameWithoutExtension(),undo());
        t->state.setProperty("flRoot",60,undo());
        if(fresh)t->setColour(lane(rows().size()-1));
        selected=fxID=id(t);a.refreshChain(index);
        if(fresh)firstTrack=jmax(0,rows().size()-jmax(1,(panels[Rack].r.getHeight()-64)/30));
        if(patRunning)launchPending=true;
        hint=t->getName()+"   /   "+String(af.getLength(),2)+" s";
        if(a.preview)a.preview->stop();
        return t;
    }
    Track* addDevice(const Browser::Item& device,Track* t,bool master=false){
        if(!t&&!master&&device.synth){a.addTrack(true);t=a.track();if(t)t->setName(device.name);}
        if(!t&&!master)t=channel(selected);
        if(!t&&!master){hint="Elige un canal de destino";return nullptr;}
        if(master&&device.synth)return nullptr;
        choose(t);a.handleDrop(a.itemDescription(device),false,a.marker,master);
        if(t&&device.synth){selected=id(t);if(patRunning)launchPending=true;}
        hint=a.status;return t;
    }
    std::vector<float>& waveform(const File& file){
        auto path=file.getFullPathName();auto it=peaks.find(path);
        if(it!=peaks.end())return it->second;
        if(peaks.size()>=48)peaks.clear();
        auto& dst=peaks[path];
        std::unique_ptr<AudioFormatReader> rd(a.format.createReaderFor(file));
        if(!rd||rd->lengthInSamples<1)return dst;
        int n=int(std::min<juce::int64>(rd->lengthInSamples,220500LL));
        AudioBuffer<float> data(1,n);
        if(rd->read(&data,0,n,0,true,false)){
            for(int i=0;i<112;i++){
                int pos=i*n/112;
                dst.push_back(data.getMagnitude(0,pos,jmax(1,(i+1)*n/112-pos)));
            }
        }
        return dst;
    }
    void browserClick(int index,bool twice){
        if(!isPositiveAndBelow(index,int(files.size())))return;
        auto e=files[index];
        if(e.group){browse(e.file);return;}
        if(e.file.hasFileExtension("flp;mls")){if(twice)mlImport(e.file);else hint="Doble clic para importar en F Loops";return;}
        if(e.item.type.startsWith("track:")){choose(channel(e.item.type.substring(6)));return;}
        if(e.item.type.startsWith("clip:")){if(auto* c=findClip(e.item.type.substring(5))){focusSong();a.selectClip(c);a.leftBeat=a.beats(c->getPosition().getStart());syncChannel();toggle(Playlist,true);a.timeline.grabKeyboardFocus();}return;}
        if(e.item.type.startsWith("pattern:")){selectPattern(e.item.type.substring(8).getIntValue());return;}
        if(audio(e.file)){
            heard=e.file;
            if(twice){sample(e.file,nullptr);return;}
            if(listen)a.previewFile(heard);hint=e.label;return;
        }
        if(twice){
            if(e.file!=File())a.dropFilesNew({e.file.getFullPathName()},a.marker);
            else addDevice(e.item,e.item.synth?nullptr:channel(selected));
        }
    }
    void accept(Entry e,Point<int> point,int offset=0){
        if(e.file.hasFileExtension("flp;mls")){mlImport(e.file);return;}
        auto h=find(point);if(h.part<0)return;
        auto* t=channel(h.obj);
        if(e.file.isDirectory()&&!e.file.hasFileExtension("vst3")){browse(e.file);return;}
        if(h.part==BrowserPane){if(audio(e.file)){heard=e.file;a.previewFile(heard);}return;}
        bool songArea=h.part==Playlist;
        if(songArea)t=trackAt(point);
        if(h.part==Mixer&&!t&&h.obj!="main")t=channel(fxID);
        if(offset>0)t=nullptr;
        if(e.file!=File()){
            if(audio(e.file)&&!songArea){if(h.obj!="main")sample(e.file,t);return;}
            double b=songArea?beatAt(point.x):a.marker;
            if(t)choose(t);
            if(songArea&&t&&(audio(e.file)||e.file.hasFileExtension("mid;midi")))a.importFiles({e.file.getFullPathName()},a.tracksList().indexOf(t),b);
            else a.dropSurfaceFiles({e.file.getFullPathName()},!t&&h.obj!="main",b,h.obj=="main");
        }else if(e.item.type.isNotEmpty()&&!e.item.type.startsWith("track:")&&!e.item.type.startsWith("clip:")&&!e.item.type.startsWith("pattern:"))addDevice(e.item,t,h.obj=="main");
    }
    bool isInterestedInFileDrag(const StringArray&)override{return isVisible();}
    void filesDropped(const StringArray& paths,int x,int y)override{
        for(auto path:paths)if(File(path).hasFileExtension("flp;mls")){mlImport(File(path));return;}
        int off=0;for(auto path:paths){File f(path);accept({f.getFileName(),f},{x,y},off++);}repaint();
    }
    bool isInterestedInDragSource(const SourceDetails& d)override{return d.description.isObject()||d.description.toString()=="library:RIGHT";}
    void itemDropped(const SourceDetails& d)override{
        if(d.description.toString()=="library:RIGHT"&&a.rightLibrary){filesDropped(a.rightLibrary->selectedFiles(),d.localPosition.x,d.localPosition.y);return;}
        if(auto* obj=d.description.getDynamicObject()){
            if(obj->getProperty("type").toString().startsWith("file:")){filesDropped({obj->getProperty("file").toString()},d.localPosition.x,d.localPosition.y);return;}
            auto h=find(d.localPosition);auto* t=channel(h.obj);if(t)choose(t);
            a.handleDrop(d.description,!t&&h.obj!="main",a.marker,h.obj=="main");
        }
    }
