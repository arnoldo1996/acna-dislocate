#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

class DislocateAudioProcessor;

namespace acna
{

/** Real FFT analyser of the engine output, log-frequency display. */
class SpectrumDisplay : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumDisplay (DislocateAudioProcessor&);
    ~SpectrumDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    static constexpr int numBins = fftSize / 2;

    DislocateAudioProcessor& processor;

    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize,
                                                 juce::dsp::WindowingFunction<float>::hann };

    std::array<float, fftSize> timeData {};
    std::array<float, fftSize * 2> fftData {};
    std::array<float, numBins> magnitudes {};
};

} // namespace acna
