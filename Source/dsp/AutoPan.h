#pragma once
#include <JuceHeader.h>
#include <cmath>

/**
 * AutoPan — LFO-driven stereo panning with equal-power law.
 *
 * The mono sum of the input is re-panned with a sine LFO, creating the
 * perception of sound slowly drifting left → right → left through space.
 * Useful for giving static granular textures a sense of movement.
 */
class AutoPan
{
public:
    void prepare (double sampleRate)
    {
        sr    = static_cast<float> (sampleRate);
        phase = 0.f;
    }

    /** @param rate  LFO rate in Hz (0.05 – 3)
     *  @param width depth of sweep (0 = centre, 1 = full L/R) */
    void setParams (float rate, float width)
    {
        lfoRate  = rate;
        lfoWidth = width;
    }

    void processBlock (juce::AudioBuffer<float>& buffer)
    {
        const int numCh = buffer.getNumChannels();
        if (numCh < 2 || lfoWidth < 0.001f) return;

        const int   numSamples = buffer.getNumSamples();
        const float phaseInc   = lfoRate * juce::MathConstants<float>::twoPi / sr;

        auto* leftPtr  = buffer.getWritePointer (0);
        auto* rightPtr = buffer.getWritePointer (1);

        for (int i = 0; i < numSamples; ++i)
        {
            const float lfo = std::sin (phase);

            // Equal-power pan law: pan is [-1, +1]
            const float pan      = lfo * lfoWidth;
            const float panAngle = (pan + 1.f) * juce::MathConstants<float>::halfPi * 0.5f;
            const float gainL    = std::cos (panAngle) * juce::MathConstants<float>::sqrt2;
            const float gainR    = std::sin (panAngle) * juce::MathConstants<float>::sqrt2;

            // Mono-sum then re-pan so we don't lose energy
            const float monoIn = (leftPtr[i] + rightPtr[i]) * 0.5f;
            leftPtr[i]  = monoIn * gainL;
            rightPtr[i] = monoIn * gainR;

            phase += phaseInc;
            if (phase > juce::MathConstants<float>::twoPi)
                phase -= juce::MathConstants<float>::twoPi;
        }
    }

private:
    float sr       = 44100.f;
    float phase    = 0.f;
    float lfoRate  = 0.2f;
    float lfoWidth = 0.5f;
};
