#include "WarpEngine.h"

#include <cmath>

namespace acna
{

void WarpEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);
    reset();
}

void WarpEngine::reset()
{
    driftPhase = 0.0;
    driftInc = juce::MathConstants<double>::twoPi * 0.23 / sr;
}

WarpFrame WarpEngine::compute (const ShaperEngine::Values& values,
                               float timeDepth,
                               float pitchDepth,
                               float grainDepth,
                               float instability,
                               float chaos,
                               bool enabled) noexcept
{
    WarpFrame frame;

    if (! enabled)
        return frame;

    const float depth = juce::jlimit (0.0f, 1.0f, timeDepth);
    float speed = 1.0f + (speedFromValue (values.time) - 1.0f) * depth;

    driftPhase += driftInc;

    if (driftPhase > juce::MathConstants<double>::twoPi)
        driftPhase -= juce::MathConstants<double>::twoPi;

    const float drift = (float) std::sin (driftPhase) * instability * 0.12f
                        + (rng.nextFloat() * 2.0f - 1.0f) * chaos * 0.02f;

    speed *= 1.0f + drift;

    // Near-zero speeds become "almost frozen" rather than a buzzing single sample.
    if (std::abs (speed) < 0.02f)
        speed = 0.02f;

    frame.rate = juce::jlimit (-4.0f, 4.0f, speed);

    frame.pitchSemis = (values.pitch - 0.5f) * 2.0f * 24.0f * juce::jlimit (0.0f, 1.0f, pitchDepth)
                       + (float) std::sin (driftPhase * 1.7) * instability * 0.6f;

    frame.grainMul = std::pow (2.0f, (values.grain - 0.5f) * 4.0f * juce::jlimit (0.0f, 1.0f, grainDepth));

    return frame;
}

} // namespace acna
