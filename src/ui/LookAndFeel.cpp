#include "LookAndFeel.h"

// =============================================================================
CrossfeedLookAndFeel::CrossfeedLookAndFeel()
    : bgColor_    (0xFF131517)   // very dark charcoal
    , fgColor_    (0xFF2A2D31)   // soft dark surface
    , accentColor_(0xFF5BC8E7)   // restrained neon cyan
    , textColor_  (0xFFBCC4CC)   // soft muted white
{
}

namespace
{
    // Builds a rounded arc [start, theta] on a circle of given centre/radius.
    juce::Path makeArc(float cx, float cy, float radius,
                       float startAngle, float endAngle)
    {
        juce::Path p;
        p.addCentredArc(cx, cy, radius, radius, 0.0f,
                        juce::jmin(startAngle, endAngle),
                        juce::jmax(startAngle, endAngle),
                        true);
        return p;
    }
}

// =============================================================================
void CrossfeedLookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float sliderPosProportional, float rotaryStartAngle,
    float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds  = juce::Rectangle<int>(x, y, width, height).toFloat();
    const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    if (diameter < 4.0f)
        return;

    const float radius   = diameter * 0.5f;
    const float cx       = bounds.getCentreX();
    const float cy       = bounds.getCentreY();

    // --- Arc geometry ------------------------------------------------------
    // Outer arc radius leaves a margin so the glow never clips at the edges.
    const float arcRadius = radius * 0.82f;
    const float trackW    = juce::jmax(1.5f, diameter * kTrackThicknessRel);

    // Clamp the proportional position to a strictly valid range.
    const float prop = juce::jlimit(0.0f, 1.0f, sliderPosProportional);
    const float sweep       = rotaryEndAngle - rotaryStartAngle;
    const float valueAngle  = rotaryStartAngle + prop * sweep;
    const bool  isZero      = prop <= 0.0001f;

    const bool enabled   = slider.isEnabled();
    const float baseAlpha = enabled ? 1.0f : 0.45f;

    const auto accent     = accentColor_.withMultipliedAlpha(baseAlpha);
    const auto trackColor = fgColor_.withMultipliedAlpha(0.85f * baseAlpha);

    // --- Inactive track (full 270° arc) -----------------------------------
    {
        auto inactive = makeArc(cx, cy, arcRadius, rotaryStartAngle, rotaryEndAngle);
        g.setColour(trackColor);
        g.strokePath(inactive, juce::PathStrokeType(trackW,
                          juce::PathStrokeType::curved,
                          juce::PathStrokeType::rounded));
    }

    // --- Active arc with three-pass restrained glow -----------------------
    if (! isZero)
    {
        auto active = makeArc(cx, cy, arcRadius, rotaryStartAngle, valueAngle);

        // Wide, low-alpha glow
        g.setColour(accent.withAlpha(0.10f));
        g.strokePath(active, juce::PathStrokeType(trackW * kGlowWideMul,
                          juce::PathStrokeType::curved,
                          juce::PathStrokeType::rounded));

        // Medium, moderate-alpha glow
        g.setColour(accent.withAlpha(0.28f));
        g.strokePath(active, juce::PathStrokeType(trackW * kGlowMedMul,
                          juce::PathStrokeType::curved,
                          juce::PathStrokeType::rounded));

        // Sharp, full-alpha core
        g.setColour(accent);
        g.strokePath(active, juce::PathStrokeType(trackW,
                          juce::PathStrokeType::curved,
                          juce::PathStrokeType::rounded));

        // Small accent terminal dot at the value end for readability
        const float dotR = trackW * 0.55f;
        const float dotX = cx + arcRadius * std::sin(valueAngle);
        const float dotY = cy - arcRadius * std::cos(valueAngle);
        g.setColour(accent);
        g.fillEllipse(dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
    }

    // --- Knob body with subtle depth gradient ------------------------------
    const float bodyRadius = radius * (1.0f - kBodyInsetRel);
    const auto bodyRect = juce::Rectangle<float>(
        cx - bodyRadius, cy - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);

    // Radial gradient: top-left slightly lighter → lower-right darker.
    const juce::Point<float> hiPt(cx - bodyRadius * 0.45f,
                                  cy - bodyRadius * 0.45f);
    juce::ColourGradient bodyGrad(
        fgColor_.withMultipliedLightness(1.20f), hiPt.getX(), hiPt.getY(),
        fgColor_.withMultipliedLightness(0.70f), cx + bodyRadius * 0.55f, cy + bodyRadius * 0.55f,
        true);
    g.setGradientFill(bodyGrad);
    g.fillEllipse(bodyRect);

    // Subtle dark bezel / outline
    g.setColour(juce::Colour(0xFF000000).withAlpha(0.55f * baseAlpha));
    g.drawEllipse(bodyRect, 1.0f);

    // Very restrained top highlight (no glossy reflection)
    {
        const float hlR = bodyRadius * 0.55f;
        const auto hlRect = juce::Rectangle<float>(
            cx - hlR, cy - bodyRadius * 0.78f, hlR * 2.0f, bodyRadius * 0.30f);
        g.setColour(juce::Colour(0xFFFFFFFF).withAlpha(0.05f * baseAlpha));
        g.fillEllipse(hlRect);
    }
}

// =============================================================================
void CrossfeedLookAndFeel::drawLinearSlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
    const bool enabled = slider.isEnabled();
    const float alpha = enabled ? 1.0f : 0.45f;

    const auto track = fgColor_.withAlpha(0.85f * alpha);
    const auto fill  = accentColor_.withMultipliedAlpha(alpha);

    if (style == juce::Slider::LinearBarVertical || style == juce::Slider::LinearVertical)
    {
        const float trackW = kLinearTrackThickness;
        const float trackX = bounds.getCentreX() - trackW * 0.5f;

        g.setColour(track);
        g.fillRoundedRectangle(trackX, bounds.getY(), trackW, bounds.getHeight(), trackW * 0.5f);

        const float fillHeight = juce::jlimit(0.0f, bounds.getHeight(),
                                              bounds.getBottom() - sliderPos);
        if (fillHeight > 0.0f)
        {
            g.setColour(fill);
            g.fillRoundedRectangle(trackX, sliderPos, trackW, fillHeight, trackW * 0.5f);
        }

        const float thumb = kLinearThumbSize;
        g.setColour(fill);
        g.fillEllipse(bounds.getCentreX() - thumb * 0.5f,
                      sliderPos - thumb * 0.5f, thumb, thumb);
    }
    else // horizontal (LinearHorizontal / LinearBar)
    {
        const float trackH = kLinearTrackThickness;
        const float trackY = bounds.getCentreY() - trackH * 0.5f;

        g.setColour(track);
        g.fillRoundedRectangle(bounds.getX(), trackY, bounds.getWidth(), trackH, trackH * 0.5f);

        const float fillW = juce::jlimit(0.0f, bounds.getWidth(),
                                         sliderPos - bounds.getX());
        if (fillW > 0.0f)
        {
            g.setColour(fill);
            g.fillRoundedRectangle(bounds.getX(), trackY, fillW, trackH, trackH * 0.5f);
        }

        const float thumb = kLinearThumbSize;
        g.setColour(fill);
        g.fillEllipse(sliderPos - thumb * 0.5f,
                      trackY + trackH * 0.5f - thumb * 0.5f, thumb, thumb);
    }
}

// =============================================================================
void CrossfeedLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& /*backgroundColour*/,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    // Inset the pill slightly so the on-state glow can breathe inside the bounds.
    const auto bounds = button.getLocalBounds().toFloat().reduced(2.0f);
    const float corner = bounds.getHeight() * 0.5f;   // pill shape

    const bool enabled = button.isEnabled();
    const bool isOn    = button.getToggleState();
    const bool down    = shouldDrawButtonAsDown;
    const float alpha  = enabled ? 1.0f : 0.45f;

    const auto accent  = accentColor_.withMultipliedAlpha(alpha);
    const auto surface = fgColor_.withMultipliedAlpha(alpha);

    // Press / hover feedback scales the body gradient (mirrors the knob body).
    float boost = 1.0f;
    if (down)                               boost = 0.85f;
    else if (shouldDrawButtonAsHighlighted) boost = 1.06f;

    // --- On state: restrained three-pass glow, like the rotary active arc ----
    if (isOn)
    {
        g.setColour(accent.withAlpha(0.10f));
        g.fillRoundedRectangle(bounds.expanded(1.5f), corner + 1.5f);

        g.setColour(accent.withAlpha(0.28f));
        g.fillRoundedRectangle(bounds.expanded(0.5f), corner + 0.5f);
    }

    // --- Body with the same subtle depth gradient as the knobs ----------------
    const auto base = isOn ? accent : surface;
    const float w = bounds.getWidth();
    const float h = bounds.getHeight();
    juce::ColourGradient bodyGrad(
        base.withMultipliedLightness(1.20f * boost),
        bounds.getX() + w * 0.30f, bounds.getY() + h * 0.30f,
        base.withMultipliedLightness(0.70f * boost),
        bounds.getX() + w * 0.75f, bounds.getY() + h * 0.75f,
        true);
    g.setGradientFill(bodyGrad);
    g.fillRoundedRectangle(bounds, corner);

    // Subtle dark bezel for crispness against the background
    g.setColour(juce::Colour(0xFF000000).withAlpha(0.45f * alpha));
    g.drawRoundedRectangle(bounds, corner, 1.0f);
}

// =============================================================================
juce::Label* CrossfeedLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = new juce::Label();

    label->setJustificationType(juce::Justification::centred);
    label->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour(juce::Label::outlineColourId,   juce::Colours::transparentBlack);
    label->setColour(juce::Label::textColourId,       textColor_);

    // Font scales with the slider's text-box height for HiDPI consistency.
    const int textBoxH = slider.getTextBoxHeight();
    const float fontSz  = juce::jlimit(9.5f, 15.0f, textBoxH * 0.62f);
    label->setFont(juce::Font(juce::FontOptions(fontSz)));

    label->setMinimumHorizontalScale(1.0f);
    return label;
}
