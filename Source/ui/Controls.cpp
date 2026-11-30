#include "Controls.h"

#include "Theme.h"

namespace acna
{

ParamKnob::ParamKnob (juce::AudioProcessorValueTreeState& state,
                      const juce::String& parameterID,
                      const juce::String& displayName,
                      const juce::String& valueSuffix)
    : stateRef (state), paramID (parameterID), name (displayName), suffix (valueSuffix)
{
    setInterceptsMouseClicks (false, true);

    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f,
                                juce::MathConstants<float>::pi * 2.8f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
    slider.setWantsKeyboardFocus (false);
    slider.onValueChange = [this] { refreshValue(); };

    nameLabel.setText (name, juce::dontSendNotification);
    nameLabel.setFont (theme::ui (9.5f, true));
    nameLabel.setColour (juce::Label::textColourId, theme::textDim);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setInterceptsMouseClicks (false, false);

    valueLabel.setFont (theme::mono (9.5f));
    valueLabel.setColour (juce::Label::textColourId, theme::text);
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (slider);
    addAndMakeVisible (nameLabel);
    addAndMakeVisible (valueLabel);

    attach();
}

void ParamKnob::attach()
{
    if (paramID.isEmpty())
        return;

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        stateRef, paramID, slider);

    refreshValue();
}

void ParamKnob::setParam (const juce::String& parameterID, const juce::String& displayName)
{
    paramID = parameterID;
    name = displayName;
    nameLabel.setText (name, juce::dontSendNotification);
    attachment.reset();
    slider.setValue (0.5, juce::dontSendNotification);
    attach();
}

void ParamKnob::setAccentColour (juce::Colour colour)
{
    slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
}

void ParamKnob::refreshValue()
{
    const double v = slider.getValue();
    juce::String text;

    if (suffix == "dB")
        text = juce::String (v, 1);
    else if (suffix == "Hz")
        text = v >= 1000.0 ? juce::String (v / 1000.0, 1) + "k" : juce::String (v, 0);
    else if (suffix == "ms")
        text = juce::String (v, 0);
    else if (suffix == "st" || suffix == "ct" || suffix == "gr/s")
        text = juce::String (v, 1);
    else
        text = juce::String (v, 2);

    if (suffix.isNotEmpty() && suffix != "gr/s")
        text += " " + suffix;

    valueLabel.setText (text, juce::dontSendNotification);
}

void ParamKnob::paint (juce::Graphics&)
{
    // visual only; children paint the control
}

void ParamKnob::resized()
{
    auto area = getLocalBounds();
    nameLabel.setBounds (area.removeFromTop (juce::jmax (10, area.getHeight() / 5)));
    valueLabel.setBounds (area.removeFromBottom (juce::jmax (10, area.getHeight() / 4)));
    slider.setBounds (area.reduced (1, 0));
}

//==============================================================================
ParamToggle::ParamToggle (juce::AudioProcessorValueTreeState& state,
                          const juce::String& parameterID,
                          const juce::String& buttonText)
    : juce::TextButton (buttonText), stateRef (state)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (false);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        stateRef, parameterID, *this);
}

void ParamToggle::setParam (const juce::String& parameterID)
{
    attachment.reset();
    setToggleState (false, juce::dontSendNotification);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        stateRef, parameterID, *this);
}

//==============================================================================
ParamCombo::ParamCombo (juce::AudioProcessorValueTreeState& state,
                        const juce::String& parameterID,
                        const juce::String& caption)
    : stateRef (state), captionText (caption)
{
    combo.setWantsKeyboardFocus (false);
    addAndMakeVisible (combo);

    populateItems (parameterID);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        stateRef, parameterID, combo);
}

void ParamCombo::populateItems (const juce::String& parameterID)
{
    combo.clear (juce::dontSendNotification);

    if (auto* parameter = stateRef.getParameter (parameterID))
        combo.addItemList (parameter->getAllValueStrings(), 1);
}

void ParamCombo::setParam (const juce::String& parameterID)
{
    attachment.reset();
    populateItems (parameterID);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        stateRef, parameterID, combo);
}

void ParamCombo::paint (juce::Graphics& g)
{
    g.setColour (theme::textDim);
    g.setFont (theme::ui (9.0f, true));
    g.drawText (captionText, getLocalBounds().removeFromTop (10),
                juce::Justification::centredLeft, false);
}

void ParamCombo::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (12);
    combo.setBounds (area.removeFromTop (juce::jmin (26, area.getHeight())));
}

} // namespace acna
