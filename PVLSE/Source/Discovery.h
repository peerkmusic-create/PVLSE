#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
class Discovery final:private juce::Thread,private juce::AsyncUpdater{
public:
 struct Asset{juce::String name,path,kind;};
 struct Snapshot{juce::Array<Asset> assets;juce::Array<juce::File> folders;juce::String status,report;int total=0,plugins=0,failed=0;bool running=false;};
 explicit Discovery(juce::KnownPluginList&,juce::File storage);
 ~Discovery()override;
 void start(bool retryFailed=false,const juce::Array<juce::File>& onlyRoots={},bool wholeComputer=false);
 std::function<void(const juce::Array<juce::File>&)> onLibraryFolders;
 void cancel();
 bool running()const{return isThreadRunning();}
 bool automatic()const{return autoSearch;}
 uint64_t revision()const noexcept{return assetRevision.load(std::memory_order_relaxed);}
 void setAutomatic(bool);
 void addFolder(const juce::File&);
 Snapshot snapshot(const juce::String& query={},int limit=2000)const;
 static juce::String kindFor(const juce::File&);
 static juce::Array<juce::File> pathsFromConfig(const juce::File&);
 static juce::Array<juce::File> defaultRoots(juce::StringArray& notes);
 // Invoked only in a separate executable process; its result contains descriptions, never DSP state.
 static int runPluginProbe(const juce::File& requestFile);
private:
 juce::KnownPluginList& known;
 juce::File storage;
 mutable juce::CriticalSection lock;
 juce::Array<Asset> assets;
 juce::String status,report;
 juce::StringArray extras;
 juce::ValueTree pluginCache{"PLUGINS"};
 juce::Array<juce::File> explicitRoots;
 juce::Array<juce::File> libraryFolders;std::atomic<bool> foldersChanged{false};bool wholeComputer=false;
 bool autoSearch=true,retry=false;
 std::atomic<int> pluginCount{0},failureCount{0};
 std::atomic<uint64_t> assetRevision{0};
 struct ProbeUpdate{juce::String path;juce::Array<juce::PluginDescription> types;bool success=false;};
 juce::Array<ProbeUpdate> pendingProbes;juce::CriticalSection probeLock;juce::StringArray scanBlacklist;
 void publishProbe(ProbeUpdate);
 void handleAsyncUpdate()override;
 void run()override;
 void saveSettings();
 void loadCache();
 void setProgress(const juce::String&);
 juce::String signature(const juce::File&)const;
 void scanPlugin(const juce::File&,juce::StringArray& messages,juce::StringArray& seenIds);
};
