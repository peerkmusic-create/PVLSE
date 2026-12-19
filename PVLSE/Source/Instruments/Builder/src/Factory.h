#pragma once
namespace pk {
class FactorySource final : public juce::InputSource {
  public:
    juce::InputStream* createInputStream() override {
        return juce::File::getSpecialLocation(juce::File::currentExecutableFile)
            .getSiblingFile("Peerk_Kick_Builder_22.bank").createInputStream().release();
    }
    juce::InputStream* createInputStreamFor(const juce::String&) override { return nullptr; }
    juce::int64 hashCode() const override { return 0x504b4241; }
};
inline std::unique_ptr<juce::InputStream> factoryStream(const juce::String& name) {
    // Each reader has its own cursor, including while multiple instances render.
    static juce::ZipFile archive(new FactorySource());
    int index=archive.getIndexOfFileName(name);
    if (index < 0) return {};
    return std::unique_ptr<juce::InputStream>(archive.createStreamForEntry(index));
}
}
