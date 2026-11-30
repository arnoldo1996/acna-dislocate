#include "BufferEngine.h"

#include <cmath>

namespace acna
{

void BufferEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);

    const int capacity = (int) std::ceil (sr * maxBufferSeconds) + 32;
    ring.prepare (2, capacity);
    pendingBuffer.setSize (2, capacity, false, true, false);
    pendingBuffer.clear();

    importState.store ((int) ImportState::idle);
    importReady = false;
    importLength = 0;
    copyCursor = 0;

    scopeInterval = juce::jmax (512, (int) (sr * 0.1));

    reset();
}

void BufferEngine::reset()
{
    ring.clear();

    holdEnd = 0;
    holdLength = 0;
    holding = false;
    wasHolding = false;

    oneShotActive = false;
    oneShotCaptured = 0;

    importReady = false;
    importLength = 0;
    copyCursor = 0;

    displayEndAtomic.store (0, std::memory_order_relaxed);
    displayLengthAtomic.store (0, std::memory_order_relaxed);

    for (auto& s : scopeBuffers)
    {
        s.mn.fill (0.0f);
        s.mx.fill (0.0f);
    }

    scopeActive.store (0, std::memory_order_release);
    scopeCounter = 0;
}

void BufferEngine::handleRequests() noexcept
{
    if (clearRequested.exchange (false, std::memory_order_acquire))
    {
        ring.clear();
        importReady = false;
        importLength = 0;
        copyCursor = 0;
        holdEnd = 0;
        holdLength = 0;
        wasHolding = false;
        oneShotActive = false;
        oneShotCaptured = 0;

        if (importState.load (std::memory_order_acquire) == (int) ImportState::consuming)
            importState.store ((int) ImportState::idle, std::memory_order_release);
    }

    if (oneShotRequested.exchange (false, std::memory_order_acquire))
    {
        ring.clear();
        importReady = false;
        oneShotActive = true;
        oneShotCaptured = 0;
        wasHolding = false;
    }
}

void BufferEngine::handleImport() noexcept
{
    auto st = importState.load (std::memory_order_acquire);

    if (st == (int) ImportState::pending)
    {
        ring.clear();
        copyCursor = 0;
        importLength = pendingLength.load (std::memory_order_acquire);
        importReady = false;
        wasHolding = false;
        importState.store ((int) ImportState::consuming, std::memory_order_release);
        st = (int) ImportState::consuming;
    }

    if (st == (int) ImportState::consuming)
    {
        const int total = importLength;
        const int chunk = juce::jmin (65536, total - copyCursor);

        if (chunk > 0)
        {
            ring.write (pendingBuffer.getReadPointer (0) + copyCursor,
                        pendingBuffer.getReadPointer (1) + copyCursor,
                        chunk);
            copyCursor += chunk;
        }

        if (copyCursor >= total)
        {
            importReady = true;
            holdEnd = total;
            holdLength = total;
            wasHolding = true;
            importState.store ((int) ImportState::idle, std::memory_order_release);

            // Publish peaks immediately so the waveform appears as soon as the
            // import lands, even if the audio device is idle.
            updateScope (holdEnd, holdLength);
        }

        displayEndAtomic.store (copyCursor, std::memory_order_relaxed);
        displayLengthAtomic.store (copyCursor, std::memory_order_relaxed);
    }
}

void BufferEngine::process (const juce::AudioBuffer<float>& input,
                            bool freezeRequested,
                            BufferMode mode,
                            float lengthSeconds,
                            bool midiGate) noexcept
{
    handleRequests();

    if (importState.load (std::memory_order_acquire) != (int) ImportState::idle)
    {
        handleImport();
        return;
    }

    const int numSamples = input.getNumSamples();
    const auto* l = input.getNumChannels() > 0 ? input.getReadPointer (0) : nullptr;
    const auto* r = input.getNumChannels() > 1 ? input.getReadPointer (1) : l;

    const bool importedHold = importReady;
    const bool modeHold = (mode == BufferMode::freeze || mode == BufferMode::loop);
    const bool oneShotHold = (mode == BufferMode::oneShot && ! oneShotActive);
    const bool hold = importedHold || freezeRequested || modeHold || oneShotHold;

    if (! hold && l != nullptr && numSamples > 0)
    {
        bool shouldWrite = true;

        if (mode == BufferMode::midiCapture)
            shouldWrite = midiGate;

        if (shouldWrite)
        {
            ring.write (l, r, numSamples);

            if (oneShotActive)
            {
                oneShotCaptured += numSamples;

                if (oneShotCaptured >= windowSamples (lengthSeconds))
                    oneShotActive = false;
            }
        }
    }

    const auto writeCount = ring.getWriteCount();

    if (! hold)
    {
        holdEnd = writeCount;
        holdLength = juce::jmin ((juce::int64) windowSamples (lengthSeconds), writeCount);
        holding = false;
        wasHolding = false;
    }
    else
    {
        if (! wasHolding)
        {
            if (importReady)
            {
                holdEnd = importLength;
                holdLength = importLength;
            }
            else
            {
                holdEnd = writeCount;
                holdLength = juce::jmin ((juce::int64) windowSamples (lengthSeconds), writeCount);
            }

            wasHolding = true;
        }

        holding = true;
    }

    displayEndAtomic.store (holdEnd, std::memory_order_relaxed);
    displayLengthAtomic.store (holdLength, std::memory_order_relaxed);

    if (++scopeCounter >= scopeInterval)
    {
        scopeCounter = 0;
        updateScope (holdEnd, holdLength);
    }
}

void BufferEngine::updateScope (juce::int64 endSample, juce::int64 lengthSamples) noexcept
{
    const int next = 1 - scopeActive.load (std::memory_order_relaxed);
    auto& dst = scopeBuffers[(size_t) next];

    if (lengthSamples < 2)
    {
        dst.mn.fill (0.0f);
        dst.mx.fill (0.0f);
        scopeActive.store (next, std::memory_order_release);
        return;
    }

    const double step = (double) lengthSamples / (double) scopeBins;
    const auto start = endSample - lengthSamples;

    for (int b = 0; b < scopeBins; ++b)
    {
        float mn = 0.0f;
        float mx = 0.0f;

        for (int k = 0; k < 6; ++k)
        {
            const double p = (double) start + (double) b * step + step * (double) k / 6.0;
            const float v = ring.readSample (0, p);
            mn = juce::jmin (mn, v);
            mx = juce::jmax (mx, v);
        }

        dst.mn[(size_t) b] = mn;
        dst.mx[(size_t) b] = mx;
    }

    scopeActive.store (next, std::memory_order_release);
}

void BufferEngine::copyScope (float* minOut, float* maxOut, int numBins) const
{
    const int active = scopeActive.load (std::memory_order_acquire);
    const auto& src = scopeBuffers[(size_t) active];

    for (int i = 0; i < numBins; ++i)
    {
        const int idx = numBins > 1 ? (i * (scopeBins - 1)) / (numBins - 1) : 0;
        minOut[i] = src.mn[(size_t) idx];
        maxOut[i] = src.mx[(size_t) idx];
    }
}

bool BufferEngine::loadAudioFile (const juce::File& file, juce::AudioFormatManager& formats)
{
    if (importState.load (std::memory_order_acquire) != (int) ImportState::idle)
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr || reader->sampleRate <= 0.0)
        return false;

    const int maxOut = pendingBuffer.getNumSamples();

    if (maxOut <= 0)
        return false;

    const auto maxSourceSamples = (juce::int64) std::floor (reader->sampleRate * maxBufferSeconds);
    const int readLength = (int) juce::jmin (reader->lengthInSamples, maxSourceSamples);

    if (readLength < 2)
        return false;

    juce::AudioBuffer<float> temp (2, readLength);

    if (! reader->read (&temp, 0, readLength, 0, true, true))
        return false;

    if (reader->numChannels < 2)
        temp.copyFrom (1, 0, temp, 0, 0, readLength);

    const double ratio = reader->sampleRate / sr;
    const int outLength = juce::jlimit (2, maxOut, (int) std::floor ((double) readLength / ratio));

    for (int ch = 0; ch < 2; ++ch)
    {
        const auto* src = temp.getReadPointer (ch);
        auto* dst = pendingBuffer.getWritePointer (ch);

        for (int i = 0; i < outLength; ++i)
        {
            const double pos = (double) i * ratio;
            const auto i0 = (int) pos;
            const auto i1 = juce::jmin (i0 + 1, readLength - 1);
            const float frac = (float) (pos - (double) i0);
            dst[i] = src[i0] + (src[i1] - src[i0]) * frac;
        }
    }

    pendingLength.store (outLength, std::memory_order_release);
    importState.store ((int) ImportState::pending, std::memory_order_release);

    return true;
}

} // namespace acna
