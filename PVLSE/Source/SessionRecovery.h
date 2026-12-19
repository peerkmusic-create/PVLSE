#pragma once
#include <future>
#if JUCE_WINDOWS
#include <process.h>
#endif

class SessionRecovery : private juce::ValueTree::Listener {
    juce::ValueTree observed;
    std::atomic<int64_t> changes {0};
    void changed() noexcept {changes.fetch_add(1,std::memory_order_relaxed);}
    void valueTreePropertyChanged(juce::ValueTree& tree,const juce::Identifier& property) override {
        // The recovery view already stores the transport cursor. A note or
        // automation point may also use "position" and must dirty the edit.
        if(property==tracktion::IDs::position && tree.hasType(tracktion::IDs::TRANSPORT)
           && tree.getParent()==observed)return;
        changed();
    }
    void valueTreeChildAdded(juce::ValueTree&,juce::ValueTree&) override {changed();}
    void valueTreeChildRemoved(juce::ValueTree&,juce::ValueTree&,int) override {changed();}
    void valueTreeChildOrderChanged(juce::ValueTree&,int,int) override {changed();}

    juce::File directory;
    juce::String token,series;
    std::future<bool> pending;
    int64_t serial=0;
    bool lastOk=true;
    static bool validID(const juce::String& s){return s.length()==32&&s.containsOnly("0123456789abcdef");}
    bool finish(){
        if(pending.valid())lastOk=pending.get();
        return lastOk;
    }
    static bool writeTree(const juce::File& target,const juce::ValueTree& tree){
        juce::TemporaryFile temp(target);
        auto xml=tree.createXml();
        return xml&&xml->writeTo(temp.getFile())&&temp.overwriteTargetFileWithTemporary();
    }
public:
    explicit SessionRecovery(juce::File root):directory(root){directory.createDirectory();}
    ~SessionRecovery(){observe({});finish();}
    int64_t revision() const {return changes.load(std::memory_order_relaxed);}
    void observe(juce::ValueTree next){
        if(observed==next)return;
        if(observed.isValid())observed.removeListener(this);
        observed=next;if(observed.isValid())observed.addListener(this);changed();
    }
    juce::File file(const char* name)const{return directory.getChildFile(name);}
    juce::String seriesID()const{return series;}
    bool interrupted()const{return validID(file("running").loadFileAsString().trim());}
    bool ready()const{return !series.isEmpty();}
    bool busy(){return pending.valid()&&pending.wait_for(std::chrono::seconds(0))!=std::future_status::ready;}
    bool result(){return busy()||finish();}
    void start(){
        token=juce::Uuid().toString();
        lastOk=file("running").replaceWithText(token);
    }
    void clean(){
        finish();
        if(file("running").loadFileAsString().trim()==token)file("running").deleteFile();
    }
    void newSeries(){finish();series=juce::Uuid().toString();serial=0;}
    void resume(const juce::ValueTree& snapshot){
        finish();series=snapshot["series"].toString();serial=juce::int64(snapshot["sequence"]);
    }
    juce::ValueTree latest() const {
        auto id=file("recent").loadFileAsString().trim();
        if(!validID(id))return {};
        juce::ValueTree best;juce::int64 newest=-1;
        for(int i=0;i<3;++i){
            auto f=directory.getChildFile(id+"-"+juce::String(i)+".xml");
            if(!f.existsAsFile())continue;
            if(auto xml=juce::parseXML(f)){
                auto s=juce::ValueTree::fromXml(*xml);const auto seq=juce::int64(s["sequence"]);
                if(s.hasType("PVLSE_BACKUP")&&s["series"].toString()==id&&seq>newest
                    &&s.getChildWithName(tracktion::IDs::EDIT).isValid()
                    &&juce::File::isAbsolutePath(s["project"].toString())){best=s;newest=seq;}
            }
        }
        if(best.isValid()) {
            if(auto xml=juce::parseXML(directory.getChildFile(id+"-view.xml"))){
                auto view=juce::ValueTree::fromXml(*xml);
                if(view.hasType("PVLSE_BACKUP") && view["series"].toString()==id
                   && juce::int64(view["sequence"])==newest && view["project"].toString()==best["project"].toString()){
                    for(const char* key:{"saved","track","master","device","clip","midiView","detail","position","leftBeat","pxBeat"})
                        if(view.hasProperty(key))best.setProperty(key,view[key],nullptr);
                }
            }
        }
        return best;
    }
    bool commitView(juce::ValueTree view){
        if(!ready() || busy() || !finish() || serial==0)return false;
        view.setProperty("series",series,nullptr);view.setProperty("sequence",juce::int64(serial),nullptr);
        const auto dest=directory.getChildFile(series+"-view.xml");
        pending=std::async(std::launch::async,[dest,view]{return writeTree(dest,view);});
        return true;
    }
    bool commit(juce::ValueTree snapshot,bool synchronous){
        if(!ready()||(!synchronous&&busy()))return false;
        finish();
        snapshot.setProperty("series",series,nullptr);snapshot.setProperty("sequence",juce::int64(++serial),nullptr);
        const auto dest=directory.getChildFile(series+"-"+juce::String(int(serial%3))+".xml");
        const auto recent=file("recent");const auto id=series;
        auto write=[snapshot,dest,recent,id]{
            if(!writeTree(dest,snapshot))return false;
            if(recent.loadFileAsString().trim()==id)return true;
            return recent.replaceWithText(id);
        };
        if(synchronous){lastOk=write();return lastOk;}
        pending=std::async(std::launch::async,std::move(write));return true;
    }
    void prune(){
        // Retain three project generations in addition to the active one.
        auto files=directory.findChildFiles(juce::File::findFiles,false,"*-*.xml");
        std::map<juce::String,juce::int64> ages;
        for(auto f:files){auto id=f.getFileName().upToFirstOccurrenceOf("-",false,false);if(validID(id))ages[id]=std::max(ages[id],f.getLastModificationTime().toMilliseconds());}
        std::vector<std::pair<juce::int64,juce::String>> ordered;for(auto& it:ages)if(it.first!=series)ordered.emplace_back(it.second,it.first);
        std::sort(ordered.rbegin(),ordered.rend());
        for(size_t n=3;n<ordered.size();++n)for(auto f:files)if(f.getFileName().startsWith(ordered[n].second+"-"))f.deleteFile();
    }
    void startMonitor() const {
        #if JUCE_WINDOWS
        const auto helper=juce::File::getSpecialLocation(juce::File::currentExecutableFile).getSiblingFile("PVLSE-Recovery.exe");
        if(helper.existsAsFile())helper.startAsProcess(juce::String(_getpid())+" "+file("running").getFullPathName().quoted()+" "+token);
        #endif
    }
};
