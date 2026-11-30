#pragma once

#include <juce_core/juce_core.h>

#include "FragmentEngine.h"
#include "ShaperEngine.h"

namespace acna
{

/**
    Engine 03 - WARP.

    Turns the five shaper values into actual playback behaviour: speed (with
    reverse for values below the slow-down zone), pitch offset and grain density
    multiplication. Instability and chaos add slow drift and per-grain variance.
*/
class WarpEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    WarpFrame compute (const ShaperEngine::Values& values,
                       float timeDepth,
                       float pitchDepth,
                       float grainDepth,
                       float instability,
                       float chaos,
                       bool enabled) noexcept;

private:
    double sr = 48000.0;
    double driftPhase = 0.0;
    double driftInc = 0.0;
    juce::Random rng { 0x77617270 };

    static float speedFromValue (float value) noexcept
    {
        // 0.5 = unity. Above: up to 4x. Below: slows to a stop then reverses.
        if (value >= 0.5f)
            return 1.0f + (value - 0.5f) / 0.5f * 3.0f;

        return 1.0f - (0.5f - value) / 0.5f * 2.0f;
    }
};

} // namespace acna
