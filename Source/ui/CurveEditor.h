#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "../dsp/Curve.h"

namespace acna
{

/** Editable breakpoint envelope with grid, snapping and drag/remove editing. */
class CurveEditor : public juce::Component
{
public:
    CurveEditor();

    void setCurve (Curve* curveToEdit, juce::Colour colour, bool showCentreLine);
    void setSnap (bool shouldSnap);
    void setDivisions (int newDivisions);

    std::function<void()> onCurveChanged;
    std::function<void()> onEditStart;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;
    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> fromScreen (juce::Point<float> point) const;
    int findPoint (juce::Point<float> position) const;
    void notifyChanged();

    Curve* curve = nullptr;
    juce::Colour colour { 0xffc8ff3d };
    bool showCentre = false;
    bool snapEnabled = false;
    int divisions = 16;
    int dragIndex = -1;
    int hoverIndex = -1;
};

} // namespace acna
