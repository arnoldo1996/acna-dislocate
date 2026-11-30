#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <utility>
#include <vector>

#include "dsp/Curve.h"
#include "dsp/ShaperEngine.h"

namespace acna::presets
{

/**
    A factory preset is a parameter override list plus five optional shaper
    curves. Applying one first resets every APVTS parameter to its default, then
    writes the overrides, so presets are deterministic and independent of the
    previous state.
*/
struct Preset
{
    juce::String name;
    juce::String category;
    std::vector<std::pair<juce::String, float>> parameters;
    std::array<std::vector<CurvePoint>, ShaperEngine::numLanes> curves;
    bool hasCurves = false;
};

const std::vector<Preset>& factoryPresets();

/** Documents/ACNA Audio/DISLOCATE/Presets, created on demand. */
juce::File getUserPresetDirectory();

/** Strips characters that are illegal in Windows file names. */
juce::String sanitisePresetName (const juce::String& name);

} // namespace acna::presets
