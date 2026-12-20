#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
namespace sessionDiagnostics {
inline std::atomic<const char*> currentAction{"startup"};
struct Action {
    const char* previous;
    explicit Action(const char* label):previous(currentAction.exchange(label)){}
    ~Action(){currentAction.store(previous);}
};
inline juce::File crashFile;
inline juce::File directory() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("PVLSE/Logs");
}
inline void crash(void*) {
    // Best effort only: a damaged process may not be able to produce a trace.
    crashFile.replaceWithText("PVLSE 1.5.3   / CIERRE INESPERADO\n"
        + juce::Time::getCurrentTime().toISO8601(true) + "\n"
        + "Accion: " + juce::String(currentAction.load()) + "\n" + juce::SystemStats::getStackBacktrace());
}
inline std::unique_ptr<juce::FileLogger> start() {
    auto folder=directory();folder.createDirectory();
    auto file=folder.getChildFile("session.log");
    if(file.existsAsFile())file.copyFileTo(folder.getChildFile("previous-session.log"));
    file.deleteFile();
    crashFile=folder.getChildFile("last-crash.log");
    auto logger=std::make_unique<juce::FileLogger>(file,"PVLSE 1.5.3   / "
        +juce::SystemStats::getOperatingSystemName(),1024*1024);
    juce::Logger::setCurrentLogger(logger.get());
    juce::SystemStats::setApplicationCrashHandler(crash);
    return logger;
}
}
