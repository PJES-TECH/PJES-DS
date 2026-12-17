#pragma once

#include "DetectorFilters.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <memory>
#include <vector>

namespace pjes
{
struct DeEsserParameters
{
    float thresholdDb = -20.0f;
    float ratio = 4.0f;
    float sharpnessDb = 10.0f;
    float makeupDb = 0.0f;
    float mix = 1.0f;
    int oversampling = 0;
    DetectorBand band = DetectorBand::high;
    bool diff = false;
    bool filter = false;
    bool bypass = false;
};

class DeEsserEngine
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int numChannels);
    void reset() noexcept;
    void setParameters(const DeEsserParameters& newParameters) noexcept;
    void process(juce::AudioBuffer<float>& buffer) noexcept;
    float getInputPeak() const noexcept;
    float getOutputPeak() const noexcept;
    float getGainReductionDb() const noexcept;
    bool hasClipping() const noexcept;
    int getLatencyInSamples() const noexcept;

private:
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> oversampledDryBuffer;
    DeEsserParameters parameters;
    double baseSampleRate = 44100.0;
    double effectiveSampleRate = 44100.0;
    int channelCount = 2;
    int lastOversamplingIndex = -1;
    int lastBand = -1;
    float envelope = 0.0f;
    float gainReductionDb = 0.0f;
    float inputPeak = 0.0f;
    float outputPeak = 0.0f;
    float bypassGain = 1.0f;
    bool clipping = false;
    std::vector<std::unique_ptr<juce::dsp::Oversampling<float>>> oversamplers;
};
}
