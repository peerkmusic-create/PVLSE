#pragma once
// Entirely separate presentation. Tracktion owns the transport, devices, mix,
// arrangement and scene clips. No second clock or note scheduler is used.
struct FLoops final:Component,DragAndDropTarget,FileDragAndDropTarget {
    using Track=te::AudioTrack;
    using Rect=Rectangle<int>;
    Main& a;
    explicit FLoops(Main& owner):a(owner){setWantsKeyboardFocus(true);setOpaque(false);resetPanels();}
    enum Part{Menu,Transport,Tempo,Time,Meters,Stats,Views,Info,Tools,Pattern,Snap,Length,
              BrowserPane,Rack,Playlist,Mixer,Graph,PianoPane,Last};
    struct Module{Rect r;Rect restore;bool visible=true;};
    std::array<Module,Last> panels{};
    std::vector<int> order;
    int width=0,height=0,painting=-1,moving=-1;
    struct Hit{Rect r;String key,obj;int i=0,part=-1;};
    std::vector<Hit> hits;
    Hit drag;
    Rect origin;Point<int> hover{-1,-1},startPt;
    double initial=0,startBeat=0,priorPosition=0;
    bool patMode=true,patRunning=false,launchPending=false,savedLoop=false,followStep=true;
    bool dragging=false,eraseSteps=false,painted=false,listen=true,showNotes=false;
    int firstStep=0,firstTrack=0,firstMix=0,firstFile=0,visibleSteps=4,graphType=0,tool=4,
        pitchTop=72,stepPixels=18,lastCell=-1,filter=0,lastRow=-1;
    String patternKey,selected,query,hint,toolTip,fxID;
    File folder,heard;
    ValueTree saved,channelCopy;
    std::array<float,108> signal{};
    std::map<String,std::vector<float>> peaks;
    bool pendingLink=false;
    struct Entry{String label;File file;Browser::Item item;bool group=false;};
    std::vector<Entry> files;
    const Colour base{0xff3d464b},face{0xff586268},shell{0xff485257},shadow{0xff283135},
        ink{0xff1d262b},dull{0xffabb9bd},text{0xffe6edef},lime{0xffb3ee59},gold{0xffffbb72},
        salmon{0xffff8c88},blue{0xff8ad4eb},dark{0xff30393e},line{0xff707d82};
    Colour lane(int i)const{
        static constexpr uint32 sw[]={0xff5467ac,0xff5569c3,0xff925997,0xffb45699,0xffb8657b,0xffa65e50,0xff557d9c,0xff598979,0xff875fa9,0xffbb834f};
        return Colour(sw[std::abs(i)%10]);
    }
    Colour colour(Track* t)const{
        if(!t)return lime;auto c=t->getColour();
        return c.isTransparent()||c.getBrightness()<.18f?lane(a.tracksList().indexOf(t)):c.withAlpha(1.f).withMultipliedSaturation(.84f);
    }
    ValueTree prefs(){
        if(!saved.isValid())saved=a.edit->state.getOrCreateChildWithName("PVLSE_FLOOPS",nullptr);
        return saved;
    }
    void resetPanels(){
        int w=jmax(840,getWidth()),h=jmax(520,getHeight());
        int top=79,side=roundToInt(w*.19),join=roundToInt(w*.465),split=top+roundToInt((h-top)*.625);
        width=w;height=h;order.clear();
        for(int i=0;i<Last;i++){order.push_back(i);panels[i]={{},{},i<Graph};}
        auto band=[&](int i,float x,float r,int y,int ht){int l=roundToInt(w*x);panels[i].r={l,y,roundToInt(w*r)-l,ht};};
        band(Menu,0,.206f,0,40);band(Transport,.206f,.298f,0,40);
        band(Tempo,.298f,.36f,0,40);band(Time,.36f,.455f,0,40);
        band(Meters,.455f,.583f,0,40);band(Stats,.583f,.682f,0,40);
        band(Views,.682f,1,0,40);band(Info,0,.233f,40,39);
        band(Tools,.233f,.51f,40,39);band(Pattern,.51f,.72f,40,39);
        band(Snap,.72f,.844f,40,39);band(Length,.844f,1,40,39);
        panels[BrowserPane].r={0,top,side-3,h-top};
        panels[Rack].r={side,top,join-side-4,split-top-4};
        panels[Playlist].r={join,top,w-join,split-top-4};
        panels[Mixer].r={side,split,w-side,h-split};
        panels[Graph].r={side,split,jmin(w-side,jmax(540,join-side+220)),jmin(242,h-split)};
        panels[PianoPane].r={side+20,top+36,w-side-45,jmax(270,split-top+65)};
    }
    void constrain(int i){
        auto& r=panels[i].r;
        int w=jmax(1,getWidth()),h=jmax(1,getHeight());
        int minW=i>=BrowserPane?(i==BrowserPane?155:i==Mixer?322:275):i==Views?174:67;
        int minH=i==Playlist?354:i>=BrowserPane?119:30;if(i==Playlist)minW=580;
        r.setSize(jlimit(jmin(minW,w),w,r.getWidth()),jlimit(jmin(minH,h),h,r.getHeight()));
        r.setPosition(jlimit(0,w-r.getWidth(),r.getX()),jlimit(0,h-r.getHeight(),r.getY()));
    }
    void resized()override{
        if(getWidth()<=0||getHeight()<=0)return;
        if(!custom){resetPanels();return;}
        for(int i=0;i<Last;i++){
            auto& m=panels[i];
            auto scale=[&](Rect r){return Rect(roundToInt(double(r.getX())*getWidth()/width),roundToInt(double(r.getY())*getHeight()/height),
             roundToInt(double(r.getWidth())*getWidth()/width),roundToInt(double(r.getHeight())*getHeight()/height));};
            m.r=scale(m.r);if(!m.restore.isEmpty())m.restore=scale(m.restore);constrain(i);
        }
        width=getWidth();height=getHeight();
    }
    bool custom=false;
    void savePanels(){
        custom=true;auto p=prefs();StringArray z;
        for(int i:order){
            z.add(String(i));auto& m=panels[i];auto r=m.restore.isEmpty()?m.r:m.restore;
            p.setProperty(Identifier("panel"+String(i)),r.toString()+(m.visible?" 1":" 0"),nullptr);
        }
        p.setProperty("order",z.joinIntoString(","),nullptr);p.setProperty("width",width,nullptr);p.setProperty("height",height,nullptr);
        edit().markAsChanged();
    }
    void restorePanels(){
        custom=false;resetPanels();
        if(!saved.hasProperty("width"))return;
        width=jmax(1,int(saved["width"]));height=jmax(1,int(saved["height"]));
        for(int i=0;i<Last;i++){
            auto s=saved[Identifier("panel"+String(i))].toString();if(s.isEmpty())continue;
            panels[i].r=Rect::fromString(s.upToLastOccurrenceOf(" ",false,false));
            panels[i].visible=i<BrowserPane||s.endsWith(" 1");
        }
        auto z=StringArray::fromTokens(saved["order"].toString(),",","");
        for(auto s:z)if(isPositiveAndBelow(s.getIntValue(),int(Last)))front(s.getIntValue());
        custom=true;resized();
    }
    void front(int p){std::erase(order,p);order.push_back(p);}
    void toggle(int p,bool force=false){
        panels[p].visible=force||!panels[p].visible;
        if(panels[p].visible)front(p);
        savePanels();placeEditor();repaint();
    }
    void maximise(int p){
        auto& m=panels[p];
        if(m.restore.isEmpty()){m.restore=m.r;m.r={0,79,getWidth(),getHeight()-79};front(p);}
        else{m.r=m.restore;m.restore={};}
        placeEditor();repaint();
    }
    #include "Patterns.h"
    #include "Library.h"
    #include "Playlist.h"
    #include "PlaylistHeaders.h"
    #include "Display.h"
    #include "Actions.h"
    void attach(){
        if(a.flLayout)restoreView();
        saved=edit().state.getChildWithName("PVLSE_FLOOPS");patternKey=saved["active"].toString();
        patMode=true;patRunning=false;launchPending=false;pendingLink=false;custom=false;drag={};moving=-1;
        firstStep=firstTrack=firstMix=firstFile=filter=0;query.clear();selected.clear();fxID.clear();channelCopy=ValueTree();
        tool=4;loaded=false;hint.clear();heard=File();pendingWave=File();peaks.clear();
        setVisible(false);if(bool(saved["view"]))open();
    }
    bool loaded=false;
    void open(){
        if(!a.edit)return;
        if(!a.flLayout)saveView();
        session().mapping(0);a.releaseHeldNotes();a.piano.stopAudition();
        setBounds(a.getLocalBounds());setVisible(true);toFront(false);grabKeyboardFocus();
        if(!loaded){
            restorePanels();folder=defaultKit();rebuild();loaded=true;
            if(rows().size()>0)selected=id(rows().getFirst());
            if(a.track()&&rows().contains(a.track()))selected=id(a.track());
            fxID=selected;
        }
        prefs().setProperty("view",true,nullptr);a.resized();repaint();
    }
    void leave(bool live){
        releasePattern(true);a.releaseHeldNotes();if(a.preview)a.preview->stop();
        prefs().setProperty("view",false,nullptr);drag={};session().mapping(0);restoreView();setVisible(false);
        session().view(live);a.resized();session().grabKeyboardFocus();
    }
    void layout(){
        if(isVisible()){setBounds(a.getLocalBounds());placeEditor();}
    }
    void pulse(){
        if(!isVisible()||!a.edit)return;
        // A finished launcher block can post its last playSlotClips change
        // after Back to Arrangement. SONG owns every lane while it plays.
        if(!patMode&&tr().isPlaying()&&!session().capture)
            for(auto* t:a.tracksList())if(t->playSlotClips.get())t->playSlotClips=false;
        if(launchPending&&patRunning)startPattern();
        if(patRunning&&!tr().isPlaying())releasePattern(false);
        if(tr().isPlaying()&&followStep&&visibleSteps>0){
            int s=jlimit(0,count()-1,int(position()/step()));
            if(s<firstStep||s>=firstStep+visibleSteps)firstStep=(s/visibleSteps)*visibleSteps;
        }
        if(pendingWave!=File()){auto f=pendingWave;pendingWave=File();waveform(f);}
        if(a.tick%2==0){
            std::rotate(signal.begin(),signal.begin()+1,signal.end());
            signal.back()=jlimit(0.f,1.f,(jmax(a.masterMeter.left,a.masterMeter.right)+60.f)/60.f);
            repaint();
        }
    }
};
inline void Main::showFLoops(){if(fl)fl->open();}
