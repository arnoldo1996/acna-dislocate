#include "ShaperEngine.h"

#include <cmath>

namespace acna
{

void ShaperEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);
    phase = 0.0;
    increment = 0.0;

    // Sensible starting shapes: unity speed, full volume, centred pitch/pan,
    // nominal grain density.
    curves[(size_t) time].setDefaults (0.5f);
    curves[(size_t) volume].setDefaults (1.0f);
    curves[(size_t) pitch].setDefaults (0.5f);
    curves[(size_t) pan].setDefaults (0.5f);
    curves[(size_t) grain].setDefaults (0.5f);
}

void ShaperEngine::setCycleBeats (double beats)
{
    cycleBeats = juce::jmax (0.0625, beats);
}

void ShaperEngine::beginBlock (double bpm, bool hasPpq, double ppq, bool playing) noexcept
{
    bpm = juce::jlimit (20.0, 300.0, bpm);

    increment = (bpm / 60.0) / cycleBeats / sr;

    if (playing && hasPpq)
    {
        phase = std::fmod (ppq / cycleBeats, 1.0);

        if (phase < 0.0)
            phase += 1.0;
    }

    lastPhase = (float) phase;
}

float ShaperEngine::phaseAt (int sampleOffset) const noexcept
{
    double p = phase + increment * (double) sampleOffset;
    p -= std::floor (p);
    return (float) p;
}

void ShaperEngine::endBlock (int numSamples) noexcept
{
    phase += increment * (double) numSamples;
    phase -= std::floor (phase);
    lastPhase = (float) phase;
}

ShaperEngine::Values ShaperEngine::evaluate (float phase01) noexcept
{
    Values v;
    v.time = curves[(size_t) time].evaluate (phase01);
    v.volume = curves[(size_t) volume].evaluate (phase01);
    v.pitch = curves[(size_t) pitch].evaluate (phase01);
    v.pan = curves[(size_t) pan].evaluate (phase01);
    v.grain = curves[(size_t) grain].evaluate (phase01);
    return v;
}

} // namespace acna
