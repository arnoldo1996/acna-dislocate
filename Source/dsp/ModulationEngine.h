#pragma once

#include <juce_core/juce_core.h>

#include <array>

namespace acna
{

/**
    Engine 06 (modulation).

    Six sources - LFO 1, LFO 2, envelope follower, sample & hold random, the
    chaos macro and the macro pair - routed into eight destinations with
    bipolar depths. Depths are read from the APVTS once per block; the engine
    produces one value per destination which the processor folds into the
    parameter values before the engines see them.
*/
class ModulationEngine
{
public:
    static constexpr int numSources = 6;
    static constexpr int numDestinations = 8;

    enum Source
    {
        lfo1 = 0,
        lfo2,
        envelope,
        randomSource,
        chaosSource,
        macroSource
    };

    enum Destination
    {
        lanePosition = 0,
        grainDensity,
        pitch,
        pan,
        filter,
        time,
        grainMix,
        destroy
    };

    void prepare (double sampleRate);
    void reset();

    void setLfo (int index, float rateHz, int shape, float depth) noexcept;
    void setDepths (const float* values) noexcept;

    /** Called once per block. envelopeInput is the peak of the dry input. */
    void process (int numSamples,
                  float envelopeInput,
                  float chaos,
                  float damage,
                  float instability) noexcept;

    float getDestination (int destination) const noexcept
    {
        return destinations[(size_t) juce::jlimit (0, numDestinations - 1, destination)];
    }

    float getSource (int source) const noexcept
    {
        return sources[(size_t) juce::jlimit (0, numSources - 1, source)];
    }

private:
    struct Lfo
    {
        double phase = 0.0;
        float rateHz = 1.0f;
        int shape = 0;
        float depth = 1.0f;
        float hold = 0.0f;
    };

    static float shapeValue (const Lfo& lfo) noexcept;

    std::array<Lfo, 2> lfos {};
    std::array<float, numSources * numDestinations> depths {};
    std::array<float, numSources> sources {};
    std::array<float, numDestinations> destinations {};

    float envelopeFollow = 0.0f;
    float randomValue = 0.0f;
    double randomCountdown = 0.0;
    double sr = 48000.0;
    juce::Random rng { 0x6d6f6475 };
};

} // namespace acna
