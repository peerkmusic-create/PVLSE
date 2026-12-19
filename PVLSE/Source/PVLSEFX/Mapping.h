#pragma once
namespace pvfx {
struct Effect;
namespace mapping {
using Param=te::AutomatableParameter::Ptr;
struct Lane {
 std::atomic<uint64_t> owner{0};
 std::atomic<int64_t> param{0};
 std::atomic<int> polarity{0}, amount{50},low{0},high{100};
 std::atomic<bool> remote{false};
};
struct Bus {
 std::atomic<bool> active{false};
 std::atomic<float> motion{.5f},depth{0};
 std::array<Lane,8> lanes;
};
struct Routes final:private juce::ValueTree::Listener {
 Effect& src;
 std::shared_ptr<Bus> bus;
 juce::ValueTree tree;
 Routes(Effect&);
 ~Routes()override;
 void refresh();
 void valueTreePropertyChanged(juce::ValueTree&,const juce::Identifier&)override;
 void valueTreeChildAdded(juce::ValueTree&,juce::ValueTree&)override{refresh();}
 void valueTreeChildRemoved(juce::ValueTree&,juce::ValueTree&,int)override{refresh();}
 void valueTreeParentChanged(juce::ValueTree&)override{refresh();}
};
int targetIndex(const Effect&);
juce::ValueTree route(Effect&,int);
Param destination(Effect&,int);
bool assign(Effect&,int,Param);
void clear(Effect&,int);
struct Learn {
 te::EditItemID source;
 int slot=-1;
 std::atomic<te::Edit*> edit{nullptr};
 std::function<void(juce::String)> status;
 std::function<void()> resetTouches;
 void cancel();
 void arm(Effect&,int);
 bool waiting(Effect&,int)const;
 bool take(Param);
};
inline Learn learn;
}
}
