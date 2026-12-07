#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <random>

class UPCParticleBusAudioProcessor : public juce::AudioProcessor
{
public:
    UPCParticleBusAudioProcessor();
    ~UPCParticleBusAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Thread-safe meter values for GUI
    std::atomic<float> inputRmsDb { -60.0f };
    std::atomic<float> limiterGrDb { 0.0f };
    std::atomic<float> bandGrLowDb { 0.0f };
    std::atomic<float> bandGrMidDb { 0.0f };
    std::atomic<float> bandGrHighDb { 0.0f };
    std::atomic<float> stochasticActivityL { 0.0f };
    std::atomic<float> stochasticActivityR { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Linkwitz-Riley 4th-order crossover filters (2 cascaded 2nd-order Butterworth per channel)
    using IIRFilter = juce::dsp::IIR::Filter<float>;
    struct ChannelCrossover
    {
        IIRFilter lp1A, lp1B; // 160 Hz Low-Pass
        IIRFilter hp1A, hp1B; // 160 Hz High-Pass
        IIRFilter lp2A, lp2B; // 2800 Hz Low-Pass
        IIRFilter hp2A, hp2B; // 2800 Hz High-Pass
    };
    std::array<ChannelCrossover, 2> crossovers;

    // 3-band dynamics envelopes
    struct BandDynamics
    {
        float envLow = 0.0f;
        float envMid = 0.0f;
        float envHigh = 0.0f;
    };
    std::array<BandDynamics, 2> bandDyn;

    // Dual-mono 4-band Ornstein-Uhlenbeck stochastic drift (Post-Saturation, Pre-Limiter)
    struct ChannelStochastic
    {
        std::array<IIRFilter, 4> bandFilters;
        std::array<float, 4> ouState { 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, 4> targetGainDb { 0.0f, 0.0f, 0.0f, 0.0f };
        std::array<float, 4> currentGainDb { 0.0f, 0.0f, 0.0f, 0.0f };
        float biasState = 0.0f;
        std::mt19937 rng;
        std::normal_distribution<float> dist { 0.0f, 1.0f };
    };
    std::array<ChannelStochastic, 2> stochastic;

    int controlCounter = 0;
    static constexpr int controlInterval = 32;

    // Adaptive Limiter state
    float limiterEnv = 0.0f;
    float inputRmsSq = 0.0f;
    double currentSampleRate = 44100.0;

    juce::SmoothedValue<float> smoothInputGain;
    juce::SmoothedValue<float> smoothAmount;
    juce::SmoothedValue<float> smoothLow;
    juce::SmoothedValue<float> smoothMid;
    juce::SmoothedValue<float> smoothHigh;
    juce::SmoothedValue<float> smoothCurrent;
    juce::SmoothedValue<float> smoothCeiling;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(UPCParticleBusAudioProcessor)
};
