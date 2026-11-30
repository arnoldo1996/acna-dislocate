#include "WaveformDisplay.h"

#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "Theme.h"

namespace acna
{

WaveformDisplay::WaveformDisplay (DislocateAudioProcessor& p)
    : processor (p)
{
    minValues.assign (BufferEngine::scopeBins, 0.0f);
    maxValues.assign (BufferEngine::scopeBins, 0.0f);
    setInterceptsMouseClicks (false, false);
    startTimerHz (24);
}

WaveformDisplay::~WaveformDisplay() = default;

void WaveformDisplay::timerCallback()
{
    processor.bufferEngine.copyScope (minValues.data(), maxValues.data(),
                                      (int) minValues.size());
    displaySeconds = processor.getBufferContentSeconds();
    repaint();
}

void WaveformDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds);

    auto inner = bounds.reduced (10.0f, 8.0f);

    g.setColour (theme::panelAlt.withAlpha (0.55f));
    g.fillRoundedRectangle (inner, 4.0f);

    // grid
    g.setColour (theme::stroke.withAlpha (0.6f));

    for (int i = 1; i < 8; ++i)
    {
        const float x = inner.getX() + inner.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
    }

    g.setColour (theme::textDim.withAlpha (0.5f));
    g.drawHorizontalLine ((int) inner.getCentreY(), inner.getX(), inner.getRight());

    // waveform
    const int columns = juce::jmax (1, (int) inner.getWidth());
    const int bins = (int) minValues.size();

    juce::Path top, bottom;

    for (int px = 0; px < columns; ++px)
    {
        const int bin = juce::jlimit (0, bins - 1, px * bins / columns);
        const float x = inner.getX() + (float) px;
        const float upper = inner.getCentreY() - maxValues[(size_t) bin] * inner.getHeight() * 0.45f;
        const float lower = inner.getCentreY() - minValues[(size_t) bin] * inner.getHeight() * 0.45f;

        if (px == 0)
        {
            top.startNewSubPath (x, upper);
            bottom.startNewSubPath (x, lower);
        }
        else
        {
            top.lineTo (x, upper);
            bottom.lineTo (x, lower);
        }
    }

    juce::Path filled = top;

    for (int px = columns - 1; px >= 0; --px)
    {
        const int bin = juce::jlimit (0, bins - 1, px * bins / columns);
        filled.lineTo (inner.getX() + (float) px,
                       inner.getCentreY() - minValues[(size_t) bin] * inner.getHeight() * 0.45f);
    }

    filled.closeSubPath();

    g.setColour (theme::accent.withAlpha (0.16f));
    g.fillPath (filled);

    g.setColour (theme::accent.withAlpha (0.75f));
    g.strokePath (top, juce::PathStrokeType (1.2f));

    // lane position markers
    for (int lane = 0; lane < FragmentEngine::maxLanes; ++lane)
    {
        auto* volume = processor.state.getRawParameterValue (params::laneId (lane, "volume"));
        auto* position = processor.state.getRawParameterValue (params::laneId (lane, "position"));

        if (volume == nullptr || position == nullptr || volume->load() < 0.01f)
            continue;

        const float x = inner.getX() + inner.getWidth() * position->load();

        g.setColour (theme::laneColours[(size_t) lane].withAlpha (0.55f));
        g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());

        g.fillEllipse (x - 2.5f, inner.getY() + 2.0f, 5.0f, 5.0f);
    }

    // shaper phase marker
    auto* shaperEnabled = processor.state.getRawParameterValue (params::ids::shaperEnabled);

    if (shaperEnabled != nullptr && shaperEnabled->load() > 0.5f)
    {
        const float x = inner.getX() + inner.getWidth() * processor.getShaperPhase();
        g.setColour (theme::accent2.withAlpha (0.7f));
        g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());
    }

    // captions
    g.setColour (theme::textDim);
    g.setFont (theme::mono (10.0f));
    g.drawText (juce::String (displaySeconds, 2) + " s  /  " + juce::String (processor.getHostBpm(), 1) + " BPM",
                inner.toNearestInt().removeFromTop (14).reduced (4, 0),
                juce::Justification::topRight, false);

    if (! processor.bufferEngine.hasContent())
    {
        g.setColour (theme::textDim);
        g.setFont (theme::ui (12.0f, true));
        g.drawText ("NO BUFFER CONTENT - PLAY THE TRANSPORT OR IMPORT A SAMPLE",
                    inner.toNearestInt(), juce::Justification::centred, false);
    }

    g.setColour (theme::textDim.withAlpha (0.9f));
    g.setFont (theme::ui (9.0f, true));
    g.drawText ("BUFFER", inner.toNearestInt().removeFromTop (12).reduced (4, 0),
                juce::Justification::topLeft, false);
}

} // namespace acna
