#pragma once
#include <tracktion_engine/tracktion_engine.h>
#include <map>
#include "VoxengoSpan.h"

namespace factoryDevices {
struct Device {
    const char* type;
    const char* name;
    bool instrument;
    const char* moduleName = nullptr;
    const char* manufacturer = "Peerk";
};

inline constexpr Device devices[] = {
    {"pvlse_factory_circuit338rack", "Peerk Circuit 338 Rack", true},
    {"pvlse_factory_genesis", "GENESIS", true},
    {"pvlse_factory_tripaloski", "Tripaloski Generator", true},
    {"pvlse_factory_siksless", "Siksless", false},
    {"pvlse_factory_rumble", "PVLSE Rumble Engine", false},
    {"pvlse_factory_raster", "PVLSE Time Raster", false},
#if JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
    {"pvlse_factory_mw_drive", "MW Drive", false, nullptr, "Modulawave Audio"},
    {"pvlse_factory_mw_complex", "MW Complex", false, nullptr, "Modulawave Audio"},
    {"pvlse_factory_mw_eq", "MW EQ", false, nullptr, "Modulawave Audio"},
    {"pvlse_factory_mw_imager", "MW Imager", false, nullptr, "Modulawave Audio"},
    {"pvlse_factory_mw_space_fx", "MW Space FX", false, nullptr, "Modulawave Audio"},
    {"pvlse_factory_mw_synth_bass", "MW Synth Bass", true, nullptr, "Modulawave Audio"},

    {"pvlse_factory_relic_52663261", "PEERK LIFT", false, "RF-2A", "PVLSE"},
    {"pvlse_factory_relic_41353561", "PEERK Q3", false, "RF-55A", "PVLSE"},
    {"pvlse_factory_relic_41313630", "PEERK CLAMP", false, "RF-16VU", "PVLSE"},
    {"pvlse_factory_relic_4d713561", "PEERK MID", false, "RF-MQ-5", "PVLSE"},
    {"pvlse_factory_relic_45713161", "PEERK AIR", false, "RF-EQ1-A", "PVLSE"},
    {"pvlse_factory_relic_41743132", "PEERK REEL", false, "RF-AT12", "PVLSE"},
    {"pvlse_factory_relic_41613830", "PEERK MAG", false, "RF-A80", "PVLSE"},
    {"pvlse_factory_relic_41353661", "PEERK X10", false, "RF-56", "PVLSE"},
    {"pvlse_factory_relic_4e763733", "PEERK N7", false, "RF-73", "PVLSE"},
    {"pvlse_factory_relic_52663162", "PEERK OPTO", false, "RF-1B", "PVLSE"},
    {"pvlse_factory_relic_46373665", "PEERK FET", false, "RF-76", "PVLSE"},
    {"pvlse_factory_relic_52663637", "PEERK MU", false, "RF-67", "PVLSE"},
    {"pvlse_factory_relic_52646973", "PEERK EDGE", false, "RF-DISS", "PVLSE"},
    {"pvlse_factory_relic_47627363", "PEERK GLUE", false, "RF-BUS", "PVLSE"},
    {"pvlse_factory_relic_52323031", "PEERK ECHO", false, "RF-201", "PVLSE"},
    {"pvlse_factory_relic_52373338", "PEERK TUBE", false, "RF-738", "PVLSE"},
    {"pvlse_factory_relic_52663735", "PEERK Q4", false, "RF-750", "PVLSE"},
    {"pvlse_factory_relic_52666531", "PEERK BUS", false, "RF-E", "PVLSE"},
    {"pvlse_factory_relic_52323234", "PEERK HALL", false, "RF-224", "PVLSE"},
    {"pvlse_factory_relic_52343872", "PEERK ROOM", false, "RF-480R", "PVLSE"},
    {voxSpan::type, "SPAN", false, "SPAN", "Voxengo"},
    {"pvlse_swtd_41726961", "PVLSE Twin Poly 8", true, "ARIA", "swtdr34mz"},
    {"pvlse_swtd_436c7073", "PVLSE Modal Drums", true, "COLLAPSE", "swtdr34mz"},
    {"pvlse_swtd_446d7066", "PVLSE Perc Synth", true, "DAMPF", "swtdr34mz"},
    {"pvlse_swtd_44723334", "PVLSE Layer 8", true, "DR34MLESS", "swtdr34mz"},
    {"pvlse_swtd_4466696e", "PVLSE Analog Kit 10", true, "DRUMFRUIT INSECT", "swtdr34mz"},
    {"pvlse_swtd_48796472", "PVLSE Morph Poly", true, "DURST", "swtdr34mz"},
    {"pvlse_swtd_46616b35", "PVLSE Ladder FM 5", true, "F1VE", "swtdr34mz"},
    {"pvlse_swtd_466b5374", "PVLSE Bass Drone", true, "FIKH-ST", "swtdr34mz"},
    {"pvlse_swtd_46627231", "PVLSE Model Kit 14", true, "MF FRANZBAER", "swtdr34mz"},
    {"pvlse_swtd_4872746d", "PVLSE Poly 6", true, "HARTERMIST", "swtdr34mz"},
    {"pvlse_swtd_48643835", "PVLSE Drone Perc 4", true, "HD-0815", "swtdr34mz"},
    {"pvlse_swtd_556c446d", "PVLSE Binaural 8", true, "HERRIN", "swtdr34mz"},
    {"pvlse_swtd_48786b73", "PVLSE Analog Beat 10", true, "HEXENKESSEL", "swtdr34mz"},
    {"pvlse_swtd_4a644e6e", "PVLSE Quad Tone 24", true, "JEIN", "swtdr34mz"},
    {"pvlse_swtd_4b697272", "PVLSE Dual Osc", true, "KIRRE", "swtdr34mz"},
    {"pvlse_swtd_4b333778", "PVLSE Para Bass 2", true, "KONSEQUENT 73", "swtdr34mz"},
    {"pvlse_swtd_4d74727a", "PVLSE Patch Poly", true, "MATRATZE", "swtdr34mz"},
    {"pvlse_swtd_506c3233", "PVLSE Patch Drums", true, "PILSNER-23", "swtdr34mz"},
    {"pvlse_swtd_5065656b", "PVLSE Triple Osc 16", true, "PIPAPO", "swtdr34mz"},
    {"pvlse_swtd_50623132", "PVLSE Hybrid 12", true, "PROBLEM 12", "swtdr34mz"},
    {"pvlse_swtd_50683637", "PVLSE Micro Poly 6", true, "PROBLEM 6", "swtdr34mz"},
    {"pvlse_swtd_52767332", "PVLSE Split Poly 16", true, "REEVES", "swtdr34mz"},
    {"pvlse_swtd_47615368", "PVLSE Tri Tone", true, "SCH1T", "swtdr34mz"},
    {"pvlse_swtd_5368726d", "PVLSE Shimmer Room", false, "SCHALL-RAUM", "swtdr34mz"},
    {"pvlse_swtd_53636831", "PVLSE Mono Circuit", true, "SCHULTZ", "swtdr34mz"},
    {"pvlse_swtd_536f3233", "PVLSE Micro Drone", true, "SOLARIUM-23A", "swtdr34mz"},
    {"pvlse_swtd_4e716430", "PVLSE Solo VA", true, "SUEDPOL 1A", "swtdr34mz"},
    {"pvlse_swtd_5370476d", "PVLSE Binaural 20", true, "SUPER-GEMEIN", "swtdr34mz"},
    {"pvlse_swtd_536c6f76", "PVLSE Tri Poly", true, "SUPERLOVA", "swtdr34mz"},
    {"pvlse_swtd_54303072", "PVLSE Beat Matrix 10", true, "T000R", "swtdr34mz"},
    {"pvlse_swtd_546d7a6e", "PVLSE Space 5", false, "TIMEZONE", "swtdr34mz"},
    {"pvlse_swtd_54676e36", "PVLSE Poly 6-12", true, "TREEGONE", "swtdr34mz"},
    {"pvlse_swtd_556e664d", "PVLSE Wave Table", true, "UNFASSBAR-M", "swtdr34mz"},
    {"pvlse_swtd_4a703838", "PVLSE Saw Feedback", true, "YR-1998", "swtdr34mz"},
#endif
};

inline juce::File directory() {
    return juce::File::getSpecialLocation(juce::File::currentExecutableFile)
        .getSiblingFile("Factory Devices");
}
inline juce::File mwFolder(){
    return juce::File(juce::SystemStats::getEnvironmentVariable("CommonProgramFiles","C:/Program Files/Common Files")).getChildFile("VST3");
}
inline juce::File module(const Device& device) {
    auto root=directory(); if(juce::String(device.type).startsWith("pvlse_factory_mw_"))root=mwFolder();if(juce::String(device.type).startsWith("pvlse_factory_relic_"))root=root.getChildFile("PEERK AUDIO");
    return root.getChildFile(juce::String(device.moduleName ? device.moduleName : device.name) + ".vst3");
}

// Read the descriptor from the installed module only when its device is used.
inline std::unique_ptr<juce::PluginDescription> describe(const juce::String& path) {
    if (!juce::File::isAbsolutePath(path)) return {};
    juce::File file(path);
    if (auto d=voxSpan::registry().descriptor(path)) return d;
    if (file.getParentDirectory()!=mwFolder() && file.getParentDirectory() != directory() && file.getParentDirectory()!=directory().getChildFile("PEERK AUDIO")) return {};
    static juce::CriticalSection lock;
    static std::map<juce::String, juce::PluginDescription> cache;
    juce::ScopedLock guard(lock);
    if (auto it = cache.find(path); it != cache.end())
        return std::make_unique<juce::PluginDescription>(it->second);
    for (const auto& device : devices) {
        if (juce::String(device.type)==voxSpan::type || file != module(device)) continue;
        juce::OwnedArray<juce::PluginDescription> descriptions;
        juce::VST3PluginFormat format;
        format.findAllTypesForFile(descriptions, path);
        if (descriptions.size() == 1) {
            cache.emplace(path, *descriptions[0]);
            return std::make_unique<juce::PluginDescription>(*descriptions[0]);
        }
    }
    return {};
}

class Instance : public tracktion::ExternalPlugin {
public:
    Instance(tracktion::PluginCreationInfo info, const Device& device)
        : ExternalPlugin(info), spec(device) {}
    juce::String getPluginType() override { return spec.type; }
    juce::String getName() const override { return spec.name; }
    bool isSynth() override { return spec.instrument; }
private:
    const Device& spec;
};

class SpanInstance final : public Instance {
public:
    using Instance::Instance;
    voxSpan::Tap tap;
    void initialise(const tracktion::PluginInitialisationInfo& info) override {
        tap.rate.store(info.sampleRate,std::memory_order_relaxed);
        Instance::initialise(info);
    }
    void applyToBuffer(const tracktion::PluginRenderContext& rc) override {
        if(rc.destBuffer && !rc.isRendering)
            tap.push(*rc.destBuffer,rc.bufferStartSample,rc.bufferNumSamples);
        Instance::applyToBuffer(rc);
    }
};
class Type final : public tracktion::PluginManager::BuiltInType {
public:
    explicit Type(const Device& d) : BuiltInType(d.type), spec(d) {}
    tracktion::Plugin::Ptr create(tracktion::PluginCreationInfo info) override {
        // Resolve relative to the current executable also when loading a moved project.
        if (juce::String(spec.type)==voxSpan::type) {
            auto f=voxSpan::registry().resolve(info.edit.engine.getPluginManager().knownPluginList);
            info.state.setProperty(tracktion::IDs::filename,f.getFullPathName(),nullptr);
            info.state.setProperty(tracktion::IDs::name,spec.name,nullptr);
            info.state.setProperty(tracktion::IDs::manufacturer,spec.manufacturer,nullptr);
            return new SpanInstance(info,spec);
        }
        auto path = module(spec).getFullPathName();
        info.state.setProperty(tracktion::IDs::filename, path, nullptr);
        info.state.setProperty(tracktion::IDs::name, spec.name, nullptr);
        if(juce::String(spec.type).startsWith("pvlse_factory_relic_")||juce::String(spec.type).startsWith("pvlse_factory_mw_"))info.state.setProperty(tracktion::IDs::manufacturer,spec.manufacturer,nullptr);
        return new Instance(info, spec);
    }
private:
    const Device& spec;
};
inline void registerTypes(tracktion::PluginManager& pm) {
    for (const auto& spec : devices) pm.registerBuiltInType(std::make_unique<Type>(spec));
}
}
