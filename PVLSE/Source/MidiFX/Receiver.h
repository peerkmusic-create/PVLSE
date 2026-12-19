#pragma once
#include <tracktion_engine/tracktion_engine.h>
namespace pmidi {
// Assignments live on the receiving instrument. The MIDI process only reads
// atomic indices. A CC never changes the stored base value or writes automation.
class Receiver:private juce::ValueTree::Listener {
    juce::ValueTree settings;
    std::unique_ptr<std::atomic<int>[]> inputs;
    std::array<int,120> last{};
    int count=0;
    void valueTreePropertyChanged(juce::ValueTree& tree,const juce::Identifier& key)override{
        if(tree!=settings||!key.toString().startsWith("pvCCMap"))return;
        int n=key.toString().getTrailingIntValue();
        if(n>=0&&n<count)inputs[n]=juce::jlimit(-1,119,int(tree.getProperty(key,-1)));
    }
    static juce::Identifier prop(int n){return juce::Identifier("pvCCMap"+juce::String(n));}
public:
    virtual ~Receiver(){if(settings.isValid())settings.removeListener(this);}
    void watchCC(const juce::ValueTree& state,int n){
        count=n;settings=state;inputs=std::make_unique<std::atomic<int>[]>(n);
        for(int i=0;i<n;++i)inputs[i]=juce::jlimit(-1,119,int(settings.getProperty(prop(i),-1)));
        settings.addListener(this);resetCC();
    }
    void resetCC(){last.fill(-1);}
    int assignedCC(int i)const{return i>=0&&i<count?inputs[i].load(std::memory_order_relaxed):-1;}
    virtual int firstAssignable()const{return 0;}
    int numAssignable()const{return count;}
    void assignCC(int n,int cc,juce::UndoManager* undo){
        if(n<firstAssignable()||n>=count||cc>119)return;
        if(cc<0)settings.removeProperty(prop(n),undo);
        else settings.setProperty(prop(n),cc,undo);
    }
    void receiveCC(const tracktion::MidiMessageArray* msgs){
        if(!msgs)return;
        if(msgs->isAllNotesOff)resetCC();
        for(auto& m:*msgs)if(m.isController()){
            int c=m.getControllerNumber();
            if(c<120)last[c]=m.getControllerValue();
            else if(c==121)resetCC();
        }
    }
    float mappedCC(int index,float base)const{
        auto id=assignedCC(index);return id<0||last[id]<0?base:last[id]/127.f;
    }
};
}
