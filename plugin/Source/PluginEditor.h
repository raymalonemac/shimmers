#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "PluginProcessor.h"

// Knobs drawn like the web version: black ribbed skirt, white cap, pointer.
class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Invisible click area placed over a panel button or jack.
class HotSpot : public juce::Component
{
public:
    std::function<void()> onClick, onLongPress;
    HotSpot() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseDown (const juce::MouseEvent&) override { downAt = juce::Time::getMillisecondCounter(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mouseWasClicked() && e.getDistanceFromDragStart() > 6) return;
        const bool longPress = juce::Time::getMillisecondCounter() - downAt > 600;
        if (longPress && onLongPress) onLongPress();
        else if (onClick) onClick();
    }
    bool hitTest (int x, int y) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        return c.getDistanceFrom ({ (float) x, (float) y }) <= getWidth() * 0.5f;
    }
private:
    juce::uint32 downAt = 0;
};

class ShimmersEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ShimmersEditor (ShimmersProcessor&);
    ~ShimmersEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    juce::Rectangle<float> panelCircle (float x, float y, float r) const;
    void setParam (const juce::String& id, float plainValue);
    float getParam (const juce::String& id) const;

    ShimmersProcessor& proc;
    PanelLookAndFeel lnf;
    juce::Image panelImage;

    struct Knob { juce::Slider slider; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; float x, y, r; bool trim; };
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<HotSpot>> hots;
    std::vector<std::tuple<HotSpot*, float, float, float>> hotPos;

    int lastFlash = 0;
    double flashTime = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShimmersEditor)
};
