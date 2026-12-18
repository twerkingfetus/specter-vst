#pragma once
#include <JuceHeader.h>
#include <vector>
#include <cmath>

/**
 * TapeProcessor — lo-fi tape degradation chain.
 *
 * Four independent effects, applied in series:
 *   1. WOW    — pitch flutter via LFO-modulated delay (tape motor instability)
 *   2. CRUSH  — bit-depth reduction (simulates cassette ADPCM / digital lo-fi)
 *   3. SATURATE — soft-clip (tanh) tape saturation / harmonic warmth
 *   4. CRACKLE — sparse random impulses (vinyl surface noise)
 */
class TapeProcessor
{
public:
    static constexpr int WOW_BUF_MS = 60;   // 60 ms max wow delay buffer

    void prepare (double sampleRate)
    {
        sr = static_cast<float> (sampleRate);
        const int wowBufSz = static_cast<int> (WOW_BUF_MS * 0.001f * sampleRate) + 2;
        wowBuf.assign (wowBufSz, 0.f);
        wowWritePos = 0;
        wowPhaseL   = 0.f;
        wowPhaseR   = juce::MathConstants<float>::pi;  // R slightly offset
    }

    /** All params 0–1 (normalised), except wowRateHz (0.05–5 Hz). */
    void setParams (float crush,    // 0 (off) – 1 (1-bit)
                    float saturate, // 0 (off) – 1 (heavy drive)
                    float wow,      // 0 (off) – 1 (heavy flutter)
                    float wowRateHz,
                    float crackle)  // 0 (off) – 1 (heavy crackle)
    {
        crushAmount    = crush;
        saturateAmount = saturate;
        wowAmount      = wow;
        wowRate        = wowRateHz;
        crackleAmount  = crackle;
    }

    void processBlock (juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numCh      = buffer.getNumChannels();

        for (int i = 0; i < numSamples; ++i)
        {
            const float wowPhaseInc = wowRate * juce::MathConstants<float>::twoPi / sr;

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* ptr = buffer.getWritePointer (ch);
                float  s   = ptr[i];

                // ── 1. WOW (pitch/timing flutter via modulated delay) ──────────────
                if (wowAmount > 0.001f)
                {
                    // Write into circular buffer
                    if (ch == 0)
                    {
                        wowBuf[wowWritePos] = s;
                        wowWritePos = (wowWritePos + 1) % static_cast<int> (wowBuf.size());
                        wowPhaseL += wowPhaseInc;
                        if (wowPhaseL > juce::MathConstants<float>::twoPi)
                            wowPhaseL -= juce::MathConstants<float>::twoPi;
                        wowPhaseR += wowPhaseInc;
                        if (wowPhaseR > juce::MathConstants<float>::twoPi)
                            wowPhaseR -= juce::MathConstants<float>::twoPi;
                    }
                    const float lfo        = (ch == 0) ? std::sin (wowPhaseL) : std::sin (wowPhaseR);
                    const float maxDelaySmp = wowAmount * 25.f;
                    const float delaySmp    = maxDelaySmp * (0.5f + 0.5f * lfo) + 1.f;
                    const int   bufSz       = static_cast<int> (wowBuf.size());
                    const int   readBase    = (wowWritePos - static_cast<int> (delaySmp) + bufSz) % bufSz;
                    const float frac        = delaySmp - std::floor (delaySmp);
                    const int   readNext    = (readBase + 1) % bufSz;
                    s = wowBuf[readBase] * (1.f - frac) + wowBuf[readNext] * frac;
                }

                // ── 2. CRUSH (bit-depth reduction) ────────────────────────────────
                if (crushAmount > 0.01f)
                {
                    const float bits  = juce::jmap (1.f - crushAmount, 0.f, 1.f, 2.f, 16.f);
                    const float steps = std::pow (2.f, bits - 1.f);
                    s = std::round (s * steps) / steps;
                }

                // ── 3. SATURATE (tanh soft clip) ──────────────────────────────────
                if (saturateAmount > 0.01f)
                {
                    const float drive = 1.f + saturateAmount * 9.f;
                    // Normalised tanh: output range stays ≈ ±1
                    s = std::tanh (s * drive) / std::tanh (drive);
                }

                // ── 4. CRACKLE (sparse random impulses) ───────────────────────────
                if (crackleAmount > 0.001f)
                {
                    const float threshold = 1.f - crackleAmount * 0.0012f;
                    if (crackleRng.nextFloat() > threshold)
                    {
                        const float impulse = (crackleRng.nextFloat() * 2.f - 1.f)
                                              * crackleAmount * 0.6f;
                        s += impulse;
                    }
                }

                ptr[i] = juce::jlimit (-1.f, 1.f, s);
            }
        }
    }

private:
    std::vector<float> wowBuf;
    int   wowWritePos  = 0;
    float wowPhaseL    = 0.f;
    float wowPhaseR    = 0.f;
    float sr           = 44100.f;

    float crushAmount    = 0.f;
    float saturateAmount = 0.f;
    float wowAmount      = 0.f;
    float wowRate        = 0.3f;
    float crackleAmount  = 0.f;

    juce::Random crackleRng;
};
