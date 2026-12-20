#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR  = juce::NormalisableRange<float>;

static std::unique_ptr<APF> pct (const char* id, const char* name, float def)
{
    return std::make_unique<APF> (juce::ParameterID { id, 1 }, name, NR (0.f, 100.f, 0.1f), def,
                                  juce::AudioParameterFloatAttributes().withLabel ("%"));
}

juce::AudioProcessorValueTreeState::ParameterLayout SudStoryProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    l.add (std::make_unique<APF> (juce::ParameterID { "drive", 1 }, "Drive", NR (0.f, 24.f, 0.01f), 8.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (pct ("warmth",  "Warmth",     35.f));
    l.add (pct ("wobble",  "Wobble",     25.f));
    l.add (std::make_unique<APF> (juce::ParameterID { "bits", 1 }, "Bit Depth", NR (4.f, 16.f, 0.1f), 12.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("bit")));
    l.add (pct ("down",    "Downsample", 20.f));
    l.add (std::make_unique<APF> (juce::ParameterID { "hp", 1 }, "Low Cut", NR (20.f, 1000.f, 1.f, 0.4f), 50.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (std::make_unique<APF> (juce::ParameterID { "lp", 1 }, "High Cut", NR (1000.f, 20000.f, 1.f, 0.35f), 7000.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    l.add (pct ("noise",   "Hiss",       12.f));
    l.add (pct ("crackle", "Crackle",    15.f));
    l.add (std::make_unique<APF> (juce::ParameterID { "out", 1 }, "Output", NR (-24.f, 12.f, 0.01f), 0.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (pct ("mix",     "Mix",        100.f));
    return l;
}

SudStoryProcessor::SudStoryProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pDrive   = apvts.getRawParameterValue ("drive");
    pWarmth  = apvts.getRawParameterValue ("warmth");
    pWobble  = apvts.getRawParameterValue ("wobble");
    pBits    = apvts.getRawParameterValue ("bits");
    pDown    = apvts.getRawParameterValue ("down");
    pHP      = apvts.getRawParameterValue ("hp");
    pLP      = apvts.getRawParameterValue ("lp");
    pNoise   = apvts.getRawParameterValue ("noise");
    pCrackle = apvts.getRawParameterValue ("crackle");
    pOut     = apvts.getRawParameterValue ("out");
    pMix     = apvts.getRawParameterValue ("mix");
}

bool SudStoryProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == layouts.getMainInputChannelSet();
}

void SudStoryProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (64, samplesPerBlock);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, (juce::uint32) kChannels };

    oversampling.initProcessing ((size_t) maxBlock);
    oversampling.reset();

    baseDelay = (float) (0.006 * sr);
    wobbleDelay.setMaximumDelayInSamples ((int) (0.020 * sr));
    wobbleDelay.prepare (spec);
    wobbleDelay.reset();

    const float totalLatency = baseDelay + oversampling.getLatencyInSamples();
    dryDelay.setMaximumDelayInSamples ((int) (totalLatency + 64));
    dryDelay.prepare (spec);
    dryDelay.reset();
    dryDelay.setDelay (totalLatency);
    setLatencySamples (juce::roundToInt (totalLatency));

    for (auto* f : { &highpass, &lowpassA, &lowpassB })
    {
        f->prepare (spec);
        f->reset();
    }
    highpass.setType (SVF::Type::highpass);
    lowpassA.setType (SVF::Type::lowpass);
    lowpassB.setType (SVF::Type::lowpass);

    wetBuf.setSize (kChannels, maxBlock);
    dryBuf.setSize (kChannels, maxBlock);
    compBuf.assign ((size_t) maxBlock, 1.0f);

    auto initSm = [this] (juce::SmoothedValue<float>& s, float v, double ramp)
    { s.reset (sr, ramp); s.setCurrentAndTargetValue (v); };
    initSm (driveSm,   juce::Decibels::decibelsToGain (pDrive->load()), 0.05);
    initSm (outSm,     juce::Decibels::decibelsToGain (pOut->load()),   0.05);
    initSm (mixSm,     pMix->load() * 0.01f,     0.05);
    initSm (wobbleSm,  pWobble->load() * 0.01f,  0.1);
    initSm (noiseSm,   pNoise->load() * 0.01f,   0.05);
    initSm (crackleSm, pCrackle->load() * 0.01f, 0.05);

    biasNow = pWarmth->load() * 0.01f * 0.5f;
    dcR = 1.0f - juce::MathConstants<float>::twoPi * 10.0f / (float) sr;
    popDecay = std::exp (-1.0f / (0.0008f * (float) sr));

    for (int c = 0; c < kChannels; ++c)
    {
        dcX[c] = dcY[c] = 0; drift[c] = driftTarget[c] = 0;
        holdPhase[c] = 1.0f; held[c] = 0; hissLP[c] = popEnv[c] = 0;
    }
    wowPhase = flutPhase = 0.0f;
    driftCounter = 0;
}

void SudStoryProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), kChannels);
    const int total = buffer.getNumSamples();
    if (numCh == 0) return;

    driveSm.setTargetValue   (juce::Decibels::decibelsToGain (pDrive->load()));
    outSm.setTargetValue     (juce::Decibels::decibelsToGain (pOut->load()));
    mixSm.setTargetValue     (pMix->load() * 0.01f);
    wobbleSm.setTargetValue  (pWobble->load() * 0.01f);
    noiseSm.setTargetValue   (pNoise->load() * 0.01f);
    crackleSm.setTargetValue (pCrackle->load() * 0.01f);

    highpass.setCutoffFrequency (pHP->load());
    const float lpF = juce::jmin (pLP->load(), (float) (sr * 0.45));
    lowpassA.setCutoffFrequency (lpF);
    lowpassB.setCutoffFrequency (lpF);

    for (int pos = 0; pos < total; pos += maxBlock)
        processChunk (buffer, pos, juce::jmin (maxBlock, total - pos), numCh);
}

void SudStoryProcessor::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numCh)
{
    const float* in[kChannels] = { buffer.getReadPointer (0, start),
                                   buffer.getReadPointer (numCh > 1 ? 1 : 0, start) };
    float* wet[kChannels] = { wetBuf.getWritePointer (0), wetBuf.getWritePointer (1) };
    float* dry[kChannels] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };

    // ---- Stage A: dry delay, low cut, drive (per-sample smoothed) ----
    for (int i = 0; i < n; ++i)
    {
        const float g = driveSm.getNextValue();
        compBuf[(size_t) i] = 1.0f / std::sqrt (g);
        for (int c = 0; c < kChannels; ++c)
        {
            const float x = in[c][i];
            dryDelay.pushSample (c, x);
            dry[c][i] = dryDelay.popSample (c);
            wet[c][i] = highpass.processSample (c, x) * g;
        }
    }

    // ---- Stage B: saturazione asimmetrica 4x oversampled ----
    const float targetBias = pWarmth->load() * 0.01f * 0.5f;
    biasNow += (targetBias - biasNow) * 0.25f;
    const float bias = biasNow;
    const float tb = std::tanh (bias);

    juce::dsp::AudioBlock<float> block (wetBuf);
    auto sub = block.getSubBlock (0, (size_t) n);
    auto up = oversampling.processSamplesUp (sub);
    for (size_t c = 0; c < (size_t) kChannels; ++c)
    {
        float* d = up.getChannelPointer (c);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
            d[i] = std::tanh (d[i] + bias) - tb;
    }
    oversampling.processSamplesDown (sub);

    // ---- Stage C: wobble, bitcrush, downsample, noise, low pass, mix ----
    const float bits = pBits->load();
    const bool crushBits = bits < 15.95f;
    const float levels = std::pow (2.0f, bits - 1.0f);
    const float downAmt = pDown->load() * 0.01f;
    const float holdRatio = downAmt <= 0.001f ? 1.0f
                          : juce::jmin (1.0f, 3000.0f * std::pow ((float) sr / 3000.0f, 1.0f - downAmt) / (float) sr);
    const float wowInc  = juce::MathConstants<float>::twoPi * 0.55f / (float) sr;
    const float flutInc = juce::MathConstants<float>::twoPi * 6.3f  / (float) sr;
    const float driftCoef = 1.0f / (0.4f * (float) sr);
    const int driftEvery = (int) (0.25 * sr);
    const float maxDelay = (float) (wobbleDelay.getMaximumDelayInSamples() - 4);

    for (int i = 0; i < n; ++i)
    {
        const float outG = outSm.getNextValue();
        const float mix  = mixSm.getNextValue();
        const float wob  = wobbleSm.getNextValue();
        const float hiss = noiseSm.getNextValue();
        const float crk  = crackleSm.getNextValue();
        const float comp = compBuf[(size_t) i];

        if (++driftCounter >= driftEvery)
        {
            driftCounter = 0;
            for (int c = 0; c < kChannels; ++c) driftTarget[c] = rng.nextFloat() * 2.0f - 1.0f;
        }
        wowPhase  += wowInc;  if (wowPhase  > juce::MathConstants<float>::twoPi) wowPhase  -= juce::MathConstants<float>::twoPi;
        flutPhase += flutInc; if (flutPhase > juce::MathConstants<float>::twoPi) flutPhase -= juce::MathConstants<float>::twoPi;

        const float depth = wob * (float) (0.0035 * sr);

        for (int c = 0; c < kChannels; ++c)
        {
            float x = wet[c][i];

            // DC blocker (la saturazione asimmetrica genera offset)
            const float dcOut = x - dcX[c] + dcR * dcY[c];
            dcX[c] = x; dcY[c] = dcOut; x = dcOut * comp;

            // wobble (wow + flutter + drift) = pitch instabile da nastro
            drift[c] += (driftTarget[c] - drift[c]) * driftCoef;
            const float mod = std::sin (wowPhase + (float) c * 0.9f)
                            + 0.05f * std::sin (flutPhase + (float) c * 1.7f)
                            + 0.35f * drift[c];
            const float d = juce::jlimit (2.0f, maxDelay, baseDelay + depth * mod);
            wobbleDelay.pushSample (c, x);
            x = wobbleDelay.popSample (c, d);

            // downsample (sample & hold, con aliasing voluto)
            if (holdRatio < 1.0f)
            {
                holdPhase[c] += holdRatio;
                if (holdPhase[c] >= 1.0f) { holdPhase[c] -= 1.0f; held[c] = x; }
                x = held[c];
            }

            // bit crush
            if (crushBits) x = std::round (x * levels) / levels;

            // hiss + crackle da vinile
            const float white = rng.nextFloat() * 2.0f - 1.0f;
            hissLP[c] += 0.3f * (white - hissLP[c]);
            if (rng.nextFloat() < crk * 30.0f / (float) sr)
                popEnv[c] = (0.2f + 0.8f * rng.nextFloat()) * (rng.nextBool() ? 1.0f : -1.0f) * (0.15f + 0.35f * crk);
            x += hissLP[c] * hiss * 0.03f + popEnv[c];
            popEnv[c] *= popDecay;

            // high cut a 24 dB/oct
            x = lowpassB.processSample (c, lowpassA.processSample (c, x));

            wet[c][i] = dry[c][i] * (1.0f - mix) + x * outG * mix;
        }
    }

    for (int c = 0; c < numCh; ++c)
        buffer.copyFrom (c, start, wet[c], n);
}

juce::AudioProcessorEditor* SudStoryProcessor::createEditor() { return new SudStoryEditor (*this); }

void SudStoryProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void SudStoryProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SudStoryProcessor(); }
