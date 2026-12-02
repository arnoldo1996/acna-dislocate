#include "PluginEditor.h"

#include "AcnaBrand.h"
#include "ui/Theme.h"

#include <cstdlib>

namespace
{
constexpr int headerHeight = 66;
constexpr int footerHeight = 22;
}

DislocateAudioProcessorEditor::DislocateAudioProcessorEditor (DislocateAudioProcessor& p)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      overviewPage (p),
      shaperPage (p),
      spectralPage (p),
      modulationPage (p),
      presetBar (p)
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (overviewPage);
    addAndMakeVisible (shaperPage);
    addAndMakeVisible (spectralPage);
    addAndMakeVisible (modulationPage);
    addAndMakeVisible (presetBar);

    static const char* tabNames[4] = { "01 OVERVIEW", "02 SHAPER", "03 SPECTRAL", "04 MODULATION" };

    for (int i = 0; i < 4; ++i)
    {
        tabs[(size_t) i].setButtonText (tabNames[i]);
        tabs[(size_t) i].setClickingTogglesState (true);
        tabs[(size_t) i].setRadioGroupId (9001);
        tabs[(size_t) i].onClick = [this, i] { showPage (i); };
        addAndMakeVisible (tabs[(size_t) i]);
    }

    statusLabel.setFont (acna::theme::mono (9.5f));
    statusLabel.setColour (juce::Label::textColourId, acna::theme::textDim);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    setResizable (true, true);
    setResizeLimits (1120, 640, 1800, 1100);
    setSize (1280, 760);

    showPage (0);

    // QA helpers: launch into a page and/or a factory preset.
    if (auto* startPage = std::getenv ("DISLOCATE_START_PAGE"))
        showPage (juce::String (startPage).getIntValue() - 1);

    if (auto* presetIndex = std::getenv ("DISLOCATE_PRESET"))
        presetBar.selectFactoryPreset (juce::String (presetIndex).getIntValue());

    if (auto* importPath = std::getenv ("DISLOCATE_IMPORT"))
        processor.importAudioFile (juce::File (juce::String (importPath)));

    if (auto* screenshotPath = std::getenv ("DISLOCATE_SCREENSHOT"))
    {
        const juce::String path (screenshotPath);
        juce::Component::SafePointer<DislocateAudioProcessorEditor> safeThis (this);

        juce::Timer::callAfterDelay (2500, [safeThis, path]
        {
            if (safeThis.getComponent() == nullptr)
                return;

            auto image = safeThis->createComponentSnapshot (safeThis->getLocalBounds(), true, 1.0f);
            juce::File file (path);
            file.getParentDirectory().createDirectory();
            file.deleteFile();

            if (auto stream = file.createOutputStream())
            {
                juce::PNGImageFormat format;
                format.writeImageToStream (image, *stream);
            }
        });
    }

    startTimerHz (5);
}
DislocateAudioProcessorEditor::~DislocateAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void DislocateAudioProcessorEditor::showPage (int index)
{
    currentPage = juce::jlimit (0, 3, index);

    overviewPage.setVisible (currentPage == 0);
    shaperPage.setVisible (currentPage == 1);
    spectralPage.setVisible (currentPage == 2);
    modulationPage.setVisible (currentPage == 3);

    for (int i = 0; i < 4; ++i)
        tabs[(size_t) i].setToggleState (i == currentPage, juce::dontSendNotification);
}

void DislocateAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (acna::theme::bg);

    auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();

    g.setColour (acna::theme::panel);
    g.fillRect (header);
    g.setColour (acna::theme::stroke);
    g.drawHorizontalLine (headerHeight - 1, 0.0f, (float) getWidth());

    // wordmark
    g.setColour (acna::theme::text);
    g.setFont (acna::theme::ui (27.0f, true).withExtraKerningFactor (0.16f));
    g.drawText ("ACNA DISLOCATE", 18, 6, 420, 34, juce::Justification::centredLeft, false);

    acna::brand::drawLockup (g, { 20.0f, 38.0f, 200.0f, 13.0f },
                             acna::theme::text, acna::theme::accent, true);

    g.setColour (acna::theme::textDim);
    g.setFont (acna::theme::mono (8.5f).withExtraKerningFactor (0.12f));

    if (getWidth() > 1240)
        g.drawText ("GRANULAR / TEMPORAL / SPECTRAL", 108, 39, 320, 12,
                    juce::Justification::centredLeft, false);

    // accent rule
    g.setColour (acna::theme::accent.withAlpha (0.7f));
    g.fillRect (18, headerHeight - 3, 64, 2);

    // footer
    auto footer = getLocalBounds().removeFromBottom (footerHeight);
    g.setColour (acna::theme::panel);
    g.fillRect (footer);
    g.setColour (acna::theme::stroke);
    g.drawHorizontalLine (footer.getY(), 0.0f, (float) getWidth());
}

void DislocateAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (headerHeight);
    auto footer = area.removeFromBottom (footerHeight);

    statusLabel.setBounds (footer.reduced (16, 0));

    auto tabArea = header.removeFromRight (440).reduced (12, 19);
    const int tabWidth = tabArea.getWidth() / 4;

    for (auto& tab : tabs)
        tab.setBounds (tabArea.removeFromLeft (tabWidth).reduced (3, 0));

    presetBar.setBounds (header.removeFromRight (390).reduced (6, 0));

    overviewPage.setBounds (area);
    shaperPage.setBounds (area);
    spectralPage.setBounds (area);
    modulationPage.setBounds (area);
}

bool DislocateAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        repaint();
        return true;
    }

    if (key.getModifiers().isCommandDown())
    {
        const auto code = key.getKeyCode();

        if (code == 'Z' || code == 'z')
        {
            if (key.getModifiers().isShiftDown())
                shaperPage.redoEdit();
            else
                shaperPage.undoEdit();

            return true;
        }

        if (code == 'Y' || code == 'y')
        {
            shaperPage.redoEdit();
            return true;
        }
    }

    if (key.getTextCharacter() >= '1' && key.getTextCharacter() <= '4')
    {
        showPage (key.getTextCharacter() - '1');
        return true;
    }

    return false;
}

void DislocateAudioProcessorEditor::timerCallback()
{
    const auto sampleRate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;

    juce::String status;
    status << juce::String (sampleRate / 1000.0, 1) << " kHz"
           << "   |   BUFFER " << juce::String (processor.getBufferContentSeconds(), 2) << " s"
           << (processor.isBufferHolding() ? " [HOLD]" : " [LIVE]")
           << "   |   PHASE " << juce::String (processor.getShaperPhase(), 2)
           << "   |   HOST " << juce::String (processor.getHostBpm(), 1) << " BPM"
           << "   |   LAT " << processor.getLatencySamples()
           << "   |   DISLOCATE v1.0.0";

    statusLabel.setText (status, juce::dontSendNotification);
}

