#include "SpectralEngine.h"

#include <cmath>
#include <cstring>

namespace acna
{
namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr float reconstructionGain = 2.0f / 3.0f; // 1 / sum(w^2) for Hann at 75% overlap
}

void SpectralEngine::Channel::push (float value) noexcept
{
    queue[(size_t) queueWrite] = value;
    queueWrite = (queueWrite + 1) % queueSize;
    ++queueCount;
}

float SpectralEngine::Channel::pop() noexcept
{
    if (queueCount <= 0)
        return 0.0f;

    const float value = queue[(size_t) queueRead];
    queueRead = (queueRead + 1) % queueSize;
    --queueCount;
    return value;
}

void SpectralEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);

    for (int i = 0; i < fftSize; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (twoPi * (float) i / (float) fftSize);

    for (int i = 0; i < hilbertTaps; ++i)
    {
        const int m = i - hilbertDelay;
        float coefficient = (std::abs (m) % 2 == 1) ? (2.0f / (juce::MathConstants<float>::pi * (float) m))
                                                    : 0.0f;

        const float w = 0.42f
                        - 0.5f * std::cos (twoPi * (float) i / (float) (hilbertTaps - 1))
                        + 0.08f * std::cos (2.0f * twoPi * (float) i / (float) (hilbertTaps - 1));

        hilbertCoefficients[(size_t) i] = coefficient * w;
    }

    prepared = true;
    reset();
}

void SpectralEngine::reset()
{
    for (auto& channel : channels)
    {
        channel.inputRing.fill (0.0f);
        channel.inputWrite = 0;
        channel.ola.fill (0.0f);
        channel.heldMag.fill (0.0f);
        channel.frozenPhase.fill (0.0f);
        channel.queue.fill (0.0f);
        channel.queueWrite = 0;
        channel.queueRead = 0;
        channel.queueCount = 0;
        channel.hilbert.fill (0.0f);
        channel.hilbertWrite = 0;
        channel.dryDelay.fill (0.0f);
        channel.dryWrite = 0;

        // Prime the output queue with one hop so the first frame can be
        // produced without underflow. The STFT itself supplies the rest of the
        // latency (see getLatencySamples).
        for (int i = 0; i < hopSize; ++i)
            channel.push (0.0f);
    }

    samplesSinceHop = 0;
    freezeWasActive = false;
    shiftPhase = 0.0f;
}

void SpectralEngine::processFrame (const SpectralParams& params) noexcept
{
    const float freeze = juce::jlimit (0.0f, 1.0f, params.freeze);
    const bool freezeActive = freeze > 0.001f;
    const bool startingFreeze = freezeActive && ! freezeWasActive;
    const float shift = juce::jlimit (-32.0f, 32.0f, params.shiftBins);
    const float blur = juce::jlimit (0.0f, 1.0f, params.blur);

    for (auto& channel : channels)
    {
        int readIndex = channel.inputWrite;

        for (int n = 0; n < fftSize; ++n)
        {
            timeDomain[(size_t) n] = { channel.inputRing[(size_t) readIndex] * window[(size_t) n], 0.0f };
            readIndex = (readIndex + 1) % fftSize;
        }

        fft.perform (timeDomain.data(), freqDomain.data(), false);

        if (freezeActive)
        {
            if (startingFreeze)
            {
                for (int k = 0; k < numBins; ++k)
                {
                    channel.heldMag[(size_t) k] = std::abs (freqDomain[(size_t) k]);
                    channel.frozenPhase[(size_t) k] = std::arg (freqDomain[(size_t) k]);
                }
            }

            for (int k = 0; k < numBins; ++k)
            {
                auto& phase = channel.frozenPhase[(size_t) k];
                phase += twoPi * (float) k * (float) hopSize / (float) fftSize;

                if (phase > 1.0e6f)
                    phase -= 1.0e6f;

                const auto frozen = std::polar (channel.heldMag[(size_t) k], phase);
                freqDomain[(size_t) k] = freqDomain[(size_t) k] * (1.0f - freeze) + frozen * freeze;
            }
        }
        else
        {
            for (int k = 0; k < numBins; ++k)
                channel.heldMag[(size_t) k] = std::abs (freqDomain[(size_t) k]);
        }

        if (std::abs (shift) > 0.001f)
        {
            shiftedDomain.fill ({ 0.0f, 0.0f });

            for (int k = 0; k < numBins; ++k)
            {
                const float source = (float) k - shift;

                if (source < 0.0f || source > (float) (numBins - 1))
                    continue;

                const int lower = (int) source;
                const int upper = juce::jmin (lower + 1, numBins - 1);
                const float fraction = source - (float) lower;

                shiftedDomain[(size_t) k] = freqDomain[(size_t) lower] * (1.0f - fraction)
                                            + freqDomain[(size_t) upper] * fraction;
            }

            for (int k = 1; k < numBins - 1; ++k)
                shiftedDomain[(size_t) (fftSize - k)] = std::conj (shiftedDomain[(size_t) k]);

            shiftedDomain[0] = { shiftedDomain[0].real(), 0.0f };
            shiftedDomain[(size_t) (numBins - 1)] = { shiftedDomain[(size_t) (numBins - 1)].real(), 0.0f };

            freqDomain = shiftedDomain;
        }

        if (blur > 0.001f)
        {
            for (int k = 0; k < numBins; ++k)
                magnitudes[(size_t) k] = std::abs (freqDomain[(size_t) k]);

            for (int k = 1; k < numBins - 1; ++k)
            {
                const float smoothed = (magnitudes[(size_t) (k - 1)]
                                        + 2.0f * magnitudes[(size_t) k]
                                        + magnitudes[(size_t) (k + 1)]) * 0.25f;

                const float magnitude = magnitudes[(size_t) k]
                                        + (smoothed - magnitudes[(size_t) k]) * blur;
                const float phase = std::arg (freqDomain[(size_t) k]);
                freqDomain[(size_t) k] = std::polar (magnitude, phase);
            }
        }

        // Restore Hermitian symmetry for a real output.
        for (int k = 1; k < numBins - 1; ++k)
            freqDomain[(size_t) (fftSize - k)] = std::conj (freqDomain[(size_t) k]);

        freqDomain[0] = { freqDomain[0].real(), 0.0f };
        freqDomain[(size_t) (numBins - 1)] = { freqDomain[(size_t) (numBins - 1)].real(), 0.0f };

        fft.perform (freqDomain.data(), timeDomain.data(), true);

        for (int n = 0; n < fftSize; ++n)
            channel.ola[(size_t) n] += timeDomain[(size_t) n].real() * window[(size_t) n] * reconstructionGain;

        for (int n = 0; n < hopSize; ++n)
            channel.push (channel.ola[(size_t) n]);

        std::memmove (channel.ola.data(), channel.ola.data() + hopSize,
                      (size_t) (fftSize - hopSize) * sizeof (float));
        std::fill (channel.ola.end() - hopSize, channel.ola.end(), 0.0f);
    }

    freezeWasActive = freezeActive;
}

float SpectralEngine::applyFrequencyShift (Channel& channel, float sample,
                                           float cosPhase, float sinPhase, float blend) noexcept
{
    channel.hilbert[(size_t) channel.hilbertWrite] = sample;

    float quadrature = 0.0f;

    if (blend > 0.0f)
    {
        int index = channel.hilbertWrite;

        for (int i = 0; i < hilbertTaps; ++i)
        {
            quadrature += hilbertCoefficients[(size_t) i] * channel.hilbert[(size_t) index];
            index = index == 0 ? hilbertTaps - 1 : index - 1;
        }
    }

    channel.hilbertWrite = (channel.hilbertWrite + 1) % hilbertTaps;

    channel.dryDelay[(size_t) channel.dryWrite] = sample;
    const int readIndex = (channel.dryWrite - hilbertDelay + (hilbertDelay + 1)) % (hilbertDelay + 1);
    const float dry = channel.dryDelay[(size_t) readIndex];
    channel.dryWrite = (channel.dryWrite + 1) % (hilbertDelay + 1);

    if (blend <= 0.0f)
        return dry;

    const float shifted = dry * cosPhase - quadrature * sinPhase;
    return dry + (shifted - dry) * blend;
}

void SpectralEngine::process (float* left, float* right, int numSamples,
                              const SpectralParams& params) noexcept
{
    if (! prepared || numSamples <= 0)
        return;

    const float frequency = juce::jlimit (-4000.0f, 4000.0f, params.freqShiftHz);
    const float frequencyBlend = juce::jlimit (0.0f, 1.0f, std::abs (frequency) / 25.0f);
    const float phaseIncrement = twoPi * frequency / (float) sr;

    for (int i = 0; i < numSamples; ++i)
    {
        channels[0].inputRing[(size_t) channels[0].inputWrite] = left[i];
        channels[1].inputRing[(size_t) channels[1].inputWrite] = right[i];

        channels[0].inputWrite = (channels[0].inputWrite + 1) % fftSize;
        channels[1].inputWrite = (channels[1].inputWrite + 1) % fftSize;

        if (++samplesSinceHop >= hopSize)
        {
            samplesSinceHop = 0;
            processFrame (params);
        }

        float l = channels[0].pop();
        float r = channels[1].pop();

        shiftPhase += phaseIncrement;

        if (shiftPhase > twoPi)
            shiftPhase -= twoPi;
        else if (shiftPhase < -twoPi)
            shiftPhase += twoPi;

        const float cosPhase = std::cos (shiftPhase);
        const float sinPhase = std::sin (shiftPhase);

        l = applyFrequencyShift (channels[0], l, cosPhase, sinPhase, frequencyBlend);
        r = applyFrequencyShift (channels[1], r, cosPhase, sinPhase, frequencyBlend);

        left[i] = l;
        right[i] = r;
    }
}

} // namespace acna
