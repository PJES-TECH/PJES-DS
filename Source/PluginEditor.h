#pragma once

#include "PluginProcessor.h"
#include <JuceHeader.h>

class PjesDsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PjesDsLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider&) override;
};

class LevelMeter : public juce::Component, private juce::Timer
{
public:
    LevelMeter(PjesDsAudioProcessor& processor, bool inputMeter);
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override;
    PjesDsAudioProcessor& processor;
    bool inputMeter;
    float leftLevel = -40.0f, rightLevel = -40.0f;
};

class PjesDsAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PjesDsAudioProcessorEditor(PjesDsAudioProcessor&);
    ~PjesDsAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void loadPreset(int index);

    PjesDsAudioProcessor& processorRef;
    PjesDsLookAndFeel lookAndFeel;
    juce::Slider processing, mix, ratio, sharpness, makeup;
    juce::ComboBox presetCombo, oversampling;
    juce::TextButton bypass { "BYPASS" }, diff { "DIFF" }, filter { "FILTER" };
    juce::TextButton bandHigh { "HIGH" }, bandHiEnd { "HI-END" }, bandLowHi { "LOW-HI" }, bandMidHi { "MID-HI" };
    juce::TextButton buttonA { "A" }, buttonB { "B" }, copyButton { "COPY" };
    LevelMeter inputMeter, outputMeter;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment, diffAttachment, filterAttachment;
    bool activeA = true;
};
