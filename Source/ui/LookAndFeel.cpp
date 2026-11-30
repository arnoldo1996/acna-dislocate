#include "LookAndFeel.h"

#include "Theme.h"

namespace acna
{

DislocateLookAndFeel::DislocateLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, theme::bg);

    setColour (juce::Label::textColourId, theme::text);

    setColour (juce::TextButton::buttonColourId, theme::panelAlt);
    setColour (juce::TextButton::buttonOnColourId, theme::accent);
    setColour (juce::TextButton::textColourOffId, theme::textDim);
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff0a0b0d));

    setColour (juce::ComboBox::backgroundColourId, theme::panelAlt);
    setColour (juce::ComboBox::outlineColourId, theme::stroke);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::arrowColourId, theme::accent);

    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::headerTextColourId, theme::textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);

    setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, theme::stroke);
    setColour (juce::Slider::thumbColourId, theme::accent);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);

    setColour (juce::TextEditor::backgroundColourId, theme::panelAlt);
    setColour (juce::TextEditor::textColourId, theme::text);
    setColour (juce::TextEditor::outlineColourId, theme::stroke);
}

void DislocateLookAndFeel::drawRotarySlider (juce::Graphics& g,
                                             int x, int y, int width, int height,
                                             float sliderPos,
                                             float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    if (radius <= 2.0f)
        return;

    const float centreX = bounds.getCentreX();
    const float centreY = bounds.getCentreY();
    const float arcRadius = radius - 3.0f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    juce::Path track;
    track.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                         rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (theme::stroke);
    g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    if (sliderPos > 0.001f)
    {
        const auto fillColour = slider.findColour (juce::Slider::rotarySliderFillColourId);

        juce::Path value;
        value.addCentredArc (centreX, centreY, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle,
                             rotaryStartAngle + (rotaryEndAngle - rotaryStartAngle) * sliderPos,
                             true);
        g.setColour (fillColour);
        g.strokePath (value, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    const float bodyRadius = juce::jmax (3.0f, arcRadius - 5.0f);
    g.setColour (theme::panelAlt);
    g.fillEllipse (centreX - bodyRadius, centreY - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (theme::stroke);
    g.drawEllipse (centreX - bodyRadius, centreY - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.startNewSubPath (centreX, centreY - bodyRadius * 0.18f);
    pointer.lineTo (centreX, centreY - bodyRadius * 0.82f);
    pointer.applyTransform (juce::AffineTransform::rotation (angle, centreX, centreY));

    g.setColour (theme::text);
    g.strokePath (pointer, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
}

void DislocateLookAndFeel::drawButtonBackground (juce::Graphics& g,
                                                 juce::Button& button,
                                                 const juce::Colour&,
                                                 bool shouldDrawButtonAsHighlighted,
                                                 bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = button.getToggleState();
    const auto onColour = button.findColour (juce::TextButton::buttonOnColourId, true);

    auto base = on ? onColour
                   : (shouldDrawButtonAsHighlighted ? theme::panelAlt.brighter (0.09f)
                                                    : theme::panelAlt);

    if (shouldDrawButtonAsDown)
        base = base.brighter (0.12f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 4.0f);

    g.setColour (on ? onColour.brighter (0.25f) : theme::stroke);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

void DislocateLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    juce::Path arrow;
    const float x = (float) width - 13.0f;
    const float y = (float) height * 0.5f - 2.0f;
    arrow.startNewSubPath (x - 4.0f, y);
    arrow.lineTo (x, y + 4.0f);
    arrow.lineTo (x + 4.0f, y);

    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.strokePath (arrow, juce::PathStrokeType (1.6f));
}

juce::Font DislocateLookAndFeel::getLabelFont (juce::Label&)
{
    return theme::ui (12.0f);
}

juce::Font DislocateLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return theme::ui (juce::jlimit (10.0f, 13.0f, (float) buttonHeight * 0.34f), true);
}

juce::Font DislocateLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return theme::ui (12.0f);
}

void DislocateLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 0, box.getWidth() - 24, box.getHeight());
    label.setFont (getComboBoxFont (box));
}

} // namespace acna
