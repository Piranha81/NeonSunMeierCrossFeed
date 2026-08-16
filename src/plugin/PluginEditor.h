#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <LookAndFeel.h>

#ifdef CROSSFEED_DEBUG_OVERLAY
#  include <DebugOverlay.h>
#endif

class CrossfeedAudioProcessor;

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
    std::unique_ptr<juce::Drawable> logo_;

    std::unique_ptr<juce::Component> mainPanel_;
    std::unique_ptr<juce::Component> advancedPanel_;
    bool showAdvanced_ = false;

    juce::Slider depthSlider_;
    juce::TextButton bypassButton_;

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
