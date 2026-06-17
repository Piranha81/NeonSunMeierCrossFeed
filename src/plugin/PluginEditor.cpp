#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "BinaryData.h"

#include <cmath>

CrossfeedAudioProcessorEditor::CrossfeedAudioProcessorEditor(
    CrossfeedAudioProcessor& processor)
    : AudioProcessorEditor(&processor)
    , processor_(processor)
{
    setLookAndFeel(&lookAndFeel_);

    logo_ = juce::ImageCache::getFromMemory(BinaryData::Logo_png,
                                            BinaryData::Logo_pngSize);

    createMainPanel();
    createAdvancedPanel();

    addAndMakeVisible(bypassButton_);

    toggleAdvancedButton_.setButtonText("Advanced");
    toggleAdvancedButton_.setClickingTogglesState(true);
    toggleAdvancedButton_.setColour(juce::TextButton::buttonColourId,
                                    juce::Colour(0xFF555555));
    toggleAdvancedButton_.setColour(juce::TextButton::buttonOnColourId,
                                    juce::Colour(0xFF4A90D9));
    toggleAdvancedButton_.setColour(juce::TextButton::textColourOffId,
                                    juce::Colour(0xFF888888));
    toggleAdvancedButton_.setColour(juce::TextButton::textColourOnId,
                                    juce::Colours::white);
    toggleAdvancedButton_.onClick = [this] { toggleAdvanced(); };
    addAndMakeVisible(toggleAdvancedButton_);

    setSize(320, 340);
    setResizable(true, true);
    setResizeLimits(280, 300, 600, 600);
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
    mainPanel_->addAndMakeVisible(depthSlider_);

    depthAttachment_ = std::make_unique<SliderAttachment>(
        processor_.getAPVTS(), "depth", depthSlider_);

    bypassButton_.setButtonText("On");
    bypassButton_.setClickingTogglesState(true);
    bypassButton_.setColour(juce::TextButton::buttonColourId,
                            juce::Colour(0xFF4A90D9));
    bypassButton_.setColour(juce::TextButton::buttonOnColourId,
                            juce::Colour(0xFF555555));
    bypassButton_.setColour(juce::TextButton::textColourOffId,
                            juce::Colours::white);
    bypassButton_.setColour(juce::TextButton::textColourOnId,
                            juce::Colour(0xFF888888));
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
    toggleAdvancedButton_.setToggleState(showAdvanced_, juce::sendNotification);
    resized();
}

void CrossfeedAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(12, 10);
    auto headerArea = area.removeFromTop(52);

    headerArea.removeFromLeft(210);
    toggleAdvancedButton_.setBounds(
        headerArea.removeFromRight(80).withSizeKeepingCentre(80, 22));

    mainPanel_->setBounds(getLocalBounds());
    advancedPanel_->setBounds(getLocalBounds());

    if (showAdvanced_)
    {
        auto gridArea = area.reduced(6);
        const int cellW = gridArea.getWidth() / 2;
        const int cellH = gridArea.getHeight() / 2;

        auto setCell = [](juce::Rectangle<int> cell, juce::Label& label,
                          juce::Slider& slider)
        {
            cell.reduce(6, 6);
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

        // On button always visible at top right (below toggle)
        auto topRight = getLocalBounds().reduced(12, 10).removeFromTop(52);
        topRight.removeFromLeft(210);
        topRight.removeFromRight(80);
        bypassButton_.setBounds(
            topRight.removeFromTop(24).withSizeKeepingCentre(70, 24));
    }
    else
    {
        const int maxKnob = juce::jmin(area.getWidth(), area.getHeight()) - 20;
        int knobSize = juce::jmin(
            static_cast<int>(juce::jlimit(100, 220, maxKnob) * 1.2f),
            maxKnob);
        auto mainArea = area.withSizeKeepingCentre(knobSize, knobSize + 40);

        depthSlider_.setBounds(mainArea.removeFromTop(knobSize).reduced(6));
        bypassButton_.setBounds(mainArea.removeFromTop(32)
                                .withSizeKeepingCentre(70, 24));
    }
}

void CrossfeedAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(lookAndFeel_.getBgColor());

    auto headerArea = getLocalBounds().reduced(12, 10).removeFromTop(52);
    auto leftArea = headerArea.removeFromLeft(210);

    // Row 1: Logo + NEON SUN
    const int logoSize = static_cast<int>(26 * 1.2f);
    const int gap = 4;

    juce::Rectangle<int> logoRect;
    if (logo_.isValid())
    {
        logoRect = leftArea.removeFromLeft(logoSize)
                    .withSizeKeepingCentre(logoSize, logoSize);
        g.drawImageWithin(logo_, logoRect.getX(), logoRect.getY(),
                          logoRect.getWidth(), logoRect.getHeight(),
                          juce::RectanglePlacement::centred);
        leftArea.removeFromLeft(gap);
    }

    const auto pullUp = 10;

    g.setColour(juce::Colours::white);
    auto neonFont = juce::Font(juce::FontOptions(20.0f, juce::Font::bold));
    const auto neonWidth = std::ceil(juce::GlyphArrangement::getStringWidth(neonFont, "NEON"));
    g.setFont(neonFont);
    {
        auto r = leftArea.removeFromLeft(static_cast<int>(neonWidth));
        r.setHeight(r.getHeight() - pullUp * 2);
        g.drawText("NEON", r, juce::Justification::centredLeft);
    }

    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::plain)));
    {
        auto r = leftArea;
        r.setHeight(r.getHeight() - pullUp * 2);
        g.drawText("SUN", r, juce::Justification::centredLeft);
    }

    // Row 2: Meier Crossfeed, inline with logo (starts just after it)
    auto row2 = getLocalBounds().reduced(12, 10).removeFromTop(52).removeFromLeft(210);
    row2.removeFromTop(logoSize + gap);
    row2.setY(row2.getY() - pullUp);
    g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::plain)));
    g.setColour(juce::Colour(0xFFAAAAAA));
    g.drawText("Meier Crossfeed",
               row2.withLeft(logoRect.getRight() > 0 ? logoRect.getRight() + gap : row2.getX()),
               juce::Justification::centredLeft);
}
