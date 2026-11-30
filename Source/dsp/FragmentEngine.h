#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <vector>

#include "BufferEngine.h"

namespace acna
{

/** One fragment lane's parameters, read from the APVTS once per block. */
struct LaneParams
{
    float position = 0.0f;
    float size = 0.3f;
    float density = 20.0f;
    float rate = 0.2f;
    float pitch = 0.0f;
    float fine = 0.0f;
    int   direction = 0;
    float scan = 0.0f;
    float pan = 0.0f;
    float wander = 0.1f;
    int   filterType = 0;
    float filterFreq = 16000.0f;
    float grainSize = 60.0f;
    float jitter = 0.05f;
    float spread = 0.2f;
    float volume = 0.0f;
    bool  mute = false;
    bool  solo = false;
};

/** Output of the warp mapper for one control chunk. */
struct WarpFrame
{
    float rate = 1.0f;
    float pitchSemis = 0.0f;
    float grainMul = 1.0f;
};

/** Per-lane controls for one control chunk, produced by the routing stage. */
struct LaneControl
{
    WarpFrame warp;
    float volume = 1.0f;
    float pan = 0.0f;
};

/**
    Engine 02 - FRAGMENT.

    Eight independent granular lanes. Each lane owns its own grain pool, spawn
    clock, scan phase, randomisation and filter. Lanes with different rates drift
    against each other, which is where the evolving polyrhythmic texture comes
    from.

    The routing stage (PluginProcessor) decides whether every lane receives the
    same warp frame (Global / Pre / Post) or its own phase-shifted frame
    (Per-Fragment).
*/
class FragmentEngine
{
public:
    static constexpr int maxLanes = 8;
    static constexpr int grainsPerLane = 10;

    void prepare (double sampleRate, int maximumBlockSize);
    void reset();

    void setLaneParams (int laneIndex, const LaneParams& params) noexcept;

    /** Renders one control chunk, adding into outL/outR. */
    void processChunk (const BufferEngine& buffer,
                       const std::array<LaneControl, maxLanes>& controls,
                       float positionOffset,
                       float chaos,
                       float instability,
                       int numSamples,
                       float* outL,
                       float* outR) noexcept;

private:
    struct Grain
    {
        bool active = false;
        double pos = 0.0;
        double inc = 1.0;
        int age = 0;
        int length = 1;
        float gainL = 0.0f;
        float gainR = 0.0f;
    };

    struct Lane
    {
        std::array<Grain, grainsPerLane> grains;
        LaneParams params;
        double spawnCountdown = 0.0;
        double scanPhase = 0.0;
        bool alternate = false;
        juce::dsp::StateVariableTPTFilter<float> filter;
    };

    void spawnGrain (Lane& lane,
                     const WarpFrame& warp,
                     juce::int64 regionEnd,
                     juce::int64 regionLength,
                     float positionOffset,
                     float chaos,
                     float instability) noexcept;

    std::array<Lane, maxLanes> lanes;
    std::array<float, maxLanes> previousVolume {};
    std::array<float, maxLanes> previousPan {};
    std::vector<float> laneL, laneR;

    double sr = 48000.0;

    juce::Random rng { 0x51ac0de };
};

} // namespace acna
