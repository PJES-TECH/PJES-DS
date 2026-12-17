#pragma once

#include "DSP/DeEsserEngine.h"
#include "Presets/FactoryPresets.h"
#include <JuceHeader.h>
#include <array>

class PjesDsAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    PjesDsAudioProcessor();
    ~PjesDsAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 16; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    void applyPreset(int index);
    void saveUserPreset(const juce::String& name);
    bool loadUserPreset(const juce::File& file);
    juce::String getCurrentPresetName() const;
    void captureSnapshot(bool isA);
    void recallSnapshot(bool isA);
    void copySnapshot(bool fromA);

    float getInputLevel(int channel) const;
    float getOutputLevel(int channel) const;
    float getGainReductionDb() const;
    bool isClipping() const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    bool restoreStateInformation(const void* data, int sizeInBytes);
    void timerCallback() override;

    juce::AudioProcessorValueTreeState apvts;
    pjes::DeEsserEngine engine;
    std::array<int, 4> latencySamplesForOversampling {};
    juce::ValueTree snapshotA { "Snapshot" };
    juce::ValueTree snapshotB { "Snapshot" };
    juce::String presetName { "Default Vocal" };
    std::atomic<float> inputPeakL { 0.0f }, inputPeakR { 0.0f };
    std::atomic<float> outputPeakL { 0.0f }, outputPeakR { 0.0f };
    std::atomic<float> gainReduction { 0.0f };
    std::atomic<bool> clipping { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PjesDsAudioProcessor)
};
