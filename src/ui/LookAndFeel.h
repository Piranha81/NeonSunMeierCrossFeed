#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// =============================================================================
// CrossfeedLookAndFeel
//
// A clean, flat, modern LookAndFeel inspired by Goodhertz:
//   - minimal colours, lots of negative space
//   - no skeuomorphic elements
//   - simple rounded sliders
//   - clear labels
// =============================================================================

class CrossfeedLookAndFeel   : public juce::LookAndFeel_V4
{
public:
    CrossfeedLookAndFeel();

    juce::Colour getBgColor() const { return bgColor_; }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;

private:
    juce::Colour bgColor_;
    juce::Colour fgColor_;
    juce::Colour accentColor_;
    juce::Colour textColor_;
};
