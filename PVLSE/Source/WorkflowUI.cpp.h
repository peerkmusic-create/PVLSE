namespace libraryPaths {
int indexOf(const StringArray& paths,const File& file) {
    for(int i=0;i<paths.size();++i) if(File(paths[i])==file) return i;
    return -1;
}
int append(StringArray& paths,const File& file) {
    int i=indexOf(paths,file);
    if(i>=0) return i;
    paths.add(file.getFullPathName());
    return paths.size()-1;
}
void read(const XmlElement* parent,const String& tag,StringArray& paths) {
    if(!parent) return;
    for(auto* child:parent->getChildIterator()) {
        auto path=child->getStringAttribute("path");
        if(child->hasTagName(tag)&&File::isAbsolutePath(path)) append(paths,File(path));
    }
}
}
LibraryPanel::LibraryPanel(Main& owner):app(owner) {
    for(auto* c:std::initializer_list<Component*>{&places,&add,&remove,&tree,&listen,&stopPreview,&autoPreview,&syncPreview}) addAndMakeVisible(c);
    autoPreview.setToggleState(true,dontSendNotification);
    syncPreview.setToggleState(app.previewSync,dontSendNotification);
    syncPreview.onClick=[this]{
        app.previewSync=syncPreview.getToggleState();
        if(app.preview&&app.preview->transport.isPlaying()) {
            auto source=app.preview->original;app.preview->stop();app.previewFile(source);
        }
    };
    listen.onClick=[this]{auto files=selectedFiles();if(!files.isEmpty())app.previewFile(File(files[0]));};
    stopPreview.onClick=[this]{if(app.preview)app.preview->stop();};
    listen.setWantsKeyboardFocus(false);stopPreview.setWantsKeyboardFocus(false);
    tree.setRootItemVisible(false);tree.setMultiSelectEnabled(true);
    tree.setDragAndDropDescription("library:RIGHT");tree.addListener(this);
    places.setTextWhenNothingSelected("Sin carpetas");
    tree.setColour(FileTreeComponent::backgroundColourId,palette::panel);
    worker.startThread();
    places.onChange=[this]{selectRoot(places.getSelectedItemIndex());app.saveUI();};
    add.onClick=[this]{chooseFolders();};
    remove.onClick=[this]{
        int index=places.getSelectedItemIndex();
        if(!isPositiveAndBelow(index,pins.size()))return;
        libraryPaths::append(hiddenFolders,File(pins[index]));
        pins.remove(index);rebuildPlaces(index);app.saveUI();
    };
    rebuildPlaces(-1);
}
void LibraryPanel::chooseFolders() {
    if(chooser)return;
    auto home=contents.getDirectory();
    if(!home.isDirectory())home=File::getSpecialLocation(File::userDocumentsDirectory);
    chooser=std::make_unique<FileChooser>(String::fromUTF8("Añadir carpetas de samples"),home,String(),true,false,this);
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories|FileBrowserComponent::canSelectMultipleItems,
        [safe=Component::SafePointer<LibraryPanel>(this)](const FileChooser& dialog){
            if(!safe)return;
            auto result=dialog.getResults();
            safe->pinFolders(result);
            safe->chooser.reset();
        });
}
LibraryPanel::~LibraryPanel(){chooser.reset();tree.removeListener(this);worker.stopThread(3000);}
void LibraryPanel::paint(Graphics& g) {
    g.fillAll(palette::panel);g.setColour(palette::text);g.setFont(Font(12,Font::bold));
    g.drawText("CARPETAS DE SAMPLES",8,0,getWidth()-16,23,Justification::centredLeft);
    g.setColour(palette::line);g.drawRect(getLocalBounds());
}
void LibraryPanel::resized() {
    auto area=getLocalBounds().reduced(6,0);area.removeFromTop(26);
    auto buttons=area.removeFromTop(28);remove.setBounds(buttons.removeFromRight(52));buttons.removeFromRight(4);add.setBounds(buttons);
    area.removeFromTop(5);places.setBounds(area.removeFromTop(27));area.removeFromTop(4);
    auto controls=area.removeFromTop(25);stopPreview.setBounds(controls.removeFromRight(52));controls.removeFromRight(4);listen.setBounds(controls);
    auto options=area.removeFromTop(26);autoPreview.setBounds(options.removeFromLeft(options.getWidth()/2));syncPreview.setBounds(options);
    area.removeFromBottom(4);tree.setBounds(area);
}
void LibraryPanel::rebuildPlaces(int selected) {
    places.clear(dontSendNotification);
    for(int i=0;i<pins.size();++i) {
        File file(pins[i]);auto label=file.getFileName();
        if(label.isEmpty())label=file.getFullPathName();
        for(int j=0;j<pins.size();++j)if(i!=j&&File(pins[j]).getFileName()==file.getFileName()){
            label=file.getFullPathName();break;
        }
        places.addItem(label,i+1);
    }
    int index=pins.isEmpty()?-1:jlimit(0,pins.size()-1,selected);
    places.setSelectedItemIndex(index,dontSendNotification);remove.setEnabled(index>=0);
    selectRoot(index);
}
void LibraryPanel::selectRoot(int index) {
    bool available=isPositiveAndBelow(index,pins.size())&&File(pins[index]).isDirectory();
    const bool refreshSame=available&&!tree.isVisible()&&contents.getDirectory()==File(pins[index]);
    tree.setVisible(available);
    if(available) {
        contents.setDirectory(File(pins[index]),true,true);
        if(refreshSame)contents.refresh();
    }else contents.clear();
}
void LibraryPanel::mergePins(const Array<File>& folders) {
    auto count=pins.size();
    for(auto& f:folders)if(f.isDirectory()&&libraryPaths::indexOf(hiddenFolders,f)<0)libraryPaths::append(pins,f);
    if(count!=pins.size()){rebuildPlaces(places.getSelectedItemIndex());app.saveUI();}
}
void LibraryPanel::pin(const File& folder){pinFolders({folder});}
void LibraryPanel::pinFolders(const Array<File>& folders) {
    int first=-1;
    for(const auto& f:folders) {
        if(!f.isDirectory())continue;
        int hidden=libraryPaths::indexOf(hiddenFolders,f);if(hidden>=0)hiddenFolders.remove(hidden);
        if(app.discovery&&!JUCEApplication::getCommandLineParameters().startsWith("--qa"))app.discovery->addFolder(f);
        int i=libraryPaths::append(pins,f);
        if(first<0)first=i;
    }
    if(first>=0){rebuildPlaces(first);app.saveUI();}
}
void LibraryPanel::restore(const XmlElement* root) {
    pins.clear();hiddenFolders.clear();
    libraryPaths::read(root,"PIN",pins);libraryPaths::read(root,"HIDDEN",hiddenFolders);
    rebuildPlaces(root?root->getIntAttribute("selected",0):0);
}
void LibraryPanel::restoreLibraries(const XmlElement& xml) {
    if(auto* samples=xml.getChildByName("SAMPLES")){restore(samples);return;}
    auto* right=xml.getChildByName("RIGHT");auto* left=xml.getChildByName("LEFT");
    restore(right);
    bool useLeft=pins.isEmpty();auto chosen=places.getSelectedItemIndex();
    libraryPaths::read(left,"PIN",pins);
    rebuildPlaces(useLeft&&left?left->getIntAttribute("selected",0):chosen);
}
void LibraryPanel::save(XmlElement& root)const {
    root.setAttribute("selected",places.getSelectedItemIndex());
    for(auto& path:pins)root.createNewChildElement("PIN")->setAttribute("path",path);
    for(auto& path:hiddenFolders)root.createNewChildElement("HIDDEN")->setAttribute("path",path);
}

StringArray LibraryPanel::selectedFiles()const{StringArray result;for(int i=0;i<tree.getNumSelectedFiles();i++){auto f=tree.getSelectedFile(i);if(f.existsAsFile())result.add(f.getFullPathName());}return result;}
bool LibraryPanel::isInterestedInFileDrag(const StringArray& files){for(auto path:files)if(File(path).isDirectory())return true;return false;}
void LibraryPanel::filesDropped(const StringArray& files,int,int){Array<File> folders;for(const auto& path:files)folders.add(File(path));pinFolders(folders);}
void LibraryPanel::selectionChanged(){if(tree.getNumSelectedFiles()>0)app.voiceLibrarySide=2;}
void LibraryPanel::fileDoubleClicked(const File& file){if(file.existsAsFile())app.dropFilesNew({file.getFullPathName()},app.marker);}
void LibraryPanel::fileClicked(const File& file,const MouseEvent& e){app.voiceLibrarySide=2;if(!file.existsAsFile())return;if(!e.mods.isPopupMenu()){if(autoPreview.getToggleState()&&Discovery::kindFor(file)=="audio")app.previewFile(file);return;}PopupMenu menu;auto kind=Discovery::kindFor(file);menu.addItem(1,"Cargar en pista nueva",kind=="audio"||kind=="midi"||kind=="rack"||kind=="device");menu.addItem(2,"Cargar en Sampler nuevo",kind=="audio");menu.addItem(3,"Mostrar archivo en carpeta");menu.addItem(4,"Preescuchar audio",kind=="audio");if(kind=="audio"){menu.addItem(5,app.voiceEnglish()?"Extract vocals":"Extraer vocal");menu.addItem(6,app.voiceEnglish()?"Separate stems":"Separar stems");}auto choice=pvlseui::showMenu(menu);if(choice==1)app.dropFilesNew({file.getFullPathName()},app.marker);if(choice==2)app.loadSampleInstrument(file);if(choice==3)file.revealToUser();if(choice==4)app.previewFile(file);if(choice==5||choice==6)app.openStems(file,nullptr,nullptr,0,choice==5);}
bool DeviceViewport::isInterestedInDragSource(const SourceDetails& d){return d.description.isObject()||d.description.toString().startsWith("library:");}
void DeviceViewport::itemDropped(const SourceDetails& d){app.handleDrop(d.description,false,app.marker,app.masterSelected);}
void DeviceViewport::filesDropped(const StringArray& files,int,int){app.dropSurfaceFiles(files,false,app.marker,app.masterSelected);}
bool PluginStrip::isInterestedInDragSource(const SourceDetails& d){return d.description.isObject()||d.description.toString().startsWith("library:");}
void PluginStrip::itemDropped(const SourceDetails& d){app.handleDrop(d.description,false,app.marker,app.masterSelected);}
void PluginStrip::paint(Graphics& g){
 const auto& skin=palette::dock(app.flLayout);

 g.fillAll(skin.panel);if(!app.edit)return;auto& list=app.currentPlugins();auto indices=app.deviceOrder();
 if(indices.isEmpty()){g.setColour(skin.dim);g.setFont(13);g.drawText("Sin dispositivos",12,0,getWidth()-24,getHeight(),Justification::centredLeft);return;}
 for(int slot=0;slot<indices.size();++slot){int i=indices[slot],x=slot*166-offset;Rectangle<int> r(x+3,4,158,getHeight()-8);if(r.getRight()<0||r.getX()>getWidth())continue;bool selected=app.chain.getSelectedItemIndex()==i;g.setColour(selected?skin.blue:skin.bg);g.fillRect(r);g.setColour(selected?skin.ink:skin.dim);g.drawRect(r);g.setFont(Font(12,Font::bold));g.drawText(list[i]->getName(),r.reduced(10,3).withTrimmedLeft(13),Justification::centredLeft);g.setColour(list[i]->isEnabled()?skin.accent:skin.dim);g.fillEllipse(float(x+11),float(getHeight()/2-4),8,8);}
 if(dragging&&dropSlot>=0){g.setColour(skin.orange);int x=jlimit(1,getWidth()-3,dropSlot*166-offset);g.fillRect(x,1,3,getHeight()-2);}
}
void PluginStrip::mouseDown(const MouseEvent& e){
 cancelDrag();app.focus=Main::device;auto indices=app.deviceOrder();int slot=(e.x+offset)/166;if(!isPositiveAndBelow(slot,indices.size()))return;int index=indices[slot];
 app.chain.setSelectedItemIndex(index,sendNotificationSync);if(e.mods.isPopupMenu())app.pluginMenu(index);
 else if((e.x+offset)%166<25){auto* p=app.currentPlugins()[index];if(p->canBeDisabled()){app.transaction();p->setEnabled(!p->isEnabled());}}
 else dragID=app.currentPlugins()[index]->itemID.toString();repaint();
}
void PluginStrip::updateDrop(int x){lastDragX=x;dropSlot=jlimit(0,app.deviceOrder().size(),int(std::floor((x+offset+83)/166.)));repaint();}
void PluginStrip::mouseDrag(const MouseEvent& e){if(dragID.isEmpty()||e.getDistanceFromDragStart()<5)return;dragging=true;updateDrop(e.x);startTimerHz(30);}
void PluginStrip::timerCallback(){if(!dragging)return;int delta=lastDragX<24?-18:lastDragX>getWidth()-24?18:0;if(delta){offset=jlimit(0,jmax(0,app.deviceOrder().size()*166-getWidth()),offset+delta);updateDrop(lastDragX);}}
void PluginStrip::mouseUp(const MouseEvent&){auto id=dragID;int slot=dropSlot;bool move=dragging;cancelDrag();if(move&&app.edit){auto& list=app.currentPlugins();for(int i=0;i<list.size();++i)if(list[i]->itemID.toString()==id){app.reorderDevice(i,slot);break;}}}
void PluginStrip::mouseDoubleClick(const MouseEvent& e){cancelDrag();auto indices=app.deviceOrder();int slot=(e.x+offset)/166;if(isPositiveAndBelow(slot,indices.size())){app.chain.setSelectedItemIndex(indices[slot],sendNotificationSync);app.openDevice();}}
void PluginStrip::mouseWheelMove(const MouseEvent&,const MouseWheelDetails& w){offset=jlimit(0,jmax(0,app.deviceOrder().size()*166-getWidth()),offset-int((w.deltaX+w.deltaY)*200));repaint();}
static File interfaceSettingsFile() {
    auto args=JUCEApplication::getCommandLineParameterArray();
    if(!args.isEmpty()&&args[0].startsWith("--qa")){
        if(args.size()<2||!File::isAbsolutePath(args[1]))return {};
        return File(args[1]).getChildFile("UI-Tests/Interface.xml");
    }
    return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("PVLSE/Interface.xml");
}
void Main::saveUI(){if(restoringUI||!rightLibrary)return;XmlElement xml("PVLSE_UI");
 for(auto& id:browser.favourites)xml.createNewChildElement("FAVOURITE")->setAttribute("id",id);
 xml.setAttribute("voiceEnglish",voiceEnglish());xml.setAttribute("voiceChannel",voiceChannel);xml.setAttribute("voiceDevice",voiceDeviceKey);xml.setAttribute("pianoPreview",piano.previewEnabled);xml.setAttribute("left",showBrowser);xml.setAttribute("categoryWidth",categoryWidth);xml.setAttribute("browserRestoreWidth",browserRestoreWidth);xml.setAttribute("rightRestoreWidth",rightRestoreWidth);xml.setAttribute("right",showRightLibrary);xml.setAttribute("overview",showOverview);xml.setAttribute("returns",showReturns);xml.setAttribute("io",showIO);xml.setAttribute("sends",showSends);xml.setAttribute("quantizeImport",quantizeImport);xml.setAttribute("warpLoops",warpLoops);xml.setAttribute("autoWarpVersion",2);xml.setAttribute("browserWidth",browserWidth);xml.setAttribute("rightWidth",rightWidth);xml.setAttribute("detailHeight",detailHeight);xml.setAttribute("detailRestoreHeight",detailRestoreHeight);xml.setAttribute("detailShown",showDetail);xml.setAttribute("console",showConsole);xml.setAttribute("consoleHeight",consoleHeight);auto saveGrid=[](XmlElement& x,const GridSettings& grid){x.setAttribute("step",grid.step);x.setAttribute("snap",grid.snap);x.setAttribute("triplet",grid.triplet);x.setAttribute("adaptive",grid.adaptive);x.setAttribute("density",grid.density);};saveGrid(*xml.createNewChildElement("ARRANGEMENT"),arrangementGrid);saveGrid(*xml.createNewChildElement("PIANO"),noteGrid);rightLibrary->save(*xml.createNewChildElement("SAMPLES"));auto* q=xml.createNewChildElement("QUANTIZE");q->setAttribute("step",quantization.step);q->setAttribute("current",quantization.currentGrid);q->setAttribute("start",quantization.starts);q->setAttribute("end",quantization.ends);q->setAttribute("amount",quantization.amount);q->setAttribute("swing",quantization.swing);auto file=interfaceSettingsFile();if(file==File())return;file.getParentDirectory().createDirectory();file.replaceWithText(xml.toString());}
void Main::restoreUI(){ScopedValueSetter<bool> restoring(restoringUI,true);auto file=interfaceSettingsFile();if(file==File())return;auto xml=parseXML(file);if(xml){
 browser.favourites.clear();
 for(auto* child:xml->getChildWithTagNameIterator("FAVOURITE")){auto id=child->getStringAttribute("id");if(!id.startsWith("pvlse_sc_"))browser.favourites.insert(id);}
 voiceChannel=jmax(-2,xml->getIntAttribute("voiceChannel",-2));voiceDeviceKey=xml->getStringAttribute("voiceDevice");voiceLanguage.setSelectedId(xml->getBoolAttribute("voiceEnglish",false)?2:1,dontSendNotification);updateVoiceButton();piano.setPreviewEnabled(xml->getBoolAttribute("pianoPreview",true));showBrowser=xml->getBoolAttribute("left",true);showRightLibrary=xml->getBoolAttribute("right",false);categoryWidth=jmax(48,xml->getIntAttribute("categoryWidth",134));browserRestoreWidth=jmax(48,xml->getIntAttribute("browserRestoreWidth",360));rightRestoreWidth=jmax(48,xml->getIntAttribute("rightRestoreWidth",240));showConsole=xml->getBoolAttribute("console",false);consoleHeight=jlimit(165,1600,xml->getIntAttribute("consoleHeight",270));showOverview=xml->getBoolAttribute("overview",true);showReturns=xml->getBoolAttribute("returns",true);showIO=xml->getBoolAttribute("io",true);showSends=!xml->getChildByName("SAMPLES")||xml->getBoolAttribute("sends",true);quantizeImport=xml->getIntAttribute("autoWarpVersion")<2||xml->getBoolAttribute("quantizeImport",true);warpLoops=xml->getIntAttribute("autoWarpVersion")<2||xml->getBoolAttribute("warpLoops",true);browserWidth=jmax(48,xml->getIntAttribute("browserWidth",360));rightWidth=jmax(48,xml->getIntAttribute("rightWidth",240));detailHeight=jmax(0,xml->getIntAttribute("detailHeight",246));detailRestoreHeight=jmax(1,xml->getIntAttribute("detailRestoreHeight",detailHeight>0?detailHeight:246));showDetail=xml->getBoolAttribute("detailShown",true);auto read=[](const XmlElement* x,GridSettings& g){if(!x)return;g.step=jlimit(GridSettings::minimum,GridSettings::maximum,x->getDoubleAttribute("step",.25));g.snap=x->getBoolAttribute("snap",true);g.triplet=x->getBoolAttribute("triplet",false);g.adaptive=x->getBoolAttribute("adaptive",false);g.density=jlimit(0,4,x->getIntAttribute("density",2));};read(xml->getChildByName("ARRANGEMENT"),arrangementGrid);read(xml->getChildByName("PIANO"),noteGrid);rightLibrary->restoreLibraries(*xml);if(auto* q=xml->getChildByName("QUANTIZE")){quantization.step=jlimit(GridSettings::minimum,32.,q->getDoubleAttribute("step",.25));quantization.amount=jlimit(0.,1.,q->getDoubleAttribute("amount",1));quantization.swing=soundcraft::unit(q->getDoubleAttribute("swing",0));quantization.currentGrid=q->getBoolAttribute("current",true);quantization.starts=q->getBoolAttribute("start",true);quantization.ends=q->getBoolAttribute("end",false);}}else{auto documents=File::getSpecialLocation(File::userDocumentsDirectory);auto live=documents.getChildFile("Ableton/User Library");auto examples=File::getSpecialLocation(File::currentExecutableFile).getSiblingFile("Examples");rightLibrary->mergePins({live,examples});}}

#include "SamplerPanel.cpp.h"
void ResizeGrip::paint(Graphics& g){
 if(kind!=3){g.fillAll(isMouseOver()?palette::accent:palette::line);return;}
 g.setColour(palette::line);g.fillRect(0,getHeight()/2,getWidth(),1);
 g.setColour(isMouseOverOrDragging()?palette::accent:palette::dim);g.fillRoundedRectangle(float(getWidth()/2-21),float(getHeight()/2-1),42.f,3.f,1.5f);
}
void ResizeGrip::mouseDown(const MouseEvent& event){
 initial=kind==1?(app.showBrowser?app.browserWidth:0):kind==2?(app.showRightLibrary?app.rightWidth:0):kind==4?app.categoryWidth:app.visibleDetailHeight();
 dragScreenX=event.getScreenX();dragScreenY=event.getScreenY();
 restoreOnCollapse=initial>0?initial:app.detailRestoreHeight;
}
void ResizeGrip::mouseDrag(const MouseEvent& event){
 const int dx=event.getScreenX()-dragScreenX;
 if(kind==1||kind==2){
    bool& visible=kind==1?app.showBrowser:app.showRightLibrary;
    int& width=kind==1?app.browserWidth:app.rightWidth;
    int& restore=kind==1?app.browserRestoreWidth:app.rightRestoreWidth;
    const int target=initial+(kind==1?dx:-dx);
    visible=target>0;
    if(visible){width=jlimit(1,app.maxSidebar(kind),target);if(width>=48)restore=width;}
    else if(initial>=48)restore=initial;
 }else if(kind==4){
    app.categoryWidth=jlimit(48,jmax(48,app.browserWidth-78),initial+dx);
 }else{
    const int height=jlimit(0,app.maximumDetailHeight(),initial+dragScreenY-event.getScreenY());
    if(app.showConsole)app.consoleHeight=jmax(165,height);else{if(!app.flLayout&&app.detailMidi&&app.midiClip())app.midiPanelHeight=height;else app.detailHeight=height;app.showDetail=height>0;app.detailRestoreHeight=height>0?height:restoreOnCollapse;}
 }
 ScopedValueSetter<bool> moving(app.resizingPanels,true);app.resized();
}
void ResizeGrip::mouseUp(const MouseEvent&){app.saveUI();}
void ResizeGrip::mouseDoubleClick(const MouseEvent&){
 if(kind==1||kind==2){
    bool& visible=kind==1?app.showBrowser:app.showRightLibrary;
    int& width=kind==1?app.browserWidth:app.rightWidth;
    int& restore=kind==1?app.browserRestoreWidth:app.rightRestoreWidth;
    if(visible)restore=width;else width=jlimit(48,app.maxSidebar(kind),restore);
    visible=!visible;
 }else if(kind==4){app.categoryWidth=134;}
 else if(app.showConsole){app.toggleConsole();return;}
 else if(int open=app.visibleDetailHeight();open>0){app.detailRestoreHeight=open;app.detailHeight=0;app.showDetail=false;}
 else app.reopenDetail();
 app.resized();app.saveUI();
}
void Main::scrollBarMoved(ScrollBar* bar,double start){if(bar==&horizontalScroll)leftBeat=start;if(bar==&verticalScroll)scrollVertical(start);timeline.repaint();}
