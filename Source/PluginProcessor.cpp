#include "PluginProcessor.h"
#include <cmath>

namespace
{
struct ParameterRange
{
    juce::String id;
    double minimum = 0.0;
    double maximum = 1.0;
    const juce::RangedAudioParameter* parameter = nullptr;
};

bool getFiniteNumericValue(const juce::var& value, double& numericValue)
{
    if (value.isDouble() || value.isInt() || value.isInt64())
    {
        numericValue = static_cast<double>(value);
        return std::isfinite(numericValue);
    }

    const auto text = value.toString().trim();
    if (text.isEmpty())
        return false;

    auto parsePosition = text.getCharPointer();
    const auto start = parsePosition;
    numericValue = juce::CharacterFunctions::readDoubleValue(parsePosition);
    return parsePosition != start && parsePosition.isEmpty() && std::isfinite(numericValue);
}

bool hasValidParameterValues(const juce::ValueTree& tree,
                             const juce::Array<ParameterRange>& parameterRanges,
                             bool valuesAreNormalized)
{
    juce::StringArray foundIDs;
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        const auto child = tree.getChild(i);
        if (!child.hasType("PARAM"))
            continue;

        if (!child.hasProperty("id") || !child.hasProperty("value"))
            return false;

        const auto id = child.getProperty("id").toString();
        const auto value = child.getProperty("value");
        int rangeIndex = -1;
        for (int range = 0; range < parameterRanges.size(); ++range)
            if (parameterRanges.getReference(range).id == id)
            {
                rangeIndex = range;
                break;
            }
        double serializedValue = 0.0;
        if (rangeIndex < 0 || foundIDs.contains(id)
            || !getFiniteNumericValue(value, serializedValue))
            return false;

        const auto& range = parameterRanges.getReference(rangeIndex);
        if (valuesAreNormalized && (serializedValue < 0.0 || serializedValue > 1.0))
            return false;
        const auto actualValue = valuesAreNormalized
            ? range.parameter->convertFrom0to1(static_cast<float>(serializedValue))
            : serializedValue;
        if (!std::isfinite(actualValue))
            return false;
        if (actualValue < range.minimum || actualValue > range.maximum)
            return false;
        foundIDs.add(id);
    }

    return foundIDs.size() == parameterRanges.size();
}

bool hasValidSnapshotValues(const juce::ValueTree& snapshot,
                            const juce::Array<ParameterRange>& parameterRanges)
{
    if (snapshot.getNumProperties() != parameterRanges.size())
        return false;

    for (int i = 0; i < parameterRanges.size(); ++i)
    {
        const auto& range = parameterRanges.getReference(i);
        const auto& id = range.id;
        if (!snapshot.hasProperty(id))
            return false;

        double normalizedValue = 0.0;
        if (!getFiniteNumericValue(snapshot.getProperty(id), normalizedValue)
            || normalizedValue < 0.0 || normalizedValue > 1.0)
            return false;
    }

    return true;
}
}

PjesDsAudioProcessor::PjesDsAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::canonicalChannelSet(2), true)
                         .withOutput("Output", juce::AudioChannelSet::canonicalChannelSet(2), true)),
      apvts(*this, nullptr, "PJES_DS_STATE", createParameterLayout())
{
    apvts.state.setProperty("presetName", presetName, nullptr);
    apvts.state.addChild(snapshotA, -1, nullptr);
    apvts.state.addChild(snapshotB, -1, nullptr);
    captureSnapshot(true);
    captureSnapshot(false);
}

PjesDsAudioProcessor::~PjesDsAudioProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout PjesDsAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "threshold", "PROCESSING", juce::NormalisableRange<float>(-40.0f, 0.0f, 0.1f), -20.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "ratio", "INTENSITY", juce::NormalisableRange<float>(1.0f, 12.0f, 0.1f), 4.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "sharpness", "SHARPNESS", juce::NormalisableRange<float>(1.0f, 20.0f, 0.1f), 10.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "makeup", "MAKE UP", juce::NormalisableRange<float>(-6.0f, 12.0f, 0.1f), 0.0f));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "MIX", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "band", "FREQUENCY", juce::StringArray{ "HIGH", "HI-END", "LOW-HI", "MID-HI" }, 0));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "oversampling", "OVERSAMPLING", juce::StringArray{ "1x", "2x", "4x", "8x" }, 1));
    params.push_back(std::make_unique<juce::AudioParameterBool>("bypass", "BYPASS", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>("diff", "DIFF", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>("filter", "FILTER", false));
    return { params.begin(), params.end() };
}

bool PjesDsAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
        return false;
    return true;
}

void PjesDsAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    stopTimer();
    engine.prepare(sampleRate, samplesPerBlock, getMainBusNumInputChannels());
    latencySamplesForOversampling.fill(0);
    for (int index = 1; index < static_cast<int>(latencySamplesForOversampling.size()); ++index)
    {
        const auto factor = static_cast<size_t>(1U << index);
        juce::dsp::Oversampling<float> latencyProbe(
            static_cast<size_t>(getMainBusNumInputChannels()), factor,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        latencyProbe.initProcessing(static_cast<size_t>(juce::jmax(1, samplesPerBlock)));
        latencySamplesForOversampling[static_cast<size_t>(index)] =
            juce::roundToInt(latencyProbe.getLatencyInSamples());
    }

    const int oversamplingIndex = juce::jlimit(
        0, static_cast<int>(latencySamplesForOversampling.size()) - 1,
        juce::roundToInt(apvts.getRawParameterValue("oversampling")->load()));
    setLatencySamples(latencySamplesForOversampling[static_cast<size_t>(oversamplingIndex)]);
    startTimerHz(30);
}

void PjesDsAudioProcessor::timerCallback()
{
    const int oversamplingIndex = juce::jlimit(
        0, static_cast<int>(latencySamplesForOversampling.size()) - 1,
        juce::roundToInt(apvts.getRawParameterValue("oversampling")->load()));
    const int latency = latencySamplesForOversampling[static_cast<size_t>(oversamplingIndex)];
    if (latency != getLatencySamples())
        setLatencySamples(latency);
}

void PjesDsAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    inputPeakL.store(juce::Decibels::gainToDecibels(
        buffer.getMagnitude(0, 0, buffer.getNumSamples()), -40.0f));
    inputPeakR.store(buffer.getNumChannels() > 1
        ? juce::Decibels::gainToDecibels(buffer.getMagnitude(1, 0, buffer.getNumSamples()), -40.0f)
        : -40.0f);
    pjes::DeEsserParameters parameters;
    parameters.thresholdDb = apvts.getRawParameterValue("threshold")->load();
    parameters.ratio = apvts.getRawParameterValue("ratio")->load();
    parameters.sharpnessDb = apvts.getRawParameterValue("sharpness")->load();
    parameters.makeupDb = apvts.getRawParameterValue("makeup")->load();
    parameters.mix = apvts.getRawParameterValue("mix")->load() / 100.0f;
    parameters.oversampling = static_cast<int>(apvts.getRawParameterValue("oversampling")->load());
    parameters.band = static_cast<pjes::DetectorBand>(
        juce::jlimit(0, 3, static_cast<int>(apvts.getRawParameterValue("band")->load())));
    parameters.bypass = apvts.getRawParameterValue("bypass")->load() > 0.5f;
    parameters.diff = apvts.getRawParameterValue("diff")->load() > 0.5f;
    parameters.filter = apvts.getRawParameterValue("filter")->load() > 0.5f;
    engine.setParameters(parameters);
    engine.process(buffer);

    outputPeakL.store(juce::Decibels::gainToDecibels(
        buffer.getMagnitude(0, 0, buffer.getNumSamples()), -40.0f));
    outputPeakR.store(buffer.getNumChannels() > 1
        ? juce::Decibels::gainToDecibels(buffer.getMagnitude(1, 0, buffer.getNumSamples()), -40.0f)
        : -40.0f);
    gainReduction.store(engine.getGainReductionDb());
    clipping.store(engine.hasClipping());
}

void PjesDsAudioProcessor::applyPreset(int index)
{
    const auto& presets = pjes::getFactoryPresets();
    if (index < 0 || index >= presets.size())
        return;
    const auto& preset = presets[index];
    apvts.getParameter("threshold")->setValueNotifyingHost(
        apvts.getParameter("threshold")->convertTo0to1(preset.threshold));
    apvts.getParameter("ratio")->setValueNotifyingHost(
        apvts.getParameter("ratio")->convertTo0to1(preset.ratio));
    apvts.getParameter("sharpness")->setValueNotifyingHost(
        apvts.getParameter("sharpness")->convertTo0to1(preset.sharpness));
    apvts.getParameter("makeup")->setValueNotifyingHost(
        apvts.getParameter("makeup")->convertTo0to1(preset.makeup));
    apvts.getParameter("mix")->setValueNotifyingHost(
        apvts.getParameter("mix")->convertTo0to1(preset.mix));
    apvts.getParameter("band")->setValueNotifyingHost(
        apvts.getParameter("band")->convertTo0to1(preset.band));
    apvts.getParameter("oversampling")->setValueNotifyingHost(
        apvts.getParameter("oversampling")->convertTo0to1(preset.oversampling));
    presetName = preset.name;
    apvts.state.setProperty("presetName", presetName, nullptr);
}

void PjesDsAudioProcessor::saveUserPreset(const juce::String& name)
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("PJES Technologies").getChildFile("PJES DS").getChildFile("Presets");
    dir.createDirectory();
    auto file = dir.getChildFile(name).withFileExtension("pjespreset");
    juce::MemoryBlock stateData;
    getStateInformation(stateData);
    juce::FileOutputStream stream(file);
    if (stream.openedOk())
    {
        stream.write(stateData.getData(), stateData.getSize());
        stream.flush();
    }
}

bool PjesDsAudioProcessor::loadUserPreset(const juce::File& file)
{
    if (!file.existsAsFile() || file.getFileExtension().toLowerCase() != ".pjespreset")
        return false;
    juce::MemoryBlock data;
    if (!file.loadFileAsData(data))
        return false;
    if (!restoreStateInformation(data.getData(), static_cast<int>(data.getSize())))
        return false;
    presetName = "User: " + file.getFileNameWithoutExtension();
    apvts.state.setProperty("presetName", presetName, nullptr);
    return true;
}

juce::String PjesDsAudioProcessor::getCurrentPresetName() const { return presetName; }

void PjesDsAudioProcessor::captureSnapshot(bool isA)
{
    auto& target = isA ? snapshotA : snapshotB;
    target = juce::ValueTree("Snapshot");
    for (auto* parameter : apvts.processor.getParameters())
        if (const auto* rangedParameter =
                dynamic_cast<const juce::RangedAudioParameter*>(parameter))
            target.setProperty(rangedParameter->getParameterID(),
                               rangedParameter->getValue(), nullptr);
}

void PjesDsAudioProcessor::recallSnapshot(bool isA)
{
    const auto& source = isA ? snapshotA : snapshotB;
    for (auto* parameter : apvts.processor.getParameters())
    {
        if (const auto* rangedParameter =
                dynamic_cast<const juce::RangedAudioParameter*>(parameter))
        {
            const auto id = rangedParameter->getParameterID();
            if (source.hasProperty(id))
                parameter->setValueNotifyingHost(static_cast<float>(source[id]));
        }
    }
}

void PjesDsAudioProcessor::copySnapshot(bool fromA)
{
    const auto& source = fromA ? snapshotA : snapshotB;
    auto& target = fromA ? snapshotB : snapshotA;
    target = source.createCopy();
}

void PjesDsAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto copy = apvts.copyState();
    copy.setProperty("presetName", presetName, nullptr);
    for (int i = 0; i < copy.getNumChildren(); ++i)
    {
        auto child = copy.getChild(i);
        if (child.hasType("PARAM"))
        {
            const auto* parameter = apvts.getParameter(child.getProperty("id").toString());
            if (parameter != nullptr)
                child.setProperty("value", parameter->getValue(), nullptr);
        }
    }
    copy.setProperty("parameterValuesNormalized", 1, nullptr);
    for (int i = copy.getNumChildren(); --i >= 0;)
        if (copy.getChild(i).hasType("Snapshot"))
            copy.removeChild(i, nullptr);
    copy.addChild(snapshotA.createCopy(), -1, nullptr);
    copy.addChild(snapshotB.createCopy(), -1, nullptr);
    juce::MemoryOutputStream stream(destData, false);
    copy.writeToStream(stream);
}

void PjesDsAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    restoreStateInformation(data, sizeInBytes);
}

bool PjesDsAudioProcessor::restoreStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return false;
    juce::ValueTree state = juce::ValueTree::readFromData(
        data, static_cast<size_t>(sizeInBytes));
    if (!state.isValid() || !state.hasType(apvts.state.getType()))
        return false;

    juce::Array<ParameterRange> parameterRanges;
    for (auto* parameter : apvts.processor.getParameters())
    {
        const auto* rangedParameter = dynamic_cast<const juce::RangedAudioParameter*>(parameter);
        if (rangedParameter == nullptr)
            return false;
        const auto& range = rangedParameter->getNormalisableRange();
        parameterRanges.add(ParameterRange {
            rangedParameter->getParameterID(), range.start, range.end, rangedParameter
        });
    }

    bool valuesAreNormalized = false;
    if (state.hasProperty("parameterValuesNormalized"))
    {
        double encoding = 0.0;
        if (!getFiniteNumericValue(state.getProperty("parameterValuesNormalized"), encoding)
            || encoding != 1.0)
            return false;
        valuesAreNormalized = true;
    }
    if (!hasValidParameterValues(state, parameterRanges, valuesAreNormalized))
        return false;

    if (valuesAreNormalized)
        for (int i = 0; i < state.getNumChildren(); ++i)
        {
            auto child = state.getChild(i);
            if (!child.hasType("PARAM"))
                continue;
            const auto id = child.getProperty("id").toString();
            const ParameterRange* parameterRange = nullptr;
            for (const auto& range : parameterRanges)
                if (range.id == id)
                {
                    parameterRange = &range;
                    break;
                }
            double normalizedValue = 0.0;
            if (parameterRange == nullptr
                || !getFiniteNumericValue(child.getProperty("value"), normalizedValue))
                return false;
            child.setProperty("value",
                              parameterRange->parameter->convertFrom0to1(
                                  static_cast<float>(normalizedValue)),
                              nullptr);
        }

    juce::ValueTree restoredSnapshots[2];
    int snapshotCount = 0;
    for (int i = 0; i < state.getNumChildren(); ++i)
    {
        const auto child = state.getChild(i);
        if (!child.hasType("Snapshot"))
            continue;
        if (snapshotCount >= 2 || !hasValidSnapshotValues(child, parameterRanges))
            return false;
        restoredSnapshots[snapshotCount++] = child.createCopy();
    }
    if (snapshotCount == 1)
        return false;

    const auto restoredPresetName = state.getProperty("presetName", presetName);
    apvts.replaceState(state);
    presetName = restoredPresetName;
    if (snapshotCount == 2)
    {
        snapshotA = restoredSnapshots[0];
        snapshotB = restoredSnapshots[1];
    }
    return true;
}

float PjesDsAudioProcessor::getInputLevel(int channel) const
{
    return juce::jlimit(-40.0f, 0.0f, channel == 0 ? inputPeakL.load() : inputPeakR.load());
}
float PjesDsAudioProcessor::getOutputLevel(int channel) const
{
    return juce::jlimit(-40.0f, 0.0f, channel == 0 ? outputPeakL.load() : outputPeakR.load());
}
float PjesDsAudioProcessor::getGainReductionDb() const { return gainReduction.load(); }
bool PjesDsAudioProcessor::isClipping() const { return clipping.load(); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PjesDsAudioProcessor();
}
