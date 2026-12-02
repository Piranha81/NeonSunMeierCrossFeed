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
    juce::Colour getAccentColor() const { return accentColor_; }

    // Secondary neon used only by the Depth-knob streak effect, paired with the
    // cyan accent. Defined once here so the visualiser never scatters literals.
    juce::Colour getFuchsiaColor() const { return fuchsiaColor_; }

    // Derived surfaces for the title block. Read-only views on the existing
    // palette: no new hues are introduced, only darker/lighter steps of the
    // same surface colour already used by the knobs and buttons.
    juce::Colour getPanelColor() const    { return fgColor_.withMultipliedLightness(0.60f); }
    juce::Colour getHairlineColor() const { return fgColor_.withMultipliedLightness(0.85f); }
    juce::Colour getSubtitleColor() const { return textColor_.withMultipliedLightness(0.82f); }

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

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    juce::Font getTextButtonFont(juce::TextButton& button, int buttonHeight) override;

    // -------------------------------------------------------------------------
    // Button state mapping
    //
    // Set this property to true on a Button whose underlying parameter is true
    // when the *feature* is off. The accent "selected" visual is then drawn for
    // the untoggled state, so the button always shows the state of the audio
    // rather than the state of the flag. Used by the bypass switch, whose
    // parameter is true when processing is bypassed.
    // -------------------------------------------------------------------------
    static constexpr const char* kInvertToggleVisualProperty = "crossfeedInvertToggleVisual";

    // Resolves the visual "selected" state of a button, honouring the property
    // above. Exposed so components can keep their text in sync with the same
    // rule the painter uses.
    static bool isVisuallySelected(const juce::Button& button) noexcept;

    juce::Label* createSliderTextBox(juce::Slider& slider) override;

private:
    // Centralised palette -------------------------------------------------
    juce::Colour bgColor_;
    juce::Colour fgColor_;
    juce::Colour accentColor_;
    juce::Colour textColor_;
    juce::Colour fuchsiaColor_;

    // Visual constants -----------------------------------------------------
    static constexpr float kTrackThicknessRel   = 0.045f; // arc thickness / knob diameter
    static constexpr float kBodyInsetRel        = 0.30f;  // knob body inset  / arc diameter
    static constexpr float kBezelInsetRel       = 0.02f;  // bezel step       / knob diameter
    static constexpr float kGlowWideMul         = 2.6f;
    static constexpr float kGlowMedMul           = 1.6f;
    static constexpr float kLinearTrackThickness = 4.0f;
    static constexpr float kLinearThumbSize      = 12.0f;

    // Rectangular button geometry (see drawButtonBackground / drawButtonText).
    // 2.5 px at the current 24 px button height reads as "slightly rounded".
    static constexpr float kButtonCornerRadius = 2.5f;
    static constexpr int   kButtonTextPadding  = 10;
};
