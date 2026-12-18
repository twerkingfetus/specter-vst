#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>

/**
 * GranularEngine — synchronous granular processor.
 *
 * Reads from a loaded sample buffer using multiple overlapping grains.
 * Each grain has its own: start position (scattered around a playhead),
 * playback pitch ratio (randomised pitch spread), stereo pan, and
 * amplitude envelope (Hanning window).
 *
 * Key references:
 *  - Curtis Roads, "Microsound" (MIT Press)
 *  - Barry Truax, "Real-time granular synthesis with a digital signal processor"
 */
class GranularEngine
{
public:
    static constexpr int MAX_GRAINS = 16;

    struct Grain
    {
        float readPos      = 0.f;   // current read position in sample buffer
        float windowPhase  = 0.f;   // 0 → 1 (drives Hanning window)
        float phaseInc     = 0.f;   // 1 / grainLengthSamples
        float pitchRatio   = 1.f;   // playback speed (1 = original, 2 = +1 octave)
        float panL         = 0.707f;
        float panR         = 0.707f;
        bool  active       = false;
    };

    void prepare (double sampleRate, int /*blockSize*/)
    {
        sr           = static_cast<float> (sampleRate);
        spawnCounter = 0.f;
        for (auto& g : grains) g = Grain{};
    }

    /** Call before processBlock. All values should be smoothed by the caller. */
    void setParams (float grainSizeMs,      // 10 – 500 ms
                    float density,          // 1 – 16 simultaneous grains
                    float scatter,          // 0 – 1  (position scatter as fraction of grain size)
                    float pitchSpreadCents, // 0 – 100 cents random spread per grain
                    float position)         // 0 – 1  (scrub position in sample)
    {
        grainSizeSamples = grainSizeMs * sr / 1000.f;
        numActiveGrains  = juce::roundToInt (density);
        scatterAmount    = scatter;
        pitchSpread      = pitchSpreadCents;
        grainPosition    = position;
        spawnInterval    = juce::jmax (1.f, grainSizeSamples / static_cast<float> (numActiveGrains));
    }

    /** Adds granular output to 'buffer' (additive — clear first if needed). */
    void processBlock (juce::AudioBuffer<float>& buffer,
                       const float* sampleData,
                       int           sampleLength)
    {
        if (sampleData == nullptr || sampleLength < 2) return;

        const int numSamples = buffer.getNumSamples();
        const int numCh      = buffer.getNumChannels();
        auto*     leftPtr    = buffer.getWritePointer (0);
        auto*     rightPtr   = numCh > 1 ? buffer.getWritePointer (1) : leftPtr;

        for (int i = 0; i < numSamples; ++i)
        {
            spawnCounter += 1.f;
            if (spawnCounter >= spawnInterval)
            {
                spawnCounter -= spawnInterval;
                spawnGrain (sampleLength);
            }

            float outL = 0.f, outR = 0.f;

            for (auto& g : grains)
            {
                if (!g.active) continue;

                // Hanning window: smooth fade-in/out avoids clicks between grains
                const float w = 0.5f * (1.f - std::cos (juce::MathConstants<float>::twoPi * g.windowPhase));

                // Linear interpolation into the sample buffer
                const float rp    = g.readPos;
                const int   idx   = static_cast<int> (rp) % sampleLength;
                const float frac  = rp - std::floor (rp);
                const int   nxt   = (idx + 1) % sampleLength;
                const float s     = (sampleData[idx] * (1.f - frac) + sampleData[nxt] * frac) * w;

                outL += s * g.panL;
                outR += s * g.panR;

                g.readPos     += g.pitchRatio;
                g.windowPhase += g.phaseInc;
                if (g.windowPhase >= 1.f) g.active = false;
            }

            leftPtr[i]  += outL;
            rightPtr[i] += outR;
        }
    }

    int getActiveGrainCount() const
    {
        int n = 0;
        for (const auto& g : grains) if (g.active) ++n;
        return n;
    }

private:
    void spawnGrain (int sampleLength)
    {
        // Find a free slot
        Grain* slot = nullptr;
        for (auto& g : grains)
            if (!g.active) { slot = &g; break; }
        if (slot == nullptr) return;   // all slots busy — skip this spawn

        // Position: centred on 'grainPosition', randomised by scatter
        const float centre = grainPosition * static_cast<float> (sampleLength);
        const float spread = scatterAmount * grainSizeSamples * 2.f;
        float startPos = centre + (rng.nextFloat() * 2.f - 1.f) * spread;
        startPos = juce::jlimit (0.f, static_cast<float> (sampleLength - 2), startPos);

        // Pitch: small random detune per grain (cents → ratio)
        const float detuneCents = (rng.nextFloat() * 2.f - 1.f) * pitchSpread;
        slot->pitchRatio   = std::pow (2.f, detuneCents / 1200.f);
        slot->readPos      = startPos;
        slot->windowPhase  = 0.f;
        slot->phaseInc     = 1.f / juce::jmax (1.f, grainSizeSamples);

        // Stereo pan: equal-power
        const float pan      = rng.nextFloat() * 2.f - 1.f;   // -1 (L) → +1 (R)
        const float panAngle = (pan + 1.f) * juce::MathConstants<float>::halfPi * 0.5f;
        slot->panL  = std::cos (panAngle);
        slot->panR  = std::sin (panAngle);
        slot->active = true;
    }

    std::array<Grain, MAX_GRAINS> grains;
    juce::Random rng;

    float sr              = 44100.f;
    float grainSizeSamples = 2000.f;
    int   numActiveGrains  = 4;
    float scatterAmount    = 0.3f;
    float pitchSpread      = 15.f;
    float grainPosition    = 0.5f;
    float spawnInterval    = 500.f;
    float spawnCounter     = 0.f;
};
