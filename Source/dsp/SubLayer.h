#pragma once
#include <JuceHeader.h>
#include <cmath>

/**
 * SubLayer — plays the loaded sample at a transposed pitch (default -12 ST)
 * in parallel with the main signal, adding sub-octave depth.
 *
 * Uses a simple independent read pointer so it loops independently and
 * stays in sync with the granular engine's overall position.
 */
class SubLayer
{
public:
    void prepare (double sampleRate)
    {
        sr      = static_cast<float> (sampleRate);
        readPos = 0.f;
    }

    /** @param level     0–1 mix of sub layer
     *  @param semitones transposition in semitones (e.g. -12 = one octave down) */
    void setParams (float level, float semitones)
    {
        subLevel    = level;
        pitchRatio  = std::pow (2.f, semitones / 12.f);
    }

    void processBlock (juce::AudioBuffer<float>& buffer,
                       const float* sampleData,
                       int           sampleLength)
    {
        if (sampleData == nullptr || sampleLength < 2 || subLevel < 0.001f) return;

        const int   numSamples = buffer.getNumSamples();
        const int   numCh      = buffer.getNumChannels();
        const float ratio      = pitchRatio;

        for (int ch = 0; ch < numCh; ++ch)
        {
            float* ptr = buffer.getWritePointer (ch);
            float  rp  = readPos;    // local copy per channel

            for (int i = 0; i < numSamples; ++i)
            {
                // Wrap safely
                while (rp >= static_cast<float> (sampleLength)) rp -= static_cast<float> (sampleLength);
                while (rp < 0.f)                                 rp += static_cast<float> (sampleLength);

                const int   idx  = static_cast<int> (rp);
                const float frac = rp - static_cast<float> (idx);
                const int   nxt  = (idx + 1) % sampleLength;
                const float s    = sampleData[idx] * (1.f - frac) + sampleData[nxt] * frac;

                ptr[i] += s * subLevel;
                rp     += ratio;
            }

            if (ch == 0)
                readPos = rp;   // advance the shared read position after first channel
        }
    }

    void resetReadPos() { readPos = 0.f; }

private:
    float sr         = 44100.f;
    float readPos    = 0.f;
    float subLevel   = 0.f;
    float pitchRatio = 0.5f;   // -12 ST default
};
