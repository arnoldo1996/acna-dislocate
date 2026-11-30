#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace acna
{

struct DestroyParams
{
    float crush = 0.0f;
    float sampleRateReduce = 0.0f;
    float ringMod = 0.0f;
    float ringFreq = 220.0f;
    float tone = 0.6f;
    float drive = 0.0f;
    float feedback = 0.0f;
    float delayMs = 150.0f;
    float delayMix = 0.0f;
    float diffusion = 0.0f;
    float damage = 0.0f;
};

/**
    Engine 05 - DESTROY.

    Bitcrush, sample-rate reduction, ring modulation, tone shaping, tape-style
    saturation, diffusion, a feedback delay and a final soft clip. Spectral
    freeze / spectral shift / frequency shifting are reserved for V0.5 and are
    intentionally not faked here.
*/
class DestroyEngine
{
public:
    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    void process (float* left, float* right, int numSamples, const DestroyParams& params) noexcept;

private:
    struct DelayLine
    {
        juce::AudioBuffer<float> buffer;
        int writeIndex = 0;

        void prepare (int lengthSamples);
        void clear();
        float read (int channel, float delaySamples) const noexcept;
        void push (int channel, float value) noexcept;
        void advance() noexcept;
    };

    DelayLine delay;
    DelayLine diffA;
    DelayLine diffB;

    double sr = 48000.0;
    float toneStateL = 0.0f;
    float toneStateR = 0.0f;
    float ringPhase = 0.0f;
    float srrHoldL = 0.0f;
    float srrHoldR = 0.0f;
    int srrCounter = 0;
};

} // namespace acna
