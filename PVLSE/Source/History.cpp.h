namespace {
struct HistorySnapshot {
    StringArray rows;
    int current = 0;
    static HistorySnapshot read(UndoManager& manager) {
        HistorySnapshot result;
        auto past = manager.getUndoDescriptions();
        result.current = past.size();
        result.rows.add("Inicio del historial disponible");
        auto append = [&](const String& name) {result.rows.add(name.isEmpty()?"Cambio sin nombre":name);};
        for(int i=past.size();--i>=0;) append(past[i]);
        for(auto& name:manager.getRedoDescriptions()) append(name);
        return result;
    }
};

class UndoHistoryPanel final : public Component, private ListBoxModel, private ChangeListener {
public:
    explicit UndoHistoryPanel(Main& owner): app(owner),manager(owner.edit->getUndoManager()),list("Historial de deshacer",this) {
        setOpaque(true);setAlwaysOnTop(true);
        addAndMakeVisible(list);addAndMakeVisible(close);
        close.onClick=[this]{setVisible(false);app.timeline.grabKeyboardFocus();};
        close.setTooltip("Cerrar el historial");manager.addChangeListener(this);reload();
    }
    ~UndoHistoryPanel() override {manager.removeChangeListener(this);list.setModel(nullptr);}
    void reload() {
        snapshot=HistorySnapshot::read(manager);list.updateContent();
        const int activeRow=snapshot.rows.size()-1-snapshot.current;
        list.selectRow(activeRow);list.scrollToEnsureRowIsOnscreen(activeRow);repaint();
    }
    void paint(Graphics& g) override {
        g.fillAll(palette::panel);g.setColour(palette::line);g.drawRect(getLocalBounds());
        g.setColour(palette::text);g.setFont(Font(14,Font::bold));
        g.drawText("Historial de deshacer",12,5,getWidth()-104,30,Justification::centredLeft);
        g.setColour(palette::dim);g.setFont(11);
        g.drawText(String(snapshot.current)+" / "+String(snapshot.rows.size()-1),getWidth()-109,5,60,30,Justification::centredRight);
    }
    void resized() override {list.setBounds(getLocalBounds().reduced(3).withTrimmedTop(35));close.setBounds(getWidth()-37,6,29,25);}
    void visibilityChanged() override {if(isVisible())reload();}
    void applyRow(int row) {
        auto fresh=HistorySnapshot::read(manager);
        if(fresh.current!=snapshot.current||fresh.rows!=snapshot.rows){reload();return;}
        if(isPositiveAndBelow(row,snapshot.rows.size())) app.historyTo(snapshot.rows.size()-1-row);
        reload();
    }
private:
    Main& app;
    UndoManager& manager;
    HistorySnapshot snapshot;
    ListBox list;
    TextButton close{"X"};
    int getNumRows() override {return snapshot.rows.size();}
    void paintListBoxItem(int row,Graphics& g,int width,int height,bool selected) override {
        if(!isPositiveAndBelow(row,snapshot.rows.size())) return;
        const int step=snapshot.rows.size()-1-row;
        const bool current=step==snapshot.current;
        g.fillAll(current?palette::line:palette::bg);
        if(current){g.setColour(palette::accent);g.fillRect(0,0,3,height);}
        if(selected){g.setColour(palette::dim);g.drawRect(0,0,width,height);}
        g.setColour(current?palette::accent:step>snapshot.current?palette::dim:palette::text);
        g.setFont(12);g.drawText(String(step)+"  "+snapshot.rows[step],10,0,width-16,height,Justification::centredLeft,true);
    }
    void changeListenerCallback(ChangeBroadcaster*) override {if(isVisible())reload();}
    void listBoxItemClicked(int row,const MouseEvent&) override {applyRow(row);}
    void returnKeyPressed(int row) override {applyRow(row);}
};
}

void Main::positionUndoHistory() {
    if(!undoHistoryPanel) return;
    auto bounds=getLocalBounds().reduced(8);
    if(bounds.getHeight()>155) bounds.removeFromTop(98);
    const int w=jmin(365,bounds.getWidth()),h=jmin(400,bounds.getHeight());
    undoHistoryPanel->setBounds(bounds.getRight()-w,bounds.getY(),w,h);
}
void Main::toggleUndoHistory() {
    if (!edit) return;
    if (!undoHistoryPanel) {
        undoHistoryPanel=std::make_unique<UndoHistoryPanel>(*this);
        addAndMakeVisible(*undoHistoryPanel);positionUndoHistory();
    } else undoHistoryPanel->setVisible(!undoHistoryPanel->isVisible());
    if(undoHistoryPanel->isVisible())undoHistoryPanel->toFront(true);
}
void Main::historyTo(int target) {
    auto& manager=edit->getUndoManager();
    const int cursor=manager.getUndoDescriptions().size();
    if(target<0||target>cursor+manager.getRedoDescriptions().size()||target==cursor)return;
    applyHistorySteps(target>cursor,std::abs(target-cursor));
}
void Main::history(bool redo){applyHistorySteps(redo,1);}
void Main::applyHistorySteps(bool redo,int count){
    auto& manager=edit->getUndoManager();
    if(count<=0||edit->getTransport().isRecording()||!(redo?manager.canRedo():manager.canUndo()))return;
    Logger::writeToLog(redo?"REDO":"UNDO");
    Array<te::EditItemID> ids;for(auto clip:selected)ids.add(clip->itemID);
    const auto activeTrack=track()?track()->itemID:te::EditItemID();
    const auto notesBefore=piano.selection;
    const String owner=autoParam?autoParam->getOwnerID().toString():String(),parameter=autoParam?autoParam->paramID:String();
    releaseHeldNotes();cancelClipInteraction();selected.clear();for(int i=windows.size();--i>=0;)if(!dynamic_cast<te::ExternalPlugin*>(windows[i]->keep.get()))windows.remove(i);clearDevicePanel();autoParam=nullptr;autoPoint=-1;
    for(int i=0;i<count;++i)if(!(redo?manager.redo():manager.undo()))break;
    for(int i=windows.size();--i>=0;)if(te::findPluginForID(*edit,windows[i]->keep->itemID)!=windows[i]->keep)windows.remove(i);
    auto available=tracksList();
    const int restored=available.indexOf(te::findAudioTrackForID(*edit,activeTrack));
    trackIndex=restored>=0?restored:jlimit(0,jmax(0,available.size()-1),trackIndex);
    for(auto id:ids)if(auto* c=te::findClipForID(*edit,id))selected.add(c);
    if(auto* c=midiClip())for(auto state:notesBefore)if(c->getSequence().getNoteFor(state))piano.selection.add(state);
    if(owner.isNotEmpty())for(auto* p:edit->getAllAutomatableParams(true))if(p->getOwnerID().toString()==owner&&p->paramID==parameter){autoParam=p;break;}
    Array<te::EditItemID> trackIDs;for(auto id:selectedTracks)if(te::findAudioTrackForID(*edit,id))trackIDs.add(id);selectedTracks=trackIDs;
    refreshChain();refreshEditing();piano.updatePitches();timeline.repaint();piano.repaint();
}
double Main::verticalPosition()const{auto visible=visibleTracks();double position=verticalOffset;for(int row=0;row<jmin(trackScroll,visible.size());++row)position+=trackHeight(visible[row]);return position;}
void Main::scrollVertical(double position){const int oldRow=trackScroll,oldOffset=verticalOffset;auto visible=visibleTracks();double total=0;for(int index:visible)total+=trackHeight(index);position=jlimit(0.,jmax(0.,total-(trackAreaBottom()-36)),position);trackScroll=0;while(trackScroll<visible.size()-1&&position>=trackHeight(visible[trackScroll])){position-=trackHeight(visible[trackScroll]);++trackScroll;}verticalOffset=jmax(0,int(position));if(trackScroll!=oldRow||verticalOffset!=oldOffset)timeline.repaint();}
