// Each tree leaf owns a description; refreshing the catalogue cannot invalidate
// an item that is being opened by a plugin's nested event loop.
struct Browser::Node final:TreeViewItem {
    Browser& owner;String label,key;std::optional<Item> item;
    Node(Browser& b,String name,String id):owner(b),label(std::move(name)),key(std::move(id)){}
    bool mightContainSubItems()override{return !item.has_value()||getNumSubItems()>0;}
    String getUniqueName()const override{return key;}
    int getItemHeight()const override{return 27;}
    void paintItem(Graphics& g,int width,int height)override{
        if(isSelected()){g.setColour(palette::line);g.fillRect(0,0,width,height);}
        if(!item){g.setColour(palette::dim);g.setFont(Font(12,Font::bold));g.drawText(label,2,0,width-4,height,Justification::centredLeft);return;}
        const bool fav=owner.favourite(*item);
        g.setColour(fav?palette::accent:palette::dim.withAlpha(.66f));
        Path star;star.addStar({10.f,height*.5f},5,3.8f,7.4f);
        if(fav)g.fillPath(star);else g.strokePath(star,PathStrokeType(1.f));
        g.setColour(item->synth?palette::blue:palette::accent);
        int y=height/2-5;
        if(item->synth){
            g.drawRect(25,y,15,11);for(int x:{29,34})g.fillRect(x,y,2,6);
        }else if(midiKind(item->type)){
            for(int i=0;i<3;i++)g.fillRect(25+5*i,y+8-i*4,5,3);
        }else{
            for(int i=0;i<3;i++){int x=26+5*i;g.fillRect(x,y,1,11);g.fillRect(x-1,y+(i==1?7:2),4,2);}
        }
        g.setColour(palette::text);g.setFont(12.f);
        g.drawText(label,46,0,jmax(0,width-48),height,Justification::centredLeft);
    }
    void itemSelectionChanged(bool selected) override { if(selected)owner.app.voiceLibrarySide=1; }
    void itemClicked(const MouseEvent& e) override { owner.app.voiceLibrarySide=1;if(item&&e.x>=0&&e.x<21&&!e.mods.isPopupMenu()&&e.getNumberOfClicks()==1)owner.toggleFavourite(*item); }
    void openItem(){if(!item){setOpen(!isOpen());return;}auto value=*item;auto safe=Component::SafePointer<Main>(&owner.app);
        MessageManager::callAsync([safe,value]{if(safe)safe->addDevice(value);});}
    void itemDoubleClicked(const MouseEvent& e)override{if(!item||e.x>=21)openItem();}
    var getDragSourceDescription()override{return item?owner.app.itemDescription(*item):var();}
    Node* folder(const String& name){
        for(int n=0;n<getNumSubItems();++n)if(auto* child=dynamic_cast<Node*>(getSubItem(n));child&&child->label.equalsIgnoreCase(name)&&!child->item)return child;
        auto* child=new Node(owner,name,name);addSubItem(child);return child;
    }
};
static String pluginCompany(const Browser::Item& item){
    if(item.type=="vst")return item.description.manufacturerName.trim().isEmpty()?"Sin fabricante":item.description.manufacturerName;
    for (const auto& device : factoryDevices::devices)
        if (item.type == device.type) return device.manufacturer;
    if(item.type==te::CompressorPlugin::xmlTypeName||item.type==te::LowPassPlugin::xmlTypeName||item.type==te::DelayPlugin::xmlTypeName||item.type==te::ReverbPlugin::xmlTypeName||item.type==te::SamplerPlugin::xmlTypeName)return "Tracktion";
    return "Peerk";
}
String Browser::identity(const Item& i){
    if(i.patch>=0)return i.type+"#"+i.name;
    if(i.type!="vst")return i.type;
    const auto& d=i.description;
    return "vst:"+d.manufacturerName.trim().toLowerCase()+":"+String(d.uniqueId)
        +(d.uniqueId==0?":"+d.name+":"+d.fileOrIdentifier:String());
}
void Browser::toggleFavourite(const Item& i){
    auto id=identity(i);
    if(!favourites.erase(id))favourites.insert(id);
    app.saveUI();tree.repaint();
    // The item receiving a mouse event must survive through JUCE dispatch.
    if(app.browserSection.getSelectedId()==1)dirty=true;
}
Browser::~Browser(){appEngineList().removeChangeListener(this);tree.setRootItem(nullptr);}
void Browser::rebuildFolders(){
    // Restoring tree openness/selection is not a new user choice of sidebar.
    ScopedValueSetter<int> preserveSidebar(app.voiceLibrarySide,app.voiceLibrarySide);
    auto& target=tree;
        auto openness=target.getOpennessState(true);target.setRootItem(nullptr);root=std::make_unique<Node>(*this,"PVLSE","root");
        for(auto& entry:shown){
            auto* parent=root.get();
            if(app.browserSection.getSelectedId()==5)parent=parent->folder(pluginCompany(entry));
            if(entry.type.startsWith("pvlse_swtd_")&&(app.browserSection.getSelectedId()==2||app.browserSection.getSelectedId()==3)){
                parent=parent->folder("PVLSE");
                if(!entry.synth)parent=parent->folder("Reverb");
                else if(entry.name.contains("Drum")||entry.name.contains("Beat")||entry.name.contains("Kit")||entry.name.contains("Perc"))parent=parent->folder("Drums");
                else if(entry.name.contains("Bass")||entry.name.contains("Drone"))parent=parent->folder("Bass / Drone");
                else parent=parent->folder("Synth");
            }
            if(entry.type.startsWith("pvlse_factory_relic_")&&app.browserSection.getSelectedId()==3){
                parent=parent->folder("PEERK AUDIO");
                if(entry.name=="PEERK CLAMP")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK OPTO")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK ECHO")parent=parent->folder("Delay");
                if(entry.name=="PEERK HALL")parent=parent->folder("Reverb");
                if(entry.name=="PEERK LIFT")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK ROOM")parent=parent->folder("Reverb");
                if(entry.name=="PEERK Q3")parent=parent->folder("EQ");
                if(entry.name=="PEERK X10")parent=parent->folder("EQ");
                if(entry.name=="PEERK MU")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK N7")parent=parent->folder("EQ");
                if(entry.name=="PEERK TUBE")parent=parent->folder("Canal");
                if(entry.name=="PEERK Q4")parent=parent->folder("EQ");
                if(entry.name=="PEERK FET")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK MAG")parent=parent->folder("Cinta");
                if(entry.name=="PEERK REEL")parent=parent->folder("Cinta");
                if(entry.name=="PEERK GLUE")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK EDGE")parent=parent->folder("Dinámica");
                if(entry.name=="PEERK BUS")parent=parent->folder("Canal");
                if(entry.name=="PEERK AIR")parent=parent->folder("EQ");
                if(entry.name=="PEERK MID")parent=parent->folder("EQ");
            }
            if(entry.type.startsWith("pvlse_factory_mw_")&&app.browserSection.getSelectedId()!=5)
                parent=parent->folder("Modulawave Audio");
            auto* leaf=new Node(*this,entry.name,identity(entry));leaf->item=entry;parent->addSubItem(leaf);
            if(entry.patch<0&&app.browserSection.getSelectedId()==4&&search.getText().trim().isEmpty())
                if(auto* d=pmidi::find(entry.type)){
                    for(int i=0;i<int(d->patches.size());++i){
                        Item patch{d->patches[i].name,d->id,{},false,{},i};
                        auto* node=new Node(*this,patch.name,identity(patch));node->item=patch;leaf->addSubItem(node);
                    }
                }
        }
        target.setRootItem(root.get());root->setOpen(true);
        if(openness)target.restoreOpennessState(*openness,true);
        if(search.getText().isNotEmpty()){
            std::function<void(TreeViewItem*)> expand=[&](TreeViewItem* node){node->setOpen(true);for(int n=0;n<node->getNumSubItems();++n)expand(node->getSubItem(n));};expand(root.get());
        }

}
