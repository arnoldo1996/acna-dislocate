#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace acna::params
{

namespace ids
{
inline constexpr const char* mix = "global.mix";
inline constexpr const char* output = "global.output";
inline constexpr const char* width = "global.width";
inline constexpr const char* chaos = "global.chaos";
inline constexpr const char* instability = "global.instability";
inline constexpr const char* damage = "global.damage";

inline constexpr const char* bufferFreeze = "buffer.freeze";
inline constexpr const char* bufferLength = "buffer.length";
inline constexpr const char* bufferMode = "buffer.mode";

inline constexpr const char* shaperEnabled = "shaper.enabled";
inline constexpr const char* shaperRate = "shaper.rate";
inline constexpr const char* shaperPosition = "shaper.position";
inline constexpr const char* shaperTimeDepth = "shaper.timeDepth";
inline constexpr const char* shaperPitchDepth = "shaper.pitchDepth";
inline constexpr const char* shaperVolumeDepth = "shaper.volumeDepth";
inline constexpr const char* shaperPanDepth = "shaper.panDepth";
inline constexpr const char* shaperGrainDepth = "shaper.grainDepth";

inline constexpr const char* crush = "destroy.crush";
inline constexpr const char* sampleRateReduce = "destroy.srr";
inline constexpr const char* ringMod = "destroy.ringMod";
inline constexpr const char* ringFreq = "destroy.ringFreq";
inline constexpr const char* tone = "destroy.tone";
inline constexpr const char* drive = "destroy.drive";
inline constexpr const char* feedback = "destroy.feedback";
inline constexpr const char* delayTime = "destroy.delayTime";
inline constexpr const char* delayMix = "destroy.delayMix";
inline constexpr const char* diffusion = "destroy.diffusion";

inline constexpr const char* spectralEnabled = "spectral.enabled";
inline constexpr const char* spectralFreeze = "spectral.freeze";
inline constexpr const char* spectralShift = "spectral.shift";
inline constexpr const char* spectralBlur = "spectral.blur";
inline constexpr const char* spectralFreqShift = "spectral.freqShift";

inline constexpr const char* lfo1Rate = "mod.lfo1Rate";
inline constexpr const char* lfo1Depth = "mod.lfo1Depth";
inline constexpr const char* lfo1Shape = "mod.lfo1Shape";
inline constexpr const char* lfo2Rate = "mod.lfo2Rate";
inline constexpr const char* lfo2Depth = "mod.lfo2Depth";
inline constexpr const char* lfo2Shape = "mod.lfo2Shape";
} // namespace ids

inline juce::String laneId (int lane, const juce::String& param)
{
    return "f" + juce::String (lane) + "." + param;
}

inline constexpr int modNumSources = 6;
inline constexpr int modNumDestinations = 8;

inline const char* modSourceName (int index) noexcept
{
    static const char* names[] = { "LFO 1", "LFO 2", "ENV 1", "RANDOM", "CHAOS", "MACRO" };
    return names[(size_t) juce::jlimit (0, modNumSources - 1, index)];
}

inline const char* modDestinationName (int index) noexcept
{
    static const char* names[] = { "LANE POS", "GRAIN", "PITCH", "PAN",
                                   "FILTER", "TIME", "GRAIN MIX", "DESTROY" };
    return names[(size_t) juce::jlimit (0, modNumDestinations - 1, index)];
}

inline const char* modDestinationKey (int index) noexcept
{
    static const char* keys[] = { "lanePos", "grain", "pitch", "pan",
                                  "filter", "time", "grainMix", "destroy" };
    return keys[(size_t) juce::jlimit (0, modNumDestinations - 1, index)];
}

inline juce::String modDepthId (int source, int destination)
{
    return "mod.m" + juce::String (source) + "." + modDestinationKey (destination);
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

float bufferLengthFromChoice (int choiceIndex) noexcept;
double cycleBeatsFromChoice (int choiceIndex) noexcept;

} // namespace acna::params
