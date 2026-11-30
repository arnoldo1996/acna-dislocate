#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

class DislocateAudioProcessor;

namespace acna
{

/** Live buffer waveform with lane position markers and shaper phase. */
class WaveformDisplay : public juce::Component, private juce::Timer
{
public:
    explicit WaveformDisplay (DislocateAudioProcessor&);
    ~WaveformDisplay() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    DislocateAudioProcessor& processor;
    std::vector<float> minValues, maxValues;
    float displaySeconds = 0.0f;
};

} // namespace acna
