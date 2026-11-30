#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <array>

#include "ShaperEngine.h"

namespace acna
{

/**
    16 snapshot slots for the five shaper lanes. Slots are stored as ValueTrees
    so the whole bank can be written into the plugin state and restored with the
    session.
*/
class PatternBank
{
public:
    static constexpr int numSlots = 16;

    void store (int slot, ShaperEngine& shaper);
    void recall (int slot, ShaperEngine& shaper) const;

    bool isStored (int slot) const noexcept;
    void clear();

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree);

private:
    std::array<juce::ValueTree, numSlots> slots;
};

} // namespace acna
