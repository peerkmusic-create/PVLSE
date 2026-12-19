#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>

// Observes callback progress without touching the Edit or logging on the audio thread.
// This is diagnostic evidence, never a recovery mechanism or proof of a root cause.
class PlaybackWatchdog final : private juce::Thread {
public:
    enum Phase { idle, transport, meters, browser, recovery };
    explicit PlaybackWatchdog(tracktion::DeviceManager& d)
        : juce::Thread("PVLSE playback watchdog"), trace(d.callbackTrace) {
        log = sessionDiagnostics::directory().getChildFile("playback-watchdog.log");
        log.getParentDirectory().createDirectory();
        if (log.existsAsFile()) log.copyFileTo(log.getSiblingFile("previous-playback-watchdog.log"));
        log.replaceWithText("PVLSE diagnostic patch / playback watchdog\n");
        startThread(juce::Thread::Priority::low);
    }
    ~PlaybackWatchdog() override {
        signalThreadShouldExit(); notify(); stopThread(3000);
    }
    void heartbeat(bool playing) noexcept {
        observedUI.store(true, std::memory_order_relaxed);
        active.store(playing, std::memory_order_relaxed);
        uiTicks.fetch_add(1, std::memory_order_relaxed);
    }
    void phase(Phase p) noexcept { currentPhase.store(p, std::memory_order_relaxed); }
    uint64_t audioCallbacks()const noexcept{return trace.callbacks.load(std::memory_order_relaxed);}
private:
    tracktion::CallbackTrace& trace;
    juce::File log;
    std::atomic<uint64_t> uiTicks{0};
    std::atomic<bool> active{false}, observedUI{false};
    std::atomic<int> currentPhase{idle};
    void run() override {
        uint64_t lastUI=uiTicks.load(), lastAudio=audioCallbacks();
        int uiStall=0, audioStall=0;
        bool reported=false;
        while (!threadShouldExit()) {
            wait(1000);
            auto ui=uiTicks.load(), audio=audioCallbacks();
            const bool playing=active.load();
            uiStall=observedUI.load()&&ui==lastUI ? uiStall+1 : 0;
            audioStall=playing&&trace.running.load()&&audio==lastAudio ? audioStall+1 : 0;
            lastUI=ui;lastAudio=audio;
            if ((uiStall>=5 || audioStall>=5) && !reported) {
                log.appendText(juce::Time::getCurrentTime().toISO8601(true)
                    + " stalled: UI=" + juce::String(uiStall)
                    + "s audio=" + juce::String(audioStall)
                    + "s phase=" + juce::String(currentPhase.load())
                    + " action=" + juce::String(sessionDiagnostics::currentAction.load()) + "\n");
                reported=true;
            } else if (reported && uiStall==0 && audioStall==0) {
                log.appendText(juce::Time::getCurrentTime().toISO8601(true)+" progress resumed\n");
                reported=false;
            }
        }
    }
};
