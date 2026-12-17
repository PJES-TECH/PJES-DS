#pragma once

#include <juce_dsp/juce_dsp.h>

namespace pjes
{
enum class DetectorBand
{
    high = 0,
    hiEnd,
    lowHi,
    midHi
};

class LinkwitzRileyBandpass
{
public:
    void prepare(double sampleRate, DetectorBand band);
    void reset();
    float process(float input) noexcept;

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
        float process(float x) noexcept;
    };

    void setBandpass(float lowHz, float highHz, float sampleRate);
    Biquad lowPassOne, lowPassTwo, highPassOne, highPassTwo;
};

struct StereoDetectorFilter
{
    LinkwitzRileyBandpass left;
    LinkwitzRileyBandpass right;
    void prepare(double sampleRate, DetectorBand band);
    void reset();
};
}
