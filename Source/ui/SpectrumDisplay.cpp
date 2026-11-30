#include "SpectrumDisplay.h"

#include "../PluginProcessor.h"
#include "Theme.h"

#include <cmath>

namespace acna
{

SpectrumDisplay::SpectrumDisplay (DislocateAudioProcessor& p)
    : processor (p)
{
    magnitudes.fill (0.0f);
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

SpectrumDisplay::~SpectrumDisplay() = default;

void SpectrumDisplay::timerCallback()
{
    processor.copyAnalysis (timeData.data(), fftSize);
    window.multiplyWithWindowingTable (timeData.data(), (size_t) fftSize);

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (timeData.begin(), timeData.end(), fftData.begin());

    fft.performFrequencyOnlyForwardTransform (fftData.data());

    for (int i = 0; i < numBins; ++i)
    {
        const float magnitude = juce::Decibels::gainToDecibels (fftData[(size_t) i] / (float) fftSize, -90.0f);
        const float normalised = juce::jlimit (0.0f, 1.0f, (magnitude + 90.0f) / 90.0f);

        auto& smoothed = magnitudes[(size_t) i];
        smoothed = juce::jmax (normalised, smoothed * 0.82f);
    }

    repaint();
}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds);

    auto inner = bounds.reduced (10.0f, 8.0f);

    g.setColour (theme::panelAlt.withAlpha (0.55f));
    g.fillRoundedRectangle (inner, 4.0f);

    // frequency grid
    const double sampleRate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    const double nyquist = sampleRate * 0.5;
    const std::array<double, 4> marks { 100.0, 1000.0, 5000.0, 15000.0 };

    g.setFont (theme::mono (8.5f));

    for (auto freq : marks)
    {
        const double norm = std::log (freq / 20.0) / std::log (20000.0 / 20.0);
        const float x = inner.getX() + inner.getWidth() * (float) norm;

        g.setColour (theme::stroke.withAlpha (0.65f));
        g.drawVerticalLine ((int) x, inner.getY(), inner.getBottom());

        g.setColour (theme::textDim.withAlpha (0.8f));
        g.drawText (freq >= 1000.0 ? juce::String (freq / 1000.0, 0) + "k" : juce::String (freq, 0),
                    (int) x - 12, (int) inner.getY(), 24, 12,
                    juce::Justification::centred, false);
    }

    for (int i = 0; i < 4; ++i)
    {
        const float y = inner.getY() + inner.getHeight() * (float) i / 4.0f;
        g.setColour (theme::stroke.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, inner.getX(), inner.getRight());
    }

    // spectrum
    juce::Path spectrum;
    const int columns = juce::jmax (2, (int) inner.getWidth());
    bool started = false;

    for (int px = 0; px < columns; ++px)
    {
        const double norm = (double) px / (double) (columns - 1);
        const double freq = 20.0 * std::pow (20000.0 / 20.0, norm);

        if (freq >= nyquist)
            break;

        const int bin = juce::jlimit (0, numBins - 1,
                                      (int) std::round (freq / nyquist * (double) numBins));

        float value = 0.0f;
        for (int k = -1; k <= 1; ++k)
            value = juce::jmax (value, magnitudes[(size_t) juce::jlimit (0, numBins - 1, bin + k)]);

        const float x = inner.getX() + (float) px;
        const float y = inner.getBottom() - value * inner.getHeight() * 0.95f;

        if (! started)
        {
            spectrum.startNewSubPath (x, y);
            started = true;
        }
        else
        {
            spectrum.lineTo (x, y);
        }
    }

    if (started)
    {
        auto filled = spectrum;
        filled.lineTo (inner.getRight(), inner.getBottom());
        filled.lineTo (inner.getX(), inner.getBottom());
        filled.closeSubPath();

        g.setColour (theme::accent2.withAlpha (0.12f));
        g.fillPath (filled);

        g.setColour (theme::accent2.withAlpha (0.85f));
        g.strokePath (spectrum, juce::PathStrokeType (1.3f));
    }

    g.setColour (theme::textDim);
    g.setFont (theme::ui (9.0f, true));
    g.drawText ("SPECTRUM / POST-DESTROY", inner.toNearestInt().removeFromTop (12).reduced (4, 0),
                juce::Justification::topLeft, false);
}

} // namespace acna
