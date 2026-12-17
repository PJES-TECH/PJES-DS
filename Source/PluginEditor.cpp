#include "PluginEditor.h"

PjesDsLookAndFeel::PjesDsLookAndFeel()
{
    setColour(juce::Slider::thumbColourId, juce::Colour(0xffc79a52));
    setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffd0a85d));
    setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff242a2c));
}

void PjesDsLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y,
                                         int width, int height,
                                         float sliderPosProportional,
                                         float rotaryStartAngle,
                                         float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(8.0f);
    auto centre = bounds.getCentre();
    auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;

    g.setColour(juce::Colour(0xff111517));
    g.fillEllipse(bounds);
    g.setColour(juce::Colour(0xff7e6a49));
    g.drawEllipse(bounds, 2.0f);

    juce::Path arc;
    arc.addCentredArc(centre.x, centre.y, radius - 5.0f, radius - 5.0f,
                      0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff555d5f));
    g.strokePath(arc, juce::PathStrokeType(3.0f));

    const float angle = rotaryStartAngle
        + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    juce::Path amber;
    amber.addCentredArc(centre.x, centre.y, radius - 5.0f, radius - 5.0f,
                        0.0f, rotaryStartAngle, angle, true);
    g.setColour(juce::Colour(0xffd39a45));
    g.strokePath(amber, juce::PathStrokeType(4.0f));

    auto knobBounds = bounds.reduced(radius * 0.22f);
    juce::ColourGradient metal(juce::Colour(0xff788083), knobBounds.getTopLeft(),
                               juce::Colour(0xff252a2b), knobBounds.getBottomRight(), false);
    g.setGradientFill(metal);
    g.fillEllipse(knobBounds);
    g.setColour(juce::Colour(0xff9da3a3));
    g.drawEllipse(knobBounds, 1.0f);

    juce::Point<float> pointer(0.0f, -radius * 0.45f);
    pointer = pointer.transformedBy(juce::AffineTransform::rotation(angle));
    g.setColour(juce::Colour(0xffffe0a0));
    g.drawLine(centre.x, centre.y, centre.x + pointer.x, centre.y + pointer.y, 2.0f);
}

LevelMeter::LevelMeter(PjesDsAudioProcessor& p, bool input)
    : processor(p), inputMeter(input) { startTimerHz(30); }

void LevelMeter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().reduced(4);
    g.setColour(juce::Colour(0xff171b1c));
    g.fillRoundedRectangle(r.toFloat(), 3.0f);
    g.setColour(juce::Colour(0xff68706f));
    g.drawRoundedRectangle(r.toFloat(), 3.0f, 1.0f);

    auto drawChannel = [&](float level, int y)
    {
        auto segments = juce::Rectangle<int>(r.getX() + 18, y, r.getWidth() - 24, 9);
        const int count = 20;
        const float normalised = juce::jlimit(0.0f, 1.0f, (level + 40.0f) / 40.0f);
        for (int i = 0; i < count; ++i)
        {
            auto seg = segments.removeFromLeft((segments.getWidth() - 2) / count).reduced(1);
            bool on = i / (float) count < normalised;
            if (i >= 17)
                g.setColour(on ? juce::Colours::red : juce::Colour(0xff3a1a18));
            else if (i >= 13)
                g.setColour(on ? juce::Colours::orange : juce::Colour(0xff3a321d));
            else
                g.setColour(on ? juce::Colour(0xff8ea66a) : juce::Colour(0xff26302a));
            g.fillRect(seg);
        }
    };
    drawChannel(leftLevel, r.getY() + 9);
    drawChannel(rightLevel, r.getY() + 31);

    g.setColour(juce::Colour(0xffd0c6a4));
    g.setFont(9.0f);
    g.drawText("L", r.getX() + 3, r.getY() + 8, 12, 10, juce::Justification::centred);
    g.drawText("R", r.getX() + 3, r.getY() + 30, 12, 10, juce::Justification::centred);

    g.drawText("0", r.getRight() - 13, r.getBottom() - 10, 10, 8, juce::Justification::right);
    g.drawText("-40", r.getX() + 18, r.getBottom() - 10, 24, 8, juce::Justification::left);
}

void LevelMeter::timerCallback()
{
    leftLevel = inputMeter ? processor.getInputLevel(0) : processor.getOutputLevel(0);
    rightLevel = inputMeter ? processor.getInputLevel(1) : processor.getOutputLevel(1);
    repaint();
}

PjesDsAudioProcessorEditor::PjesDsAudioProcessorEditor(PjesDsAudioProcessor& p)
    : AudioProcessorEditor(&p), processorRef(p),
      inputMeter(p, true), outputMeter(p, false)
{
    setLookAndFeel(&lookAndFeel);
    setSize(820, 540);
    setOpaque(true);

    auto configureSlider = [&](juce::Slider& slider)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 20);
        slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffeee3c3));
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff1d2223));
        addAndMakeVisible(slider);
    };
    configureSlider(processing);
    configureSlider(ratio);
    configureSlider(sharpness);
    configureSlider(makeup);
    configureSlider(mix);

    processing.setRange(-40.0f, 0.0f, 0.1f);
    ratio.setRange(1.0f, 12.0f, 0.1f);
    sharpness.setRange(1.0f, 20.0f, 0.1f);
    makeup.setRange(-6.0f, 12.0f, 0.1f);
    mix.setRange(0.0f, 100.0f, 0.1f);

    for (auto* s : { &processing, &ratio, &sharpness, &makeup, &mix })
    {
        juce::String suffix;
        if (s == &processing) suffix = " dB";
        if (s == &makeup) suffix = " dB";
        if (s == &mix) suffix = "%";
        if (s == &ratio) suffix = ":1";
        s->setTextValueSuffix(suffix);
    }

    for (auto* id : { "threshold", "ratio", "sharpness", "makeup", "mix" })
    {
        const juce::String idString(id);
        juce::Slider* slider = idString == juce::String("threshold") ? &processing
            : idString == juce::String("ratio") ? &ratio
            : idString == juce::String("sharpness") ? &sharpness
            : idString == juce::String("makeup") ? &makeup : &mix;
        sliderAttachments.add(new juce::AudioProcessorValueTreeState::SliderAttachment(
            processorRef.getAPVTS(), id, *slider));
    }

    presetCombo.setColour(juce::ComboBox::textColourId, juce::Colour(0xfff1e4c1));
    presetCombo.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff252b2c));
    for (int i = 0; i < pjes::getFactoryPresets().size(); ++i)
        presetCombo.addItem(pjes::getFactoryPresets()[i].name, i + 1);
    presetCombo.setSelectedId(1, juce::dontSendNotification);
    presetCombo.onChange = [this] { loadPreset(presetCombo.getSelectedId() - 1); };
    addAndMakeVisible(presetCombo);

    oversampling.addItemList({ "1x", "2x", "4x", "8x" }, 1);
    oversamplingAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            processorRef.getAPVTS(), "oversampling", oversampling);
    addAndMakeVisible(oversampling);

    for (auto* button : { &bypass, &diff, &filter, &bandHigh, &bandHiEnd, &bandLowHi, &bandMidHi,
                          &buttonA, &buttonB, &copyButton })
    {
        button->setClickingTogglesState(button != &copyButton);
        button->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff262c2d));
        button->setColour(juce::TextButton::textColourOffId, juce::Colour(0xffd9cfad));
        button->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        addAndMakeVisible(*button);
    }
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), "bypass", bypass);
    diffAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), "diff", diff);
    filterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processorRef.getAPVTS(), "filter", filter);

    bandHigh.onClick = [this] { processorRef.getAPVTS().getParameter("band")->setValueNotifyingHost(0.0f); };
    bandHiEnd.onClick = [this] { processorRef.getAPVTS().getParameter("band")->setValueNotifyingHost(1.0f / 3.0f); };
    bandLowHi.onClick = [this] { processorRef.getAPVTS().getParameter("band")->setValueNotifyingHost(2.0f / 3.0f); };
    bandMidHi.onClick = [this] { processorRef.getAPVTS().getParameter("band")->setValueNotifyingHost(1.0f); };

    buttonA.onClick = [this] { activeA = true; processorRef.recallSnapshot(true); buttonA.setToggleState(true, dontSendNotification); buttonB.setToggleState(false, dontSendNotification); };
    buttonB.onClick = [this] { activeA = false; processorRef.recallSnapshot(false); buttonB.setToggleState(true, dontSendNotification); buttonA.setToggleState(false, dontSendNotification); };
    copyButton.onClick = [this] { processorRef.copySnapshot(activeA); };

    buttonA.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(inputMeter);
    addAndMakeVisible(outputMeter);
    startTimerHz(30);
}

PjesDsAudioProcessorEditor::~PjesDsAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void PjesDsAudioProcessorEditor::timerCallback()
{
    const int band = juce::jlimit(0, 3,
        static_cast<int>(*processorRef.getAPVTS().getRawParameterValue("band")));
    bandHigh.setToggleState(band == 0, juce::dontSendNotification);
    bandHiEnd.setToggleState(band == 1, juce::dontSendNotification);
    bandLowHi.setToggleState(band == 2, juce::dontSendNotification);
    bandMidHi.setToggleState(band == 3, juce::dontSendNotification);
}

void PjesDsAudioProcessorEditor::loadPreset(int index)
{
    processorRef.applyPreset(index);
}

void PjesDsAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();
    juce::ColourGradient metal(juce::Colour(0xff4b5558), 0.0f, 0.0f,
                               juce::Colour(0xff30383a), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(metal);
    g.fillRect(bounds);

    g.setColour(juce::Colour(0xff1f2425));
    g.fillRect(bounds.removeFromBottom(48));

    g.setColour(juce::Colour(0xffd4a85c));
    g.drawRect(getLocalBounds(), 3.0f);
    g.setColour(juce::Colour(0xff202425));
    g.fillRoundedRectangle(juce::Rectangle<float>(12, 12, 86, 42), 4.0f);
    g.setColour(juce::Colour(0xffd7b66f));
    g.drawRoundedRectangle(juce::Rectangle<float>(12, 12, 86, 42), 4.0f, 2.0f);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.setColour(juce::Colour(0xffefd7a0));
    g.drawText("PJES DS", 12, 12, 86, 42, juce::Justification::centred);

    g.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    g.setColour(juce::Colour(0xffeee4c6));
    g.drawText("PJES DE-ESSER", 110, 15, 600, 38, juce::Justification::centred);

    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.setColour(juce::Colour(0xffd4c69e));
    g.drawText("PJES DS \xE2\x80\xA2 ANALOGUE CLASSIC DE-ESSER \xE2\x80\xA2 BRITISH SERIES",
               100, getHeight() - 35, 620, 12, juce::Justification::centred);
    g.setFont(9.0f);
    g.drawText("STUDIO OUTBOARD EMULATION", 100, getHeight() - 20, 620, 10,
               juce::Justification::centred);

    auto screw = [&](int x, int y)
    {
        g.setColour(juce::Colour(0xff202425));
        g.fillEllipse(static_cast<float>(x), static_cast<float>(y), 16.0f, 16.0f);
        g.setColour(juce::Colour(0xff9d9c90));
        g.drawEllipse(static_cast<float>(x), static_cast<float>(y), 16.0f, 16.0f, 1.0f);
        g.drawLine(static_cast<float>(x + 3), static_cast<float>(y + 8),
                   static_cast<float>(x + 13), static_cast<float>(y + 8), 1.0f);
    };
    screw(9, 9); screw(getWidth() - 25, 9); screw(9, getHeight() - 57); screw(getWidth() - 25, getHeight() - 57);

    auto sectionLabel = [&](juce::Rectangle<int> r, const juce::String& text)
    {
        g.setColour(juce::Colour(0xffdbca9f));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText(text, r, juce::Justification::centredTop);
    };
    sectionLabel({ 40, 72, 170, 18 }, "INPUT LEVEL");
    sectionLabel({ 610, 72, 170, 18 }, "OUTPUT LEVEL");
    sectionLabel({ 230, 65, 360, 20 }, "PRESET / A-B");
    sectionLabel({ 230, 205, 360, 20 }, "PROCESSING");
}

void PjesDsAudioProcessorEditor::resized()
{
    presetCombo.setBounds(260, 92, 230, 28);
    oversampling.setBounds(510, 92, 70, 28);
    buttonA.setBounds(260, 126, 42, 28);
    buttonB.setBounds(306, 126, 42, 28);
    copyButton.setBounds(352, 126, 58, 28);
    bypass.setBounds(690, 115, 90, 38);
    diff.setBounds(690, 225, 90, 32);
    filter.setBounds(690, 264, 90, 32);

    inputMeter.setBounds(40, 95, 170, 80);
    outputMeter.setBounds(610, 95, 170, 80);

    processing.setBounds(350, 230, 150, 150);
    ratio.setBounds(220, 330, 120, 120);
    sharpness.setBounds(610, 330, 120, 120);
    makeup.setBounds(470, 350, 120, 100);
    mix.setBounds(340, 380, 120, 100);

    bandHigh.setBounds(90, 230, 95, 36);
    bandHiEnd.setBounds(90, 270, 95, 36);
    bandLowHi.setBounds(90, 310, 95, 36);
    bandMidHi.setBounds(90, 350, 95, 36);
}
