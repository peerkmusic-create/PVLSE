#pragma once

class ChannelMixer final : public juce::Component {
public:
    explicit ChannelMixer(Main&);
    void refresh();
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::Slider busGain;
    juce::Slider* sendControl(int bus) const;

private:
    struct SendCell final : juce::Component {
        SendCell(ChannelMixer&, int);
        void paint(juce::Graphics&) override;
        void resized() override;
        ChannelMixer& mixer;
        int bus;
        float gainDb=-100.f;
        juce::Slider knob;
    };
    void applySend(int, float);
    Main& app;
    juce::Viewport sendView;
    juce::Component sendRow;
    juce::OwnedArray<SendCell> sends;
    juce::TextButton addReturn{"+"};
    juce::String channelName, volumeName;
    int panX=0, sendsX=0;
};
