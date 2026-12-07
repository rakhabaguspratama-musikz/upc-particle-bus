#include "PluginEditor.h"
#include <cmath>

ParticleLookAndFeel::ParticleLookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xFFE8D8B0));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0x66141418));
}

void ParticleLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                           juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(6.0f);
    const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const bool isHero = slider.getName() == "HERO";
    const juce::Colour accent = isHero ? juce::Colour(0xFFFFB347) : juce::Colour(0xFF4CE0B3);

    // Outer track arc
    juce::Path bgArc;
    bgArc.addCentredArc(centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                        0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xFF262730));
    g.strokePath(bgArc, juce::PathStrokeType(isHero ? 5.0f : 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active value arc
    juce::Path valArc;
    valArc.addCentredArc(centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                         0.0f, rotaryStartAngle, angle, true);
    g.setColour(accent);
    g.strokePath(valArc, juce::PathStrokeType(isHero ? 5.0f : 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Metallic obsidian dial cap
    const float innerR = radius * 0.76f;
    juce::ColourGradient grad(juce::Colour(0xFF2B2C36), centre.x, centre.y - innerR,
                              juce::Colour(0xFF101116), centre.x, centre.y + innerR, false);
    g.setGradientFill(grad);
    g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);

    g.setColour(juce::Colour(0xFF4A473E));
    g.drawEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.2f);

    // Indicator pointer
    juce::Path pointer;
    const float pointerLength = innerR * 0.65f;
    const float pointerThickness = isHero ? 3.2f : 2.2f;
    pointer.addRoundedRectangle(-pointerThickness * 0.5f, -innerR + 4.0f, pointerThickness, pointerLength, 1.5f);
    pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    g.setColour(accent);
    g.fillPath(pointer);
}

void ParticleLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float, float,
                                           juce::Slider::SliderStyle, juce::Slider&)
{
    const float trackX = x + width * 0.5f - 2.0f;
    g.setColour(juce::Colour(0xFF23242C));
    g.fillRoundedRectangle(trackX, static_cast<float>(y), 4.0f, static_cast<float>(height), 2.0f);

    // Center 0 dB tick
    const float midY = y + height * 0.5f;
    g.setColour(juce::Colour(0xFF555248));
    g.fillRect(trackX - 5.0f, midY - 0.5f, 14.0f, 1.0f);

    // Fill from center to thumb
    g.setColour(juce::Colour(0xFFD9A74A));
    const float topY = std::min(midY, sliderPos);
    const float barH = std::abs(sliderPos - midY);
    g.fillRoundedRectangle(trackX, topY, 4.0f, barH, 2.0f);

    // Gold fader cap
    g.setColour(juce::Colour(0xFFF2D184));
    g.fillRoundedRectangle(trackX - 7.0f, sliderPos - 4.0f, 18.0f, 8.0f, 2.5f);
}

UPCParticleBusAudioProcessorEditor::UPCParticleBusAudioProcessorEditor(UPCParticleBusAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    setLookAndFeel(&customLaf);
    setSize(680, 440);

    auto setupRotary = [this](juce::Slider& s, juce::Label& l, const juce::String& suffix, bool isHero)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
        s.setTextValueSuffix(suffix);
        if (isHero)
            s.setName("HERO");
        addAndMakeVisible(s);

        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
        l.setColour(juce::Label::textColourId, juce::Colour(0xFFC8BA98));
        addAndMakeVisible(l);
    };

    auto setupVertical = [this](juce::Slider& s, juce::Label& l)
    {
        s.setSliderStyle(juce::Slider::LinearVertical);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
        s.setTextValueSuffix(" dB");
        addAndMakeVisible(s);

        l.setJustificationType(juce::Justification::centred);
        l.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        l.setColour(juce::Label::textColourId, juce::Colour(0xFFC8BA98));
        addAndMakeVisible(l);
    };

    setupRotary(inputSlider, inputLabel, " dB", false);
    setupRotary(amountSlider, amountLabel, " %", true);
    setupRotary(currentSlider, currentLabel, " %", false);
    setupRotary(ceilingSlider, ceilingLabel, " dB", false);

    setupVertical(lowSlider, lowLabel);
    setupVertical(midSlider, midLabel);
    setupVertical(highSlider, highLabel);

    bypassButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xFFD9A74A));
    bypassButton.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xFFFFB347));
    addAndMakeVisible(bypassButton);

    inputAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "inputGain", inputSlider);
    amountAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "amount", amountSlider);
    currentAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "current", currentSlider);
    lowAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "lowGain", lowSlider);
    midAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "midGain", midSlider);
    highAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "highGain", highSlider);
    ceilingAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "ceiling", ceilingSlider);
    bypassAtt = std::make_unique<ButtonAttachment>(audioProcessor.apvts, "bypass", bypassButton);

    startTimerHz(30);
}

UPCParticleBusAudioProcessorEditor::~UPCParticleBusAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void UPCParticleBusAudioProcessorEditor::timerCallback()
{
    const float rawIn = audioProcessor.inputRmsDb.load();
    const float rawGr = audioProcessor.limiterGrDb.load();
    displayedInputDb = 0.75f * displayedInputDb + 0.25f * rawIn;
    displayedGrDb = 0.70f * displayedGrDb + 0.30f * rawGr;
    driftL = audioProcessor.stochasticActivityL.load();
    driftR = audioProcessor.stochasticActivityR.load();
    pulsePhase += 0.08f;
    repaint();
}

void UPCParticleBusAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Deep obsidian radial backdrop
    juce::ColourGradient bg(juce::Colour(0xFF191A22), getWidth() * 0.5f, getHeight() * 0.42f,
                            juce::Colour(0xFF0B0B0E), 0.0f, 0.0f, true);
    g.setGradientFill(bg);
    g.fillAll();

    // Subtle brushed-gold outer border
    g.setColour(juce::Colour(0xFF3E382C));
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(4.0f), 8.0f, 1.5f);

    // Header Title
    g.setColour(juce::Colour(0xFFF0D496));
    g.setFont(juce::Font(juce::FontOptions(17.0f, juce::Font::bold)));
    g.drawText("UP-C PARTICLE BUS", 24, 14, 300, 24, juce::Justification::left);

    g.setColour(juce::Colour(0xFF8C8472));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    g.drawText("STOCHASTIC MIX-BUS PROCESSOR  |  UP-C STUDIOS", 24, 34, 340, 18, juce::Justification::left);

    // Glowing Plasma Core Halo behind central AMOUNT dial
    const float energyNorm = juce::jlimit(0.0f, 1.0f, (displayedInputDb + 30.0f) / 22.0f);
    const float haloRadius = 92.0f + 10.0f * energyNorm * std::sin(pulsePhase);
    const float cx = getWidth() * 0.5f;
    const float cy = 158.0f;

    juce::ColourGradient halo(juce::Colour(0x44FFB347).withAlpha(0.18f + 0.22f * energyNorm), cx, cy,
                              juce::Colours::transparentBlack, cx + haloRadius, cy, true);
    g.setGradientFill(halo);
    g.fillEllipse(cx - haloRadius, cy - haloRadius, haloRadius * 2.0f, haloRadius * 2.0f);

    // Left Input Calibration Meter with Sweet-Spot Target Zone (-14 to -10 dBFS)
    const juce::Rectangle<float> inMeterRect(34.0f, 74.0f, 18.0f, 250.0f);
    g.setColour(juce::Colour(0xFF14151B));
    g.fillRoundedRectangle(inMeterRect, 4.0f);
    g.setColour(juce::Colour(0xFF33343E));
    g.drawRoundedRectangle(inMeterRect, 4.0f, 1.0f);

    const float normIn = juce::jlimit(0.0f, 1.0f, (displayedInputDb + 36.0f) / 36.0f);
    const float fillH = inMeterRect.getHeight() * normIn;
    const bool inSweetSpot = (displayedInputDb >= -14.5f && displayedInputDb <= -9.5f);
    g.setColour(inSweetSpot ? juce::Colour(0xFF4CE0B3) : juce::Colour(0xFFFFB347));
    g.fillRoundedRectangle(inMeterRect.getX() + 2.0f, inMeterRect.getBottom() - fillH,
                           inMeterRect.getWidth() - 4.0f, fillH, 3.0f);

    // Sweet-spot target brackets (-14 to -10 dBFS)
    const float sweetTop = inMeterRect.getBottom() - inMeterRect.getHeight() * ((-10.0f + 36.0f) / 36.0f);
    const float sweetBot = inMeterRect.getBottom() - inMeterRect.getHeight() * ((-14.0f + 36.0f) / 36.0f);
    g.setColour(juce::Colour(0xFF4CE0B3));
    g.drawRect(inMeterRect.getX() - 3.0f, sweetTop, inMeterRect.getWidth() + 6.0f, sweetBot - sweetTop, 1.5f);

    g.setColour(juce::Colour(0xFF9E9684));
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("TARGET", 20, 328, 46, 14, juce::Justification::centred);

    // Right Limiter Gain Reduction (GR) Meter
    const juce::Rectangle<float> grMeterRect(getWidth() - 52.0f, 74.0f, 18.0f, 250.0f);
    g.setColour(juce::Colour(0xFF14151B));
    g.fillRoundedRectangle(grMeterRect, 4.0f);
    g.setColour(juce::Colour(0xFF33343E));
    g.drawRoundedRectangle(grMeterRect, 4.0f, 1.0f);

    const float normGr = juce::jlimit(0.0f, 1.0f, displayedGrDb / 12.0f);
    const float grH = grMeterRect.getHeight() * normGr;
    g.setColour(juce::Colour(0xFFFF5E5B));
    g.fillRoundedRectangle(grMeterRect.getX() + 2.0f, grMeterRect.getY(),
                           grMeterRect.getWidth() - 4.0f, grH, 3.0f);

    g.setColour(juce::Colour(0xFF9E9684));
    g.drawText("GR", getWidth() - 62, 328, 38, 14, juce::Justification::centred);

    // Dual-Mono Stochastic Drift L/R Live Tolerance Bars
    const float stocCenterX = 165.0f;
    const float stocY = 304.0f;
    g.setColour(juce::Colour(0xFF4CE0B3).withAlpha(0.75f));
    g.fillRoundedRectangle(stocCenterX - 24.0f, stocY - std::abs(driftL) * 14.0f, 8.0f, 4.0f + std::abs(driftL) * 14.0f, 2.0f);
    g.fillRoundedRectangle(stocCenterX + 16.0f, stocY - std::abs(driftR) * 14.0f, 8.0f, 4.0f + std::abs(driftR) * 14.0f, 2.0f);
}

void UPCParticleBusAudioProcessorEditor::resized()
{
    bypassButton.setBounds(getWidth() - 104, 18, 84, 24);

    // Left Column: Input Trim & Dual-Mono Stochastic Current
    inputLabel.setBounds(74, 72, 90, 16);
    inputSlider.setBounds(74, 88, 90, 96);

    currentLabel.setBounds(74, 206, 90, 16);
    currentSlider.setBounds(74, 222, 90, 96);

    // Center Hero: AMOUNT Dial + 3-Band Balance Sliders
    amountLabel.setBounds(265, 68, 150, 18);
    amountSlider.setBounds(265, 86, 150, 154);

    lowLabel.setBounds(225, 256, 64, 16);
    lowSlider.setBounds(225, 272, 64, 134);

    midLabel.setBounds(308, 256, 64, 16);
    midSlider.setBounds(308, 272, 64, 134);

    highLabel.setBounds(391, 256, 64, 16);
    highSlider.setBounds(391, 272, 64, 134);

    // Right Column: Output Limiter Ceiling (-2.0 dB default)
    ceilingLabel.setBounds(514, 138, 90, 16);
    ceilingSlider.setBounds(514, 154, 90, 96);
}
