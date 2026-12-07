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
};

class BandPushPullControl : public juce::Component
{
public:
    BandPushPullControl(juce::AudioProcessorValueTreeState& state,
                        const juce::String& paramId,
                        const juce::String& bandTitle,
                        float targetCenterNorm);

    void setLiveGainReductionDb(float grDb);
    void paint(juce::Graphics& g) override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

private:
    void setValueFromMouseX(float mouseX);

    juce::RangedAudioParameter* param = nullptr;
    juce::ParameterAttachment attachment;
    juce::String title;
    float targetNorm = 0.5f;
    float currentEqDb = 0.0f;
    float liveGrDb = 0.0f;
    bool isDragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BandPushPullControl)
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
    juce::Slider ceilingSlider;
    juce::ToggleButton bypassButton { "BYPASS" };

    juce::Label inputLabel { {}, "INPUT" };
    juce::Label amountLabel { {}, "AMOUNT" };
    juce::Label currentLabel { {}, "CURRENT" };
    juce::Label ceilingLabel { {}, "CEILING" };

    BandPushPullControl highBandControl;
    BandPushPullControl midBandControl;
    BandPushPullControl lowBandControl;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> inputAtt, amountAtt, currentAtt, ceilingAtt;
    std::unique_ptr<ButtonAttachment> bypassAtt;

    float displayedInputDb = -60.0f;
    float displayedGrDb = 0.0f;
    float displayedBandGr[3] { 0.0f, 0.0f, 0.0f };
    float driftL = 0.0f;
    float driftR = 0.0f;
    float pulsePhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UPCParticleBusAudioProcessorEditor)
};
