#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "../src/plugin/PluginProcessor.h"

namespace
{
constexpr int stateTestBlockSize = 128;

std::vector<float> stateParameterValues(juce::AudioProcessor& processor)
{
    std::vector<float> result;
    for (auto* parameter : processor.getParameters())
        result.push_back(parameter->getValue());
    return result;
}

juce::MemoryBlock saveProcessorState(juce::AudioProcessor& processor)
{
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    return state;
}

juce::MemoryBlock encodeStateXml(const juce::XmlElement& xml)
{
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary(xml, state);
    return state;
}

juce::MemoryBlock invalidStateXml(const juce::MemoryBlock& validState)
{
    auto invalid = validState;
    auto* text = static_cast<char*>(invalid.getData()) + 8;
    const auto length = invalid.getSize() - 9;
    std::fill_n(text, length, 'x');
    return invalid;
}

void compareStateTestAudio(juce::AudioProcessor& actual, juce::AudioProcessor& reference,
                           int firstSample)
{
    juce::AudioBuffer<float> input(2, stateTestBlockSize);
    juce::AudioBuffer<float> expected(2, stateTestBlockSize);
    juce::MidiBuffer midi;
    bool heardSignal = false;
    for (int block = 0; block < 4; ++block)
    {
        for (int sample = 0; sample < stateTestBlockSize; ++sample)
        {
            const auto time = static_cast<float>(firstSample + block * stateTestBlockSize + sample);
            input.setSample(0, sample, 0.3f * std::sin(0.037f * time));
            input.setSample(1, sample, 0.2f * std::cos(0.092f * time));
        }

        expected.makeCopyOf(input);
        actual.processBlock(input, midi);
        reference.processBlock(expected, midi);
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto* samples = input.getReadPointer(channel);
            REQUIRE(std::equal(samples, samples + stateTestBlockSize, expected.getReadPointer(channel)));
            heardSignal |= std::any_of(samples, samples + stateTestBlockSize,
                                      [](float value) { return std::isfinite(value) && value != 0.0f; });
        }
    }
    REQUIRE(heardSignal);
}

void useNonDefaultState(CrossfeedAudioProcessor& processor)
{
    for (auto* parameter : processor.getParameters())
    {
        auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
        if (identified != nullptr && identified->paramID == "depth")
        {
            parameter->setValueNotifyingHost(0.23f);
            return;
        }
    }
    FAIL("Test parameter is missing");
}

} // namespace

TEST_CASE("Processor state restores non-default parameters", "[proc][state]")
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    CrossfeedAudioProcessor source;
    CrossfeedAudioProcessor restored;
    useNonDefaultState(source);
    REQUIRE(stateParameterValues(source) != stateParameterValues(restored));

    const auto state = saveProcessorState(source);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(stateParameterValues(restored) == stateParameterValues(source));
    REQUIRE(saveProcessorState(restored) == state);

    source.prepareToPlay(48000.0, stateTestBlockSize);
    restored.prepareToPlay(48000.0, stateTestBlockSize);
    compareStateTestAudio(restored, source, 0);
    restored.releaseResources();
    source.releaseResources();
}

TEST_CASE("Rejected processor state preserves parameters, serialized state and audio history", "[proc][state]")
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    CrossfeedAudioProcessor actual;
    CrossfeedAudioProcessor reference;
    useNonDefaultState(actual);
    useNonDefaultState(reference);
    const auto snapshot = saveProcessorState(actual);
    const auto values = stateParameterValues(actual);

    juce::XmlElement wrongRoot("WrongStateRoot");
    const auto wrong = encodeStateXml(wrongRoot);
    wrongRoot.setAttribute("schema_version", 5);
    const auto wrongWithSchema = encodeStateXml(wrongRoot);
    wrongRoot.setTagName("parameters");
    const auto wrongCase = encodeStateXml(wrongRoot);
    const unsigned char randomBytes[] = { 0x92, 0x37, 0x0d, 0x8e, 0x12, 0xd7, 0x01, 0xa2, 0x38, 0x5c, 0x08, 0xfa };
    const juce::MemoryBlock random(randomBytes, sizeof(randomBytes));
    const auto invalidXml = invalidStateXml(snapshot);
    const juce::MemoryBlock truncatedHeader(snapshot.getData(), 7);
    const juce::MemoryBlock truncatedXml(snapshot.getData(), 11);
    const juce::MemoryBlock missingTerminator(snapshot.getData(), snapshot.getSize() - 1);
    const juce::MemoryBlock empty;

    const std::pair<const char*, const juce::MemoryBlock*> cases[] = {
        { "wrong root", &wrong },
        { "wrong root with schema attribute", &wrongWithSchema },
        { "wrong root case", &wrongCase },
        { "random bytes", &random },
        { "invalid XML", &invalidXml },
        { "truncated header", &truncatedHeader },
        { "truncated XML", &truncatedXml },
        { "missing terminator", &missingTerminator },
        { "empty", &empty },
    };

    actual.prepareToPlay(48000.0, stateTestBlockSize);
    reference.prepareToPlay(48000.0, stateTestBlockSize);
    int firstSample = 0;
    compareStateTestAudio(actual, reference, firstSample);
    for (const auto& [name, bytes] : cases)
    {
        CAPTURE(name);
        actual.setStateInformation(bytes->getData(), static_cast<int>(bytes->getSize()));
        REQUIRE(stateParameterValues(actual) == values);
        REQUIRE(saveProcessorState(actual) == snapshot);
        firstSample += 4 * stateTestBlockSize;
        compareStateTestAudio(actual, reference, firstSample);
    }
    actual.releaseResources();
    reference.releaseResources();
}
