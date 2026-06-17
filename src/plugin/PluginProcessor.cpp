#include "PluginProcessor.h"
#include "PluginEditor.h"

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
                { return juce::String(static_cast<int>(v * 100.0f)) + "%"; })));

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
    , apvts_(*this, nullptr, "Parameters", createParameterLayout())
{
}

CrossfeedAudioProcessor::~CrossfeedAudioProcessor() = default;

// =============================================================================
void CrossfeedAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    crossfeed_.prepare(sampleRate);

    MeierExtendedCrossfeed::Parameters p;
    p.depth              = apvts_.getRawParameterValue("depth")->load();
    p.crossfeedGainDb    = apvts_.getRawParameterValue("crossfeedGainDb")->load();
    p.midFrequencyHz     = apvts_.getRawParameterValue("midFrequencyHz")->load();
    p.highFrequencyHz    = apvts_.getRawParameterValue("highFrequencyHz")->load();
    p.bassCompensationDb = apvts_.getRawParameterValue("bassCompensationDb")->load();
    crossfeed_.setParameters(p);
}

void CrossfeedAudioProcessor::releaseResources()
{
}

void CrossfeedAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numChannels = buffer.getNumChannels();
    const auto numSamples  = buffer.getNumSamples();

    if (numSamples == 0)
        return;

    // ── Bypass or mono: pass through unchanged ───────────────────────────
    const bool bypassed = *apvts_.getRawParameterValue("bypass") > 0.5f;
    if (numChannels < 2 || bypassed)
        return;

    auto* left  = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);

    // ── Read current parameters ─────────────────────────────────────────
    MeierExtendedCrossfeed::Parameters p;
    p.depth              = apvts_.getRawParameterValue("depth")->load();
    p.crossfeedGainDb    = apvts_.getRawParameterValue("crossfeedGainDb")->load();
    p.midFrequencyHz     = apvts_.getRawParameterValue("midFrequencyHz")->load();
    p.highFrequencyHz    = apvts_.getRawParameterValue("highFrequencyHz")->load();
    p.bassCompensationDb = apvts_.getRawParameterValue("bassCompensationDb")->load();

    crossfeed_.setParameters(p);

    // ── Process ─────────────────────────────────────────────────────────
    crossfeed_.processBlock(left, right, numSamples);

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
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr)
        apvts_.replaceState(juce::ValueTree::fromXml(*xml));
}

// =============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CrossfeedAudioProcessor();
}
