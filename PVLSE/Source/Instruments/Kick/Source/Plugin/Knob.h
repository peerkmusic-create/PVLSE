#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

struct PrecisionSlider : juce::Slider
{
    PrecisionSlider()
    {
        configureReadout();
    }
    void childrenChanged() override
    {
        configureReadout();
    }
    void configureReadout()
    {
        for (auto *child : getChildren())
            if (auto *label = dynamic_cast<juce::Label *>(child))
            {
                label->setInterceptsMouseClicks(false, false);
                label->onEditorShow = [label] { label->setInterceptsMouseClicks(true, true); };
                label->onEditorHide = [label] { label->setInterceptsMouseClicks(false, false); };
            }
    }
    float initial = 0;
    std::unique_ptr<juce::Slider::ScopedDragNotification> gesture;
    juce::Point<float> previousPosition;
    double dragProportion = 0;

    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!isEnabled())
            return;
        gesture.reset();
        if (e.mods.isPopupMenu())
        {
            hideTextBox(true);
            juce::Slider::ScopedDragNotification resetGesture(*this);
            setValue(initial, juce::sendNotificationSync);
            return;
        }
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks() > 1)
            return;
        hideTextBox(false);
        previousPosition = e.position;
        dragProportion = valueToProportionOfLength(getValue());
        gesture = std::make_unique<juce::Slider::ScopedDragNotification>(*this);
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (!gesture || !isEnabled())
            return;
        const auto movement =
            (e.position.x - previousPosition.x) - (e.position.y - previousPosition.y);
        previousPosition = e.position;
        const double sensitivity = e.mods.isShiftDown() ? 1800.0 : 250.0;
        dragProportion = juce::jlimit(0.0, 1.0, dragProportion + movement / sensitivity);
        setValue(proportionOfLengthToValue(dragProportion), juce::sendNotificationSync);
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        gesture.reset();
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (!isEnabled() || e.mods.isPopupMenu())
            return;
        gesture.reset();
        showTextBox();
    }
};
