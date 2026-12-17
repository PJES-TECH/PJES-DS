#include "../Source/DSP/DeEsserEngine.h"
#include "../Source/PluginProcessor.h"
#include "../Source/Presets/FactoryPresets.h"
#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

juce::AudioProcessorEditor* PjesDsAudioProcessor::createEditor()
{
    return nullptr;
}

namespace
{
constexpr double testSampleRate = 48000.0;
constexpr std::array<const char*, 10> parameterIDs
{
    "threshold", "ratio", "sharpness", "makeup", "mix",
    "band", "oversampling", "bypass", "diff", "filter"
};

void fillSine(juce::AudioBuffer<float>& buffer, float frequencyHz, float amplitude)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const float phase = 2.0f * juce::MathConstants<float>::pi
                * frequencyHz * static_cast<float>(i) / static_cast<float>(testSampleRate);
            buffer.setSample(channel, i, amplitude * std::sin(phase));
        }
    }
}

float measureBandpassRms(pjes::DetectorBand band, float frequencyHz)
{
    pjes::LinkwitzRileyBandpass detector;
    detector.prepare(testSampleRate, band);

    constexpr int blockSize = 16384;
    constexpr int warmupSamples = 8192;
    double sumSquares = 0.0;
    int measuredSamples = 0;

    for (int i = 0; i < blockSize; ++i)
    {
        const float phase = 2.0f * juce::MathConstants<float>::pi
            * frequencyHz * static_cast<float>(i) / static_cast<float>(testSampleRate);
        const float output = detector.process(0.5f * std::sin(phase));
        if (i >= warmupSamples)
        {
            sumSquares += static_cast<double>(output) * output;
            ++measuredSamples;
        }
    }

    return measuredSamples > 0
        ? static_cast<float>(std::sqrt(sumSquares / measuredSamples))
        : 0.0f;
}

float runGainReduction(pjes::DetectorBand band, float frequencyHz,
                       float thresholdDb, float ratio)
{
    pjes::DeEsserEngine engine;
    engine.prepare(testSampleRate, 8192, 1);

    pjes::DeEsserParameters parameters;
    parameters.band = band;
    parameters.thresholdDb = thresholdDb;
    parameters.ratio = ratio;
    parameters.sharpnessDb = 4.0f;
    parameters.makeupDb = 0.0f;
    parameters.mix = 1.0f;
    parameters.oversampling = 0;
    engine.setParameters(parameters);

    juce::AudioBuffer<float> buffer(1, 8192);
    buffer.clear();
    fillSine(buffer, frequencyHz, 0.5f);
    engine.process(buffer);
    return engine.getGainReductionDb();
}

void setParameter(PjesDsAudioProcessor& processor, const char* id, float actualValue)
{
    auto* parameter = processor.getAPVTS().getParameter(id);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(actualValue));
}

float getParameterValue(PjesDsAudioProcessor& processor, const char* id)
{
    return processor.getAPVTS().getParameter(id)->getValue();
}

juce::ValueTree parseState(const juce::MemoryBlock& data)
{
    return juce::ValueTree::readFromData(data.getData(), data.getSize());
}

juce::MemoryBlock serializeState(const juce::ValueTree& state)
{
    juce::MemoryBlock data;
    juce::MemoryOutputStream stream(data, false);
    state.writeToStream(stream);
    return data;
}

juce::ValueTree findParameterNode(const juce::ValueTree& state, const juce::String& id)
{
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto child = state.getChild(i);
        if (child.hasType("PARAM") && child.getProperty("id").toString() == id)
            return child;
    }
    return {};
}

class PjesDsTests : public juce::UnitTest
{
public:
    PjesDsTests() : juce::UnitTest("PJES DS validation", "DSP") {}

    void runTest() override
    {
        beginTest("Factory preset coverage");
        expect(pjes::getFactoryPresets().size() == 15);
        for (int i = 0; i < pjes::getFactoryPresets().size(); ++i)
            expect(pjes::getFactoryPresets()[i].name.isNotEmpty());

        beginTest("Silence and finite processing");
        pjes::DeEsserEngine engine;
        engine.prepare(testSampleRate, 512, 2);
        pjes::DeEsserParameters parameters;
        engine.setParameters(parameters);
        juce::AudioBuffer<float> buffer(2, 512);
        buffer.clear();
        engine.process(buffer);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                expect(std::isfinite(buffer.getSample(ch, i)));

        beginTest("Mix at 0% preserves dry audio");
        juce::AudioBuffer<float> dry(1, 256);
        for (int i = 0; i < 256; ++i)
        {
            const float phase = 2.0f * juce::MathConstants<float>::pi
                * 997.0f * static_cast<float>(i) / static_cast<float>(testSampleRate);
            dry.setSample(0, i, 0.125f * std::sin(phase)
                + 0.0375f * std::sin(phase * 3.0f));
        }
        juce::AudioBuffer<float> copy;
        copy.makeCopyOf(dry);
        parameters.mix = 0.0f;
        engine.prepare(testSampleRate, 256, 1);
        engine.reset();
        engine.setParameters(parameters);
        engine.process(copy);
        for (int i = 0; i < 256; ++i)
            expectWithinAbsoluteError(copy.getSample(0, i), dry.getSample(0, i), 1.0e-6f);

        beginTest("Threshold and ratio produce meaningful gain reduction differences");
        const float ratioOneReduction = runGainReduction(
            pjes::DetectorBand::high, 7000.0f, -30.0f, 1.0f);
        const float ratioTwelveReduction = runGainReduction(
            pjes::DetectorBand::high, 7000.0f, -30.0f, 12.0f);
        const float highThresholdReduction = runGainReduction(
            pjes::DetectorBand::high, 7000.0f, -10.0f, 12.0f);
        const float lowThresholdReduction = runGainReduction(
            pjes::DetectorBand::high, 7000.0f, -40.0f, 12.0f);

        expect(std::isfinite(ratioOneReduction));
        expect(std::isfinite(ratioTwelveReduction));
        expect(std::isfinite(highThresholdReduction));
        expect(std::isfinite(lowThresholdReduction));
        expect(ratioTwelveReduction < -2.0f);
        expect(ratioTwelveReduction < ratioOneReduction - 2.0f);
        expect(lowThresholdReduction < highThresholdReduction - 2.0f);

        beginTest("All detector bands select their configured frequency ranges");
        struct BandCase
        {
            pjes::DetectorBand band;
            float inBandFrequency;
            float outOfBandFrequency;
        };

        const BandCase bandCases[] =
        {
            { pjes::DetectorBand::high, 7000.0f, 2000.0f },
            { pjes::DetectorBand::hiEnd, 12000.0f, 2000.0f },
            { pjes::DetectorBand::lowHi, 2500.0f, 7000.0f },
            { pjes::DetectorBand::midHi, 3000.0f, 8000.0f }
        };

        for (const auto& testCase : bandCases)
        {
            const float inRms = measureBandpassRms(testCase.band, testCase.inBandFrequency);
            const float outRms = measureBandpassRms(testCase.band, testCase.outOfBandFrequency);
            expect(std::isfinite(inRms));
            expect(std::isfinite(outRms));
            expect(inRms > outRms * 2.0f);

            const float inReduction = runGainReduction(
                testCase.band, testCase.inBandFrequency, -30.0f, 12.0f);
            const float outReduction = runGainReduction(
                testCase.band, testCase.outOfBandFrequency, -30.0f, 12.0f);
            expect(std::isfinite(inReduction));
            expect(std::isfinite(outReduction));
            expect(inReduction < outReduction - 2.0f);
        }

        beginTest("DIFF and FILTER modes stay finite");
        for (int band = 0; band < 4; ++band)
        {
            parameters.band = static_cast<pjes::DetectorBand>(band);
            for (bool diff : { false, true })
            {
                parameters.diff = diff;
                parameters.filter = !diff;
                parameters.mix = 1.0f;
                engine.reset();
                engine.setParameters(parameters);
                juce::AudioBuffer<float> testBuffer(2, 512);
                testBuffer.clear();
                fillSine(testBuffer, 7000.0f, 0.2f);
                engine.process(testBuffer);
                for (int ch = 0; ch < testBuffer.getNumChannels(); ++ch)
                    for (int i = 0; i < testBuffer.getNumSamples(); ++i)
                        expect(std::isfinite(testBuffer.getSample(ch, i)));
            }
        }

        beginTest("Normalized APVTS values restore and invalid values are rejected");
        PjesDsAudioProcessor processor;
        setParameter(processor, "threshold", -30.0f);
        setParameter(processor, "ratio", 7.0f);
        juce::MemoryBlock savedState;
        processor.getStateInformation(savedState);
        const auto normalizedState = parseState(savedState);
        const auto savedThreshold = findParameterNode(normalizedState, "threshold");
        const auto savedRatio = findParameterNode(normalizedState, "ratio");
        expect(savedThreshold.isValid());
        expect(savedRatio.isValid());
        expectWithinAbsoluteError(static_cast<float>(savedThreshold.getProperty("value")),
                                  getParameterValue(processor, "threshold"), 1.0e-6f);
        expectWithinAbsoluteError(static_cast<float>(savedRatio.getProperty("value")),
                                  getParameterValue(processor, "ratio"), 1.0e-6f);

        setParameter(processor, "threshold", -8.0f);
        setParameter(processor, "ratio", 2.0f);
        processor.setStateInformation(savedState.getData(), static_cast<int>(savedState.getSize()));
        expectWithinAbsoluteError(processor.getAPVTS().getRawParameterValue("threshold")->load(),
                                  -30.0f, 0.11f);
        expectWithinAbsoluteError(processor.getAPVTS().getRawParameterValue("ratio")->load(),
                                  7.0f, 0.11f);

        for (const double invalidNormalizedValue : { -0.01, 1.01 })
        {
            auto invalidState = normalizedState.createCopy();
            findParameterNode(invalidState, "threshold").setProperty(
                "value", invalidNormalizedValue, nullptr);
            const auto invalidData = serializeState(invalidState);
            setParameter(processor, "threshold", -16.0f);
            setParameter(processor, "ratio", 3.0f);
            processor.setStateInformation(invalidData.getData(),
                                          static_cast<int>(invalidData.getSize()));
            expectWithinAbsoluteError(processor.getAPVTS().getRawParameterValue("threshold")->load(),
                                      -16.0f, 0.11f);
            expectWithinAbsoluteError(processor.getAPVTS().getRawParameterValue("ratio")->load(),
                                      3.0f, 0.11f);
        }

        beginTest("A/B snapshots and preset name survive valid state restoration");
        const std::array<float, parameterIDs.size()> snapshotAValues
        {
            -31.0f, 2.4f, 5.5f, 1.0f, 35.0f, 2.0f, 3.0f, 1.0f, 1.0f, 0.0f
        };
        const std::array<float, parameterIDs.size()> snapshotBValues
        {
            -11.0f, 9.0f, 17.0f, -2.0f, 75.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f
        };
        for (size_t i = 0; i < parameterIDs.size(); ++i)
            setParameter(processor, parameterIDs[i], snapshotAValues[i]);
        std::array<float, parameterIDs.size()> snapshotANormalized {};
        for (size_t i = 0; i < parameterIDs.size(); ++i)
            snapshotANormalized[i] = getParameterValue(processor, parameterIDs[i]);
        processor.captureSnapshot(true);

        for (size_t i = 0; i < parameterIDs.size(); ++i)
            setParameter(processor, parameterIDs[i], snapshotBValues[i]);
        std::array<float, parameterIDs.size()> snapshotBNormalized {};
        for (size_t i = 0; i < parameterIDs.size(); ++i)
            snapshotBNormalized[i] = getParameterValue(processor, parameterIDs[i]);
        processor.captureSnapshot(false);
        processor.applyPreset(2);
        juce::MemoryBlock snapshotState;
        processor.getStateInformation(snapshotState);

        for (size_t i = 0; i < parameterIDs.size(); ++i)
            setParameter(processor, parameterIDs[i], snapshotAValues[i]);
        processor.setStateInformation(snapshotState.getData(),
                                       static_cast<int>(snapshotState.getSize()));
        expect(processor.getCurrentPresetName() == "Female Vocal");
        processor.recallSnapshot(true);
        for (size_t i = 0; i < parameterIDs.size(); ++i)
            expectWithinAbsoluteError(getParameterValue(processor, parameterIDs[i]),
                                      snapshotANormalized[i], 1.0e-6f);
        processor.recallSnapshot(false);
        for (size_t i = 0; i < parameterIDs.size(); ++i)
            expectWithinAbsoluteError(getParameterValue(processor, parameterIDs[i]),
                                      snapshotBNormalized[i], 1.0e-6f);
    }
};

static PjesDsTests pjesDsTests;
}

int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure(false);
    runner.runAllTests();
    int failures = 0;
    juce::StringArray messages;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* result = runner.getResult(i);
        failures += result->failures;
        if (result->failures > 0)
            messages.add(result->messages.joinIntoString("\n"));
    }
    juce::Logger::writeToLog(messages.joinIntoString("\n"));
    return failures == 0 ? 0 : 1;
}
