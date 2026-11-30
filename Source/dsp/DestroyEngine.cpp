#include "DestroyEngine.h"

#include <cmath>

namespace acna
{

void DestroyEngine::DelayLine::prepare (int lengthSamples)
{
    buffer.setSize (2, juce::jmax (8, lengthSamples), false, true, false);
    clear();
}

void DestroyEngine::DelayLine::clear()
{
    buffer.clear();
    writeIndex = 0;
}

float DestroyEngine::DelayLine::read (int channel, float delaySamples) const noexcept
{
    const int size = buffer.getNumSamples();

    if (size < 4)
        return 0.0f;

    const float d = juce::jlimit (1.0f, (float) (size - 2), delaySamples);
    float pos = (float) writeIndex - d;

    while (pos < 0.0f)
        pos += (float) size;

    const int i0 = (int) pos;
    const int i1 = (i0 + 1) % size;
    const float frac = pos - (float) i0;
    const auto* data = buffer.getReadPointer (juce::jlimit (0, buffer.getNumChannels() - 1, channel));

    return data[i0] + (data[i1] - data[i0]) * frac;
}

void DestroyEngine::DelayLine::push (int channel, float value) noexcept
{
    buffer.setSample (juce::jlimit (0, buffer.getNumChannels() - 1, channel), writeIndex, value);
}

void DestroyEngine::DelayLine::advance() noexcept
{
    if (++writeIndex >= buffer.getNumSamples())
        writeIndex = 0;
}

void DestroyEngine::prepare (double sampleRate, int maximumBlockSize)
{
    juce::ignoreUnused (maximumBlockSize);

    sr = juce::jmax (8000.0, sampleRate);

    delay.prepare ((int) (sr * 0.75));
    diffA.prepare ((int) (sr * 0.12));
    diffB.prepare ((int) (sr * 0.19));

    reset();
}

void DestroyEngine::reset()
{
    delay.clear();
    diffA.clear();
    diffB.clear();

    toneStateL = 0.0f;
    toneStateR = 0.0f;
    ringPhase = 0.0f;
    srrHoldL = 0.0f;
    srrHoldR = 0.0f;
    srrCounter = 0;
}

void DestroyEngine::process (float* left, float* right, int numSamples, const DestroyParams& p) noexcept
{
    const float damage = juce::jlimit (0.0f, 1.0f, p.damage);

    // Bit depth: 16 bit down to 4 bit as crush + damage increase.
    const int bits = juce::jlimit (4, 16, 16 - (int) std::lround (juce::jlimit (0.0f, 1.0f, p.crush) * damage * 12.0f));
    const float steps = (float) (1 << bits);
    const float quantStep = 2.0f / juce::jmax (1.0f, steps);
    const bool doCrush = p.crush * damage > 0.001f;

    const int srrFactor = juce::jlimit (1, 64, 1 + (int) std::lround (juce::jlimit (0.0f, 1.0f, p.sampleRateReduce) * damage * 63.0f));
    const bool doSrr = srrFactor > 1;

    const float ringAmount = juce::jlimit (0.0f, 1.0f, p.ringMod);
    const float ringInc = juce::jlimit (10.0f, 8000.0f, p.ringFreq) * juce::MathConstants<float>::twoPi / (float) sr;

    const float driveGain = 1.0f + juce::jlimit (0.0f, 1.0f, p.drive) * damage * 10.0f;
    const bool doDrive = p.drive * damage > 0.001f;

    const float toneCutoff = juce::jlimit (120.0f, (float) (sr * 0.45),
                                           200.0f * std::pow (90.0f, juce::jlimit (0.0f, 1.0f, p.tone)));
    const float toneCoeff = std::exp (-juce::MathConstants<float>::twoPi * toneCutoff / (float) sr);

    const float diffusion = juce::jlimit (0.0f, 1.0f, p.diffusion) * 0.65f;
    const float diffDelayA = (float) (sr * 0.029);
    const float diffDelayB = (float) (sr * 0.047);

    const float delaySamples = juce::jlimit (1.0f, (float) (delay.buffer.getNumSamples() - 2),
                                             juce::jlimit (1.0f, 500.0f, p.delayMs) * 0.001f * (float) sr);
    const float feedback = juce::jlimit (0.0f, 0.92f, p.feedback);
    const float delayMix = juce::jlimit (0.0f, 1.0f, p.delayMix);

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        if (ringAmount > 0.001f)
        {
            const float m = std::sin (ringPhase);
            ringPhase += ringInc;

            if (ringPhase > juce::MathConstants<float>::twoPi)
                ringPhase -= juce::MathConstants<float>::twoPi;

            l = l * (1.0f - ringAmount) + l * m * ringAmount;
            r = r * (1.0f - ringAmount) + r * m * ringAmount;
        }

        if (doSrr)
        {
            if (--srrCounter <= 0)
            {
                srrCounter = srrFactor;
                srrHoldL = l;
                srrHoldR = r;
            }
            else
            {
                l = srrHoldL;
                r = srrHoldR;
            }
        }

        if (doCrush)
        {
            l = quantStep * std::round (l / quantStep);
            r = quantStep * std::round (r / quantStep);
        }

        if (doDrive)
        {
            l = std::tanh (l * driveGain) / std::sqrt (driveGain);
            r = std::tanh (r * driveGain) / std::sqrt (driveGain);
        }

        toneStateL = (1.0f - toneCoeff) * l + toneCoeff * toneStateL;
        toneStateR = (1.0f - toneCoeff) * r + toneCoeff * toneStateR;
        l = toneStateL;
        r = toneStateR;

        if (diffusion > 0.001f)
        {
            const float dA = diffA.read (0, diffDelayA);
            const float lOut = -diffusion * l + dA;
            diffA.push (0, l + diffusion * lOut);

            const float dAr = diffA.read (1, diffDelayA);
            const float rOut = -diffusion * r + dAr;
            diffA.push (1, r + diffusion * rOut);

            const float dB = diffB.read (0, diffDelayB);
            const float lOut2 = -diffusion * lOut + dB;
            diffB.push (0, lOut + diffusion * lOut2);

            const float dBr = diffB.read (1, diffDelayB);
            const float rOut2 = -diffusion * rOut + dBr;
            diffB.push (1, rOut + diffusion * rOut2);

            l = lOut2;
            r = rOut2;
        }

        if (delayMix > 0.001f)
        {
            const float dl = delay.read (0, delaySamples);
            const float dr = delay.read (1, delaySamples);
            delay.push (0, l + dl * feedback);
            delay.push (1, r + dr * feedback);

            l = l * (1.0f - delayMix) + dl * delayMix;
            r = r * (1.0f - delayMix) + dr * delayMix;
        }
        else
        {
            delay.push (0, 0.0f);
            delay.push (1, 0.0f);
        }

        delay.advance();
        diffA.advance();
        diffB.advance();

        left[i] = std::tanh (l * 1.1f) * 0.95f;
        right[i] = std::tanh (r * 1.1f) * 0.95f;
    }
}

} // namespace acna
