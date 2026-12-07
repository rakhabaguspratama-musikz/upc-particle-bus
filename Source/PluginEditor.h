#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class ParticleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ParticleLookAndFeel();

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override;
};

class UPCParticleBusAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit UPCParticleBusAudioProcessorEditor(UPCParticleBusAudioProcessor&);
    ~UPCParticleBusAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    UPCParticleBusAudioProcessor& audioProcessor;
    ParticleLookAndFeel customLaf;

    juce::Slider inputSlider;
    juce::Slider amountSlider;
    juce::Slider currentSlider;
    juce::Slider lowSlider;
    juce::Slider midSlider;
    juce::Slider highSlider;
    juce::Slider ceilingSlider;
    juce::ToggleButton bypassButton { "BYPASS" };

    juce::Label inputLabel { {}, "INPUT" };
    juce::Label amountLabel { {}, "AMOUNT" };
    juce::Label currentLabel { {}, "CURRENT" };
    juce::Label lowLabel { {}, "LOW" };
    juce::Label midLabel { {}, "MID" };
    juce::Label highLabel { {}, "HIGH" };
    juce::Label ceilingLabel { {}, "CEILING" };

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputAtt, amountAtt, currentAtt, lowAtt, midAtt, highAtt, ceilingAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;

    float displayedInputDb = -60.0f;
    float displayedGrDb = 0.0f;
    float driftL = 0.0f;
    float driftR = 0.0f;
    float pulsePhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UPCParticleBusAudioProcessorEditor)
};
