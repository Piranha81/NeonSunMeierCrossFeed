#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "BinaryData.h"

#include <cmath>

namespace
{
    // Rotary range ≈ 270° (from 225° to 315° going clockwise). Used by all
    // rotary sliders; the LookAndFeel honours the actual angles passed by JUCE.
    constexpr float kRotaryStartAngle = 1.25f * juce::MathConstants<float>::pi;
    constexpr float kRotaryEndAngle   = 2.75f * juce::MathConstants<float>::pi;

    // ---- Title block ------------------------------------------------------
    constexpr int   kTitleBlockHeight   = 52;   // same height the header always reserved
    constexpr float kTitleBlockRadius   = 24.0f;
    constexpr int   kTitleBlockPadX     = 8;
    constexpr int   kTitleBlockPadY     = 4;
    constexpr int   kTitleLogoSize      = 34;
    constexpr int   kTitleLogoGap       = 6;
    constexpr int   kTitleRightPadding  = 9;    // px after the rendered wordmark
    constexpr float kTitleFontSize      = 21.6f;
    constexpr float kSubtitleFontSize   = 12.6f;

    // ---- Layout -----------------------------------------------------------
    constexpr int kOuterMarginX       = 12;  // editor margin, unchanged
    constexpr int kOuterMarginY       = 10;
    constexpr int kTitleToControlsGap = 16;  // vertical padding under the block
    constexpr int kAdvancedButtonW    = 75;
    constexpr int kAdvancedButtonH    = 24;
    constexpr int kTitleToButtonGap   = 8;
    constexpr int kBypassButtonW      = 82;  // fits "Bypassed" at 12 px
    constexpr int kBypassButtonH      = 24;
    constexpr int kBypassTopGap       = 12;  // gap between knobs and the button
    constexpr int kBypassBottomInset  = 12;  // button sits above the bottom margin

    // ---- Depth-knob aura ---------------------------------------------------
    constexpr int    kAuraRefreshHz        = 30;    // UI sampling rate
    constexpr int    kAuraSliderTextHeight = 20;    // matches setTextBoxStyle()
    constexpr int    kAuraTextBoxWidth     = 60;    // matches setTextBoxStyle()
    constexpr int    kAuraEdgeMargin       = 6;     // keep tips off the editor edges
    constexpr int    kAuraObstacleMargin   = 6;     // stop tips short of controls
    constexpr int    kAuraStaleTicks       = 15;    // 0.5 s at 30 Hz
    constexpr double kAuraMaxStepSeconds   = 0.10;  // clamp abnormal frame gaps

    // Activity mapping. level = sqrt(clamp(raw * gain)) keeps quiet material
    // visible; extent, density, brightness and dash length are all linear in
    // `level`, so the whole effect grows and recedes monotonically with the
    // real crossfeed signal.
    constexpr float kAuraDisplayGain    = 3.0f;
    constexpr float kAuraVisibleFloor   = 0.005f;
    constexpr float kAuraExtentMin      = 0.45f;  // travel region at the floor
    constexpr float kAuraAlphaMin       = 0.38f;
    constexpr float kAuraAlphaMax       = 0.90f;
    constexpr float kAuraSpeedScaleMin  = 0.80f;
    constexpr float kAuraSpeedScaleMax  = 1.30f;
    constexpr float kAuraThresholdMax   = 0.45f;  // spread of per-streak gates
    constexpr float kAuraDensityRamp    = 0.06f;  // gate width, avoids popping

    // ---- Streak field (built once per geometry change) ---------------------
    constexpr juce::uint32 kAuraSeed    = 0x9E3779B9u;  // fixed composition
    constexpr float kAuraAngleJitter    = 0.45f;  // fraction of one angular slot
    constexpr float kAuraInnerRel       = 0.90f;  // path start / knob radius
    constexpr float kAuraInnerSpread    = 0.22f;  // per-streak start offset / path
    constexpr float kAuraReachRel       = 2.00f;  // max travel / knob radius
    constexpr float kAuraSpeedMin       = 60.0f;  // px per second
    constexpr float kAuraSpeedMax       = 120.0f;
    constexpr float kAuraDashFracMin    = 0.35f;  // dash length / travelled distance
    constexpr float kAuraDashFracMax    = 0.62f;
    constexpr float kAuraFuchsiaChance  = 0.25f;  // ~25 % fuchsia, 75 % cyan
    constexpr float kAuraFadeInPx       = 10.0f;  // emergence ramp
    constexpr float kAuraFadeOutPx      = 14.0f;  // fade before the travel limit
    constexpr float kAuraHaloWidth      = 3.4f;
    constexpr float kAuraCoreWidth      = 1.15f;
    constexpr float kAuraHaloRatio      = 0.24f;
} // namespace

// =============================================================================
// CrossfeedAura
// =============================================================================

CrossfeedAura::CrossfeedAura(const CrossfeedAudioProcessor& processor,
                             juce::Colour accent, juce::Colour fuchsia)
    : processor_(processor)
    , accent_(accent)
    , fuchsia_(fuchsia)
{
    // Purely decorative: never take the mouse away from the controls.
    setInterceptsMouseClicks(false, false);
    setOpaque(false);
}

CrossfeedAura::~CrossfeedAura()
{
    stopTimer();
}

namespace
{
    // Distance along the ray where it first enters `r`, or -1 when it misses.
    float rayEntryDistance(const juce::Point<float>& origin, float dx, float dy,
                           const juce::Rectangle<float>& r) noexcept
    {
        float tMin = 0.0f, tMax = 1.0e9f;

        if (std::abs(dx) < 1.0e-6f)
        {
            if (origin.x < r.getX() || origin.x > r.getRight())
                return -1.0f;
        }
        else
        {
            const float t1 = (r.getX()     - origin.x) / dx;
            const float t2 = (r.getRight() - origin.x) / dx;
            tMin = juce::jmax(tMin, juce::jmin(t1, t2));
            tMax = juce::jmin(tMax, juce::jmax(t1, t2));
        }

        if (std::abs(dy) < 1.0e-6f)
        {
            if (origin.y < r.getY() || origin.y > r.getBottom())
                return -1.0f;
        }
        else
        {
            const float t1 = (r.getY()      - origin.y) / dy;
            const float t2 = (r.getBottom() - origin.y) / dy;
            tMin = juce::jmax(tMin, juce::jmin(t1, t2));
            tMax = juce::jmin(tMax, juce::jmax(t1, t2));
        }

        return (tMax >= tMin && tMin > 0.0f) ? tMin : -1.0f;
    }

    float smoothstep(float edge0, float edge1, float x) noexcept
    {
        const float t = juce::jlimit(0.0f, 1.0f, (x - edge0) / (edge1 - edge0));
        return t * t * (3.0f - 2.0f * t);
    }
} // namespace

void CrossfeedAura::visibilityChanged()
{
    if (isVisible())
    {
        // Restart the clock so returning from Advanced never replays the
        // elapsed time as one large jump.
        lastTimeMs_ = juce::Time::getMillisecondCounterHiRes();
        level_      = 0.0f;
        wasActive_  = false;
        startTimerHz(kAuraRefreshHz);
    }
    else
    {
        // Leaving the base view: stop sampling and drop the streaks immediately.
        stopTimer();
        level_      = 0.0f;
        wasActive_  = false;
        staleTicks_ = 0;
    }
}

void CrossfeedAura::setGeometry(const Geometry& geometry)
{
    origin_        = geometry.origin;
    knobRadius_    = geometry.knobRadius;
    obstacleCount_ = juce::jlimit(0, static_cast<int>(obstacles_.size()),
                                  geometry.obstacleCount);

    for (int i = 0; i < obstacleCount_; ++i)
        obstacles_[static_cast<std::size_t>(i)] =
            geometry.obstacles[static_cast<std::size_t>(i)];

    rebuildStreaks();
}

void CrossfeedAura::timerCallback()
{
    const double nowMs = juce::Time::getMillisecondCounterHiRes();
    const double dt = juce::jlimit(0.0, kAuraMaxStepSeconds,
                                   (nowMs - lastTimeMs_) / 1000.0);
    lastTimeMs_ = nowMs;

    const auto serial = processor_.getCrossfeedActivitySerial();

    if (serial == lastSerial_)
    {
        // The audio thread has not published a block (host idle or transport
        // stopped). Settle to rest instead of freezing the streaks.
        if (++staleTicks_ > kAuraStaleTicks)
            level_ = 0.0f;
    }
    else
    {
        lastSerial_ = serial;
        staleTicks_ = 0;

        // Square-root display curve: quiet material still reads, loud material
        // approaches full extent without saturating immediately.
        const float level = std::sqrt(juce::jlimit(
            0.0f, 1.0f, processor_.getCrossfeedActivity() * kAuraDisplayGain));

        level_ = (level < kAuraVisibleFloor) ? 0.0f : level;
    }

    if (level_ > 0.0f)
    {
        advance(dt);
        wasActive_ = true;
        repaint();              // constant activity still moves, so always repaint
    }
    else if (wasActive_)
    {
        wasActive_ = false;
        repaint();              // erase the last frame
    }
}

void CrossfeedAura::advance(double seconds)
{
    const float speedScale = kAuraSpeedScaleMin
                           + (kAuraSpeedScaleMax - kAuraSpeedScaleMin) * level_;

    for (int i = 0; i < kStreakCount; ++i)
    {
        auto& streak = streaks_[static_cast<std::size_t>(i)];
        if (! streak.active)
            continue;

        const float pathLength = streak.travel - streak.inner;
        if (pathLength <= 0.0f)
            continue;

        streak.phase += static_cast<float>(seconds) * streak.speed * speedScale / pathLength;
        streak.phase -= std::floor(streak.phase);   // wrap into [0, 1)
    }
}

void CrossfeedAura::rebuildStreaks()
{
    streakCount_ = 0;

    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());

    if (w <= 0.0f || h <= 0.0f || knobRadius_ <= 4.0f)
        return;

    const float ox        = origin_.x;
    const float oy        = origin_.y;
    const float innerBase = knobRadius_ * kAuraInnerRel;
    const float maxReach  = knobRadius_ * kAuraReachRel;

    // Fixed seed: the field depends only on the geometry, never on when or how
    // often the component is laid out.
    juce::uint32 rng = kAuraSeed;

    const auto next = [&rng]() noexcept
    {
        rng = rng * 1664525u + 1013904223u;
        return static_cast<float>(rng >> 8) * (1.0f / 16777216.0f);
    };

    const float slot = juce::MathConstants<float>::twoPi
                     / static_cast<float>(kStreakCount);

    for (int i = 0; i < kStreakCount; ++i)
    {
        const float angle = slot * static_cast<float>(i)
                          + (next() - 0.5f) * slot * kAuraAngleJitter;

        const float dx = std::cos(angle);
        const float dy = std::sin(angle);

        // Travel limit: the editor margins first, then the first protected
        // control the ray reaches. The margins keep bright tips off both.
        float travel = maxReach;

        if (dx >  1.0e-4f) travel = juce::jmin(travel, (w - kAuraEdgeMargin - ox) / dx);
        if (dx < -1.0e-4f) travel = juce::jmin(travel, (kAuraEdgeMargin - ox) / dx);
        if (dy >  1.0e-4f) travel = juce::jmin(travel, (h - kAuraEdgeMargin - oy) / dy);
        if (dy < -1.0e-4f) travel = juce::jmin(travel, (kAuraEdgeMargin - oy) / dy);

        for (int o = 0; o < obstacleCount_; ++o)
        {
            const auto& obstacle = obstacles_[static_cast<std::size_t>(o)];

            if (obstacle.isEmpty())
                continue;

            const float hit = rayEntryDistance(origin_, dx, dy, obstacle);

            if (hit > 0.0f)
                travel = juce::jmin(travel, hit - static_cast<float>(kAuraObstacleMargin));
        }

        auto& streak = streaks_[static_cast<std::size_t>(i)];

        // Paths shorter than a dash would only render a stationary dot.
        const float span = travel - innerBase;
        streak.active = span > 6.0f;
        if (! streak.active)
            continue;

        streak.dirX      = dx;
        streak.dirY      = dy;
        // Staggered start radius: the inner edge of the field is a fuzzy band
        // rather than a perfect ring at the knob rim.
        streak.inner     = innerBase + kAuraInnerSpread * span * next();
        streak.travel    = travel;
        streak.speed     = kAuraSpeedMin + (kAuraSpeedMax - kAuraSpeedMin) * next();
        streak.dash      = kAuraDashFracMin
                         + (kAuraDashFracMax - kAuraDashFracMin) * next();
        streak.threshold = kAuraThresholdMax * next();
        streak.phase     = static_cast<float>(i) / static_cast<float>(kStreakCount)
                         + (next() - 0.5f) * (0.8f / static_cast<float>(kStreakCount));
        streak.phase    -= std::floor(streak.phase);
        streak.fuchsia   = next() < kAuraFuchsiaChance;

        ++streakCount_;
    }
}

void CrossfeedAura::paint(juce::Graphics& g)
{
    if (level_ <= 0.0f || streakCount_ == 0)
        return;

    for (auto& path : streakPaths_)
        path.clear();

    // Activity controls how far the streaks may travel, how many of them are
    // alive and how bright they are. Time only advances `phase`, so the field
    // keeps moving while the level is steady.
    const float extent     = kAuraExtentMin + (1.0f - kAuraExtentMin) * level_;
    const float alphaScale = kAuraAlphaMin + (kAuraAlphaMax - kAuraAlphaMin) * level_;

    for (int i = 0; i < kStreakCount; ++i)
    {
        const auto& streak = streaks_[static_cast<std::size_t>(i)];
        if (! streak.active)
            continue;

        // Density: each streak has its own gate, ramped in over a small window
        // so the count grows smoothly instead of popping.
        const float activation = smoothstep(streak.threshold,
                                            streak.threshold + kAuraDensityRamp,
                                            level_);
        if (activation <= 0.0f)
            continue;

        const float pathLength = streak.travel - streak.inner;
        const float visibleLen = pathLength * extent;
        const float position   = pathLength * streak.phase;

        // Still beyond the travel limit the current activity allows: it will
        // reappear at its start radius once it wraps.
        if (position >= visibleLen || visibleLen <= 1.0f)
            continue;

        const float head = streak.inner + position;
        const float dash = juce::jmax(3.0f, position * streak.dash);
        const float tail = juce::jmax(streak.inner, head - dash);

        if (head <= tail)
            continue;

        // Soft emergence behind the knob (the dash is extruded outward), soft
        // disappearance before the limit. Both ramps shrink with the travel
        // region so short regions still fade instead of turning into a hard
        // edged band.
        const float fadeInLen  = juce::jmin(kAuraFadeInPx,  visibleLen * 0.5f);
        const float fadeOutLen = juce::jmin(kAuraFadeOutPx, visibleLen * 0.5f);

        const float fadeIn  = smoothstep(streak.inner, streak.inner + fadeInLen, head);
        const float fadeOut = 1.0f - smoothstep(visibleLen - fadeOutLen,
                                                visibleLen, position);
        const float alpha   = activation * fadeIn * fadeOut * alphaScale;

        // Alpha is bucketed so the whole frame can be stroked a bounded number
        // of times; eight steps are finer than one frame of motion.
        const int step = juce::jlimit(0, kAlphaSteps - 1,
                                      static_cast<int>(alpha * static_cast<float>(kAlphaSteps)));

        if (step == 0)
            continue;

        auto& path = streakPaths_[static_cast<std::size_t>(
            pathIndex(streak.fuchsia ? 1 : 0, step))];

        path.startNewSubPath(origin_.x + streak.dirX * tail,
                             origin_.y + streak.dirY * tail);
        path.lineTo(origin_.x + streak.dirX * head,
                    origin_.y + streak.dirY * head);
    }

    const juce::PathStrokeType haloStroke(kAuraHaloWidth,
                                          juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded);
    const juce::PathStrokeType coreStroke(kAuraCoreWidth,
                                          juce::PathStrokeType::curved,
                                          juce::PathStrokeType::rounded);

    for (int colour = 0; colour < kColourSteps; ++colour)
    {
        const auto base = (colour == 0) ? accent_ : fuchsia_;

        for (int step = 1; step < kAlphaSteps; ++step)
        {
            const auto& path = streakPaths_[static_cast<std::size_t>(
                pathIndex(colour, step))];

            if (path.isEmpty())
                continue;

            // Bucket midpoint: no streak is drawn fully opaque, and the fade
            // never lands on a hard 0/1 boundary.
            const float alpha = (static_cast<float>(step) + 0.5f)
                              / static_cast<float>(kAlphaSteps);

            g.setColour(base.withAlpha(alpha * kAuraHaloRatio));
            g.strokePath(path, haloStroke);

            g.setColour(base.withAlpha(alpha));
            g.strokePath(path, coreStroke);
        }
    }
}

// =============================================================================
// CrossfeedBypassButton
// =============================================================================

CrossfeedBypassButton::CrossfeedBypassButton()
{
    // `bypass` is true when processing is OFF, so tell the LookAndFeel to paint
    // the accent "selected" style for the *untoggled* state. The button then
    // lights up when the crossfeed is actually running.
    getProperties().set(CrossfeedLookAndFeel::kInvertToggleVisualProperty, true);

    setButtonText(processingLabel());
}

void CrossfeedBypassButton::buttonStateChanged()
{
    setButtonText(processingLabel());
}

juce::String CrossfeedBypassButton::processingLabel() const
{
    return getToggleState() ? "Bypassed" : "Active";
}

// =============================================================================
// CrossfeedTitleBlock
// =============================================================================

CrossfeedTitleBlock::CrossfeedTitleBlock(const CrossfeedLookAndFeel& lookAndFeel)
    : panelColour_   (lookAndFeel.getPanelColor())
    , borderColour_  (lookAndFeel.getHairlineColor())
    , subtitleColour_(lookAndFeel.getSubtitleColor())
{
    setOpaque(false);
    setInterceptsMouseClicks(false, false);

    logo_ = juce::Drawable::createFromImageData(BinaryData::NS_logo_svg,
                                                BinaryData::NS_logo_svgSize);
}

int CrossfeedTitleBlock::getPreferredWidth() const
{
    const auto boldFont  = juce::Font(juce::FontOptions(kTitleFontSize, juce::Font::bold));
    const auto plainFont = juce::Font(juce::FontOptions(kTitleFontSize, juce::Font::plain));
    const auto subFont   = juce::Font(juce::FontOptions(kSubtitleFontSize, juce::Font::plain));

    const auto wordmark = std::ceil(juce::GlyphArrangement::getStringWidth(boldFont, "NEON"))
                        + std::ceil(juce::GlyphArrangement::getStringWidth(plainFont, "SUN"));
    const auto subtitle = std::ceil(juce::GlyphArrangement::getStringWidth(subFont, "Meier Crossfeed"));

    return kTitleBlockPadX + kTitleLogoSize + kTitleLogoGap
         + static_cast<int>(juce::jmax(wordmark, subtitle))
         + kTitleRightPadding;
}

void CrossfeedTitleBlock::paint(juce::Graphics& g)
{
    // Intruding panel: flush top+left, only the bottom-right corner rounded.
    // This is the one geometric idea borrowed from the Accent header.
    auto bounds = getLocalBounds().toFloat();

    juce::Path panel;
    panel.addRoundedRectangle(bounds.getX(), bounds.getY(),
                              bounds.getWidth(), bounds.getHeight(),
                              kTitleBlockRadius, kTitleBlockRadius,
                              false, false, false, true);
    g.setColour(panelColour_);
    g.fillPath(panel);
    g.setColour(borderColour_);
    g.strokePath(panel, juce::PathStrokeType(1.0f));

    // The panel is sized to the wordmark plus a small right padding, so the
    // content area trims asymmetrically: padX on the left, the tight padding
    // on the right. Text and logo positions are unchanged.
    auto area = getLocalBounds().reduced(0, kTitleBlockPadY)
                     .withTrimmedLeft(kTitleBlockPadX)
                     .withTrimmedRight(kTitleRightPadding);

    if (logo_ != nullptr)
    {
        auto logoRect = area.removeFromLeft(kTitleLogoSize)
                            .withSizeKeepingCentre(kTitleLogoSize, kTitleLogoSize);
        logo_->drawWithin(g, logoRect.toFloat(),
                          juce::RectanglePlacement::centred, 1.0f);
    }
    area.removeFromLeft(kTitleLogoGap);

    // Fit the wordmark to the available width so the block can never clip it,
    // at any window width down to the minimum resize limit.
    auto boldFont  = juce::Font(juce::FontOptions(kTitleFontSize, juce::Font::bold));
    auto plainFont = juce::Font(juce::FontOptions(kTitleFontSize, juce::Font::plain));

    const auto neonWidth = std::ceil(juce::GlyphArrangement::getStringWidth(boldFont, "NEON"));
    const auto sunWidth  = std::ceil(juce::GlyphArrangement::getStringWidth(plainFont, "SUN"));

    if (neonWidth + sunWidth > static_cast<float>(area.getWidth())
        && neonWidth + sunWidth > 0.0f)
    {
        const auto scale = static_cast<float>(area.getWidth())
                         / static_cast<float>(neonWidth + sunWidth);

        boldFont  = juce::Font(juce::FontOptions(kTitleFontSize * scale, juce::Font::bold));
        plainFont = juce::Font(juce::FontOptions(kTitleFontSize * scale, juce::Font::plain));
    }

    // Row 1: brand lockup. Row 2: product name. Both share the same left edge,
    // just right of the logo.
    auto row1 = area.removeFromTop(area.getHeight() * 3 / 5);
    auto row2 = area;

    g.setColour(juce::Colours::white);

    g.setFont(boldFont);
    g.drawText("NEON",
               row1.removeFromLeft(static_cast<int>(
                   std::ceil(juce::GlyphArrangement::getStringWidth(boldFont, "NEON")))),
               juce::Justification::centredLeft);

    g.setFont(plainFont);
    g.drawText("SUN", row1, juce::Justification::centredLeft);

    g.setColour(subtitleColour_);
    g.setFont(juce::Font(juce::FontOptions(kSubtitleFontSize, juce::Font::plain)));
    g.drawText("Meier Crossfeed", row2, juce::Justification::centredLeft);
}

CrossfeedAudioProcessorEditor::CrossfeedAudioProcessorEditor(
    CrossfeedAudioProcessor& processor)
    : AudioProcessorEditor(&processor)
    , processor_(processor)
{
    setLookAndFeel(&lookAndFeel_);

    // Created first, so the streaks travel behind every control.
    aura_ = std::make_unique<CrossfeedAura>(processor_,
                                            lookAndFeel_.getAccentColor(),
                                            lookAndFeel_.getFuchsiaColor());
    addAndMakeVisible(*aura_);

    titleBlock_ = std::make_unique<CrossfeedTitleBlock>(lookAndFeel_);
    addAndMakeVisible(*titleBlock_);

    createMainPanel();
    createAdvancedPanel();

    addAndMakeVisible(bypassButton_);

    toggleAdvancedButton_.setButtonText("Advanced");
    toggleAdvancedButton_.setClickingTogglesState(true);
    toggleAdvancedButton_.onClick = [this] { toggleAdvanced(); };
    addAndMakeVisible(toggleAdvancedButton_);

    setSize(280, 340);
    setResizable(true, true);
    setResizeLimits(275, 300, 600, 600);
}

CrossfeedAudioProcessorEditor::~CrossfeedAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void CrossfeedAudioProcessorEditor::createMainPanel()
{
    mainPanel_ = std::make_unique<juce::Component>();
    mainPanel_->setVisible(true);

    depthSlider_.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    depthSlider_.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    depthSlider_.setNumDecimalPlacesToDisplay(0);
    depthSlider_.setRotaryParameters(kRotaryStartAngle, kRotaryEndAngle, true);
    mainPanel_->addAndMakeVisible(depthSlider_);

    depthAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "depth", depthSlider_);

    // Label and colours come from CrossfeedBypassButton + CrossfeedLookAndFeel,
    // which map the `bypass` flag to the state of the audio. The attachment
    // itself is unchanged: it still reads and writes the same parameter.
    bypassButton_.setClickingTogglesState(true);
    bypassAttachment_ = std::make_unique<ButtonAttachment>(
        processor_.getAPVTS(), "bypass", bypassButton_);

    addChildComponent(mainPanel_.get());
}

void CrossfeedAudioProcessorEditor::createAdvancedPanel()
{
    advancedPanel_ = std::make_unique<juce::Component>();
    advancedPanel_->setVisible(false);

    auto makeSlider = [&](juce::Slider& slider, juce::Label& label,
                          const juce::String& text)
    {
        slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
        slider.setRotaryParameters(kRotaryStartAngle, kRotaryEndAngle, true);
        advancedPanel_->addAndMakeVisible(slider);

        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(juce::Font(juce::FontOptions(12.0f)));
        advancedPanel_->addAndMakeVisible(label);
    };

    makeSlider(bassCompSlider_, bassCompLabel_, "Bass Comp");
    bassCompAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "bassCompensationDb", bassCompSlider_);

    makeSlider(gainTrimSlider_, gainTrimLabel_, "Trim");
    gainTrimAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "crossfeedGainDb", gainTrimSlider_);

    makeSlider(midFreqSlider_, midFreqLabel_, "Mid Freq");
    midFreqAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "midFrequencyHz", midFreqSlider_);

    makeSlider(highFreqSlider_, highFreqLabel_, "High Freq");
    highFreqAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "highFrequencyHz", highFreqSlider_);

    addChildComponent(advancedPanel_.get());
}

void CrossfeedAudioProcessorEditor::toggleAdvanced()
{
    showAdvanced_ = !showAdvanced_;
    mainPanel_->setVisible(!showAdvanced_);
    advancedPanel_->setVisible(showAdvanced_);
    aura_->setVisible(!showAdvanced_);   // aura belongs to the depth knob only
    toggleAdvancedButton_.setToggleState(showAdvanced_, juce::sendNotification);
    resized();
}

void CrossfeedAudioProcessorEditor::resized()
{
    // ── Title block ──────────────────────────────────────────────────────
    // Flush to the window's top-left corner. The panel hugs the rendered
    // wordmark; it only narrows further if the Advanced button would collide.
    const int titleWidth = juce::jmin(titleBlock_->getPreferredWidth(),
                                      getWidth() - kOuterMarginX
                                          - kAdvancedButtonW
                                          - kTitleToButtonGap);
    titleBlock_->setBounds(0, 0, titleWidth, kTitleBlockHeight);

    toggleAdvancedButton_.setBounds(
        juce::Rectangle<int>(getWidth() - kOuterMarginX - kAdvancedButtonW,
                             (kTitleBlockHeight - kAdvancedButtonH) / 2,
                             kAdvancedButtonW, kAdvancedButtonH));

    // ── Controls area ────────────────────────────────────────────────────
    // Starts below the title block, separated by a fixed vertical padding.
    // The same padding is used in both modes, so toggling Advanced never
    // moves the title block, the Advanced button or the bypass button.
    auto area = getLocalBounds().reduced(kOuterMarginX, kOuterMarginY);
    area.setTop(kTitleBlockHeight + kTitleToControlsGap);

    mainPanel_->setBounds(getLocalBounds());
    advancedPanel_->setBounds(getLocalBounds());

    // ── Bypass button: identical rect in base and Advanced mode ──────────
    auto buttonRow = area.removeFromBottom(kBypassButtonH
                                           + kBypassTopGap
                                           + kBypassBottomInset);
    buttonRow.removeFromTop(kBypassTopGap);
    bypassButton_.setBounds(buttonRow.removeFromTop(kBypassButtonH)
                                    .withSizeKeepingCentre(kBypassButtonW,
                                                           kBypassButtonH));

    if (showAdvanced_)
    {
        auto gridArea = area.reduced(4, 0);

        if (gridArea.getHeight() > 0)
        {
            const int cellW = gridArea.getWidth() / 2;
            const int cellH = gridArea.getHeight() / 2;

            auto setCell = [](juce::Rectangle<int> cell, juce::Label& label,
                              juce::Slider& slider)
            {
                cell.reduce(6, 2);
                label.setBounds(cell.removeFromTop(14));
                cell.removeFromTop(5);
                slider.setBounds(cell);
            };

            auto row0 = gridArea.removeFromTop(cellH);
            auto row1 = gridArea;

            setCell(row0.removeFromLeft(cellW), bassCompLabel_, bassCompSlider_);
            setCell(row0,                        gainTrimLabel_, gainTrimSlider_);
            setCell(row1.removeFromLeft(cellW), midFreqLabel_,  midFreqSlider_);
            setCell(row1,                        highFreqLabel_, highFreqSlider_);
        }
    }
    else
    {
        // Square knob centred in the remaining area; the 20 px at the bottom
        // is the slider's text box, so the circle never touches the button.
        // The 242 px cap preserves the previous behaviour at large sizes.
        const int knobSize = juce::jmin(242,
                                        area.getWidth() - 12,
                                        area.getHeight() - 20);

        if (knobSize > 0)
        {
            depthSlider_.setBounds(area.withSizeKeepingCentre(knobSize, knobSize + 20)
                                       .reduced(6, 0));
        }
    }

    // ── Aura geometry ────────────────────────────────────────────────────
    // The visualiser spans the whole editor; its travel limits are derived
    // from the real control bounds, so no streak can reach a label or button.
    aura_->setBounds(getLocalBounds());

    if (! showAdvanced_ && depthSlider_.getWidth() > 0)
    {
        const auto slider   = getLocalArea(&depthSlider_, depthSlider_.getLocalBounds());
        const auto rotary   = slider.withTrimmedBottom(kAuraSliderTextHeight);
        const int  diameter = juce::jmin(rotary.getWidth(), rotary.getHeight());

        CrossfeedAura::Geometry geometry;
        geometry.origin     = rotary.getCentre().toFloat();
        geometry.knobRadius = static_cast<float>(diameter) * 0.5f;
        geometry.obstacles  = {
            titleBlock_->getBounds().toFloat(),
            toggleAdvancedButton_.getBounds().toFloat(),
            bypassButton_.getBounds().toFloat(),
            juce::Rectangle<int>(slider.getCentreX() - kAuraTextBoxWidth / 2,
                                 slider.getBottom() - kAuraSliderTextHeight,
                                 kAuraTextBoxWidth,
                                 kAuraSliderTextHeight).toFloat()
        };
        geometry.obstacleCount = 4;
        aura_->setGeometry(geometry);
    }
}

void CrossfeedAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(lookAndFeel_.getBgColor());

    // The title block paints itself; nothing else is drawn at the top.

#ifdef CROSSFEED_DEBUG_OVERLAY
    DebugOverlay::paintOverlay(g, *this, mousePos_);
#endif
}

#ifdef CROSSFEED_DEBUG_OVERLAY
void CrossfeedAudioProcessorEditor::mouseMove(const juce::MouseEvent& e)
{
    mousePos_ = e.position;
    repaint();
}
#endif
