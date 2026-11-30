#include "PatternBank.h"

namespace acna
{

void PatternBank::store (int slot, ShaperEngine& shaper)
{
    if (! juce::isPositiveAndBelow (slot, numSlots))
        return;

    juce::ValueTree tree ("SLOT");
    tree.setProperty ("i", slot, nullptr);

    for (int lane = 0; lane < ShaperEngine::getNumLanes(); ++lane)
        tree.appendChild (shaper.getCurve (lane).toValueTree (
                              juce::Identifier ("LANE" + juce::String (lane))),
                          nullptr);

    slots[(size_t) slot] = tree;
}

void PatternBank::recall (int slot, ShaperEngine& shaper) const
{
    if (! isStored (slot))
        return;

    const auto& tree = slots[(size_t) slot];

    for (int lane = 0; lane < ShaperEngine::getNumLanes(); ++lane)
    {
        const auto laneTree = tree.getChildWithName ("LANE" + juce::String (lane));

        if (laneTree.isValid())
            shaper.getCurve (lane).fromValueTree (laneTree);
    }
}

bool PatternBank::isStored (int slot) const noexcept
{
    return juce::isPositiveAndBelow (slot, numSlots) && slots[(size_t) slot].isValid();
}

void PatternBank::clear()
{
    for (auto& slot : slots)
        slot = juce::ValueTree();
}

juce::ValueTree PatternBank::toValueTree() const
{
    juce::ValueTree tree ("PATTERNS");

    for (int slot = 0; slot < numSlots; ++slot)
        if (slots[(size_t) slot].isValid())
            tree.appendChild (slots[(size_t) slot].createCopy(), nullptr);

    return tree;
}

void PatternBank::fromValueTree (const juce::ValueTree& tree)
{
    clear();

    if (! tree.isValid())
        return;

    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        const auto child = tree.getChild (i);

        if (! child.hasType ("SLOT"))
            continue;

        const int slot = (int) child.getProperty ("i", -1);

        if (juce::isPositiveAndBelow (slot, numSlots))
            slots[(size_t) slot] = child.createCopy();
    }
}

} // namespace acna
