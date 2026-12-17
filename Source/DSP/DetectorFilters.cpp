#include "DetectorFilters.h"
#include <cmath>

namespace pjes
{
float LinkwitzRileyBandpass::Biquad::process(float x) noexcept
{
    const float y = b0 * x + z1;
    z1 = b1 * x - a1 * y + z2;
    z2 = b2 * x - a2 * y;
    return y;
}

void LinkwitzRileyBandpass::setBandpass(float lowHz, float highHz, float sampleRate)
{
    // Stable RBJ-derived 2nd-order low/high pass stages. Cascading a low-pass
    // and high-pass pair gives a robust band-limited detector.
    auto makeLow = [sampleRate](float hz)
    {
        const float w = juce::jmin(juce::MathConstants<float>::pi * 0.98f,
                                   2.0f * juce::MathConstants<float>::pi * hz / sampleRate);
        const float c = std::cos(w);
        const float s = std::sin(w);
        const float q = 0.70710678f;
        const float alpha = s / (2.0f * q);
        LinkwitzRileyBandpass::Biquad b;
        b.b0 = ((1.0f - c) * 0.5f) / (1.0f + alpha);
        b.b1 = (1.0f - c) / (1.0f + alpha);
        b.b2 = b.b0;
        b.a1 = (-2.0f * c) / (1.0f + alpha);
        b.a2 = (1.0f - alpha) / (1.0f + alpha);
        return b;
    };

    auto makeHigh = [sampleRate](float hz)
    {
        const float w = juce::jmin(juce::MathConstants<float>::pi * 0.98f,
                                   2.0f * juce::MathConstants<float>::pi * hz / sampleRate);
        const float c = std::cos(w);
        const float s = std::sin(w);
        const float q = 0.70710678f;
        const float alpha = s / (2.0f * q);
        LinkwitzRileyBandpass::Biquad b;
        b.b0 = ((1.0f + c) * 0.5f) / (1.0f + alpha);
        b.b1 = -(1.0f + c) / (1.0f + alpha);
        b.b2 = b.b0;
        b.a1 = (-2.0f * c) / (1.0f + alpha);
        b.a2 = (1.0f - alpha) / (1.0f + alpha);
        return b;
    };

    highPassOne = makeHigh(lowHz);
    highPassTwo = makeHigh(lowHz);
    lowPassOne = makeLow(highHz);
    lowPassTwo = makeLow(highHz);
}

void LinkwitzRileyBandpass::prepare(double sampleRate, DetectorBand band)
{
    float low = 5000.0f, high = 10000.0f;
    switch (band)
    {
        case DetectorBand::high: low = 5000.0f; high = 10000.0f; break;
        case DetectorBand::hiEnd: low = 5000.0f; high = 20000.0f; break;
        case DetectorBand::lowHi: low = 1000.0f; high = 4000.0f; break;
        case DetectorBand::midHi: low = 2000.0f; high = 4000.0f; break;
    }
    setBandpass(juce::jmin(low, static_cast<float>(sampleRate * 0.45)),
                juce::jmin(high, static_cast<float>(sampleRate * 0.45)), static_cast<float>(sampleRate));
}

void LinkwitzRileyBandpass::reset()
{
    for (auto* b : { &lowPassOne, &lowPassTwo, &highPassOne, &highPassTwo })
        b->z1 = b->z2 = 0.0f;
}

float LinkwitzRileyBandpass::process(float input) noexcept
{
    float y = highPassOne.process(input);
    y = highPassTwo.process(y);
    y = lowPassOne.process(y);
    return lowPassTwo.process(y);
}

void StereoDetectorFilter::prepare(double sampleRate, DetectorBand band)
{
    left.prepare(sampleRate, band);
    right.prepare(sampleRate, band);
}
void StereoDetectorFilter::reset()
{
    left.reset();
    right.reset();
}
}
