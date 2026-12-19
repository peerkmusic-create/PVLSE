#pragma once

class MixConsole final : public juce::Component {
public:
    explicit MixConsole(Main&);
    ~MixConsole() override;
    void refresh();
    void updateMeters();
    void resized() override;
private:
    class Strip;
    Main& app;
    juce::Component channels;
    juce::Viewport scroll;
    juce::OwnedArray<Strip> strips;
    std::unique_ptr<Strip> mainStrip;
    juce::Array<tracktion::EditItemID> order;
    enum { stripWidth=127 };
};
