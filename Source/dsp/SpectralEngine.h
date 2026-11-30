#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <complex>

namespace acna
{

struct SpectralParams
{
    float freeze = 0.0f;
    float shiftBins = 0.0f;
    float blur = 0.0f;
    float freqShiftHz = 0.0f;
};

/**
    Engine 05 - SPECTRAL (V0.5).

    STFT with a 1024-point Hann window and 75% overlap. Provides spectral freeze,
    bin shift, spectral blur and a Hilbert-based frequency shifter. The stage
    reports a fixed latency (FFT size + Hilbert group delay) so the processor can
    delay the dry path to match and let the host compensate as a single value.
*/
class SpectralEngine
{
public:
    static constexpr int fftOrder = 10;
    static constexpr int fftSize = 1 << fftOrder;   // 1024
    static constexpr int hopSize = fftSize / 4;     // 256
    static constexpr int numBins = fftSize / 2 + 1;
    static constexpr int hilbertTaps = 255;
    static constexpr int hilbertDelay = (hilbertTaps - 1) / 2;
    static constexpr int queueSize = 1 << 15;

    void prepare (double sampleRate);
    void reset();

    void process (float* left, float* right, int numSamples, const SpectralParams& params) noexcept;

    int getLatencySamples() const noexcept { return fftSize + hilbertDelay; }

private:
    struct Channel
    {
        std::array<float, fftSize> inputRing {};
        int inputWrite = 0;

        std::array<float, fftSize> ola {};

        std::array<float, numBins> heldMag {};
        std::array<float, numBins> frozenPhase {};

        std::array<float, queueSize> queue {};
        int queueWrite = 0, queueRead = 0, queueCount = 0;

        std::array<float, hilbertTaps> hilbert {};
        int hilbertWrite = 0;

        std::array<float, hilbertDelay + 1> dryDelay {};
        int dryWrite = 0;

        void push (float value) noexcept;
        float pop() noexcept;
    };

    void processFrame (const SpectralParams& params) noexcept;
    float applyFrequencyShift (Channel& channel, float sample,
                               float cosPhase, float sinPhase, float blend) noexcept;

    std::array<Channel, 2> channels;
    std::array<float, fftSize> window {};
    std::array<float, hilbertTaps> hilbertCoefficients {};
    std::array<std::complex<float>, fftSize> timeDomain {};
    std::array<std::complex<float>, fftSize> freqDomain {};
    std::array<std::complex<float>, fftSize> shiftedDomain {};
    std::array<float, numBins> magnitudes {};

    juce::dsp::FFT fft { fftOrder };

    double sr = 48000.0;
    int samplesSinceHop = 0;
    bool freezeWasActive = false;
    float shiftPhase = 0.0f;
    bool prepared = false;
};

} // namespace acna
