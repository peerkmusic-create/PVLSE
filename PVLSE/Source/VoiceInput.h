#pragma once
#include <juce_core/juce_core.h>
#include <memory>
#include <vector>

// UI-thread facade. Audio capture and SAPI objects live on a dedicated worker.
class VoiceCapture;
class VoiceInput final {
public:
    enum class Kind { ready, phrase, feedback, error };
    struct Event { Kind kind; juce::String text; };
    VoiceInput();
    ~VoiceInput();
    void start(bool english, std::shared_ptr<VoiceCapture> capture = {});
    int takeWindowsLevel();
    void stop();
    std::vector<Event> drain();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
