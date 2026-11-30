#pragma once

#include <array>

#include "Curve.h"

namespace acna
{

/**
    Engine 04 - SHAPER.

    Five synchronised envelope lanes sharing one host-synced timeline:
    TIME, VOLUME, PITCH, PAN and GRAIN. This class only stores and evaluates the
    curves; WarpEngine interprets the values for the granular playback.
*/
class ShaperEngine
{
public:
    enum LaneIndex
    {
        time = 0,
        volume,
        pitch,
        pan,
        grain,
        numLanes
    };

    struct Values
    {
        float time = 0.5f;
        float volume = 1.0f;
        float pitch = 0.5f;
        float pan = 0.5f;
        float grain = 0.5f;
    };

    void prepare (double sampleRate);
    void setCycleBeats (double beats);

    /** Called at the start of each audio block. */
    void beginBlock (double bpm, bool hasPpq, double ppq, bool playing) noexcept;
    void endBlock (int numSamples) noexcept;

    float phaseAt (int sampleOffset) const noexcept;

    Values evaluate (float phase) noexcept;

    Curve& getCurve (int laneIndex) noexcept
    {
        return curves[(size_t) juce::jlimit (0, (int) numLanes - 1, laneIndex)];
    }

    float getDisplayPhase() const noexcept { return (float) phase; }

    static constexpr int getNumLanes() noexcept { return (int) numLanes; }

private:
    std::array<Curve, numLanes> curves;
    double sr = 48000.0;
    double phase = 0.0;
    double increment = 0.0;
    double cycleBeats = 1.0;
    float lastPhase = 0.0f;
};

} // namespace acna
