#include "CircularBuffer.h"

#include <cmath>

namespace acna
{

void CircularBuffer::prepare (int numChannels, int capacitySamples)
{
    capacity = juce::jmax (2, capacitySamples);
    data.setSize (juce::jmax (1, numChannels), capacity, false, true, false);
    data.clear();
    writeCount.store (0, std::memory_order_release);
}

void CircularBuffer::clear()
{
    data.clear();
    writeCount.store (0, std::memory_order_release);
}

void CircularBuffer::write (const float* left, const float* right, int numSamples) noexcept
{
    if (capacity <= 0 || numSamples <= 0)
        return;

    auto wc = writeCount.load (std::memory_order_relaxed);
    const int start = wrap (wc);
    const int first = juce::jmin (numSamples, capacity - start);

    auto* dstL = data.getWritePointer (0);
    auto* dstR = data.getNumChannels() > 1 ? data.getWritePointer (1) : dstL;

    juce::FloatVectorOperations::copy (dstL + start, left, first);
    juce::FloatVectorOperations::copy (dstR + start, right != nullptr ? right : left, first);

    if (numSamples > first)
    {
        const int remaining = numSamples - first;
        juce::FloatVectorOperations::copy (dstL, left + first, remaining);
        juce::FloatVectorOperations::copy (dstR, (right != nullptr ? right : left) + first, remaining);
    }

    writeCount.store (wc + numSamples, std::memory_order_release);
}

float CircularBuffer::readSample (int channel, double absolutePosition) const noexcept
{
    if (capacity <= 0 || data.getNumChannels() == 0)
        return 0.0f;

    const auto ch = juce::jlimit (0, data.getNumChannels() - 1, channel);
    const auto* src = data.getReadPointer (ch);

    const double floored = std::floor (absolutePosition);
    const auto base = (juce::int64) floored;
    const float frac = (float) (absolutePosition - floored);

    const float a = src[wrap (base)];
    const float b = src[wrap (base + 1)];

    return a + (b - a) * frac;
}

} // namespace acna
