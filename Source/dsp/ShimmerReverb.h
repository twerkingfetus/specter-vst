#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>

/**
 * ShimmerReverb — Schroeder FDN reverb with a crossfading pitch shifter
 * in the feedback path (the classic Eno/Lanois shimmer technique).
 *
 * Architecture:
 *   input + shimmer_feedback
 *       → 4× parallel comb filters (Schroeder)
 *       → 2× series allpass diffusers
 *       → reverb output
 *       → crossfading pitch shifter (+5th or +octave)
 *       → shimmer_feedback (fed back to input)
 *
 * References:
 *   - Valhalla DSP blog: "Shimmer: Modulation, autocorrelation and decorrelation"
 *   - CCRMA Stanford: "Shimmer Audio Effect – A Harmonic Reverberator"
 *   - Schroeder (1962), "Natural-sounding artificial reverberation"
 */
class ShimmerReverb
{
public:
    static constexpr int PITCH_BUF_SIZE = 8192;   // must be power of 2
    static constexpr int XFADE_LEN      = 512;
    static constexpr int NUM_COMBS      = 4;
    static constexpr int NUM_APS        = 2;

    void prepare (double sampleRate, int /*blockSize*/)
    {
        sr = static_cast<float> (sampleRate);

        // Delay times tuned to avoid colouration (Moorer 1979 prime-ish values)
        static const float combMs[] = { 29.7f, 37.1f, 41.1f, 43.7f };
        for (int i = 0; i < NUM_COMBS; ++i)
        {
            const int sz = static_cast<int> (combMs[i] * 0.001f * sampleRate) + 1;
            combBuf[i].assign (sz, 0.f);
            combPos[i] = 0;
            combFb[i]  = 0.84f;   // will be updated by setParams
        }

        static const float apMs[] = { 5.0f, 1.7f };
        for (int i = 0; i < NUM_APS; ++i)
        {
            const int sz = static_cast<int> (apMs[i] * 0.001f * sampleRate) + 1;
            apBuf[i].assign (sz, 0.f);
            apPos[i] = 0;
        }

        pitchBuf.assign (PITCH_BUF_SIZE, 0.f);
        writeHead     = 0;
        readHead1     = 0.f;
        readHead2     = static_cast<float> (PITCH_BUF_SIZE / 2);
        xfadePos      = XFADE_LEN;    // start fully on rh1
        shimmerFb     = 0.f;
    }

    /**
     * @param roomSize    0–1  (reverb density / size)
     * @param decay       0–1  (mapped to 0.5s – 15s RT60)
     * @param shimmerAmt  0–1  (how much pitch-shifted signal feeds back)
     * @param shimmerMode 0=fifth (+7 ST), 1=octave (+12 ST)
     */
    void setParams (float roomSize, float decay, float shimmerAmt, float shimmerMode)
    {
        const float decayTime = 0.5f + decay * 14.5f;  // 0.5 → 15 s

        for (int i = 0; i < NUM_COMBS; ++i)
        {
            const float delayMs = static_cast<float> (combBuf[i].size()) / sr * 1000.f;
            // RT60 formula: fb = 10^(-3 * delayTime / decayTime)
            float fb = std::pow (10.f, -3.f * delayMs * 0.001f / decayTime);
            combFb[i] = juce::jlimit (0.f, 0.98f, fb * (0.6f + roomSize * 0.38f));
        }

        shimmerAmount = shimmerAmt;
        const float semitones = shimmerMode < 0.5f ? 7.f : 12.f;
        shimmerRatio  = std::pow (2.f, semitones / 12.f);
    }

    /** Process in-place. Blends dry/wet by mix (0=dry, 1=full wet). */
    void processBlock (juce::AudioBuffer<float>& buffer, float mix)
    {
        if (mix < 0.001f) return;

        const int numSamples = buffer.getNumSamples();
        const int numCh      = buffer.getNumChannels();

        for (int i = 0; i < numSamples; ++i)
        {
            // Mono sum for reverb input
            float monoIn = 0.f;
            for (int ch = 0; ch < numCh; ++ch)
                monoIn += buffer.getReadPointer (ch)[i];
            monoIn /= static_cast<float> (numCh);

            // Inject shimmer feedback
            const float x = monoIn + shimmerFb * shimmerAmount * 0.35f;

            // 4 parallel comb filters
            float combSum = 0.f;
            for (int c = 0; c < NUM_COMBS; ++c)
            {
                const int bufSz   = static_cast<int> (combBuf[c].size());
                const float delay = combBuf[c][combPos[c]];
                combBuf[c][combPos[c]] = x + delay * combFb[c];
                combPos[c] = (combPos[c] + 1) % bufSz;
                combSum += delay;
            }
            combSum *= 0.25f;

            // 2 series allpass diffusers (g = 0.5)
            float ap = combSum;
            for (int a = 0; a < NUM_APS; ++a)
            {
                const int bufSz   = static_cast<int> (apBuf[a].size());
                const float delay = apBuf[a][apPos[a]];
                const float v     = ap + delay * 0.5f;
                apBuf[a][apPos[a]] = v;
                apPos[a] = (apPos[a] + 1) % bufSz;
                ap = delay - 0.5f * v;
            }

            // Store reverb output as shimmer input for next cycle
            shimmerFb = pitchShiftSample (ap);

            // Write mixed output back to all channels
            for (int ch = 0; ch < numCh; ++ch)
            {
                float* ptr = buffer.getWritePointer (ch);
                ptr[i] = ptr[i] * (1.f - mix) + ap * mix;
            }
        }
    }

private:
    /** Crossfading single-sideband pitch shifter (time-domain, no FFT).
     *  Writes input to circular buffer; two read heads advance at shimmerRatio speed.
     *  When one head approaches the write head, it crossfades to the other. */
    float pitchShiftSample (float input)
    {
        pitchBuf[writeHead] = input;

        const int r1i = static_cast<int> (readHead1) & (PITCH_BUF_SIZE - 1);
        const int r2i = static_cast<int> (readHead2) & (PITCH_BUF_SIZE - 1);
        const float f1 = readHead1 - std::floor (readHead1);
        const float f2 = readHead2 - std::floor (readHead2);

        const float s1 = pitchBuf[r1i] * (1.f - f1)
                       + pitchBuf[(r1i + 1) & (PITCH_BUF_SIZE - 1)] * f1;
        const float s2 = pitchBuf[r2i] * (1.f - f2)
                       + pitchBuf[(r2i + 1) & (PITCH_BUF_SIZE - 1)] * f2;

        const float xfade = static_cast<float> (xfadePos) / static_cast<float> (XFADE_LEN);
        const float out   = s1 * (1.f - xfade) + s2 * xfade;

        readHead1 += shimmerRatio;
        readHead2 += shimmerRatio;

        // Wrap and restart crossfade when a head catches the write head
        const int gap = (writeHead - static_cast<int> (readHead1) + PITCH_BUF_SIZE) & (PITCH_BUF_SIZE - 1);
        if (gap < 128)
        {
            readHead1 = readHead2;
            readHead2 = readHead1 + static_cast<float> (PITCH_BUF_SIZE / 2);
            xfadePos  = 0;
        }
        // Keep heads in range
        while (readHead1 >= static_cast<float> (PITCH_BUF_SIZE * 2)) readHead1 -= PITCH_BUF_SIZE;
        while (readHead2 >= static_cast<float> (PITCH_BUF_SIZE * 2)) readHead2 -= PITCH_BUF_SIZE;

        if (xfadePos < XFADE_LEN) ++xfadePos;

        writeHead = (writeHead + 1) & (PITCH_BUF_SIZE - 1);
        return out;
    }

    // ── Reverb buffers ────────────────────────────────────────────────────────
    std::array<std::vector<float>, NUM_COMBS> combBuf;
    std::array<std::vector<float>, NUM_APS>   apBuf;
    std::array<int,   NUM_COMBS> combPos = {};
    std::array<int,   NUM_APS>   apPos   = {};
    std::array<float, NUM_COMBS> combFb  = {};

    // ── Pitch shifter ─────────────────────────────────────────────────────────
    std::vector<float> pitchBuf;
    int   writeHead   = 0;
    float readHead1   = 0.f;
    float readHead2   = 0.f;
    int   xfadePos    = 0;

    float shimmerFb     = 0.f;
    float shimmerAmount = 0.3f;
    float shimmerRatio  = 2.0f;
    float sr            = 44100.f;
};
