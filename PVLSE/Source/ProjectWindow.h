#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

void setPluginOwner(juce::Component& editor,juce::Component* owner);
class ProjectWindow final : public juce::DocumentWindow, private juce::Timer {
public:
    ProjectWindow(juce::Colour background, const juce::Image& icon);
    ~ProjectWindow() override;
    std::function<void(bool)> rebindEditors;
    void togglePresentation();
    bool inPresentation() const { return presentation; }
    juce::BorderSize<int> getBorderThickness() override;
    void closeButtonPressed() override;
private:
    struct SavedPlacement;
    void coverDisplay();
    void timerCallback() override;
    bool presentation = false;
    juce::Rectangle<int> previousBounds;
    juce::String previousState;
    bool wasMaximised = false;
    std::unique_ptr<SavedPlacement> placement;
};
