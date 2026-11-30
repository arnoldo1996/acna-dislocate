#include "Presets.h"

#include "Parameters.h"
#include "dsp/ModulationEngine.h"

namespace acna::presets
{

namespace
{
std::vector<CurvePoint> flat (float value)
{
    return { { 0.0f, value }, { 1.0f, value } };
}

void setDefaultCurves (Preset& preset)
{
    preset.curves[(size_t) ShaperEngine::time] = flat (0.5f);
    preset.curves[(size_t) ShaperEngine::volume] = flat (1.0f);
    preset.curves[(size_t) ShaperEngine::pitch] = flat (0.5f);
    preset.curves[(size_t) ShaperEngine::pan] = flat (0.5f);
    preset.curves[(size_t) ShaperEngine::grain] = flat (0.5f);
    preset.hasCurves = true;
}

void setLane (Preset& preset, int lane, const juce::String& parameter, float value)
{
    preset.parameters.emplace_back (params::laneId (lane, parameter), value);
}

std::vector<Preset> buildFactoryPresets()
{
    std::vector<Preset> list;

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Init";
        p.category = "Init";
        setDefaultCurves (p);
        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Tape Stop";
        p.category = "Temporal";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::shaperEnabled, 1.0f },
            { params::ids::shaperRate, 2.0f },
            { params::ids::shaperPosition, 3.0f },
            { params::ids::feedback, 0.18f },
            { params::ids::tone, 0.8f },
            { params::ids::diffusion, 0.15f }
        };

        p.curves[(size_t) ShaperEngine::time] = {
            { 0.0f, 0.5f }, { 0.55f, 0.5f }, { 0.82f, 0.33f }, { 0.94f, 0.27f }, { 1.0f, 0.5f }
        };
        p.curves[(size_t) ShaperEngine::volume] = flat (1.0f);

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Stutter Grid";
        p.category = "Rhythmic";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::shaperEnabled, 1.0f },
            { params::ids::shaperRate, 4.0f },
            { params::ids::shaperPosition, 3.0f },
            { params::ids::shaperTimeDepth, 1.0f },
            { params::ids::width, 1.2f }
        };

        setLane (p, 0, "density", 34.0f);
        setLane (p, 0, "grainSize", 42.0f);
        setLane (p, 0, "volume", 0.85f);

        p.curves[(size_t) ShaperEngine::time] = {
            { 0.0f, 1.0f }, { 0.12f, 0.5f }, { 0.25f, 1.0f }, { 0.37f, 0.5f },
            { 0.5f, 1.0f }, { 0.62f, 0.5f }, { 0.75f, 1.0f }, { 0.87f, 0.5f }, { 1.0f, 1.0f }
        };
        p.curves[(size_t) ShaperEngine::volume] = {
            { 0.0f, 1.0f }, { 0.24f, 1.0f }, { 0.26f, 0.0f }, { 0.49f, 0.0f },
            { 0.51f, 1.0f }, { 0.74f, 1.0f }, { 0.76f, 0.0f }, { 1.0f, 0.0f }
        };

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Reverse Clouds";
        p.category = "Granular";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::width, 1.4f },
            { params::ids::diffusion, 0.45f },
            { params::ids::delayMix, 0.2f }
        };

        const std::array<float, 4> volumes { 0.65f, 0.45f, 0.35f, 0.25f };
        const std::array<float, 4> pitches { 12.0f, 7.0f, 0.0f, -12.0f };

        for (int lane = 0; lane < 4; ++lane)
        {
            setLane (p, lane, "direction", 1.0f);
            setLane (p, lane, "size", 0.5f);
            setLane (p, lane, "density", 12.0f);
            setLane (p, lane, "grainSize", 130.0f);
            setLane (p, lane, "wander", 0.5f);
            setLane (p, lane, "spread", 0.8f);
            setLane (p, lane, "volume", volumes[(size_t) lane]);
            setLane (p, lane, "pitch", pitches[(size_t) lane]);
        }

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Granular Halo";
        p.category = "Granular";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 0.85f },
            { params::ids::width, 1.5f },
            { params::ids::diffusion, 0.5f },
            { params::ids::delayMix, 0.28f },
            { params::ids::tone, 0.7f }
        };

        const std::array<float, 4> volumes { 0.8f, 0.5f, 0.4f, 0.3f };
        const std::array<float, 4> pitches { 12.0f, 7.0f, 0.0f, -12.0f };

        for (int lane = 0; lane < 4; ++lane)
        {
            setLane (p, lane, "density", 45.0f);
            setLane (p, lane, "grainSize", 180.0f);
            setLane (p, lane, "size", 0.6f);
            setLane (p, lane, "jitter", 0.3f);
            setLane (p, lane, "spread", 0.7f);
            setLane (p, lane, "filterFreq", 8000.0f);
            setLane (p, lane, "volume", volumes[(size_t) lane]);
            setLane (p, lane, "pitch", pitches[(size_t) lane]);
        }

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Half-Time Drift";
        p.category = "Temporal";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::shaperEnabled, 1.0f },
            { params::ids::shaperRate, 1.0f },
            { params::ids::shaperPosition, 1.0f },
            { params::ids::shaperTimeDepth, 0.8f },
            { params::ids::instability, 0.25f }
        };

        for (int lane = 0; lane < 4; ++lane)
        {
            setLane (p, lane, "rate", 0.04f + (float) lane * 0.023f);
            setLane (p, lane, "scan", 0.25f);
            setLane (p, lane, "grainSize", 110.0f);
        }

        p.curves[(size_t) ShaperEngine::time] = {
            { 0.0f, 0.42f }, { 0.25f, 0.38f }, { 0.5f, 0.44f }, { 0.75f, 0.36f }, { 1.0f, 0.42f }
        };

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Broken Transmission";
        p.category = "Destructive";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::crush, 0.3f },
            { params::ids::sampleRateReduce, 0.5f },
            { params::ids::ringMod, 0.25f },
            { params::ids::ringFreq, 380.0f },
            { params::ids::tone, 0.5f },
            { params::ids::damage, 0.45f },
            { params::ids::lfo1Rate, 6.0f },
            { params::ids::lfo1Shape, 3.0f },
            { params::ids::lfo1Depth, 1.0f },
            { params::modDepthId (0, ModulationEngine::filter), 0.65f },
            { params::modDepthId (0, ModulationEngine::grainDensity), 0.35f },
            { params::modDepthId (3, ModulationEngine::pan), 0.4f }
        };

        for (int lane = 0; lane < 3; ++lane)
        {
            setLane (p, lane, "density", 26.0f);
            setLane (p, lane, "grainSize", 34.0f);
        }

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Spectral Ruin";
        p.category = "Spectral";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::spectralEnabled, 1.0f },
            { params::ids::spectralFreeze, 0.7f },
            { params::ids::spectralShift, 6.0f },
            { params::ids::spectralBlur, 0.6f },
            { params::ids::spectralFreqShift, 170.0f },
            { params::ids::crush, 0.4f },
            { params::ids::sampleRateReduce, 0.3f },
            { params::ids::drive, 0.3f },
            { params::ids::feedback, 0.35f },
            { params::ids::delayMix, 0.25f },
            { params::ids::diffusion, 0.4f },
            { params::ids::damage, 0.6f }
        };

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Dub Chamber";
        p.category = "Spatial";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 0.7f },
            { params::ids::feedback, 0.6f },
            { params::ids::delayTime, 320.0f },
            { params::ids::delayMix, 0.5f },
            { params::ids::diffusion, 0.6f },
            { params::ids::tone, 0.45f },
            { params::ids::width, 1.3f }
        };

        for (int lane = 0; lane < 3; ++lane)
        {
            setLane (p, lane, "density", 6.0f);
            setLane (p, lane, "grainSize", 250.0f);
            setLane (p, lane, "size", 0.5f);
        }

        list.push_back (std::move (p));
    }

    // -----------------------------------------------------------------------
    {
        Preset p;
        p.name = "Empty Signal";
        p.category = "Spectral";
        setDefaultCurves (p);

        p.parameters = {
            { params::ids::mix, 1.0f },
            { params::ids::spectralEnabled, 1.0f },
            { params::ids::spectralFreeze, 1.0f },
            { params::ids::spectralBlur, 0.8f },
            { params::ids::spectralFreqShift, -220.0f },
            { params::ids::crush, 0.5f },
            { params::ids::drive, 0.5f },
            { params::ids::feedback, 0.4f },
            { params::ids::damage, 0.55f }
        };

        p.curves[(size_t) ShaperEngine::volume] = {
            { 0.0f, 1.0f }, { 0.5f, 0.85f }, { 1.0f, 1.0f }
        };

        list.push_back (std::move (p));
    }

    return list;
}

} // namespace

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = buildFactoryPresets();
    return presets;
}

juce::File getUserPresetDirectory()
{
    auto directory = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                         .getChildFile ("ACNA Audio")
                         .getChildFile ("DISLOCATE")
                         .getChildFile ("Presets");

    if (! directory.isDirectory())
        directory.createDirectory();

    return directory;
}

juce::String sanitisePresetName (const juce::String& name)
{
    auto trimmed = name.trim();

    if (trimmed.isEmpty())
        return {};

    return trimmed.retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-()")
        .trim();
}

} // namespace acna::presets
