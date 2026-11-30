#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace acna
{

/**
    A preallocated stereo ring buffer addressed by absolute sample index.

    All access happens on the audio thread (write + granular reads). The GUI
    never touches this buffer directly - BufferEngine publishes peak data for
    the waveform display instead.
*/
class CircularBuffer
{
public:
    void prepare (int numChannels, int capacitySamples);
    void clear();

    void write (const float* left, const float* right, int numSamples) noexcept;

    /** Linear-interpolated read at an absolute sample position, wrapped. */
    float readSample (int channel, double absolutePosition) const noexcept;

    int getCapacity() const noexcept { return capacity; }
    juce::int64 getWriteCount() const noexcept { return writeCount.load (std::memory_order_relaxed); }
    void setWriteCount (juce::int64 count) noexcept { writeCount.store (count, std::memory_order_release); }

private:
    juce::AudioBuffer<float> data;
    int capacity = 0;
    std::atomic<juce::int64> writeCount { 0 };

    int wrap (juce::int64 index) const noexcept
    {
        auto m = index % capacity;
        return (int) (m < 0 ? m + capacity : m);
    }
};

} // namespace acna
