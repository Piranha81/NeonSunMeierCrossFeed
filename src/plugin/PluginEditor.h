#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include <LookAndFeel.h>

#ifdef CROSSFEED_DEBUG_OVERLAY
#  include <DebugOverlay.h>
#endif

class CrossfeedAudioProcessor;

// =============================================================================
// CrossfeedBypassButton
//
// A TextButton attached to the `bypass` parameter. That parameter is TRUE when
// processing is OFF, so the button's toggle state is the inverse of "crossfeed
// active". This component keeps the label describing the audio instead of the
// flag:
//
//     bypass == false  ->  "Active"    (crossfeed running, accent style)
//     bypass == true   ->  "Bypassed"  (pass-through, dimmed style)
//
// The parameter ID, its semantics and the ButtonAttachment are untouched; only
// the presented state is mapped.
// =============================================================================

class CrossfeedBypassButton   : public juce::TextButton
{
public:
    CrossfeedBypassButton();

    void buttonStateChanged() override;

private:
    juce::String processingLabel() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossfeedBypassButton)
};

// =============================================================================
// CrossfeedAura
//
// Audio-reactive neon streaks behind the Depth knob. Each streak travels
// outward from the knob rim while the crossfeed signal is active; the activity
// level controls how many streaks are visible, how far they travel and how
// bright they are. Time only advances the outward motion.
//
// The streak field is precomputed on every geometry change from a fixed seed,
// so a given size always produces the same composition. The component spans
// the editor and never intercepts the mouse.
// =============================================================================

class CrossfeedAura   : public juce::Component,
                        private juce::Timer
{
public:
    // Origin and protected control bounds, in this component's coordinates.
    struct Geometry
    {
        juce::Point<float> origin;
        float knobRadius = 0.0f;
        std::array<juce::Rectangle<float>, 4> obstacles {};
        int obstacleCount = 0;
    };

    CrossfeedAura(const CrossfeedAudioProcessor& processor,
                  juce::Colour accent, juce::Colour fuchsia);
    ~CrossfeedAura() override;

    void setGeometry(const Geometry& geometry);

    void paint(juce::Graphics& g) override;

private:
    // One precomputed streak. Only `phase` changes while the audio plays.
    struct Streak
    {
        float dirX       = 1.0f;  // unit direction away from the knob centre
        float dirY       = 0.0f;
        float speed      = 0.0f;  // px per second
        float dash       = 0.0f;  // dash length as a fraction of its travelled distance
        float phase      = 0.0f;  // 0..1 along its path
        float threshold  = 0.0f;  // level at which this streak starts to appear
        float inner      = 0.0f;  // path start radius
        float travel     = 0.0f;  // path end radius (obstacle / margin limited)
        bool  fuchsia    = false;
        bool  active     = false;
    };

    void timerCallback() override;
    void visibilityChanged() override;
    void advance(double seconds);
    void rebuildStreaks();

    static int pathIndex(int colour, int alphaStep) noexcept
    {
        return colour * kAlphaSteps + alphaStep;
    }

    static constexpr int kStreakCount = 96;
    static constexpr int kAlphaSteps  = 8;
    static constexpr int kColourSteps = 2;

    const CrossfeedAudioProcessor& processor_;
    juce::Colour accent_;
    juce::Colour fuchsia_;

    std::array<Streak, kStreakCount> streaks_ {};
    int streakCount_ = 0;

    // One path per (colour, quantised alpha) pair. Rebuilt every frame but
    // never reallocated after the first: Path::clear() keeps its capacity.
    std::array<juce::Path, kColourSteps * kAlphaSteps> streakPaths_;

    juce::Point<float> origin_ { 0.0f, 0.0f };
    float knobRadius_ = 0.0f;
    std::array<juce::Rectangle<float>, 4> obstacles_ {};
    int obstacleCount_ = 0;

    float        level_      = 0.0f;
    double       lastTimeMs_ = 0.0;
    juce::uint32 lastSerial_ = 0;
    int          staleTicks_ = 0;
    bool         wasActive_  = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossfeedAura)
};

// =============================================================================
// CrossfeedTitleBlock
//
// The product title block: NS logo + "NEON SUN" wordmark + "Meier Crossfeed",
// inside a single-corner-rounded panel that sits flush against the window's
// top-left edge.
//
// The treatment is adapted from the Accent plugin's HeaderBar: the same
// intruding-panel geometry (only the bottom-right corner is rounded, the panel
// is flush top+left), a surface fill and a 1 px hairline. Everything else —
// palette, fonts, logo asset and text content — comes from Meier Crossfeed, so
// the block reads as part of this plugin rather than a copy of Accent's.
// =============================================================================

class CrossfeedTitleBlock   : public juce::Component
{
public:
    explicit CrossfeedTitleBlock(const CrossfeedLookAndFeel& lookAndFeel);

    // Panel width that leaves kTitleRightPadding after the rendered wordmark
    // (or the subtitle, if that is wider). Derived from the actual fonts.
    int getPreferredWidth() const;

    void paint(juce::Graphics& g) override;

private:
    std::unique_ptr<juce::Drawable> logo_;

    juce::Colour panelColour_;
    juce::Colour borderColour_;
    juce::Colour subtitleColour_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossfeedTitleBlock)
};

class CrossfeedAudioProcessorEditor   : public juce::AudioProcessorEditor
{
public:
    explicit CrossfeedAudioProcessorEditor(CrossfeedAudioProcessor& processor);
    ~CrossfeedAudioProcessorEditor() override;

    void resized() override;
    void paint(juce::Graphics& g) override;

#ifdef CROSSFEED_DEBUG_OVERLAY
    void mouseMove(const juce::MouseEvent& e) override;
#endif

private:
    CrossfeedAudioProcessor& processor_;
    CrossfeedLookAndFeel lookAndFeel_;
    std::unique_ptr<CrossfeedTitleBlock> titleBlock_;
    std::unique_ptr<CrossfeedAura> aura_;

    std::unique_ptr<juce::Component> mainPanel_;
    std::unique_ptr<juce::Component> advancedPanel_;
    bool showAdvanced_ = false;

    juce::Slider depthSlider_;
    CrossfeedBypassButton bypassButton_;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> depthAttachment_;
    std::unique_ptr<ButtonAttachment> bypassAttachment_;

    juce::Slider bassCompSlider_;
    juce::Label  bassCompLabel_;
    juce::Slider gainTrimSlider_;
    juce::Label  gainTrimLabel_;
    juce::Slider midFreqSlider_;
    juce::Label  midFreqLabel_;
    juce::Slider highFreqSlider_;
    juce::Label  highFreqLabel_;

    std::unique_ptr<SliderAttachment> bassCompAttachment_;
    std::unique_ptr<SliderAttachment> gainTrimAttachment_;
    std::unique_ptr<SliderAttachment> midFreqAttachment_;
    std::unique_ptr<SliderAttachment> highFreqAttachment_;

    juce::TextButton toggleAdvancedButton_;

    void createMainPanel();
    void createAdvancedPanel();
    void toggleAdvanced();

#ifdef CROSSFEED_DEBUG_OVERLAY
    juce::Point<float> mousePos_{};
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossfeedAudioProcessorEditor)
};
