#include "Parameters.h"

#include "dsp/FragmentEngine.h"

namespace acna::params
{

namespace
{
void addFloat (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
               const juce::String& id,
               const juce::String& name,
               float minValue,
               float maxValue,
               float defaultValue,
               float skew = 1.0f,
               const juce::String& suffix = {})
{
    juce::NormalisableRange<float> range (minValue, maxValue, 0.0f, skew);
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 },
        name,
        range,
        defaultValue,
        juce::AudioParameterFloatAttributes().withLabel (suffix)));
}

void addChoice (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                const juce::String& id,
                const juce::String& name,
                const juce::StringArray& items,
                int defaultIndex)
{
    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { id, 1 }, name, items, defaultIndex));
}

void addBool (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
              const juce::String& id,
              const juce::String& name,
              bool defaultValue)
{
    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { id, 1 }, name, defaultValue));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // --- Global -------------------------------------------------------------
    addFloat (layout, ids::mix, "Mix", 0.0f, 1.0f, 0.75f);
    addFloat (layout, ids::output, "Output", -24.0f, 12.0f, 0.0f, 1.0f, "dB");
    addFloat (layout, ids::width, "Width", 0.0f, 2.0f, 1.0f);
    addFloat (layout, ids::chaos, "Chaos", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::instability, "Instability", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::damage, "Damage", 0.0f, 1.0f, 0.0f);

    // --- Buffer -------------------------------------------------------------
    addBool (layout, ids::bufferFreeze, "Freeze", false);
    addChoice (layout, ids::bufferLength, "Buffer Length",
               { "1 s", "2 s", "4 s", "8 s", "16 s", "32 s" }, 2);
    addChoice (layout, ids::bufferMode, "Buffer Mode",
               { "Rolling", "Freeze", "One-Shot", "Loop", "MIDI Capture" }, 0);

    // --- Shaper -------------------------------------------------------------
    addBool (layout, ids::shaperEnabled, "Shaper Enabled", false);
    addChoice (layout, ids::shaperRate, "Shaper Rate",
               { "1/1", "1/2", "1/4", "1/8", "1/16" }, 2);
    addChoice (layout, ids::shaperPosition, "Shaper Position",
               { "Pre-Granular", "Per-Fragment", "Post-Granular", "Global" }, 3);
    addFloat (layout, ids::shaperTimeDepth, "Time Depth", 0.0f, 1.0f, 1.0f);
    addFloat (layout, ids::shaperPitchDepth, "Pitch Depth", 0.0f, 1.0f, 1.0f);
    addFloat (layout, ids::shaperVolumeDepth, "Volume Depth", 0.0f, 1.0f, 1.0f);
    addFloat (layout, ids::shaperPanDepth, "Pan Depth", 0.0f, 1.0f, 1.0f);
    addFloat (layout, ids::shaperGrainDepth, "Grain Depth", 0.0f, 1.0f, 1.0f);

    // --- Fragment lanes -----------------------------------------------------
    const std::array<float, FragmentEngine::maxLanes> defaultPosition { 0.10f, 0.32f, 0.55f, 0.78f, 0.20f, 0.42f, 0.64f, 0.86f };
    const std::array<float, FragmentEngine::maxLanes> defaultVolume   { 0.70f, 0.35f, 0.30f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f };
    const std::array<float, FragmentEngine::maxLanes> defaultPitch    { 0.0f, 12.0f, 7.0f, -5.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    const std::array<float, FragmentEngine::maxLanes> defaultPan      { -0.7f, 0.7f, -0.3f, 0.3f, -0.85f, 0.85f, -0.45f, 0.45f };

    for (int lane = 0; lane < FragmentEngine::maxLanes; ++lane)
    {
        const auto prefix = "L" + juce::String (lane + 1) + " ";

        addFloat (layout, laneId (lane, "position"), prefix + "Position", 0.0f, 1.0f, defaultPosition[(size_t) lane]);
        addFloat (layout, laneId (lane, "size"), prefix + "Size", 0.01f, 1.0f, 0.22f);
        addFloat (layout, laneId (lane, "density"), prefix + "Density", 0.5f, 100.0f, 18.0f, 0.4f, "gr/s");
        addFloat (layout, laneId (lane, "rate"), prefix + "Rate", 0.01f, 8.0f, 0.12f + (float) lane * 0.017f, 0.5f, "Hz");
        addFloat (layout, laneId (lane, "pitch"), prefix + "Pitch", -24.0f, 24.0f, defaultPitch[(size_t) lane], 1.0f, "st");
        addFloat (layout, laneId (lane, "fine"), prefix + "Fine", -100.0f, 100.0f, 0.0f, 1.0f, "ct");
        addChoice (layout, laneId (lane, "direction"), prefix + "Direction",
                   { "Forward", "Reverse", "Alternate", "Random" }, 0);
        addFloat (layout, laneId (lane, "scan"), prefix + "Scan", 0.0f, 1.0f, 0.15f);
        addFloat (layout, laneId (lane, "pan"), prefix + "Pan", -1.0f, 1.0f, defaultPan[(size_t) lane]);
        addFloat (layout, laneId (lane, "wander"), prefix + "Wander", 0.0f, 1.0f, 0.2f);
        addChoice (layout, laneId (lane, "filterType"), prefix + "Filter",
                   { "Low Pass", "High Pass", "Band Pass", "Notch" }, 0);
        addFloat (layout, laneId (lane, "filterFreq"), prefix + "Filter Freq", 20.0f, 18000.0f, 14000.0f, 0.25f, "Hz");
        addFloat (layout, laneId (lane, "grainSize"), prefix + "Grain Size", 5.0f, 500.0f, 60.0f, 0.5f, "ms");
        addFloat (layout, laneId (lane, "jitter"), prefix + "Jitter", 0.0f, 1.0f, 0.05f);
        addFloat (layout, laneId (lane, "spread"), prefix + "Spread", 0.0f, 1.0f, 0.3f);
        addFloat (layout, laneId (lane, "volume"), prefix + "Volume", 0.0f, 1.0f, defaultVolume[(size_t) lane]);
        addBool (layout, laneId (lane, "mute"), prefix + "Mute", false);
        addBool (layout, laneId (lane, "solo"), prefix + "Solo", false);
    }

    // --- Destroy ------------------------------------------------------------
    addFloat (layout, ids::crush, "Bitcrush", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::sampleRateReduce, "Sample Rate Reduce", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::ringMod, "Ring Mod Amount", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::ringFreq, "Ring Mod Freq", 10.0f, 4000.0f, 220.0f, 0.3f, "Hz");
    addFloat (layout, ids::tone, "Tone", 0.0f, 1.0f, 0.75f);
    addFloat (layout, ids::drive, "Drive", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::feedback, "Feedback", 0.0f, 0.92f, 0.0f);
    addFloat (layout, ids::delayTime, "Delay Time", 1.0f, 500.0f, 150.0f, 0.5f, "ms");
    addFloat (layout, ids::delayMix, "Delay Mix", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::diffusion, "Diffusion", 0.0f, 1.0f, 0.0f);

    // --- Spectral (STFT) ----------------------------------------------------
    addBool (layout, ids::spectralEnabled, "Spectral Engine", false);
    addFloat (layout, ids::spectralFreeze, "Spectral Freeze", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::spectralShift, "Spectral Shift", -24.0f, 24.0f, 0.0f);
    addFloat (layout, ids::spectralBlur, "Spectral Blur", 0.0f, 1.0f, 0.0f);
    addFloat (layout, ids::spectralFreqShift, "Frequency Shift", -1000.0f, 1000.0f, 0.0f);

    // --- Modulation (reserved) ---------------------------------------------
    addFloat (layout, ids::lfo1Rate, "LFO 1 Rate", 0.01f, 20.0f, 0.5f, 0.4f, "Hz");
    addFloat (layout, ids::lfo1Depth, "LFO 1 Depth", 0.0f, 1.0f, 1.0f);
    addChoice (layout, ids::lfo1Shape, "LFO 1 Shape", { "Sine", "Triangle", "Saw", "Square", "Random" }, 0);
    addFloat (layout, ids::lfo2Rate, "LFO 2 Rate", 0.01f, 20.0f, 0.25f, 0.4f, "Hz");
    addFloat (layout, ids::lfo2Depth, "LFO 2 Depth", 0.0f, 1.0f, 1.0f);
    addChoice (layout, ids::lfo2Shape, "LFO 2 Shape", { "Sine", "Triangle", "Saw", "Square", "Random" }, 0);

    // --- Modulation matrix --------------------------------------------------
    for (int source = 0; source < modNumSources; ++source)
    {
        for (int destination = 0; destination < modNumDestinations; ++destination)
        {
            const juce::String name = juce::String ("Mod ") + modSourceName (source)
                                      + " > " + modDestinationName (destination);

            addFloat (layout, modDepthId (source, destination), name, -1.0f, 1.0f, 0.0f);
        }
    }

    return layout;
}

float bufferLengthFromChoice (int choiceIndex) noexcept
{
    static constexpr float seconds[] { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f };
    return seconds[(size_t) juce::jlimit (0, 5, choiceIndex)];
}

double cycleBeatsFromChoice (int choiceIndex) noexcept
{
    static constexpr double beats[] { 4.0, 2.0, 1.0, 0.5, 0.25 };
    return beats[(size_t) juce::jlimit (0, 4, choiceIndex)];
}

} // namespace acna::params
