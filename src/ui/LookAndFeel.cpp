#include "LookAndFeel.h"

// =============================================================================
CrossfeedLookAndFeel::CrossfeedLookAndFeel()
    : bgColor_    (0xFF131517)   // very dark charcoal
    , fgColor_    (0xFF2A2D31)   // soft dark surface
    , accentColor_(0xFF5BC8E7)   // restrained neon cyan
    , textColor_  (0xFFBCC4CC)   // soft muted white
    , fuchsiaColor_(0xFFF45BC8)  // neon fuchsia, paired with the cyan accent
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
// =============================================================================
// Buttons
//
// One shared compact rectangular style for every clickable control: a 1 px
// cyan outline on the plugin background, filled with the accent when selected.
// Deliberately flat — no gradient, glow, bevel or shadow — so the buttons stay
// precise and understated next to the knobs.
//
// States, in order of precedence: disabled, pressed, selected (accent fill),
// hover, normal. Hover and press only shift the fill lightness, so the
// cyan/dark relationship is identical in every state.
// =============================================================================

bool CrossfeedLookAndFeel::isVisuallySelected(const juce::Button& button) noexcept
{
    const bool invert = static_cast<bool>(
        button.getProperties().getWithDefault(kInvertToggleVisualProperty, false));

    return invert ? ! button.getToggleState() : button.getToggleState();
}

void CrossfeedLookAndFeel::drawButtonBackground(
    juce::Graphics& g, juce::Button& button, const juce::Colour& /*backgroundColour*/,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    // Inset by one pixel: a 1 px stroke centred on the path then spans
    // 0.5..1.5 px inside the component, so the outline is never clipped.
    // The full component bounds stay clickable.
    const auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);

    if (bounds.getWidth() <= 1.0f || bounds.getHeight() <= 1.0f)
        return;

    const bool enabled  = button.isEnabled();
    const bool selected = isVisuallySelected(button);
    const bool down     = enabled && shouldDrawButtonAsDown;
    const bool hover    = enabled && shouldDrawButtonAsHighlighted && ! down;

    // Disabled: the whole control is drawn at reduced opacity.
    const float alpha = enabled ? 1.0f : 0.45f;

    const auto accent = accentColor_.withMultipliedAlpha(alpha);
    const auto bg     = bgColor_.withMultipliedAlpha(alpha);

    // --- Flat fill: background normally, accent when selected ---------------
    auto fill = selected ? accent : bg;

    // Hover lifts the fill, press settles it just below hover. Lightness only:
    // the fill never stops being either the background or the accent.
    if (enabled)
    {
        if (down)       fill = fill.withMultipliedLightness(selected ? 0.90f : 1.15f);
        else if (hover) fill = fill.withMultipliedLightness(selected ? 1.06f : 1.35f);
    }

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, kButtonCornerRadius);

    // --- 1 px cyan outline: same weight, inset and radius in both states ----
    g.setColour(accent);
    g.drawRoundedRectangle(bounds, kButtonCornerRadius, 1.0f);

    // --- Keyboard focus: drawn inside, so it can never be clipped -----------
    // Uses the text colour of the current state, which is always the opposite
    // of the fill: accent on the dark button, background on the accent one.
    if (enabled && button.hasKeyboardFocus(true))
    {
        g.setColour(selected ? bgColor_ : accentColor_);
        g.drawRoundedRectangle(bounds.reduced(2.0f), kButtonCornerRadius, 1.0f);
    }
}

void CrossfeedLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                          bool /*shouldDrawButtonAsHighlighted*/,
                                          bool /*shouldDrawButtonAsDown*/)
{
    g.setFont(getTextButtonFont(button, button.getHeight()));

    const bool enabled  = button.isEnabled();
    const bool selected = isVisuallySelected(button);

    // The label always takes the opposite role to the fill: accent on the dark
    // button, plugin background on the accent-filled one.
    auto colour = selected ? bgColor_ : accentColor_;
    if (! enabled)
        colour = colour.withMultipliedAlpha(0.45f);

    g.setColour(colour);

    // Fixed horizontal padding: the label never shifts between states, and it
    // matches the previous pill layout, so nothing moves on screen.
    const int yIndent   = juce::jmin(3, button.proportionOfHeight(0.3f));
    const int textWidth = button.getWidth() - kButtonTextPadding * 2;

    if (textWidth > 0)
        g.drawFittedText(button.getButtonText(),
                         kButtonTextPadding, yIndent, textWidth,
                         button.getHeight() - yIndent * 2,
                         juce::Justification::centred, 1, 0.9f);
}

juce::Font CrossfeedLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight)
{
    // 24 px buttons get 12 px text; clamped so the label never overflows the
    // 24 px button and never becomes illegible at the minimum window size.
    return juce::Font(juce::FontOptions(juce::jlimit(11.5f, 13.5f, buttonHeight * 0.50f)));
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
