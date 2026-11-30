#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include "PluginProcessor.h"
#include "ui/LookAndFeel.h"
#include "ui/Pages.h"
#include "ui/PresetBar.h"

class DislocateAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit DislocateAudioProcessorEditor (DislocateAudioProcessor&);
    ~DislocateAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void showPage (int index);
    void timerCallback() override;

    DislocateAudioProcessor& processor;
    acna::DislocateLookAndFeel lookAndFeel;

    acna::OverviewPage overviewPage;
    acna::ShaperPage shaperPage;
    acna::SpectralPage spectralPage;
    acna::ModulationPage modulationPage;
    acna::PresetBar presetBar;

    std::array<juce::TextButton, 4> tabs;
    juce::Label statusLabel;

    int currentPage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DislocateAudioProcessorEditor)
};
