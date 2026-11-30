#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace acna::theme
{

inline const juce::Colour bg       { 0xff08090b };
inline const juce::Colour panel    { 0xff101216 };
inline const juce::Colour panelAlt { 0xff171a1f };
inline const juce::Colour stroke   { 0xff272b33 };
inline const juce::Colour text     { 0xffd9dee6 };
inline const juce::Colour textDim  { 0xff7b8494 };
inline const juce::Colour accent   { 0xffc8ff3d };
inline const juce::Colour accent2  { 0xff3fe0d0 };
inline const juce::Colour danger   { 0xffff5b3d };
inline const juce::Colour warn     { 0xffffb020 };

inline const std::array<juce::Colour, 8> laneColours
{
    juce::Colour (0xffc8ff3d),
    juce::Colour (0xff3fe0d0),
    juce::Colour (0xffffb020),
    juce::Colour (0xffff5b8d),
    juce::Colour (0xff8f7bff),
    juce::Colour (0xff5bafff),
    juce::Colour (0xff5bff9d),
    juce::Colour (0xffff8f3d)
};

inline juce::Font ui (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font mono (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions ("Consolas", height,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

inline void drawPanel (juce::Graphics& g, juce::Rectangle<float> area, float corner = 6.0f)
{
    g.setColour (panel);
    g.fillRoundedRectangle (area, corner);
    g.setColour (stroke);
    g.drawRoundedRectangle (area.reduced (0.5f), corner, 1.0f);
}

inline void drawGrid (juce::Graphics& g, juce::Rectangle<float> area, int divisions, float alpha = 0.5f)
{
    g.setColour (stroke.withAlpha (alpha));

    for (int i = 1; i < divisions; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / (float) divisions;
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }

    for (int i = 1; i < 4; ++i)
    {
        const float y = area.getY() + area.getHeight() * (float) i / 4.0f;
        g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
    }
}

} // namespace acna::theme
