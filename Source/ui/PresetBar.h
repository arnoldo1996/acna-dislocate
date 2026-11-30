#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

#include "../Presets.h"

class DislocateAudioProcessor;

namespace acna
{

/** Preset browser + A/B compare strip hosted in the editor header. */
class PresetBar : public juce::Component,
                  private juce::ChangeListener
{
public:
    explicit PresetBar (DislocateAudioProcessor&);
    ~PresetBar() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Applies a factory preset by index and keeps the combo selection in sync. */
    void selectFactoryPreset (int factoryIndex);

    /** Called after a factory/user preset or A/B slot is applied. */
    std::function<void()> onStateLoaded;

private:
    struct Entry
    {
        juce::String name;
        int factoryIndex = -1;
        juce::File file;
    };

    void refreshPresetList();
    void applyEntry (int entryIndex);
    void savePresetAs();
    void deleteCurrentUserPreset();
    void showMenu();
    void updateABButton();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    DislocateAudioProcessor& processor;

    juce::ComboBox presetBox;
    juce::TextButton previousButton { "<" }, nextButton { ">" }, saveButton { "SAVE" },
                     abButton { "A" }, copyButton { "COPY" }, menuButton { "..." };

    std::vector<Entry> entries;
    int currentEntry = 0;
};

} // namespace acna
