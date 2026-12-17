#include "DeEsserEngine.h"
#include <algorithm>
#include <cmath>

namespace pjes
{
void DeEsserEngine::prepare(double sampleRate, int maximumBlockSize, int numChannels)
{
    baseSampleRate = sampleRate;
    channelCount = juce::jlimit(1, 2, numChannels);
    dryBuffer.setSize(channelCount, maximumBlockSize * 8, false, true, true);
    oversampledDryBuffer.setSize(channelCount, maximumBlockSize * 8, false, true, true);
    oversamplers.clear();
    oversamplers.reserve(4);
    oversamplers.emplace_back(nullptr);
    for (size_t i = 1; i < 4; ++i)
    {
        const size_t factor = 1ULL << i;
        oversamplers.emplace_back(std::make_unique<juce::dsp::Oversampling<float>>(
            static_cast<size_t>(channelCount), factor,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR,
            true, false));
        oversamplers.back()->initProcessing(static_cast<size_t>(maximumBlockSize));
        oversamplers.back()->reset();
    }
    reset();
}

void DeEsserEngine::reset() noexcept
{
    envelope = 0.0f;
    gainReductionDb = 0.0f;
    inputPeak = 0.0f;
    outputPeak = 0.0f;
    bypassGain = parameters.bypass ? 0.0f : 1.0f;
    for (auto& oversampler : oversamplers)
        if (oversampler != nullptr)
            oversampler->reset();
}

void DeEsserEngine::setParameters(const DeEsserParameters& newParameters) noexcept
{
    parameters = newParameters;
}

float DeEsserEngine::getInputPeak() const noexcept { return inputPeak; }
float DeEsserEngine::getOutputPeak() const noexcept { return outputPeak; }
float DeEsserEngine::getGainReductionDb() const noexcept { return gainReductionDb; }
bool DeEsserEngine::hasClipping() const noexcept { return clipping; }

int DeEsserEngine::getLatencyInSamples() const noexcept
{
    const int index = juce::jlimit(0, 3, parameters.oversampling);
    if (index == 0 || oversamplers[index] == nullptr)
        return 0;
    return juce::roundToInt(oversamplers[index]->getLatencyInSamples());
}

void DeEsserEngine::process(juce::AudioBuffer<float>& buffer) noexcept
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin(buffer.getNumChannels(), channelCount);
    if (numSamples == 0)
        return;

    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    float measuredInput = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        measuredInput = juce::jmax(measuredInput, buffer.getMagnitude(ch, 0, numSamples));
    inputPeak = juce::jmax(measuredInput, inputPeak * 0.985f);

    if (parameters.bypass)
    {
        bypassGain *= 0.9992f;
        for (int ch = 0; ch < numChannels; ++ch)
            for (int i = 0; i < numSamples; ++i)
                buffer.getWritePointer(ch)[i] *= bypassGain;
    }
    else
    {
        if (bypassGain < 1.0f)
            bypassGain = juce::jmin(1.0f, bypassGain + (1.0f - bypassGain) * 0.0008f);
        const int oversamplingIndex = juce::jlimit(0, 3, parameters.oversampling);
        const size_t factor = oversamplingIndex == 0 ? 1 : (1ULL << oversamplingIndex);
        effectiveSampleRate = baseSampleRate * static_cast<double>(factor);

        StereoDetectorFilter detectorOversampled;
        detectorOversampled.prepare(effectiveSampleRate, parameters.band);

        if (oversamplingIndex == 0)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float linkedDetector = 0.0f;
                if (numChannels == 1)
                    linkedDetector = std::abs(detectorOversampled.left.process(buffer.getReadPointer(0)[i]));
                else
                {
                    const float l = std::abs(detectorOversampled.left.process(buffer.getReadPointer(0)[i]));
                    const float r = std::abs(detectorOversampled.right.process(buffer.getReadPointer(1)[i]));
                    linkedDetector = juce::jmax(l, r);
                }

                const float detectorDb = linkedDetector > 1.0e-7f
                    ? juce::Decibels::gainToDecibels(linkedDetector, -120.0f)
                    : -120.0f;

                const float attackMs = 1.2f;
                const float releaseMs = 80.0f;
                const float coeff = detectorDb > envelope
                    ? std::exp(-1.0f / (effectiveSampleRate * attackMs * 0.001f))
                    : std::exp(-1.0f / (effectiveSampleRate * releaseMs * 0.001f));
                envelope = coeff * envelope + (1.0f - coeff) * detectorDb;

                const float threshold = parameters.thresholdDb;
                const float knee = juce::jlimit(1.0f, 20.0f, parameters.sharpnessDb);
                const float lower = threshold - knee * 0.5f;
                const float upper = threshold + knee * 0.5f;
                float above = 0.0f;
                if (envelope > upper)
                    above = envelope - threshold;
                else if (envelope > lower)
                {
                    const float x = (envelope - lower) / juce::jmax(knee, 0.001f);
                    const float smoothKnee = x * x;
                    above = smoothKnee * (envelope - threshold);
                }

                const float ratio = juce::jlimit(1.0f, 12.0f, parameters.ratio);
                float reductionDb = above > 0.0f ? -(above - above / ratio) : 0.0f;
                reductionDb = juce::jmin(0.0f, reductionDb);

                const float smoothing = reductionDb < gainReductionDb ? 0.999f : 0.995f;
                gainReductionDb = smoothing * gainReductionDb + (1.0f - smoothing) * reductionDb;
                const float gain = juce::Decibels::decibelsToGain(gainReductionDb);
                const float makeup = juce::Decibels::decibelsToGain(
                    juce::jlimit(-6.0f, 12.0f, parameters.makeupDb));

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float dry = dryBuffer.getReadPointer(ch)[i];
                    float processed = buffer.getReadPointer(ch)[i] * gain;
                    if (parameters.diff)
                        processed = dry - processed;
                    else if (parameters.filter)
                        processed = ch == 0
                            ? std::abs(detectorOversampled.left.process(buffer.getReadPointer(0)[i]))
                            : std::abs(detectorOversampled.right.process(buffer.getReadPointer(1)[i]));

                    processed *= makeup;
                    const float wet = juce::jlimit(0.0f, 1.0f, parameters.mix);
                    const float mixed = parameters.filter || parameters.diff
                        ? processed
                        : dry * (1.0f - wet) + processed * wet;
                    buffer.getWritePointer(ch)[i] = juce::jlimit(-4.0f, 4.0f, mixed);
                }
            }
        }
        else
        {
            auto& oversampler = *oversamplers[oversamplingIndex];
            juce::dsp::AudioBlock<float> inputBlock(buffer);
            auto oversampled = oversampler.processSamplesUp(
                juce::dsp::AudioBlock<const float>(inputBlock));
            const int oversampledSamples = static_cast<int>(oversampled.getNumSamples());

            for (int ch = 0; ch < numChannels; ++ch)
                oversampledDryBuffer.copyFrom(ch, 0, oversampled.getChannelPointer(ch),
                                              oversampledSamples);

            StereoDetectorFilter oversampleDetector;
            oversampleDetector.prepare(effectiveSampleRate, parameters.band);

            for (int i = 0; i < oversampledSamples; ++i)
            {
                float linkedDetector = 0.0f;
                if (numChannels == 1)
                    linkedDetector = std::abs(oversampleDetector.left.process(
                        oversampled.getChannelPointer(0)[i]));
                else
                {
                    const float l = std::abs(oversampleDetector.left.process(
                        oversampled.getChannelPointer(0)[i]));
                    const float r = std::abs(oversampleDetector.right.process(
                        oversampled.getChannelPointer(1)[i]));
                    linkedDetector = juce::jmax(l, r);
                }

                const float detectorDb = linkedDetector > 1.0e-7f
                    ? juce::Decibels::gainToDecibels(linkedDetector, -120.0f)
                    : -120.0f;
                const float attackMs = 1.2f;
                const float releaseMs = 80.0f;
                const float coeff = detectorDb > envelope
                    ? std::exp(-1.0f / (effectiveSampleRate * attackMs * 0.001f))
                    : std::exp(-1.0f / (effectiveSampleRate * releaseMs * 0.001f));
                envelope = coeff * envelope + (1.0f - coeff) * detectorDb;

                const float threshold = parameters.thresholdDb;
                const float knee = juce::jlimit(1.0f, 20.0f, parameters.sharpnessDb);
                const float lower = threshold - knee * 0.5f;
                const float upper = threshold + knee * 0.5f;
                float above = 0.0f;
                if (envelope > upper)
                    above = envelope - threshold;
                else if (envelope > lower)
                {
                    const float x = (envelope - lower) / juce::jmax(knee, 0.001f);
                    above = x * x * (envelope - threshold);
                }
                const float ratio = juce::jlimit(1.0f, 12.0f, parameters.ratio);
                float reductionDb = above > 0.0f ? -(above - above / ratio) : 0.0f;
                reductionDb = juce::jmin(0.0f, reductionDb);
                const float smoothing = reductionDb < gainReductionDb ? 0.999f : 0.995f;
                gainReductionDb = smoothing * gainReductionDb + (1.0f - smoothing) * reductionDb;
                const float gain = juce::Decibels::decibelsToGain(gainReductionDb);
                const float makeup = juce::Decibels::decibelsToGain(
                    juce::jlimit(-6.0f, 12.0f, parameters.makeupDb));
                const float wet = juce::jlimit(0.0f, 1.0f, parameters.mix);

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const float dry = oversampledDryBuffer.getReadPointer(ch)[i];
                    float processed = oversampled.getChannelPointer(ch)[i] * gain;
                    if (parameters.diff)
                        processed = dry - processed;
                    else if (parameters.filter)
                        processed = ch == 0
                            ? std::abs(oversampleDetector.left.process(dry))
                            : std::abs(oversampleDetector.right.process(dry));
                    processed *= makeup;
                    const float mixed = parameters.filter || parameters.diff
                        ? processed
                        : dry * (1.0f - wet) + processed * wet;
                    oversampled.getChannelPointer(ch)[i] = juce::jlimit(-4.0f, 4.0f, mixed);
                }
            }
            oversampler.processSamplesDown(inputBlock);
        }
    }

    float measuredOutput = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        measuredOutput = juce::jmax(measuredOutput, buffer.getMagnitude(ch, 0, numSamples));
        clipping = clipping || buffer.getMagnitude(ch, 0, numSamples) > 1.0f;
    }
    outputPeak = juce::jmax(measuredOutput, outputPeak * 0.985f);
}
}
