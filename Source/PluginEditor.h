#pragma once
#include "PluginProcessor.h"

class RackLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h,
                          float pos, float startAngle, float endAngle,
                          juce::Slider&) override;
    juce::Colour ring = juce::Colour(0xff2fd6c4);
};

class ConcertChorusEditor : public juce::AudioProcessorEditor,
                            private juce::Timer
{
public:
    explicit ConcertChorusEditor(ConcertChorusProcessor&);
    ~ConcertChorusEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void placeKnob(juce::Slider&, juce::Label&, int x, int y);
    void drawVoiceBars(juce::Graphics&, juce::Rectangle<int>);
    void drawMeter(juce::Graphics&, juce::Rectangle<int>, float level, juce::Colour);

    ConcertChorusProcessor& proc;
    RackLookAndFeel look;

    juce::Slider sizeKnob, mixKnob, genderKnob, spreadKnob,
                 formantKnob, vibratoKnob, roomKnob, outKnob;
    juce::Label sizeLabel, mixLabel, genderLabel, spreadLabel,
                formantLabel, vibratoLabel, roomLabel, outLabel;

    using Att = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Att> sizeAtt, mixAtt, genderAtt, spreadAtt,
                         formantAtt, vibratoAtt, roomAtt, outAtt;

    float meterIn = 0.0f, meterOut = 0.0f;
    std::array<float, ConcertChorusProcessor::kMaxVoices> shown{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ConcertChorusEditor)
};
