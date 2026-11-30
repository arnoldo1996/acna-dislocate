#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace acna
{

/** Rotary control bound to an APVTS parameter, with its own caption and value text. */
class ParamKnob : public juce::Component
{
public:
    ParamKnob (juce::AudioProcessorValueTreeState& state,
               const juce::String& parameterID,
               const juce::String& displayName,
               const juce::String& valueSuffix = {});

    void setParam (const juce::String& parameterID, const juce::String& displayName);
    void setAccentColour (juce::Colour colour);

    juce::Slider& getSlider() noexcept { return slider; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void attach();
    void refreshValue();

    juce::AudioProcessorValueTreeState& stateRef;
    juce::Slider slider;
    juce::Label nameLabel, valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String paramID, name, suffix;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamKnob)
};

/** Toggle button bound to a boolean parameter. */
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState& state,
                 const juce::String& parameterID,
                 const juce::String& buttonText);

    void setParam (const juce::String& parameterID);

private:
    juce::AudioProcessorValueTreeState& stateRef;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamToggle)
};

/** Captioned combo box bound to a choice parameter. */
class ParamCombo : public juce::Component
{
public:
    ParamCombo (juce::AudioProcessorValueTreeState& state,
                const juce::String& parameterID,
                const juce::String& caption);

    void setParam (const juce::String& parameterID);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void populateItems (const juce::String& parameterID);

    juce::AudioProcessorValueTreeState& stateRef;
    juce::ComboBox combo;
    juce::String captionText;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParamCombo)
};

} // namespace acna
