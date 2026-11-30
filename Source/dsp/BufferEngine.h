#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include "CircularBuffer.h"

namespace acna
{

enum class BufferMode : int
{
    rolling = 0,
    freeze  = 1,
    oneShot = 2,
    loop    = 3,
    midiCapture = 4
};

/**
    Engine 01 - BUFFER.

    Owns the rolling capture ring, the freeze/hold logic, the one-shot capture
    state machine, MIDI-gated capture and sample import.

    Import decoding happens on the message thread. The decoded, resampled audio
    is handed to the audio thread through a single-producer/single-consumer
    state machine and copied into the ring in chunks, so no allocation, file I/O
    or unbounded work happens inside processBlock.
*/
class BufferEngine
{
public:
    static constexpr int scopeBins = 512;
    static constexpr double maxBufferSeconds = 32.0;

    void prepare (double sampleRate);
    void reset();

    /** Called once per block, before the granular engine renders. */
    void process (const juce::AudioBuffer<float>& input,
                  bool freezeRequested,
                  BufferMode mode,
                  float lengthSeconds,
                  bool midiGate) noexcept;

    /** Decodes a file and schedules it for import. Message thread only. */
    bool loadAudioFile (const juce::File& file, juce::AudioFormatManager& formats);

    void requestClear() noexcept { clearRequested.store (true, std::memory_order_release); }
    void triggerOneShot() noexcept { oneShotRequested.store (true, std::memory_order_release); }

    float readSample (int channel, double absolutePosition) const noexcept
    {
        return ring.readSample (channel, absolutePosition);
    }

    /** The region the granular engine should read, in absolute ring samples. */
    void getRegion (juce::int64& endSample, juce::int64& lengthSamples) const noexcept
    {
        endSample = displayEndAtomic.load (std::memory_order_relaxed);
        lengthSamples = displayLengthAtomic.load (std::memory_order_relaxed);
    }

    bool hasContent() const noexcept
    {
        return displayLengthAtomic.load (std::memory_order_relaxed) > 1;
    }

    bool isHolding() const noexcept { return holding; }
    bool hasImportedSample() const noexcept { return importReady; }

    float getContentSeconds() const noexcept
    {
        const auto samples = displayLengthAtomic.load (std::memory_order_relaxed);
        return sr > 0.0 ? (float) (samples / sr) : 0.0f;
    }

    // --- Display (message thread) ----------------------------------------------
    void copyScope (float* minOut, float* maxOut, int numBins) const;
    void getDisplayRegion (juce::int64& endSample, juce::int64& lengthSamples) const noexcept
    {
        getRegion (endSample, lengthSamples);
    }

private:
    enum class ImportState : int { idle = 0, pending = 1, consuming = 2 };

    void handleImport() noexcept;
    void handleRequests() noexcept;
    void updateScope (juce::int64 endSample, juce::int64 lengthSamples) noexcept;

    int windowSamples (float lengthSeconds) const noexcept
    {
        return juce::jlimit (64, juce::jmax (64, ring.getCapacity() - 8),
                             (int) std::lround (lengthSeconds * sr));
    }

    CircularBuffer ring;
    double sr = 48000.0;

    std::atomic<juce::int64> displayEndAtomic { 0 };
    std::atomic<juce::int64> displayLengthAtomic { 0 };

    juce::int64 holdEnd = 0;
    juce::int64 holdLength = 0;
    bool holding = false;
    bool wasHolding = false;

    // one-shot
    bool oneShotActive = false;
    juce::int64 oneShotCaptured = 0;
    std::atomic<bool> oneShotRequested { false };

    // import
    juce::AudioBuffer<float> pendingBuffer;
    std::atomic<int> pendingLength { 0 };
    std::atomic<int> importState { (int) ImportState::idle };
    bool importReady = false;
    int importLength = 0;
    int copyCursor = 0;

    std::atomic<bool> clearRequested { false };

    // scope publishing
    struct ScopeBuffer
    {
        std::array<float, scopeBins> mn {};
        std::array<float, scopeBins> mx {};
    };

    std::array<ScopeBuffer, 2> scopeBuffers;
    std::atomic<int> scopeActive { 0 };
    int scopeCounter = 0;
    int scopeInterval = 4096;
};

} // namespace acna
