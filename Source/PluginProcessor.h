#pragma once
#include <JuceHeader.h>
#include "dsp/GranularEngine.h"
#include "dsp/ShimmerReverb.h"
#include "dsp/TapeProcessor.h"
#include "dsp/AutoPan.h"
#include "dsp/SubLayer.h"

//==============================================================================
class SpecterProcessor  : public juce::AudioProcessor
{
public:
    SpecterProcessor();
    ~SpecterProcessor() override;

    // AudioProcessor interface
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool   acceptsMidi()         const override { return false; }
    bool   producesMidi()        const override { return false; }
    bool   isMidiEffect()        const override { return false; }
    double getTailLengthSeconds()const override { return 4.0; }

    int  getNumPrograms()    override { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ── Sample loading ────────────────────────────────────────────────────────
    void loadSampleFile (const juce::File& file);
    bool hasSample() const noexcept { return sampleBuffer.getNumSamples() > 0; }
    const juce::AudioBuffer<float>& getSampleBuffer() const noexcept { return sampleBuffer; }

    // ── Parameters (APVTS) ────────────────────────────────────────────────────
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // ── Metering ──────────────────────────────────────────────────────────────
    std::atomic<float> vuL { 0.f }, vuR { 0.f };

private:
    // DSP modules
    GranularEngine  granular;
    ShimmerReverb   shimmer;
    TapeProcessor   tape;
    AutoPan         autoPan;
    SubLayer        subLayer;

    // Loaded sample (stereo float, any SR — resampled to host SR on load)
    juce::AudioBuffer<float>  sampleBuffer;
    juce::CriticalSection     sampleLock;

    // Per-block wet output buffer for granular (additive)
    juce::AudioBuffer<float>  wetBuf;

    // Smoothed parameter helpers
    juce::SmoothedValue<float> masterVolSmooth;

    juce::AudioFormatManager formatManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpecterProcessor)
};
