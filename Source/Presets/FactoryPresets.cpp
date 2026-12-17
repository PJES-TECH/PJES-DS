#include "FactoryPresets.h"

namespace pjes
{
const juce::Array<Preset>& getFactoryPresets()
{
    static juce::Array<Preset> presets;
    if (presets.isEmpty())
    {
        presets.add({ "Default Vocal", -20.0f, 4.0f, 10.0f, 0.0f, 100.0f, 0, 1 });
        presets.add({ "Gentle Vocal", -24.0f, 2.0f, 14.0f, 0.5f, 85.0f, 0, 1 });
        presets.add({ "Female Vocal", -21.0f, 5.0f, 9.0f, 1.0f, 100.0f, 1, 2 });
        presets.add({ "Male Vocal", -18.0f, 3.5f, 12.0f, 0.0f, 95.0f, 2, 1 });
        presets.add({ "Bright Vocal", -17.0f, 6.0f, 8.0f, 1.5f, 100.0f, 0, 2 });
        presets.add({ "Aggressive Sibilance", -14.0f, 9.0f, 6.0f, 2.0f, 100.0f, 0, 2 });
        presets.add({ "Smooth Spoken Word", -23.0f, 3.0f, 16.0f, 0.0f, 90.0f, 0, 1 });
        presets.add({ "Podcast Voice", -21.0f, 3.5f, 13.0f, 1.0f, 95.0f, 2, 1 });
        presets.add({ "Broadcast Voice", -19.0f, 4.5f, 11.0f, 0.5f, 100.0f, 3, 1 });
        presets.add({ "Airy Vocal", -25.0f, 2.5f, 18.0f, 1.5f, 80.0f, 1, 2 });
        presets.add({ "Harsh Vocal", -16.0f, 7.0f, 7.0f, 0.5f, 100.0f, 3, 2 });
        presets.add({ "Acoustic Guitar", -28.0f, 2.0f, 15.0f, 0.0f, 70.0f, 1, 1 });
        presets.add({ "Electric Guitar", -22.0f, 4.0f, 10.0f, 0.0f, 85.0f, 3, 1 });
        presets.add({ "Drum Overheads", -26.0f, 3.0f, 12.0f, 0.5f, 75.0f, 1, 2 });
        presets.add({ "Mix Bus", -30.0f, 1.8f, 18.0f, 0.0f, 60.0f, 1, 2 });
    }
    return presets;
}
}
