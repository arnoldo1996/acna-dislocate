#include "FragmentEngine.h"

#include <algorithm>
#include <cmath>

namespace acna
{

void FragmentEngine::prepare (double sampleRate, int maximumBlockSize)
{
    sr = juce::jmax (8000.0, sampleRate);

    const auto capacity = (size_t) juce::jmax (64, maximumBlockSize);
    laneL.assign (capacity, 0.0f);
    laneR.assign (capacity, 0.0f);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, maximumBlockSize), 2 };

    for (auto& lane : lanes)
    {
        lane.filter.prepare (spec);
        lane.filter.setResonance (0.7f);
    }

    reset();
}

void FragmentEngine::reset()
{
    for (auto& lane : lanes)
    {
        for (auto& g : lane.grains)
            g.active = false;

        lane.spawnCountdown = 0.0;
        lane.scanPhase = 0.0;
        lane.alternate = false;
        lane.filter.reset();
    }

    previousVolume.fill (1.0f);
    previousPan.fill (0.0f);
}

void FragmentEngine::setLaneParams (int laneIndex, const LaneParams& params) noexcept
{
    if (juce::isPositiveAndBelow (laneIndex, maxLanes))
        lanes[(size_t) laneIndex].params = params;
}

void FragmentEngine::spawnGrain (Lane& lane,
                                 const WarpFrame& warp,
                                 juce::int64 regionEnd,
                                 juce::int64 regionLength,
                                 float positionOffset,
                                 float chaos,
                                 float instability) noexcept
{
    Grain* grain = nullptr;

    for (auto& candidate : lane.grains)
    {
        if (! candidate.active)
        {
            grain = &candidate;
            break;
        }
    }

    if (grain == nullptr)
    {
        float oldest = -1.0f;

        for (auto& candidate : lane.grains)
        {
            const float life = (float) candidate.age / (float) juce::jmax (1, candidate.length);

            if (life > oldest)
            {
                oldest = life;
                grain = &candidate;
            }
        }
    }

    if (grain == nullptr)
        return;

    const auto& p = lane.params;

    const double regionStart = (double) (regionEnd - regionLength);
    const double span = juce::jlimit (16.0, (double) regionLength,
                                      (double) regionLength * (double) p.size);

    double base = regionStart + (double) regionLength * (double) p.position - span * 0.5;
    base = juce::jlimit (regionStart, regionStart + (double) regionLength - span, base);

    if (positionOffset != 0.0f)
    {
        base += (double) positionOffset * (double) regionLength;

        const double relative = base - regionStart;
        const double wrapped = relative - std::floor (relative / (double) regionLength) * (double) regionLength;
        base = regionStart + juce::jlimit (0.0, (double) regionLength - span, wrapped);
    }

    const double scan = std::sin (lane.scanPhase) * (double) p.scan * span * 0.5;

    const double jitterAmount = juce::jlimit (0.0, 1.0,
                                              (double) p.jitter + (double) chaos * 0.6 + (double) instability * 0.4);
    const double jitter = (rng.nextDouble() * 2.0 - 1.0) * span * 0.5 * jitterAmount;

    const double pos = juce::jlimit (regionStart,
                                     regionStart + (double) regionLength - 1.0,
                                     base + scan + jitter);

    int direction = 1;

    switch (p.direction)
    {
        case 1: direction = -1; break;
        case 2: direction = lane.alternate ? -1 : 1; lane.alternate = ! lane.alternate; break;
        case 3: direction = rng.nextBool() ? -1 : 1; break;
        default: break;
    }

    const double semitones = (double) p.pitch
                             + (double) p.fine / 100.0
                             + (double) warp.pitchSemis
                             + (rng.nextDouble() * 2.0 - 1.0) * (double) instability * 0.4;

    double inc = std::pow (2.0, semitones / 12.0) * (double) warp.rate * (double) direction;

    if (std::abs (inc) < 1.0e-4)
        inc = 0.0;

    const double milliseconds = (double) p.grainSize * (0.6 + rng.nextDouble() * 0.8);
    const int length = (int) juce::jlimit (16.0, sr * 4.0, milliseconds * 0.001 * sr);

    const float pan = (float) juce::jlimit (-1.0, 1.0,
                                            (double) p.pan
                                                + (rng.nextDouble() * 2.0 - 1.0)
                                                      * ((double) p.wander * 0.6
                                                         + (double) p.spread * 0.4
                                                         + (double) chaos * 0.3));

    const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;

    float amp = 1.0f / std::sqrt (juce::jmax (1.0f, (float) ((double) p.density * (double) length / sr)));
    amp = juce::jlimit (0.02f, 1.0f, amp * 1.3f);

    grain->pos = pos;
    grain->inc = inc;
    grain->age = 0;
    grain->length = length;
    grain->active = true;
    grain->gainL = std::cos (angle) * amp;
    grain->gainR = std::sin (angle) * amp;
}

void FragmentEngine::processChunk (const BufferEngine& buffer,
                                   const std::array<LaneControl, maxLanes>& controls,
                                   float positionOffset,
                                   float chaos,
                                   float instability,
                                   int numSamples,
                                   float* outL,
                                   float* outR) noexcept
{
    numSamples = juce::jlimit (0, (int) laneL.size(), numSamples);

    if (numSamples <= 0)
        return;

    juce::int64 regionEnd = 0;
    juce::int64 regionLength = 0;
    buffer.getRegion (regionEnd, regionLength);

    bool anySolo = false;

    for (const auto& lane : lanes)
        if (lane.params.solo)
            anySolo = true;

    const float invN = 1.0f / (float) numSamples;

    for (int laneIndex = 0; laneIndex < maxLanes; ++laneIndex)
    {
        auto& lane = lanes[(size_t) laneIndex];
        const auto& p = lane.params;
        const auto& control = controls[(size_t) laneIndex];

        const bool audible = ! p.mute
                             && (! anySolo || p.solo)
                             && p.volume > 0.0001f
                             && regionLength > 8;

        if (! audible)
        {
            for (auto& g : lane.grains)
                g.active = false;

            previousVolume[(size_t) laneIndex] = control.volume;
            previousPan[(size_t) laneIndex] = control.pan;
            continue;
        }

        lane.filter.setCutoffFrequency (juce::jlimit (20.0f, (float) (sr * 0.45), p.filterFreq));
        lane.filter.setResonance (0.65f);

        switch (p.filterType)
        {
            case 1:  lane.filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
            case 2:  lane.filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
            case 3:  lane.filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
            default: lane.filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass); break;
        }

        const double density = juce::jmax (0.5, (double) p.density * (double) control.warp.grainMul);
        const double baseInterval = sr / density;
        const double scanInc = juce::MathConstants<double>::twoPi * (double) p.rate / sr;

        for (int i = 0; i < numSamples; ++i)
        {
            lane.scanPhase += scanInc;

            if (lane.scanPhase > juce::MathConstants<double>::twoPi)
                lane.scanPhase -= juce::MathConstants<double>::twoPi;

            lane.spawnCountdown -= 1.0;

            if (lane.spawnCountdown <= 0.0)
            {
                spawnGrain (lane, control.warp, regionEnd, regionLength,
                            positionOffset, chaos, instability);

                const double humanise = 1.0 + (rng.nextDouble() * 2.0 - 1.0) * (double) p.jitter * 0.6;
                lane.spawnCountdown += juce::jmax (1.0, baseInterval * humanise);
            }

            float l = 0.0f;
            float r = 0.0f;

            for (auto& g : lane.grains)
            {
                if (! g.active)
                    continue;

                const float windowPhase = (float) g.age / (float) juce::jmax (1, g.length);
                const float window = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * windowPhase);

                l += buffer.readSample (0, g.pos) * window * g.gainL;
                r += buffer.readSample (1, g.pos) * window * g.gainR;

                g.pos += g.inc;

                if (++g.age >= g.length)
                    g.active = false;
            }

            laneL[(size_t) i] = lane.filter.processSample (0, l);
            laneR[(size_t) i] = lane.filter.processSample (1, r);
        }

        const float volumeStart = previousVolume[(size_t) laneIndex];
        const float volumeEnd = control.volume;
        const float panStart = previousPan[(size_t) laneIndex];
        const float panEnd = control.pan;
        const float laneGain = p.volume;

        for (int i = 0; i < numSamples; ++i)
        {
            const float t = (float) (i + 1) * invN;
            const float volume = volumeStart + (volumeEnd - volumeStart) * t;
            const float pan = panStart + (panEnd - panStart) * t;

            const float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            const float gl = std::cos (angle) * juce::MathConstants<float>::sqrt2;
            const float gr = std::sin (angle) * juce::MathConstants<float>::sqrt2;

            outL[i] += laneL[(size_t) i] * laneGain * volume * gl;
            outR[i] += laneR[(size_t) i] * laneGain * volume * gr;
        }

        previousVolume[(size_t) laneIndex] = volumeEnd;
        previousPan[(size_t) laneIndex] = panEnd;
    }
}

} // namespace acna
