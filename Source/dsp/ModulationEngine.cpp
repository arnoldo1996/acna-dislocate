#include "ModulationEngine.h"

#include <cmath>

namespace acna
{

void ModulationEngine::prepare (double sampleRate)
{
    sr = juce::jmax (8000.0, sampleRate);
    reset();
}

void ModulationEngine::reset()
{
    for (auto& lfo : lfos)
    {
        lfo.phase = 0.0;
        lfo.hold = 0.0f;
    }

    sources.fill (0.0f);
    destinations.fill (0.0f);
    envelopeFollow = 0.0f;
    randomValue = 0.0f;
    randomCountdown = 0.0;
}

void ModulationEngine::setLfo (int index, float rateHz, int shape, float depth) noexcept
{
    if (! juce::isPositiveAndBelow (index, (int) lfos.size()))
        return;

    auto& lfo = lfos[(size_t) index];
    lfo.rateHz = juce::jlimit (0.01f, 40.0f, rateHz);
    lfo.shape = juce::jlimit (0, 4, shape);
    lfo.depth = juce::jlimit (0.0f, 1.0f, depth);
}

void ModulationEngine::setDepths (const float* values) noexcept
{
    if (values == nullptr)
        return;

    for (int i = 0; i < numSources * numDestinations; ++i)
        depths[(size_t) i] = juce::jlimit (-1.0f, 1.0f, values[i]);
}

float ModulationEngine::shapeValue (const Lfo& lfo) noexcept
{
    const float phase = (float) lfo.phase;

    switch (lfo.shape)
    {
        case 0:  return std::sin (phase * juce::MathConstants<float>::twoPi);
        case 1:  return 1.0f - 4.0f * std::abs (phase - 0.5f);
        case 2:  return phase * 2.0f - 1.0f;
        case 3:  return phase < 0.5f ? 1.0f : -1.0f;
        default: return lfo.hold;
    }
}

void ModulationEngine::process (int numSamples,
                                float envelopeInput,
                                float chaos,
                                float damage,
                                float instability) noexcept
{
    const double seconds = (double) numSamples / sr;

    for (auto& lfo : lfos)
    {
        lfo.phase += (double) lfo.rateHz * seconds;

        while (lfo.phase >= 1.0)
        {
            lfo.phase -= 1.0;
            lfo.hold = rng.nextFloat() * 2.0f - 1.0f;
        }

        if (lfo.phase < 0.0)
            lfo.phase += 1.0;
    }

    const float target = juce::jlimit (0.0f, 1.0f, envelopeInput);
    envelopeFollow += (target - envelopeFollow) * (target > envelopeFollow ? 0.4f : 0.07f);
    envelopeFollow = juce::jlimit (0.0f, 1.0f, envelopeFollow);

    randomCountdown -= seconds;

    if (randomCountdown <= 0.0)
    {
        randomCountdown = 0.18 + rng.nextDouble() * 0.35;
        randomValue = rng.nextFloat() * 2.0f - 1.0f;
    }

    sources[(size_t) lfo1] = shapeValue (lfos[0]) * lfos[0].depth;
    sources[(size_t) lfo2] = shapeValue (lfos[1]) * lfos[1].depth;
    sources[(size_t) envelope] = juce::jlimit (0.0f, 1.0f, envelopeFollow * 3.0f);
    sources[(size_t) randomSource] = randomValue;
    sources[(size_t) chaosSource] = juce::jlimit (0.0f, 1.0f, chaos);
    sources[(size_t) macroSource] = juce::jlimit (0.0f, 1.0f, (damage + instability) * 0.5f);

    for (int destination = 0; destination < numDestinations; ++destination)
    {
        float sum = 0.0f;

        for (int source = 0; source < numSources; ++source)
            sum += sources[(size_t) source] * depths[(size_t) (source * numDestinations + destination)];

        destinations[(size_t) destination] = juce::jlimit (-1.0f, 1.0f, sum);
    }
}

} // namespace acna
