#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

#include <MeierExtendedCrossfeed.h>

class CrossfeedAudioProcessor   : public juce::AudioProcessor
{
public:
    CrossfeedAudioProcessor();
    ~CrossfeedAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts_; }

    // -------------------------------------------------------------------------
    // Visual metering
    //
    // The DSP writes its crossfeed envelope per sample; the audio thread copies
    // it here once per block. Both values are relaxed atomics: the UI thread
    // only ever loads them, so there is no lock and no shared audio buffer.
    // -------------------------------------------------------------------------
    float getCrossfeedActivity() const noexcept
    {
        return crossfeedActivity_.load (std::memory_order_relaxed);
    }

    // Bumped once per published block. The UI uses it to detect a stalled audio
    // thread and let the aura fall back to rest instead of freezing.
    juce::uint32 getCrossfeedActivitySerial() const noexcept
    {
        return activitySerial_.load (std::memory_order_relaxed);
    }

private:
    // Resolved once, so processBlock never does a map lookup or string work.
    void cacheParameterPointers();
    void pushParametersToDsp();

    // Audio thread -> UI thread hand-off for the aura meter.
    void publishActivity (float value) noexcept
    {
        crossfeedActivity_.store (value, std::memory_order_relaxed);
        activitySerial_.fetch_add (1, std::memory_order_relaxed);
    }

    MeierExtendedCrossfeed crossfeed_;
    juce::AudioProcessorValueTreeState apvts_;

    std::atomic<float>        crossfeedActivity_ { 0.0f };
    std::atomic<juce::uint32> activitySerial_    { 0 };

    std::atomic<float>* depthParam_         = nullptr;
    std::atomic<float>* crossfeedGainParam_ = nullptr;
    std::atomic<float>* midFreqParam_       = nullptr;
    std::atomic<float>* highFreqParam_      = nullptr;
    std::atomic<float>* bassCompParam_      = nullptr;
    std::atomic<float>* bypassParam_        = nullptr;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossfeedAudioProcessor)
};
