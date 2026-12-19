#pragma once
#include "SerumImport.h"
#include <juce_data_structures/juce_data_structures.h>
#include "HybridPatch.h"
void readHybridSerum2(const juce::var&,const juce::var&,wave::ImportResult&,const juce::File&,const juce::File&);
juce::ValueTree saveHybrid(const wave::HybridPatch&);
std::shared_ptr<wave::HybridPatch> restoreHybrid(const juce::ValueTree&);
std::shared_ptr<wave::SampleData> readAudioSample(const juce::File&);
std::shared_ptr<wave::UserTable> spectralTable(const wave::SampleData&);

void upgradeHybridSerum1(const unsigned char*,size_t,wave::ImportResult&,const juce::File&,const juce::File&);
wave::Curve readXferShape(const juce::File&);
std::vector<wave::FxSpec> readXferEffects(const juce::File&,const juce::File&,juce::String& report);

std::vector<wave::NoteClip> readXferClips(const juce::File&,bool& arp,juce::String& report);
