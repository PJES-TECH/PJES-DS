#pragma once

#include <juce_core/juce_core.h>

namespace pjes
{
struct Preset
{
    juce::String name;
    float threshold = -20.0f;
    float ratio = 4.0f;
    float sharpness = 10.0f;
    float makeup = 0.0f;
    float mix = 100.0f;
    int band = 0;
    int oversampling = 0;
};

const juce::Array<Preset>& getFactoryPresets();
}
