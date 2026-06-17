#include "LookAndFeel.h"

// =============================================================================
CrossfeedLookAndFeel::CrossfeedLookAndFeel()
    : bgColor_    (0xFF1E1E1E)
    , fgColor_    (0xFF3A3A3A)
    , accentColor_(0xFF4A90D9)
    , textColor_  (0xFFCCCCCC)
{
}

// =============================================================================
void CrossfeedLookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float sliderPosProportional, float /*rotaryStartAngle*/,
    float /*rotaryEndAngle*/, juce::Slider& /*slider*/)
{
    const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();

    // Reserve space at bottom for text box gap
    const auto drawBounds = bounds.withTrimmedBottom(10.0f);
    const float drawDiameter = juce::jmin(drawBounds.getWidth(), drawBounds.getHeight());
    const float drawRadius = drawDiameter * 0.5f;
    const float drawCentreX = drawBounds.getCentreX();
    const float drawCentreY = drawBounds.getCentreY();

    // Background circle
    g.setColour(fgColor_);
    g.fillEllipse(drawCentreX - drawRadius, drawCentreY - drawRadius, drawDiameter, drawDiameter);

    // Filled arc
    const float angle = sliderPosProportional * 2.0f * juce::MathConstants<float>::pi;
    juce::Path arc;
    arc.addCentredArc(drawCentreX, drawCentreY, drawRadius * 0.85f, drawRadius * 0.85f,
                      0.0f, 0.0f, angle, true);
    g.setColour(accentColor_);
    g.strokePath(arc, juce::PathStrokeType(drawRadius * 0.15f));

    // Centre dot
    g.setColour(accentColor_);
    g.fillEllipse(drawCentreX - drawRadius * 0.08f, drawCentreY - drawRadius * 0.08f,
                  drawRadius * 0.16f, drawRadius * 0.16f);
}

// =============================================================================
void CrossfeedLookAndFeel::drawLinearSlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
    juce::Slider::SliderStyle style, juce::Slider& /*slider*/)
{
    if (style == juce::Slider::LinearBarVertical)
    {
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
        const float trackWidth = 4.0f;
        const float trackX = bounds.getCentreX() - trackWidth * 0.5f;

        // Track
        g.setColour(fgColor_);
        g.fillRoundedRectangle(trackX, bounds.getY(), trackWidth, bounds.getHeight(), 2.0f);

        // Filled portion
        const float fillHeight = sliderPos - bounds.getY();
        if (fillHeight > 0.0f)
        {
            g.setColour(accentColor_);
            g.fillRoundedRectangle(trackX, bounds.getBottom() - fillHeight,
                                   trackWidth, fillHeight, 2.0f);
        }

        // Thumb
        const float thumbSize = 14.0f;
        g.setColour(accentColor_);
        g.fillEllipse(trackX - (thumbSize - trackWidth) * 0.5f,
                      sliderPos - thumbSize * 0.5f,
                      thumbSize, thumbSize);
    }
    else
    {
        // Horizontal slider
        const auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat();
        const float trackHeight = 4.0f;
        const float trackY = bounds.getCentreY() - trackHeight * 0.5f;

        g.setColour(fgColor_);
        g.fillRoundedRectangle(bounds.getX(), trackY, bounds.getWidth(), trackHeight, 2.0f);

        g.setColour(accentColor_);
        g.fillRoundedRectangle(bounds.getX(), trackY, sliderPos - bounds.getX(), trackHeight, 2.0f);

        const float thumbSize = 14.0f;
        g.fillEllipse(sliderPos - thumbSize * 0.5f,
                      trackY - (thumbSize - trackHeight) * 0.5f,
                      thumbSize, thumbSize);
    }
}

// =============================================================================
juce::Label* CrossfeedLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = new juce::Label();
    label->setJustificationType(juce::Justification::centred);
    label->setColour(juce::Label::textColourId, textColor_);
    label->setFont(juce::Font(juce::FontOptions(12.0f)));
    label->setMinimumHorizontalScale(1.0f);
    return label;
}
