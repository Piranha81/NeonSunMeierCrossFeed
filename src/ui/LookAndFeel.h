#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// =============================================================================
// CrossfeedLookAndFeel
//
// A compact, premium, dark knob style inspired by modern 2026 audio plugins:
//   - very dark charcoal background
//   - soft dark circular knob body with subtle depth (gradient, no gloss)
//   - understated inactive arc + thin neon-style active arc with rounded ends
//   - restrained three-pass glow
//   - minimal decoration, no skeuomorphic reflections
//   - same visual language for rotary, linear and switch controls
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

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;

private:
    // Centralised palette -------------------------------------------------
    juce::Colour bgColor_;
    juce::Colour fgColor_;
    juce::Colour accentColor_;
    juce::Colour textColor_;

    // Visual constants -----------------------------------------------------
    static constexpr float kTrackThicknessRel   = 0.045f; // arc thickness / knob diameter
    static constexpr float kBodyInsetRel        = 0.30f;  // knob body inset  / arc diameter
    static constexpr float kBezelInsetRel       = 0.02f;  // bezel step       / knob diameter
    static constexpr float kGlowWideMul         = 2.6f;
    static constexpr float kGlowMedMul           = 1.6f;
    static constexpr float kLinearTrackThickness = 4.0f;
    static constexpr float kLinearThumbSize      = 12.0f;
};
