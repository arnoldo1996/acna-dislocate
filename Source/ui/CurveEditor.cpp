#include "CurveEditor.h"

#include "Theme.h"

namespace acna
{

CurveEditor::CurveEditor()
{
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

void CurveEditor::setCurve (Curve* curveToEdit, juce::Colour newColour, bool showCentreLine)
{
    curve = curveToEdit;
    colour = newColour;
    showCentre = showCentreLine;
    dragIndex = -1;
    hoverIndex = -1;
    repaint();
}

void CurveEditor::setSnap (bool shouldSnap)
{
    snapEnabled = shouldSnap;
    repaint();
}

void CurveEditor::setDivisions (int newDivisions)
{
    divisions = juce::jlimit (1, 64, newDivisions);
    repaint();
}

juce::Rectangle<float> CurveEditor::plotArea() const
{
    return getLocalBounds().toFloat().reduced (12.0f, 10.0f);
}

juce::Point<float> CurveEditor::toScreen (float x, float y) const
{
    auto area = plotArea();
    return { area.getX() + juce::jlimit (0.0f, 1.0f, x) * area.getWidth(),
             area.getBottom() - juce::jlimit (0.0f, 1.0f, y) * area.getHeight() };
}

juce::Point<float> CurveEditor::fromScreen (juce::Point<float> point) const
{
    auto area = plotArea();

    if (area.getWidth() <= 0.0f || area.getHeight() <= 0.0f)
        return {};

    return { juce::jlimit (0.0f, 1.0f, (point.x - area.getX()) / area.getWidth()),
             juce::jlimit (0.0f, 1.0f, (area.getBottom() - point.y) / area.getHeight()) };
}

int CurveEditor::findPoint (juce::Point<float> position) const
{
    if (curve == nullptr)
        return -1;

    int best = -1;
    float bestDistance = 12.0f;

    for (int i = 0; i < curve->getNumPoints(); ++i)
    {
        const auto point = curve->getPoint (i);
        const auto screen = toScreen (point.x, point.y);
        const float distance = screen.getDistanceFrom (position);

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }

    return best;
}

void CurveEditor::notifyChanged()
{
    if (onCurveChanged)
        onCurveChanged();

    repaint();
}

void CurveEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds);

    auto area = plotArea();

    g.setColour (theme::panelAlt.withAlpha (0.6f));
    g.fillRect (area);

    theme::drawGrid (g, area, divisions, 0.5f);

    if (showCentre)
    {
        g.setColour (theme::textDim.withAlpha (0.45f));
        const float dash[] { 4.0f, 4.0f };
        juce::Line<float> centreLine (area.getX(), area.getCentreY(), area.getRight(), area.getCentreY());
        g.drawDashedLine (centreLine, dash, 2, 1.0f);
    }

    if (curve == nullptr)
        return;

    // curve shape
    const int columns = juce::jmax (2, (int) area.getWidth());
    juce::Path path;

    for (int px = 0; px < columns; ++px)
    {
        const float nx = (float) px / (float) (columns - 1);
        const float value = curve->evaluate (nx);
        const auto point = toScreen (nx, value);

        if (px == 0)
            path.startNewSubPath (point);
        else
            path.lineTo (point);
    }

    juce::Path filled = path;
    filled.lineTo (area.getRight(), area.getBottom());
    filled.lineTo (area.getX(), area.getBottom());
    filled.closeSubPath();

    g.setColour (colour.withAlpha (0.10f));
    g.fillPath (filled);

    g.setColour (colour);
    g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    // points
    for (int i = 0; i < curve->getNumPoints(); ++i)
    {
        const auto point = curve->getPoint (i);
        const auto screen = toScreen (point.x, point.y);
        const bool active = (i == hoverIndex || i == dragIndex);
        const float radius = active ? 6.0f : 4.0f;

        g.setColour (theme::panel);
        g.fillEllipse (screen.x - radius - 1.5f, screen.y - radius - 1.5f,
                       (radius + 1.5f) * 2.0f, (radius + 1.5f) * 2.0f);

        g.setColour (colour);
        g.fillEllipse (screen.x - radius, screen.y - radius, radius * 2.0f, radius * 2.0f);

        g.setColour (theme::bg);
        g.fillEllipse (screen.x - 1.5f, screen.y - 1.5f, 3.0f, 3.0f);
    }

    g.setColour (theme::textDim.withAlpha (0.75f));
    g.setFont (theme::mono (8.5f));
    g.drawText ("0.0", area.toNearestInt().removeFromBottom (10), juce::Justification::bottomLeft, false);
    g.drawText ("1.0", area.toNearestInt().removeFromBottom (10), juce::Justification::bottomRight, false);
}

void CurveEditor::mouseDown (const juce::MouseEvent& event)
{
    if (curve == nullptr)
        return;

    const int index = findPoint (event.position);

    if (event.mods.isPopupMenu())
    {
        if (index >= 0)
        {
            if (onEditStart)
                onEditStart();

            curve->removePoint (index);
            hoverIndex = -1;
            notifyChanged();
        }

        return;
    }

    if (onEditStart)
        onEditStart();

    auto position = fromScreen (event.position);

    if (snapEnabled)
        position.x = std::round (position.x * (float) divisions) / (float) divisions;

    if (index >= 0)
    {
        dragIndex = index;
        curve->movePoint (dragIndex, position.x, position.y);
    }
    else
    {
        curve->addPoint (position.x, position.y);
        dragIndex = -1;
        hoverIndex = -1;
    }

    notifyChanged();
}

void CurveEditor::mouseDrag (const juce::MouseEvent& event)
{
    if (curve == nullptr || dragIndex < 0)
        return;

    auto position = fromScreen (event.position);

    if (snapEnabled)
    {
        position.x = std::round (position.x * (float) divisions) / (float) divisions;
        position.y = std::round (position.y * 16.0f) / 16.0f;
    }

    curve->movePoint (dragIndex, position.x, position.y);
    notifyChanged();
}

void CurveEditor::mouseUp (const juce::MouseEvent&)
{
    dragIndex = -1;
}

void CurveEditor::mouseMove (const juce::MouseEvent& event)
{
    if (curve == nullptr)
        return;

    const int newHover = findPoint (event.position);

    if (newHover != hoverIndex)
    {
        hoverIndex = newHover;
        repaint();
    }
}

void CurveEditor::mouseExit (const juce::MouseEvent&)
{
    if (hoverIndex != -1)
    {
        hoverIndex = -1;
        repaint();
    }
}

} // namespace acna
