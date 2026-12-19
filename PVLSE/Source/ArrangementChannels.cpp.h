// Fixed return lanes share the track objects and routing of the mixer.
Array<int> Main::returnRows() const
{
    if(paintLayout)return paintLayout->returns;
    Array<int> result;
    auto all=tracksList();
    for(int i=0;i<all.size();++i)
        if(all[i]->state.hasProperty("pvlseReturn"))result.add(i);
    std::sort(result.begin(),result.end(),[&](int a,int b){
        return int(all[a]->state["pvlseReturn"])<int(all[b]->state["pvlseReturn"]);
    });
    return result;
}

bool Main::rowFolded(te::AudioTrack& t) const
{
    return bool(t.state.getProperty("pvlseRowFolded",t.state.hasProperty("pvlseReturn")));
}
void Main::foldRows(int index,bool together)
{
    auto all=tracksList();
    if(!isPositiveAndBelow(index,all.size()))return;
    bool fold=!rowFolded(*all[index]);
    const bool returns=all[index]->state.hasProperty("pvlseReturn");
    transaction(fold?"Plegar canales":"Desplegar canales");
    for(auto* t:all)
        if(t==all[index] || (together && t->state.hasProperty("pvlseReturn")==returns))
            t->state.setProperty("pvlseRowFolded",fold,&edit->getUndoManager());
    resized();updateScrollRanges();timeline.repaint();
}
int Main::returnContentHeight() const
{
    if(!showReturns)return 0;
    if(paintLayout)return paintLayout->returnHeight;
    int total=0;for(int i:returnRows())total+=trackHeight(i);return total;
}
int Main::returnDockCapacity() const
{
    const int room=jmax(0,masterTop()-barRulerHeight-timeRulerHeight-horizontalBarHeight-dropHeight);
    return jmax(0,jmin(room-12,jmax(3*foldedHeight,room/2)));
}
int Main::returnDockHeight() const { return jmin(returnContentHeight(),returnDockCapacity()); }
int Main::returnScrollPosition() const
{
    return jlimit(0,jmax(0,returnContentHeight()-returnDockHeight()),returnScroll);
}
int Main::returnRowTop(int index) const
{
    int y=returnDockTop()-returnScrollPosition();
    for(int i:returnRows()) {if(i==index)return y;y+=trackHeight(i);}
    return -10000;
}
void Main::revealReturn(int index)
{
    if(!showReturns)return;
    const int y=returnRowTop(index), height=trackBaseHeight(index);
    if(y<returnDockTop())returnScroll+=y-returnDockTop();
    else if(y+height>masterTop())returnScroll+=jmin(y-returnDockTop(),y+height-masterTop());
    returnScroll=returnScrollPosition();
}
te::TrackInsertPoint Main::lastRegularTrack() const
{
    te::Track* previous=nullptr;
    for(auto* t:tracksList())if(!t->state.hasProperty("pvlseReturn"))previous=t;
    return {nullptr,previous};
}
void Main::installDefaultReturns()
{
    auto bus=[this](int n,const char* name,Colour colour,const char* id,std::initializer_list<float> values){
        if(auto* track=createReturn(false)){
            track->setName(name);track->setColour(colour);edit->setAuxBusName(n,track->getName());
            auto fx=edit->getPluginCache().createNewPlugin(id,{});
            if(auto* effect=dynamic_cast<pvfx::Effect*>(raw(fx))){
                auto params=effect->getAutomatableParameters();
                if(params.size()<int(values.size()))return;
                int index=0;
                for(auto v:values)params[index++]->setParameter(v,sendNotificationSync);
                track->pluginList.insertPlugin(fx,1,nullptr);
            }
        }
    };
    bus(0,"Reverb",palette::returnYellow,"pv37_verb",{1.72f,24,76,45,94,185,9200,110,100});
    bus(1,"Delay",palette::orange,"pv37_echo",{320,32,6,165,6800,3,0,18,106,100});
}
