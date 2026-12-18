#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

//==============================================================================
static juce::NormalisableRange<float> logRange (float lo, float hi, float snap = 0.f)
{
    return { lo, hi, snap, 0.4f };   // skew towards lower values (log feel)
}

APVTS::ParameterLayout SpecterProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    // ── GRAIN ─────────────────────────────────────────────────────────────────
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_size",    "Grain Size (ms)",    logRange (10.f,  500.f, 1.f),  80.f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_density", "Grain Density",      juce::NormalisableRange<float> (1.f, 16.f, 1.f), 4.f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_scatter", "Grain Scatter",      juce::NormalisableRange<float> (0.f,  1.f),      0.35f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_pitch",   "Pitch Spread (ct)",  juce::NormalisableRange<float> (0.f, 100.f, 1.f),15.f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_pos",     "Position",           juce::NormalisableRange<float> (0.f,  1.f),      0.5f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("grain_mix",     "Grain Mix",          juce::NormalisableRange<float> (0.f,  1.f),      0.8f));

    // ── SHIMMER ───────────────────────────────────────────────────────────────
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("shim_room",     "Room Size",          juce::NormalisableRange<float> (0.f,  1.f),      0.6f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("shim_decay",    "Decay",              juce::NormalisableRange<float> (0.f,  1.f),      0.5f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("shim_amount",   "Shimmer Amount",     juce::NormalisableRange<float> (0.f,  1.f),      0.4f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("shim_interval", "Interval",           juce::NormalisableRange<float> (0.f,  1.f),      1.f));  // 0=5th, 1=octave
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("shim_mix",      "Shimmer Mix",        juce::NormalisableRange<float> (0.f,  1.f),      0.5f));

    // ── TAPE ──────────────────────────────────────────────────────────────────
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("tape_crush",    "Crush",              juce::NormalisableRange<float> (0.f,  1.f),      0.f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("tape_saturate", "Saturate",           juce::NormalisableRange<float> (0.f,  1.f),      0.2f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("tape_wow",      "Wow",                juce::NormalisableRange<float> (0.f,  1.f),      0.1f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("tape_wowrate",  "Wow Rate (Hz)",      logRange (0.05f, 5.f),                           0.3f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("tape_crackle",  "Crackle",            juce::NormalisableRange<float> (0.f,  1.f),      0.05f));

    // ── SPACE ─────────────────────────────────────────────────────────────────
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("pan_rate",      "Pan Rate (Hz)",      logRange (0.05f, 3.f),                           0.15f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("pan_width",     "Pan Width",          juce::NormalisableRange<float> (0.f,  1.f),      0.6f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("sub_level",     "Sub Level",          juce::NormalisableRange<float> (0.f,  1.f),      0.3f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("sub_tune",      "Sub Tune (ST)",      juce::NormalisableRange<float> (-24.f, 0.f, 1.f),-12.f));

    // ── MASTER ────────────────────────────────────────────────────────────────
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("master_vol",    "Volume (dB)",        juce::NormalisableRange<float> (-24.f, 6.f, 0.1f),0.f));
    p.push_back (std::make_unique<juce::AudioParameterFloat> ("master_mix",    "Dry/Wet Mix",        juce::NormalisableRange<float> (0.f,   1.f),      1.f));

    return { p.begin(), p.end() };
}

//==============================================================================
SpecterProcessor::SpecterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SPECTER_STATE", createParameterLayout())
{
    formatManager.registerBasicFormats();
}

SpecterProcessor::~SpecterProcessor() {}

//==============================================================================
void SpecterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    granular.prepare (sampleRate, samplesPerBlock);
    shimmer.prepare  (sampleRate, samplesPerBlock);
    tape.prepare     (sampleRate);
    autoPan.prepare  (sampleRate);
    subLayer.prepare (sampleRate);

    wetBuf.setSize (2, samplesPerBlock);
    masterVolSmooth.reset (sampleRate, 0.02);   // 20 ms ramp
    masterVolSmooth.setCurrentAndTargetValue (1.f);
}

void SpecterProcessor::releaseResources() {}

bool SpecterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

//==============================================================================
void SpecterProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                     juce::MidiBuffer& /*midi*/)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();

    // ── Read params ───────────────────────────────────────────────────────────
    auto get = [&] (const char* id) {
        return apvts.getRawParameterValue (id)->load();
    };

    granular.setParams (get ("grain_size"), get ("grain_density"),
                        get ("grain_scatter"), get ("grain_pitch"), get ("grain_pos"));
    shimmer.setParams  (get ("shim_room"),  get ("shim_decay"),
                        get ("shim_amount"), get ("shim_interval"));
    tape.setParams     (get ("tape_crush"),   get ("tape_saturate"),
                        get ("tape_wow"),     get ("tape_wowrate"), get ("tape_crackle"));
    autoPan.setParams  (get ("pan_rate"), get ("pan_width"));
    subLayer.setParams (get ("sub_level"), get ("sub_tune"));

    const float grainMix  = get ("grain_mix");
    const float shimMix   = get ("shim_mix");
    const float masterVol = juce::Decibels::decibelsToGain (get ("master_vol"));
    const float dryWet    = get ("master_mix");

    masterVolSmooth.setTargetValue (masterVol);

    // ── Build wet signal ──────────────────────────────────────────────────────
    wetBuf.setSize (2, numSamples, false, false, true);
    wetBuf.clear();

    {
        const juce::ScopedTryLock sl (sampleLock);
        if (sl.isLocked() && hasSample())
        {
            const float* smpL = sampleBuffer.getReadPointer (0);
            const int    smpLen = sampleBuffer.getNumSamples();

            // 1. Granular layer
            if (grainMix > 0.001f)
            {
                juce::AudioBuffer<float> grainBuf (2, numSamples);
                grainBuf.clear();
                granular.processBlock (grainBuf, smpL, smpLen);
                for (int ch = 0; ch < 2; ++ch)
                    wetBuf.addFrom (ch, 0, grainBuf, ch, 0, numSamples, grainMix);
            }

            // 2. Sub layer (additive on top of granular)
            subLayer.processBlock (wetBuf, smpL, smpLen);
        }
    }

    // 3. Tape degradation
    tape.processBlock (wetBuf);

    // 4. Shimmer reverb
    shimmer.processBlock (wetBuf, shimMix);

    // 5. Auto pan
    autoPan.processBlock (wetBuf);

    // ── Dry/wet blend → output ────────────────────────────────────────────────
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* dryPtr = buffer.getReadPointer (ch);
        const float* wetPtr = wetBuf.getReadPointer (ch);
        float*       outPtr = buffer.getWritePointer (ch);

        for (int i = 0; i < numSamples; ++i)
        {
            const float vol = masterVolSmooth.getNextValue();
            outPtr[i] = (dryPtr[i] * (1.f - dryWet) + wetPtr[i] * dryWet) * vol;
        }
    }

    // ── VU metering ───────────────────────────────────────────────────────────
    vuL.store (buffer.getMagnitude (0, 0, numSamples));
    if (buffer.getNumChannels() > 1)
        vuR.store (buffer.getMagnitude (1, 0, numSamples));
}

//==============================================================================
void SpecterProcessor::loadSampleFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (
        formatManager.createReaderFor (file));

    if (reader == nullptr) return;

    const double fileRate   = reader->sampleRate;
    const int    fileLength = static_cast<int> (reader->lengthInSamples);
    const int    numCh      = static_cast<int> (reader->numChannels);

    // Load into a temporary buffer
    juce::AudioBuffer<float> tmp (numCh, fileLength);
    reader->read (&tmp, 0, fileLength, 0, true, true);

    // Resample to host sample rate if needed
    const double hostRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    juce::AudioBuffer<float> resampled;

    if (std::abs (fileRate - hostRate) > 1.0)
    {
        const double ratio      = hostRate / fileRate;
        const int    newLength  = static_cast<int> (fileLength * ratio);
        resampled.setSize (1, newLength);

        juce::LagrangeInterpolator interp;
        interp.reset();
        interp.process (1.0 / ratio,
                        tmp.getReadPointer (0),
                        resampled.getWritePointer (0),
                        newLength);
    }
    else
    {
        resampled.setSize (1, fileLength);
        // Downmix to mono
        resampled.copyFrom (0, 0, tmp, 0, 0, fileLength);
        if (numCh > 1)
            resampled.addFrom (0, 0, tmp, 1, 0, fileLength, 0.5f);
        // Normalise
        const float peak = resampled.getMagnitude (0, 0, resampled.getNumSamples());
        if (peak > 0.001f)
            resampled.applyGain (0.9f / peak);
    }

    {
        const juce::ScopedLock sl (sampleLock);
        sampleBuffer = std::move (resampled);
    }

    subLayer.resetReadPos();
}

//==============================================================================
juce::AudioProcessorEditor* SpecterProcessor::createEditor()
{
    return new SpecterEditor (*this);
}

void SpecterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SpecterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpecterProcessor();
}
