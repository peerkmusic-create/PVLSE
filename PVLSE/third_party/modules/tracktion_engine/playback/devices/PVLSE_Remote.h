#pragma once
// Device threads only enqueue messages. The GUI thread owns all project mutations.
namespace pvlseRemote {
inline std::atomic<bool> learn{false}, assigned[4096]{}, held[2048]{};
inline std::atomic_flag producer = ATOMIC_FLAG_INIT;
struct Event { int id, value; };
inline Event queue[1024]{};
inline std::atomic<unsigned> head{0}, tail{0};
inline bool filter(const juce::MidiMessage& m) noexcept {
    if (!m.isController() && !m.isNoteOnOrOff()) return false;
    int id=(m.getChannel()-1)*128+(m.isController()?2048+m.getControllerNumber():m.getNoteNumber());
    if (id<0 || id>=4096) return false;
    if (m.isNoteOff()) return held[id].exchange(false);
    if (!learn.load() && !assigned[id].load()) return false;
    if(id<2048) held[id]=true;
    if(producer.test_and_set(std::memory_order_acquire)) return true;
    unsigned h=head.load(std::memory_order_relaxed), next=(h+1)%1024;
    if(next!=tail.load(std::memory_order_acquire)){
        queue[h]={id, m.isController()?m.getControllerValue():int(m.getVelocity())};
        head.store(next,std::memory_order_release);
    }
    producer.clear(std::memory_order_release);
    return true;
}
inline bool pop(Event& e) noexcept {
    auto t=tail.load();
    if(t==head.load(std::memory_order_acquire)) return false;
    e=queue[t];tail.store((t+1)%1024,std::memory_order_release);return true;
}
}
