#include "PresetBar.h"

#include "../PluginProcessor.h"
#include "Theme.h"

#include <algorithm>

namespace acna
{

PresetBar::PresetBar (DislocateAudioProcessor& p)
    : processor (p)
{
    presetBox.setTooltip ("Factory and user presets");
    presetBox.setWantsKeyboardFocus (false);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();

        if (id > 0)
            applyEntry (id - 1);
    };
    addAndMakeVisible (presetBox);

    previousButton.setTooltip ("Previous preset");
    previousButton.onClick = [this]
    {
        if (entries.empty())
            return;

        const int next = (currentEntry - 1 + (int) entries.size()) % (int) entries.size();
        applyEntry (next);
    };

    nextButton.setTooltip ("Next preset");
    nextButton.onClick = [this]
    {
        if (entries.empty())
            return;

        const int next = (currentEntry + 1) % (int) entries.size();
        applyEntry (next);
    };

    saveButton.setTooltip ("Save the current state as a user preset");
    saveButton.onClick = [this] { savePresetAs(); };

    abButton.setTooltip ("Switch between the A and B states");
    abButton.onClick = [this]
    {
        processor.toggleAB();
        updateABButton();

        if (onStateLoaded)
            onStateLoaded();
    };

    copyButton.setTooltip ("Copy the current state into the other A/B slot");
    copyButton.onClick = [this]
    {
        processor.copyAB();
        updateABButton();
    };

    menuButton.setTooltip ("Preset folder, refresh, delete, reset");
    menuButton.onClick = [this] { showMenu(); };

    for (auto* button : { &previousButton, &nextButton, &saveButton, &abButton, &copyButton, &menuButton })
        addAndMakeVisible (*button);

    refreshPresetList();
    updateABButton();

    processor.addChangeListener (this);
}

PresetBar::~PresetBar()
{
    processor.removeChangeListener (this);
}

void PresetBar::refreshPresetList()
{
    presetBox.clear (juce::dontSendNotification);
    entries.clear();

    presetBox.addSectionHeading ("FACTORY");

    const auto& factory = presets::factoryPresets();

    for (int i = 0; i < (int) factory.size(); ++i)
    {
        entries.push_back ({ factory[(size_t) i].name, i, {} });
        presetBox.addItem (factory[(size_t) i].name, (int) entries.size());
    }

    presetBox.addSectionHeading ("USER");

    auto files = presets::getUserPresetDirectory().findChildFiles (juce::File::findFiles, false, "*.dislocate");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
    {
        return a.getFileName().compareIgnoreCase (b.getFileName()) < 0;
    });

    for (const auto& file : files)
    {
        entries.push_back ({ file.getFileNameWithoutExtension(), -1, file });
        presetBox.addItem (file.getFileNameWithoutExtension(), (int) entries.size());
    }

    currentEntry = juce::jlimit (0, juce::jmax (0, (int) entries.size() - 1), currentEntry);

    if (! entries.empty())
        presetBox.setSelectedId (currentEntry + 1, juce::dontSendNotification);
}

void PresetBar::applyEntry (int entryIndex)
{
    if (! juce::isPositiveAndBelow (entryIndex, (int) entries.size()))
        return;

    const auto entry = entries[(size_t) entryIndex];

    if (entry.factoryIndex >= 0)
    {
        processor.applyPreset (presets::factoryPresets()[(size_t) entry.factoryIndex]);
    }
    else
    {
        auto xml = juce::XmlDocument::parse (entry.file);

        if (xml == nullptr)
            return;

        const auto tree = juce::ValueTree::fromXml (*xml);

        if (! tree.isValid())
            return;

        processor.restoreState (tree);
    }

    currentEntry = entryIndex;
    presetBox.setSelectedId (entryIndex + 1, juce::dontSendNotification);

    if (onStateLoaded)
        onStateLoaded();
}

void PresetBar::selectFactoryPreset (int factoryIndex)
{
    for (int i = 0; i < (int) entries.size(); ++i)
    {
        if (entries[(size_t) i].factoryIndex == factoryIndex)
        {
            applyEntry (i);
            return;
        }
    }
}

void PresetBar::savePresetAs()
{
    auto* window = new juce::AlertWindow ("Save Preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", "My Preset");
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safeThis (this);

    window->enterModalState (true,
        juce::ModalCallbackFunction::create ([safeThis, window] (int result)
        {
            const auto typed = window->getTextEditorContents ("name");

            if (safeThis.getComponent() == nullptr || result != 1)
                return;

            const auto name = presets::sanitisePresetName (typed);

            if (name.isEmpty())
                return;

            const auto file = presets::getUserPresetDirectory().getChildFile (name + ".dislocate");
            const auto tree = safeThis->processor.captureState();
            const auto xml = tree.createXml();

            if (xml != nullptr)
                xml->writeTo (file);

            safeThis->refreshPresetList();

            for (int i = 0; i < (int) safeThis->entries.size(); ++i)
            {
                if (safeThis->entries[(size_t) i].file == file)
                {
                    safeThis->currentEntry = i;
                    safeThis->presetBox.setSelectedId (i + 1, juce::dontSendNotification);
                    break;
                }
            }
        }),
        true);
}

void PresetBar::deleteCurrentUserPreset()
{
    if (! juce::isPositiveAndBelow (currentEntry, (int) entries.size()))
        return;

    const auto& entry = entries[(size_t) currentEntry];

    if (entry.factoryIndex >= 0 || ! entry.file.existsAsFile())
        return;

    entry.file.deleteFile();
    refreshPresetList();
}

void PresetBar::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Save Preset As...");
    menu.addItem (2, "Open Preset Folder");
    menu.addItem (3, "Refresh Preset List");
    menu.addSeparator();
    menu.addItem (4, "Delete Current User Preset",
                  juce::isPositiveAndBelow (currentEntry, (int) entries.size())
                      && entries[(size_t) currentEntry].factoryIndex < 0);
    menu.addItem (5, "Reset to Init");

    juce::Component::SafePointer<PresetBar> safeThis (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton),
                        [safeThis] (int result)
                        {
                            if (safeThis.getComponent() == nullptr)
                                return;

                            if (result == 1)
                                safeThis->savePresetAs();
                            else if (result == 2)
                                presets::getUserPresetDirectory().revealToUser();
                            else if (result == 3)
                                safeThis->refreshPresetList();
                            else if (result == 4)
                                safeThis->deleteCurrentUserPreset();
                            else if (result == 5)
                                safeThis->applyEntry (0);
                        });
}

void PresetBar::updateABButton()
{
    abButton.setButtonText (processor.isSlotAActive() ? "A" : "B");
}

void PresetBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    updateABButton();
}

void PresetBar::paint (juce::Graphics& g)
{
    g.setColour (theme::textDim);
    g.setFont (theme::mono (8.0f, true));
    g.drawText ("PRESET", getLocalBounds().removeFromTop (10).removeFromLeft (60),
                juce::Justification::centredLeft, false);

    g.drawText ("A/B", getLocalBounds().removeFromTop (10).removeFromRight (120).removeFromLeft (40),
                juce::Justification::centredLeft, false);
}

void PresetBar::resized()
{
    auto area = getLocalBounds().reduced (0, 6);
    area.removeFromTop (10);

    presetBox.setBounds (area.removeFromLeft (150).reduced (0, 2));
    previousButton.setBounds (area.removeFromLeft (20).reduced (1, 2));
    nextButton.setBounds (area.removeFromLeft (20).reduced (1, 2));
    saveButton.setBounds (area.removeFromLeft (48).reduced (2, 2));

    area.removeFromLeft (8);

    abButton.setBounds (area.removeFromLeft (30).reduced (1, 2));
    copyButton.setBounds (area.removeFromLeft (46).reduced (2, 2));
    menuButton.setBounds (area.removeFromLeft (26).reduced (1, 2));
}

} // namespace acna
