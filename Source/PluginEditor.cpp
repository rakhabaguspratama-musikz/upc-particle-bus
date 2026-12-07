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

// ==============================================================================
// BandPushPullControl: Horizontal Push/Pull EQ + Live GR Target Bracket Bar
// ==============================================================================
BandPushPullControl::BandPushPullControl(juce::AudioProcessorValueTreeState& state,
                                         const juce::String& paramId,
                                         const juce::String& bandTitle,
                                         float targetCenterNorm)
    : param(state.getParameter(paramId)),
      attachment(*param, [this](float newVal)
      {
          currentEqDb = newVal;
          repaint();
      }),
      title(bandTitle),
      targetNorm(targetCenterNorm)
{
    setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    attachment.sendInitialUpdate();
}

void BandPushPullControl::setLiveGainReductionDb(float grDb)
{
    if (std::abs(liveGrDb - grDb) > 0.01f)
    {
        liveGrDb = grDb;
        repaint();
    }
}

void BandPushPullControl::setValueFromMouseX(float mouseX)
{
    const float trackX = 6.0f;
    const float trackW = static_cast<float>(getWidth()) - 12.0f;
    if (trackW <= 1.0f)
        return;

    const float norm = juce::jlimit(0.0f, 1.0f, (mouseX - trackX) / trackW);
    const float rawDb = juce::jmap(norm, -6.0f, 6.0f);
    const float snappedDb = std::round(rawDb * 10.0f) * 0.1f;
    attachment.setValueAsPartOfGesture(snappedDb);
}

void BandPushPullControl::mouseDown(const juce::MouseEvent& e)
{
    isDragging = true;
    attachment.beginGesture();
    setValueFromMouseX(e.position.x);
}

void BandPushPullControl::mouseDrag(const juce::MouseEvent& e)
{
    if (isDragging)
        setValueFromMouseX(e.position.x);
}

void BandPushPullControl::mouseUp(const juce::MouseEvent&)
{
    if (isDragging)
    {
        isDragging = false;
        attachment.endGesture();
        repaint();
    }
}

void BandPushPullControl::mouseDoubleClick(const juce::MouseEvent&)
{
    attachment.beginGesture();
    attachment.setValueAsPartOfGesture(0.0f);
    attachment.endGesture();
    repaint();
}

void BandPushPullControl::paint(juce::Graphics& g)
{
    const float w = static_cast<float>(getWidth());
    const juce::Rectangle<float> trackRect(6.0f, 5.0f, w - 12.0f, 16.0f);

    // Dark recessed horizontal meter/EQ bar
    g.setColour(juce::Colour(0xFF131419));
    g.fillRoundedRectangle(trackRect, 3.0f);
    g.setColour(juce::Colour(0xFF282933));
    g.drawRoundedRectangle(trackRect, 3.0f, 1.0f);

    // Live Band Gain Reduction / Energy Fill (0 to 6 dB full scale)
    const float grNorm = juce::jlimit(0.0f, 1.0f, liveGrDb / 6.0f);
    const float inTargetMin = targetNorm - 0.08f;
    const float inTargetMax = targetNorm + 0.08f;
    const bool hitTarget = (grNorm >= inTargetMin && grNorm <= inTargetMax);

    if (grNorm > 0.002f)
    {
        const float fillW = (trackRect.getWidth() - 4.0f) * grNorm;
        g.setColour(hitTarget ? juce::Colour(0xFF39D99B).withAlpha(0.85f)
                              : juce::Colour(0xFF289672).withAlpha(0.65f));
        g.fillRoundedRectangle(trackRect.getX() + 2.0f, trackRect.getY() + 2.0f,
                               fillW, trackRect.getHeight() - 4.0f, 2.0f);
    }

    // Center 0.0 dB EQ reference tick
    const float centerX = trackRect.getCentreX();
    g.setColour(juce::Colour(0xFF4F4C42));
    g.fillRect(centerX - 0.5f, trackRect.getY() + 2.0f, 1.0f, trackRect.getHeight() - 4.0f);

    // Push/Pull EQ Offset Bar & Thumb (-6 dB to +6 dB)
    const float eqNorm = juce::jlimit(0.0f, 1.0f, (currentEqDb + 6.0f) / 12.0f);
    const float eqThumbX = trackRect.getX() + eqNorm * trackRect.getWidth();

    if (std::abs(currentEqDb) > 0.05f)
    {
        g.setColour(juce::Colour(0xFFFFB347).withAlpha(0.45f));
        const float leftX = std::min(centerX, eqThumbX);
        const float spanW = std::abs(eqThumbX - centerX);
        g.fillRect(leftX, trackRect.getBottom() - 3.5f, spanW, 2.5f);
    }

    // Gold EQ position needle
    g.setColour(isDragging ? juce::Colour(0xFFFFD27D) : juce::Colour(0xFFD9A74A));
    g.fillRoundedRectangle(eqThumbX - 1.5f, trackRect.getY() + 1.0f, 3.0f, trackRect.getHeight() - 2.0f, 1.5f);

    // Signature Open-Top/Bottom Emerald Target Brackets ([  ])
    const float bracketW = 30.0f;
    const float bracketCenterX = trackRect.getX() + targetNorm * trackRect.getWidth();
    const juce::Rectangle<float> bRect(bracketCenterX - bracketW * 0.5f,
                                       trackRect.getY() - 3.5f,
                                       bracketW,
                                       trackRect.getHeight() + 7.0f);
    const float hookLen = 5.5f;
    const float r = 3.5f;

    juce::Path brackets;
    // Left C-bracket
    brackets.startNewSubPath(bRect.getX() + hookLen, bRect.getY());
    brackets.lineTo(bRect.getX() + r, bRect.getY());
    brackets.quadraticTo(bRect.getX(), bRect.getY(), bRect.getX(), bRect.getY() + r);
    brackets.lineTo(bRect.getX(), bRect.getBottom() - r);
    brackets.quadraticTo(bRect.getX(), bRect.getBottom(), bRect.getX() + r, bRect.getBottom());
    brackets.lineTo(bRect.getX() + hookLen, bRect.getBottom());

    // Right C-bracket
    brackets.startNewSubPath(bRect.getRight() - hookLen, bRect.getY());
    brackets.lineTo(bRect.getRight() - r, bRect.getY());
    brackets.quadraticTo(bRect.getRight(), bRect.getY(), bRect.getRight(), bRect.getY() + r);
    brackets.lineTo(bRect.getRight(), bRect.getBottom() - r);
    brackets.quadraticTo(bRect.getRight(), bRect.getBottom(), bRect.getRight() - r, bRect.getBottom());
    brackets.lineTo(bRect.getRight() - hookLen, bRect.getBottom());

    g.setColour(hitTarget ? juce::Colour(0xFF4CE0B3) : juce::Colour(0xFF1F9D6E));
    g.strokePath(brackets, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Bottom Row: Band Name (left), Push/Pull EQ dB readout (center-left), Live GR readout (right)
    const int labelY = 26;
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::plain)));
    g.setColour(juce::Colour(0xFF6BBF9E));
    g.drawText(title, 6, labelY, 44, 18, juce::Justification::left);

    // Push/Pull EQ Parameter Value (always visible & clear)
    juce::String eqText = (currentEqDb > 0.05f ? "+" : "") + juce::String(currentEqDb, 1) + " dB";
    g.setFont(juce::Font(juce::FontOptions(11.5f, std::abs(currentEqDb) > 0.05f ? juce::Font::bold : juce::Font::plain)));
    g.setColour(std::abs(currentEqDb) > 0.05f ? juce::Colour(0xFFFFC86B) : juce::Colour(0xFF8C8472));
    g.drawText(eqText, 50, labelY, 72, 18, juce::Justification::left);

    // Live Band Gain Reduction Numeric Value (matches original right-aligned readout)
    g.setFont(juce::Font(juce::FontOptions(12.5f, juce::Font::plain)));
    g.setColour(juce::Colour(0xFF6BBF9E));
    g.drawText(juce::String(liveGrDb, 1), getWidth() - 54, labelY, 48, 18, juce::Justification::right);
}

// ==============================================================================
// UPCParticleBusAudioProcessorEditor
// ==============================================================================
UPCParticleBusAudioProcessorEditor::UPCParticleBusAudioProcessorEditor(UPCParticleBusAudioProcessor& p)
    : AudioProcessorEditor(&p),
      audioProcessor(p),
      highBandControl(p.apvts, "highGain", "high", 0.84f),
      midBandControl(p.apvts, "midGain", "mid", 0.44f),
      lowBandControl(p.apvts, "lowGain", "low", 0.66f)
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

    setupRotary(inputSlider, inputLabel, " dB", false);
    setupRotary(amountSlider, amountLabel, " %", true);
    setupRotary(currentSlider, currentLabel, " %", false);
    setupRotary(ceilingSlider, ceilingLabel, " dB", false);

    addAndMakeVisible(highBandControl);
    addAndMakeVisible(midBandControl);
    addAndMakeVisible(lowBandControl);

    bypassButton.setColour(juce::ToggleButton::textColourId, juce::Colour(0xFFD9A74A));
    bypassButton.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xFFFFB347));
    addAndMakeVisible(bypassButton);

    inputAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "inputGain", inputSlider);
    amountAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "amount", amountSlider);
    currentAtt = std::make_unique<SliderAttachment>(audioProcessor.apvts, "current", currentSlider);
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

    displayedBandGr[0] = 0.72f * displayedBandGr[0] + 0.28f * audioProcessor.bandGrHighDb.load();
    displayedBandGr[1] = 0.72f * displayedBandGr[1] + 0.28f * audioProcessor.bandGrMidDb.load();
    displayedBandGr[2] = 0.72f * displayedBandGr[2] + 0.28f * audioProcessor.bandGrLowDb.load();

    highBandControl.setLiveGainReductionDb(displayedBandGr[0]);
    midBandControl.setLiveGainReductionDb(displayedBandGr[1]);
    lowBandControl.setLiveGainReductionDb(displayedBandGr[2]);

    driftL = audioProcessor.stochasticActivityL.load();
    driftR = audioProcessor.stochasticActivityR.load();
    pulsePhase += 0.08f;
    repaint();
}

void UPCParticleBusAudioProcessorEditor::paint(juce::Graphics& g)
{
    // Deep obsidian radial backdrop
    juce::ColourGradient bg(juce::Colour(0xFF191A22), getWidth() * 0.5f, getHeight() * 0.40f,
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
    const float haloRadius = 88.0f + 10.0f * energyNorm * std::sin(pulsePhase);
    const float cx = getWidth() * 0.5f;
    const float cy = 148.0f;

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

    // Dual-Mono Stochastic Drift L/R Live Tolerance Bars (neatly below CURRENT)
    const float stocCenterX = 119.0f;
    const float stocBaseY = 342.0f;
    g.setColour(juce::Colour(0xFF4CE0B3).withAlpha(0.75f));
    const float hL = 3.0f + std::abs(driftL) * 12.0f;
    const float hR = 3.0f + std::abs(driftR) * 12.0f;
    g.fillRoundedRectangle(stocCenterX - 16.0f, stocBaseY - hL, 6.0f, hL, 2.0f);
    g.fillRoundedRectangle(stocCenterX + 10.0f, stocBaseY - hR, 6.0f, hR, 2.0f);

    g.setColour(juce::Colour(0xFF7D7668));
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("L   R", 94, 344, 50, 12, juce::Justification::centred);
}

void UPCParticleBusAudioProcessorEditor::resized()
{
    bypassButton.setBounds(getWidth() - 104, 18, 84, 24);

    // Left Column: Input Trim & Dual-Mono Stochastic Current
    inputLabel.setBounds(74, 72, 90, 16);
    inputSlider.setBounds(74, 88, 90, 96);

    currentLabel.setBounds(74, 200, 90, 16);
    currentSlider.setBounds(74, 216, 90, 96);

    // Center Hero: AMOUNT Dial + Stacked High / Mid / Low Push-Pull Bars
    amountLabel.setBounds(265, 62, 150, 18);
    amountSlider.setBounds(265, 80, 150, 148);

    const int bandX = 215;
    const int bandW = 250;
    highBandControl.setBounds(bandX, 242, bandW, 48);
    midBandControl.setBounds(bandX, 298, bandW, 48);
    lowBandControl.setBounds(bandX, 354, bandW, 48);

    // Right Column: Output Limiter Ceiling (-2.0 dB default)
    ceilingLabel.setBounds(514, 138, 90, 16);
    ceilingSlider.setBounds(514, 154, 90, 96);
}
