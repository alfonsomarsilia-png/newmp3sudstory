#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

class SudStoryProcessor : public juce::AudioProcessor
{
public:
    SudStoryProcessor();
    ~SudStoryProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int kChannels = 2;
    using SVF = juce::dsp::StateVariableTPTFilter<float>;

    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numCh);

    double sr = 44100.0;
    int maxBlock = 512;

    juce::dsp::Oversampling<float> oversampling { (size_t) kChannels, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false };

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> wobbleDelay { 4096 };
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>      dryDelay    { 8192 };

    SVF highpass, lowpassA, lowpassB;

    juce::AudioBuffer<float> wetBuf, dryBuf;
    std::vector<float> compBuf;

    // smoothing
    juce::SmoothedValue<float> driveSm, outSm, mixSm, wobbleSm, noiseSm, crackleSm;
    float biasNow = 0.0f;

    // DC blocker
    float dcX[kChannels] {}, dcY[kChannels] {};
    float dcR = 0.999f;

    // wobble
    float baseDelay = 0.0f, wowPhase = 0.0f, flutPhase = 0.0f;
    float drift[kChannels] {}, driftTarget[kChannels] {};
    int driftCounter = 0;
    juce::Random rng;

    // bitcrush / downsample
    float holdPhase[kChannels] {}, held[kChannels] {};

    // noise
    float hissLP[kChannels] {}, popEnv[kChannels] {};
    float popDecay = 0.9f;

    std::atomic<float>* pDrive, *pWarmth, *pWobble, *pBits, *pDown, *pHP, *pLP,
                       *pNoise, *pCrackle, *pOut, *pMix;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SudStoryProcessor)
};
