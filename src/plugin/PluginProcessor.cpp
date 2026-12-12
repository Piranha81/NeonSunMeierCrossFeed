#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr auto stateRoot = "Parameters";
}

// =============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
CrossfeedAudioProcessor::createParameterLayout()
{
    using namespace juce;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // Crossfeed depth  (0 – 100 %, default 50 %)
    layout.add(std::make_unique<AudioParameterFloat>(
        "depth", "Depth",
        NormalisableRange<float>(0.0f, 1.0f, 0.01f),
        0.5f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int)
                { return juce::String(v * 100.0f, 0) + "%"; })
            .withValueFromStringFunction([](const juce::String& text)
                {
                    const auto value = text.getFloatValue();
                    return text.trimEnd().endsWithChar('%') ? value / 100.0f : value;
                })));

    // Crossfeed gain trim
    layout.add(std::make_unique<AudioParameterFloat>(
        "crossfeedGainDb", "Crossfeed Gain",
        NormalisableRange<float>(-24.0f, 0.0f, 0.1f),
        -6.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int)
                { return juce::String(v, 1) + " dB"; })));

    // Mid frequency
    layout.add(std::make_unique<AudioParameterFloat>(
        "midFrequencyHz", "Mid Frequency",
        NormalisableRange<float>(300.0f, 1500.0f, 1.0f),
        700.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int)
                { return juce::String(static_cast<int>(v)) + " Hz"; })));

    // High frequency
    layout.add(std::make_unique<AudioParameterFloat>(
        "highFrequencyHz", "High Frequency",
        NormalisableRange<float>(1500.0f, 6000.0f, 1.0f),
        2900.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int)
                { return juce::String(static_cast<int>(v)) + " Hz"; })));

    // Bass compensation
    layout.add(std::make_unique<AudioParameterFloat>(
        "bassCompensationDb", "Bass Compensation",
        NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction([](float v, int)
                { return juce::String(v, 1) + " dB"; })));

    // Bypass
    layout.add(std::make_unique<AudioParameterBool>("bypass", "Bypass", false));

    return layout;
}

// =============================================================================
CrossfeedAudioProcessor::CrossfeedAudioProcessor()
    : AudioProcessor(BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
    , apvts_(*this, nullptr, stateRoot, createParameterLayout())
{
    cacheParameterPointers();
}

CrossfeedAudioProcessor::~CrossfeedAudioProcessor() = default;

// =============================================================================
void CrossfeedAudioProcessor::cacheParameterPointers()
{
    // getRawParameterValue() performs a map lookup, so it must not run on the
    // audio thread. The pointers stay valid for the lifetime of the APVTS.
    depthParam_         = apvts_.getRawParameterValue("depth");
    crossfeedGainParam_ = apvts_.getRawParameterValue("crossfeedGainDb");
    midFreqParam_       = apvts_.getRawParameterValue("midFrequencyHz");
    highFreqParam_      = apvts_.getRawParameterValue("highFrequencyHz");
    bassCompParam_      = apvts_.getRawParameterValue("bassCompensationDb");
    bypassParam_        = apvts_.getRawParameterValue("bypass");

    jassert (depthParam_ != nullptr && crossfeedGainParam_ != nullptr
             && midFreqParam_ != nullptr && highFreqParam_ != nullptr
             && bassCompParam_ != nullptr && bypassParam_ != nullptr);
}

void CrossfeedAudioProcessor::pushParametersToDsp()
{
    // Atomic loads only: allocation-free and safe on the audio thread.
    MeierExtendedCrossfeed::Parameters p;
    p.depth              = depthParam_        ->load (std::memory_order_relaxed);
    p.crossfeedGainDb    = crossfeedGainParam_->load (std::memory_order_relaxed);
    p.midFrequencyHz     = midFreqParam_      ->load (std::memory_order_relaxed);
    p.highFrequencyHz    = highFreqParam_     ->load (std::memory_order_relaxed);
    p.bassCompensationDb = bassCompParam_     ->load (std::memory_order_relaxed);

    crossfeed_.setParameters (p);
}

// =============================================================================
void CrossfeedAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    crossfeed_.prepare(sampleRate);
    pushParametersToDsp();
    publishActivity (0.0f);
}

void CrossfeedAudioProcessor::releaseResources()
{
    publishActivity (0.0f);
}

void CrossfeedAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numChannels = buffer.getNumChannels();
    const auto numSamples  = buffer.getNumSamples();

    if (numSamples == 0)
    {
        publishActivity (0.0f);
        return;
    }

    // ── Bypass ───────────────────────────────────────────────────────────
    // Handled inside the DSP so the crossfeed is ramped to zero instead of
    // being switched off in one sample: click-free, and bit-exact once the
    // ramp has settled.
    const bool bypassed = bypassParam_->load (std::memory_order_relaxed) > 0.5f;
    crossfeed_.setBypass (bypassed);

    // Pushed even while bypassed, so the targets are already current when
    // bypass is released.
    pushParametersToDsp();

    // ── Mono: pass through unchanged ─────────────────────────────────────
    if (numChannels < 2)
    {
        publishActivity (0.0f);
        return;
    }

    auto* left  = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);

    // ── Process ─────────────────────────────────────────────────────────
    crossfeed_.processBlock(left, right, numSamples);

    // ── Metering: crossfeed activity for the UI aura ─────────────────────
    // Zero while bypassed, so the aura never shows a stale value.
    publishActivity (bypassed ? 0.0f : crossfeed_.getCrossfeedActivity());

    // ── 3+ channels: propagate processed stereo to remaining channels ───
    for (int ch = 2; ch < numChannels; ++ch)
        buffer.copyFrom(ch, 0, buffer, ch % 2, 0, numSamples);
}

// =============================================================================
// juce::AudioProcessor overrides
// =============================================================================

juce::AudioProcessorEditor* CrossfeedAudioProcessor::createEditor()
{
    return new CrossfeedAudioProcessorEditor(*this);
}

bool CrossfeedAudioProcessor::hasEditor() const { return true; }

const juce::String CrossfeedAudioProcessor::getName() const { return "Meier Crossfeed"; }

bool CrossfeedAudioProcessor::acceptsMidi() const { return false; }
bool CrossfeedAudioProcessor::producesMidi() const { return false; }
bool CrossfeedAudioProcessor::isMidiEffect() const { return false; }
double CrossfeedAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int CrossfeedAudioProcessor::getNumPrograms() { return 1; }
int CrossfeedAudioProcessor::getCurrentProgram() { return 0; }
void CrossfeedAudioProcessor::setCurrentProgram(int) {}
const juce::String CrossfeedAudioProcessor::getProgramName(int) { return {}; }
void CrossfeedAudioProcessor::changeProgramName(int, const juce::String&) {}

void CrossfeedAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    copyXmlToBinary(*apvts_.copyState().createXml(), destData);
}

void CrossfeedAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    // JUCE's decoder can parse a clipped XML payload. Require the complete
    // length-prefixed payload and terminator before parsing it.
    constexpr int headerBytes = 2 * sizeof(juce::uint32);
    if (data == nullptr || sizeInBytes <= headerBytes)
        return;
    const auto* bytes = static_cast<const char*>(data);
    const auto xmlBytes = juce::ByteOrder::littleEndianInt(bytes + sizeof(juce::uint32));
    if (xmlBytes >= static_cast<juce::uint32>(sizeInBytes - headerBytes)
        || bytes[headerBytes + xmlBytes] != '\0')
        return;
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->getTagName() == stateRoot)
        apvts_.replaceState(juce::ValueTree::fromXml(*xml));
}

// =============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CrossfeedAudioProcessor();
}
