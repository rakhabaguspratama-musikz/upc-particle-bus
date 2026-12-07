#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

UPCParticleBusAudioProcessor::UPCParticleBusAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    stochastic[0].rng.seed(1337u);
    stochastic[1].rng.seed(7919u);
}

juce::AudioProcessorValueTreeState::ParameterLayout UPCParticleBusAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("inputGain", 1), "Input Trim",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("amount", 1), "Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lowGain", 1), "Low",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("midGain", 1), "Mid",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("highGain", 1), "High",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("current", 1), "Current (Stochastic)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ceiling", 1), "Limiter Ceiling",
        juce::NormalisableRange<float>(-6.0f, 0.0f, 0.1f), -2.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("bypass", 1), "Bypass", false));

    return { params.begin(), params.end() };
}

void UPCParticleBusAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    auto lp160 = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 160.0f, 0.7071f);
    auto hp160 = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 160.0f, 0.7071f);
    auto lp2800 = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 2800.0f, 0.7071f);
    auto hp2800 = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 2800.0f, 0.7071f);

    for (int ch = 0; ch < 2; ++ch)
    {
        crossovers[ch].lp1A.coefficients = lp160;
        crossovers[ch].lp1B.coefficients = lp160;
        crossovers[ch].hp1A.coefficients = hp160;
        crossovers[ch].hp1B.coefficients = hp160;
        crossovers[ch].lp2A.coefficients = lp2800;
        crossovers[ch].lp2B.coefficients = lp2800;
        crossovers[ch].hp2A.coefficients = hp2800;
        crossovers[ch].hp2B.coefficients = hp2800;

        crossovers[ch].lp1A.reset();
        crossovers[ch].lp1B.reset();
        crossovers[ch].hp1A.reset();
        crossovers[ch].hp1B.reset();
        crossovers[ch].lp2A.reset();
        crossovers[ch].lp2B.reset();
        crossovers[ch].hp2A.reset();
        crossovers[ch].hp2B.reset();

        bandDyn[ch] = {};

        for (int b = 0; b < 4; ++b)
        {
            stochastic[ch].bandFilters[b].reset();
            stochastic[ch].ouState[b] = 0.0f;
            stochastic[ch].currentGainDb[b] = 0.0f;
            stochastic[ch].targetGainDb[b] = 0.0f;
        }
        stochastic[ch].biasState = 0.0f;
    }

    limiterEnv = 0.0f;
    inputRmsSq = 0.0f;
    controlCounter = 0;

    smoothInputGain.reset(currentSampleRate, 0.02);
    smoothAmount.reset(currentSampleRate, 0.02);
    smoothLow.reset(currentSampleRate, 0.02);
    smoothMid.reset(currentSampleRate, 0.02);
    smoothHigh.reset(currentSampleRate, 0.02);
    smoothCurrent.reset(currentSampleRate, 0.02);
    smoothCeiling.reset(currentSampleRate, 0.02);
}

void UPCParticleBusAudioProcessor::releaseResources() {}

bool UPCParticleBusAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void UPCParticleBusAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels < 2 || numSamples == 0)
        return;

    const bool isBypassed = apvts.getRawParameterValue("bypass")->load() > 0.5f;
    if (isBypassed)
    {
        limiterGrDb.store(0.0f);
        bandGrLowDb.store(0.0f);
        bandGrMidDb.store(0.0f);
        bandGrHighDb.store(0.0f);
        return;
    }

    smoothInputGain.setTargetValue(juce::Decibels::decibelsToGain(apvts.getRawParameterValue("inputGain")->load()));
    smoothAmount.setTargetValue(apvts.getRawParameterValue("amount")->load() * 0.01f);
    smoothLow.setTargetValue(juce::Decibels::decibelsToGain(apvts.getRawParameterValue("lowGain")->load()));
    smoothMid.setTargetValue(juce::Decibels::decibelsToGain(apvts.getRawParameterValue("midGain")->load()));
    smoothHigh.setTargetValue(juce::Decibels::decibelsToGain(apvts.getRawParameterValue("highGain")->load()));
    smoothCurrent.setTargetValue(apvts.getRawParameterValue("current")->load() * 0.01f);
    smoothCeiling.setTargetValue(juce::Decibels::decibelsToGain(apvts.getRawParameterValue("ceiling")->load()));

    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getWritePointer(1);

    // Envelope coefficients
    const float rmsAlpha = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.150f));
    const float attLow = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.025f));
    const float relLow = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.140f));
    const float attMid = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.015f));
    const float relMid = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.110f));
    const float attHigh = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.008f));
    const float relHigh = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.080f));
    const float limAtt = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.0002f));
    const float limRel = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * 0.065f));

    constexpr std::array<float, 4> driftFreqs { 90.0f, 420.0f, 2200.0f, 8500.0f };
    const float dt = static_cast<float>(controlInterval) / static_cast<float>(currentSampleRate);
    const float theta = 1.8f;
    const float sigma = 0.65f;

    float maxLimGrBlock = 0.0f;
    float maxLowGrBlock = 0.0f;
    float maxMidGrBlock = 0.0f;
    float maxHighGrBlock = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inGain = smoothInputGain.getNextValue();
        const float amt = smoothAmount.getNextValue();
        const float gLowUser = smoothLow.getNextValue();
        const float gMidUser = smoothMid.getNextValue();
        const float gHighUser = smoothHigh.getNextValue();
        const float currAmt = smoothCurrent.getNextValue();
        const float ceilLin = smoothCeiling.getNextValue();

        // 1. Input Gain & Calibration RMS Metering
        float inL = left[i] * inGain;
        float inR = right[i] * inGain;

        const float instPower = 0.5f * (inL * inL + inR * inR);
        inputRmsSq = rmsAlpha * inputRmsSq + (1.0f - rmsAlpha) * instPower;

        std::array<float, 2> dry { inL, inR };
        std::array<float, 2> wet { 0.0f, 0.0f };

        // 2 & 3. Pre-Character Push/Pull Band EQ -> 3-Band Dynamics -> Harmonic Waveshaper
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& xo = crossovers[ch];
            auto& dyn = bandDyn[ch];

            // Pre-character Push/Pull EQ applied before multiband dynamics
            float low = xo.lp1B.processSample(xo.lp1A.processSample(dry[ch])) * gLowUser;
            float rest = xo.hp1B.processSample(xo.hp1A.processSample(dry[ch]));
            float mid = xo.lp2B.processSample(xo.lp2A.processSample(rest)) * gMidUser;
            float high = xo.hp2B.processSample(xo.hp2A.processSample(rest)) * gHighUser;

            auto processBand = [](float sample, float& env, float att, float rel,
                                  float thresh, float ratio, float makeup, float& outGrDb)
            {
                const float absS = std::abs(sample);
                env = (absS > env) ? (att * env + (1.0f - att) * absS)
                                   : (rel * env + (1.0f - rel) * absS);
                float gain = 1.0f;
                outGrDb = 0.0f;
                if (env > thresh)
                {
                    const float overDb = juce::Decibels::gainToDecibels(env / thresh);
                    const float grDb = overDb * (1.0f - 1.0f / ratio);
                    outGrDb = grDb;
                    gain = juce::Decibels::decibelsToGain(-grDb);
                }
                return sample * gain * makeup;
            };

            float grL = 0.0f, grM = 0.0f, grH = 0.0f;
            low = processBand(low, dyn.envLow, attLow, relLow, 0.14f, 2.2f, 1.08f, grL);
            mid = processBand(mid, dyn.envMid, attMid, relMid, 0.13f, 2.0f, 1.12f, grM);
            high = processBand(high, dyn.envHigh, attHigh, relHigh, 0.06f, 2.4f, 1.18f, grH);

            maxLowGrBlock = std::max(maxLowGrBlock, grL * amt);
            maxMidGrBlock = std::max(maxMidGrBlock, grM * amt);
            maxHighGrBlock = std::max(maxHighGrBlock, grH * amt);

            float summed = low + mid + high;

            // Parallel cubic waveshaper density curve
            const float clamped = juce::jlimit(-1.0f, 1.0f, summed * 1.12f);
            const float cubicShape = (1.5f * clamped) - (0.5f * clamped * clamped * clamped);
            const float evenWarmth = 0.035f * clamped * std::abs(clamped);
            const float saturated = cubicShape + evenWarmth;

            wet[ch] = juce::jmap(amt, dry[ch], saturated);
        }

        // Subtle Mid/Side high-frequency air expansion scaled by Amount
        const float midSig = 0.5f * (wet[0] + wet[1]);
        const float sideSig = 0.5f * (wet[0] - wet[1]) * (1.0f + 0.14f * amt);
        wet[0] = midSig + sideSig;
        wet[1] = midSig - sideSig;

        // 4. UP-C Signature Dual-Mono Stochastic Drift (Post-Saturation, Pre-Limiter)
        if (--controlCounter <= 0)
        {
            controlCounter = controlInterval;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& st = stochastic[ch];
                for (int b = 0; b < 4; ++b)
                {
                    const float dW = st.dist(st.rng) * std::sqrt(dt);
                    st.ouState[b] += theta * (0.0f - st.ouState[b]) * dt + sigma * dW;
                    st.ouState[b] = juce::jlimit(-2.5f, 2.5f, st.ouState[b]);
                    st.targetGainDb[b] = st.ouState[b] * 0.16f * currAmt;

                    if (b == 0)
                        *st.bandFilters[b].coefficients = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
                            currentSampleRate, driftFreqs[b], 0.707f, juce::Decibels::decibelsToGain(st.targetGainDb[b]));
                    else if (b == 3)
                        *st.bandFilters[b].coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                            currentSampleRate, driftFreqs[b], 0.707f, juce::Decibels::decibelsToGain(st.targetGainDb[b]));
                    else
                        *st.bandFilters[b].coefficients = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(
                            currentSampleRate, driftFreqs[b], 0.85f, juce::Decibels::decibelsToGain(st.targetGainDb[b]));
                }
                const float dWBias = st.dist(st.rng) * std::sqrt(dt);
                st.biasState += 2.2f * (0.0f - st.biasState) * dt + 0.5f * dWBias;
                st.biasState = juce::jlimit(-1.0f, 1.0f, st.biasState);
            }
        }

        if (currAmt > 0.0001f)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& st = stochastic[ch];
                float s = wet[ch];
                for (int b = 0; b < 4; ++b)
                    s = st.bandFilters[b].processSample(s);

                const float bias = st.biasState * 0.006f * currAmt;
                s = s + bias * (s * s);
                wet[ch] = s;
            }
        }

        // 5. Program-Dependent Adaptive Brickwall Limiter (Pre-calibrated to -2.0 dB default)
        const float stereoPeak = std::max(std::abs(wet[0]), std::abs(wet[1]));
        limiterEnv = (stereoPeak > limiterEnv) ? (limAtt * limiterEnv + (1.0f - limAtt) * stereoPeak)
                                               : (limRel * limiterEnv + (1.0f - limRel) * stereoPeak);

        float limGain = 1.0f;
        if (limiterEnv > ceilLin && limiterEnv > 1e-6f)
        {
            limGain = ceilLin / limiterEnv;
            const float grDb = -juce::Decibels::gainToDecibels(limGain);
            maxLimGrBlock = std::max(maxLimGrBlock, grDb);
        }

        left[i] = juce::jlimit(-ceilLin, ceilLin, wet[0] * limGain);
        right[i] = juce::jlimit(-ceilLin, ceilLin, wet[1] * limGain);
    }

    inputRmsDb.store(juce::Decibels::gainToDecibels(std::sqrt(std::max(inputRmsSq, 1e-12f))));
    limiterGrDb.store(maxLimGrBlock);
    bandGrLowDb.store(maxLowGrBlock);
    bandGrMidDb.store(maxMidGrBlock);
    bandGrHighDb.store(maxHighGrBlock);
    stochasticActivityL.store(stochastic[0].ouState[1] * smoothCurrent.getCurrentValue());
    stochasticActivityR.store(stochastic[1].ouState[2] * smoothCurrent.getCurrentValue());
}

juce::AudioProcessorEditor* UPCParticleBusAudioProcessor::createEditor()
{
    return new UPCParticleBusAudioProcessorEditor(*this);
}

void UPCParticleBusAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void UPCParticleBusAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UPCParticleBusAudioProcessor();
}
