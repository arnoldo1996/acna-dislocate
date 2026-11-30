#include "Pages.h"

#include "../Parameters.h"
#include "../PluginProcessor.h"
#include "Theme.h"

#include <cmath>

namespace acna
{

namespace
{
void drawPageHeader (juce::Graphics& g, juce::Component& component,
                     const juce::String& index, const juce::String& title,
                     const juce::String& meta)
{
    auto area = component.getLocalBounds().removeFromTop (32).reduced (12, 6);

    g.setColour (theme::text);
    g.setFont (theme::ui (12.0f, true));
    g.drawText (index + " / " + title, area, juce::Justification::topLeft, false);

    g.setColour (theme::textDim);
    g.setFont (theme::mono (9.0f));
    g.drawText (meta, area, juce::Justification::topRight, false);
}
} // namespace

//==============================================================================
LaneStrip::LaneStrip (juce::AudioProcessorValueTreeState& state, int laneIndex)
    : stateRef (state),
      index (laneIndex),
      position (state, params::laneId (index, "position"), "POS"),
      grain (state, params::laneId (index, "grainSize"), "GRN", "ms"),
      pitch (state, params::laneId (index, "pitch"), "PITCH", "st"),
      volume (state, params::laneId (index, "volume"), "VOL"),
      mute (state, params::laneId (index, "mute"), "M"),
      solo (state, params::laneId (index, "solo"), "S")
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (position);
    addAndMakeVisible (grain);
    addAndMakeVisible (pitch);
    addAndMakeVisible (volume);
    addAndMakeVisible (mute);
    addAndMakeVisible (solo);

    const auto colour = theme::laneColours[(size_t) index];
    position.setAccentColour (colour);
    grain.setAccentColour (colour);
    pitch.setAccentColour (colour);
    volume.setAccentColour (colour);
}

void LaneStrip::setSelected (bool shouldBeSelected)
{
    selected = shouldBeSelected;
    repaint();
}

void LaneStrip::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const auto colour = theme::laneColours[(size_t) index];

    g.setColour (theme::panel);
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (selected ? colour.withAlpha (0.9f) : theme::stroke);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, selected ? 1.6f : 1.0f);

    g.setColour (colour);
    g.fillRect (bounds.getX() + 4.0f, bounds.getY() + 6.0f, 2.5f, bounds.getHeight() - 12.0f);

    g.setColour (colour);
    g.setFont (theme::mono (10.0f, true));
    g.drawText ("L" + juce::String (index + 1),
                bounds.toNearestInt().removeFromTop (20).withTrimmedLeft (12),
                juce::Justification::centredLeft, false);
}

void LaneStrip::resized()
{
    auto area = getLocalBounds().reduced (4, 2);
    auto header = area.removeFromTop (18);

    auto buttons = header.removeFromRight (40);
    solo.setBounds (buttons.removeFromRight (19).reduced (0, 1));
    mute.setBounds (buttons.removeFromRight (19).reduced (0, 1));

    area.removeFromTop (1);

    const int halfWidth = area.getWidth() / 2;
    const int halfHeight = area.getHeight() / 2;

    position.setBounds (area.getX(), area.getY(), halfWidth, halfHeight);
    grain.setBounds (area.getX() + halfWidth, area.getY(), halfWidth, halfHeight);
    pitch.setBounds (area.getX(), area.getY() + halfHeight, halfWidth, halfHeight);
    volume.setBounds (area.getX() + halfWidth, area.getY() + halfHeight, halfWidth, halfHeight);
}

void LaneStrip::mouseDown (const juce::MouseEvent&)
{
    if (onSelect)
        onSelect (index);
}

//==============================================================================
OverviewPage::OverviewPage (DislocateAudioProcessor& p)
    : processor (p),
      waveform (p),
      modeCombo (p.state, params::ids::bufferMode, "MODE"),
      lengthCombo (p.state, params::ids::bufferLength, "LENGTH"),
      freezeButton (p.state, params::ids::bufferFreeze, "FREEZE"),
      mixKnob (p.state, params::ids::mix, "MIX"),
      outputKnob (p.state, params::ids::output, "OUTPUT", "dB"),
      widthKnob (p.state, params::ids::width, "WIDTH"),
      chaosKnob (p.state, params::ids::chaos, "CHAOS"),
      instabilityKnob (p.state, params::ids::instability, "INSTABILITY"),
      damageKnob (p.state, params::ids::damage, "DAMAGE")
{
    addAndMakeVisible (waveform);
    addAndMakeVisible (modeCombo);
    addAndMakeVisible (lengthCombo);
    addAndMakeVisible (freezeButton);
    addAndMakeVisible (clearButton);
    addAndMakeVisible (importButton);

    chaosKnob.setAccentColour (theme::danger);
    instabilityKnob.setAccentColour (theme::warn);
    damageKnob.setAccentColour (theme::danger);

    for (auto* knob : { &mixKnob, &outputKnob, &widthKnob, &chaosKnob, &instabilityKnob, &damageKnob })
        addAndMakeVisible (*knob);

    clearButton.onClick = [this] { processor.requestClearBuffer(); };
    importButton.onClick = [this] { chooseImportFile(); };

    for (int lane = 0; lane < FragmentEngine::maxLanes; ++lane)
    {
        strips[(size_t) lane] = std::make_unique<LaneStrip> (processor.state, lane);
        strips[(size_t) lane]->onSelect = [this] (int selected) { selectLane (selected); };
        addAndMakeVisible (*strips[(size_t) lane]);
    }

    static const struct
    {
        const char* id;
        const char* name;
        const char* suffix;
    } detailSpecs[10] = {
        { "size", "SIZE", "" },
        { "density", "DENS", "gr/s" },
        { "rate", "RATE", "Hz" },
        { "scan", "SCAN", "" },
        { "fine", "FINE", "ct" },
        { "pan", "PAN", "" },
        { "wander", "WANDER", "" },
        { "jitter", "JITTER", "" },
        { "spread", "SPREAD", "" },
        { "filterFreq", "FILT", "Hz" }
    };

    for (int i = 0; i < 10; ++i)
    {
        detailKnobs[(size_t) i] = std::make_unique<ParamKnob> (
            processor.state,
            params::laneId (0, detailSpecs[i].id),
            detailSpecs[i].name,
            detailSpecs[i].suffix);

        detailKnobs[(size_t) i]->setAccentColour (theme::textDim.brighter (0.4f));
        addAndMakeVisible (*detailKnobs[(size_t) i]);
    }

    detailCombos[0] = std::make_unique<ParamCombo> (processor.state,
                                                    params::laneId (0, "direction"), "DIRECTION");
    detailCombos[1] = std::make_unique<ParamCombo> (processor.state,
                                                    params::laneId (0, "filterType"), "FILTER");
    addAndMakeVisible (*detailCombos[0]);
    addAndMakeVisible (*detailCombos[1]);

    selectLane (0);
}

OverviewPage::~OverviewPage() = default;

void OverviewPage::selectLane (int lane)
{
    selectedLane = juce::jlimit (0, FragmentEngine::maxLanes - 1, lane);

    for (int i = 0; i < FragmentEngine::maxLanes; ++i)
        strips[(size_t) i]->setSelected (i == selectedLane);

    static const char* knobs[10] = { "size", "density", "rate", "scan", "fine",
                                     "pan", "wander", "jitter", "spread", "filterFreq" };
    static const char* names[10] = { "SIZE", "DENS", "RATE", "SCAN", "FINE",
                                     "PAN", "WANDER", "JITTER", "SPREAD", "FILT" };

    for (int i = 0; i < 10; ++i)
    {
        detailKnobs[(size_t) i]->setParam (params::laneId (selectedLane, knobs[i]), names[i]);
        detailKnobs[(size_t) i]->setAccentColour (theme::laneColours[(size_t) selectedLane]);
    }

    detailCombos[0]->setParam (params::laneId (selectedLane, "direction"));
    detailCombos[1]->setParam (params::laneId (selectedLane, "filterType"));
}

void OverviewPage::chooseImportFile()
{
    fileChooser = std::make_unique<juce::FileChooser> ("Import audio into the DISLOCATE buffer",
                                                       juce::File {},
                                                       "*.wav;*.aif;*.aiff;*.flac");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode
                                  | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& chooser)
                              {
                                  const auto file = chooser.getResult();

                                  if (file.existsAsFile())
                                      processor.importAudioFile (file);
                              });
}

void OverviewPage::paint (juce::Graphics& g)
{
    drawPageHeader (g, *this, "01", "OVERVIEW", "BUFFER + 8 FRAGMENT LANES");
}

void OverviewPage::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (20);

    const int waveHeight = juce::jlimit (100, 220, area.getHeight() / 3);
    waveform.setBounds (area.removeFromTop (waveHeight));
    area.removeFromTop (8);

    auto controlRow = area.removeFromTop (84);

    auto left = controlRow.removeFromLeft (juce::jmin (410, controlRow.getWidth() / 3));
    modeCombo.setBounds (left.removeFromLeft (104).reduced (2, 8));
    lengthCombo.setBounds (left.removeFromLeft (92).reduced (2, 8));
    freezeButton.setBounds (left.removeFromLeft (76).reduced (2, 27));
    clearButton.setBounds (left.removeFromLeft (66).reduced (2, 27));
    importButton.setBounds (left.removeFromLeft (66).reduced (2, 27));

    const int knobWidth = juce::jmax (56, controlRow.getWidth() / 6);

    for (auto* knob : { &mixKnob, &outputKnob, &widthKnob, &chaosKnob, &instabilityKnob, &damageKnob })
        knob->setBounds (controlRow.removeFromLeft (knobWidth));

    area.removeFromTop (8);

    auto detailRow = area.removeFromBottom (94);
    area.removeFromBottom (6);

    const int columnWidth = detailRow.getWidth() / 12;

    for (auto& knob : detailKnobs)
        knob->setBounds (detailRow.removeFromLeft (columnWidth));

    detailCombos[0]->setBounds (detailRow.removeFromLeft (columnWidth).reduced (3, 22));
    detailCombos[1]->setBounds (detailRow.removeFromLeft (columnWidth).reduced (3, 22));

    for (int lane = 0; lane < FragmentEngine::maxLanes; ++lane)
    {
        const int width = area.getWidth() / (FragmentEngine::maxLanes - lane);
        strips[(size_t) lane]->setBounds (area.removeFromLeft (width).reduced (2, 0));
    }
}

//==============================================================================
ShaperPage::ShaperPage (DislocateAudioProcessor& p)
    : processor (p),
      enableToggle (p.state, params::ids::shaperEnabled, "SHAPER ON"),
      rateCombo (p.state, params::ids::shaperRate, "RATE"),
      routingCombo (p.state, params::ids::shaperPosition, "ROUTING")
{
    static const char* laneNames[ShaperEngine::numLanes] = { "TIME", "VOLUME", "PITCH", "PAN", "GRAIN" };

    for (int lane = 0; lane < ShaperEngine::numLanes; ++lane)
    {
        auto& button = laneButtons[(size_t) lane];
        button.setButtonText (laneNames[lane]);
        button.setClickingTogglesState (true);
        button.setRadioGroupId (4711);
        button.setColour (juce::TextButton::buttonOnColourId, theme::laneColours[(size_t) lane]);
        button.onClick = [this, lane] { selectLane (lane); };
        addAndMakeVisible (button);
    }

    addAndMakeVisible (editor);
    addAndMakeVisible (enableToggle);
    addAndMakeVisible (rateCombo);
    addAndMakeVisible (routingCombo);

    static const char* depthIds[5] = {
        params::ids::shaperTimeDepth,
        params::ids::shaperPitchDepth,
        params::ids::shaperVolumeDepth,
        params::ids::shaperPanDepth,
        params::ids::shaperGrainDepth
    };
    static const char* depthNames[5] = { "TIME", "PITCH", "VOLUME", "PAN", "GRAIN" };

    for (int i = 0; i < 5; ++i)
    {
        depthKnobs[(size_t) i] = std::make_unique<ParamKnob> (processor.state, depthIds[i], depthNames[i]);
        depthKnobs[(size_t) i]->setAccentColour (theme::laneColours[(size_t) i]);
        addAndMakeVisible (*depthKnobs[(size_t) i]);
    }

    for (int slot = 0; slot < 16; ++slot)
    {
        auto& button = patternButtons[(size_t) slot];
        button.setButtonText (juce::String (slot + 1).paddedLeft ('0', 2));
        button.onClick = [this, slot]
        {
            if (storeModeButton.getToggleState())
                storePattern (slot);
            else
                recallPattern (slot);
        };
        addAndMakeVisible (button);
        updatePatternButton (slot);
    }

    for (auto* button : { &randomButton, &invertButton, &mirrorButton, &stepButton,
                          &clearButton, &snapButton, &undoButton, &redoButton, &storeModeButton })
        addAndMakeVisible (*button);

    editor.onEditStart = [this] { pushUndo(); };

    undoButton.onClick = [this] { undoEdit(); };
    redoButton.onClick = [this] { redoEdit(); };
    updateUndoButtons();

    processor.addChangeListener (this);
    startTimerHz (4);

    storeModeButton.setClickingTogglesState (true);

    randomButton.onClick = [this]
    {
        pushUndo();
        processor.shaper.getCurve (selectedLane).randomise (8, rng);
        editor.repaint();
    };

    invertButton.onClick = [this]
    {
        pushUndo();
        processor.shaper.getCurve (selectedLane).invert();
        editor.repaint();
    };

    mirrorButton.onClick = [this]
    {
        pushUndo();
        processor.shaper.getCurve (selectedLane).mirror();
        editor.repaint();
    };

    stepButton.onClick = [this] { applyStepToCurrentLane(); };

    clearButton.onClick = [this]
    {
        pushUndo();
        processor.shaper.getCurve (selectedLane).setDefaults (selectedLane == 1 ? 1.0f : 0.5f);
        editor.repaint();
    };

    snapButton.setClickingTogglesState (true);
    snapButton.onClick = [this] { editor.setSnap (snapButton.getToggleState()); };

    selectLane (0);
}

ShaperPage::~ShaperPage()
{
    processor.removeChangeListener (this);
}

void ShaperPage::selectLane (int lane)
{
    selectedLane = juce::jlimit (0, ShaperEngine::numLanes - 1, lane);

    for (int i = 0; i < ShaperEngine::numLanes; ++i)
        laneButtons[(size_t) i].setToggleState (i == selectedLane, juce::dontSendNotification);

    const bool bipolar = selectedLane == ShaperEngine::time
                         || selectedLane == ShaperEngine::pitch
                         || selectedLane == ShaperEngine::pan;

    editor.setCurve (&processor.shaper.getCurve (selectedLane),
                     theme::laneColours[(size_t) selectedLane],
                     bipolar);
}

void ShaperPage::storePattern (int slot)
{
    if (! juce::isPositiveAndBelow (slot, 16))
        return;

    processor.patternBank.store (slot, processor.shaper);
    updatePatternButton (slot);
}

void ShaperPage::recallPattern (int slot)
{
    if (! processor.patternBank.isStored (slot))
        return;

    pushUndo();
    processor.patternBank.recall (slot, processor.shaper);
    editor.repaint();
}

void ShaperPage::updatePatternButton (int slot)
{
    auto& button = patternButtons[(size_t) slot];
    const bool stored = processor.patternBank.isStored (slot);

    lastStored[(size_t) slot] = stored;

    button.setColour (juce::TextButton::textColourOffId, stored ? theme::accent : theme::textDim);
    button.setColour (juce::TextButton::buttonColourId,
                      stored ? theme::accent.withAlpha (0.12f) : theme::panelAlt);
}

void ShaperPage::timerCallback()
{
    for (int slot = 0; slot < 16; ++slot)
        if (lastStored[(size_t) slot] != processor.patternBank.isStored (slot))
            updatePatternButton (slot);
}

ShaperPage::CurveSnapshot ShaperPage::captureCurveSnapshot() const
{
    CurveSnapshot snapshot;

    for (int lane = 0; lane < ShaperEngine::numLanes; ++lane)
    {
        const auto& curve = processor.shaper.getCurve (lane);
        auto& state = snapshot[(size_t) lane];

        state.points = curve.getPoints();
        state.interps.clear();

        for (int segment = 0; segment < curve.getNumPoints() - 1; ++segment)
            state.interps.push_back (curve.getInterp (segment));
    }

    return snapshot;
}

void ShaperPage::applyCurveSnapshot (const CurveSnapshot& snapshot)
{
    for (int lane = 0; lane < ShaperEngine::numLanes; ++lane)
    {
        const auto& state = snapshot[(size_t) lane];

        if (state.points.empty())
            continue;

        auto& curve = processor.shaper.getCurve (lane);
        curve.setPoints (state.points);

        for (int segment = 0; segment < (int) state.interps.size(); ++segment)
            curve.setInterp (segment, state.interps[(size_t) segment]);
    }

    editor.repaint();
}

void ShaperPage::pushUndo()
{
    undoStack.push_back (captureCurveSnapshot());

    if (undoStack.size() > 64)
        undoStack.erase (undoStack.begin());

    redoStack.clear();
    updateUndoButtons();
}

void ShaperPage::undoEdit()
{
    if (undoStack.empty())
        return;

    redoStack.push_back (captureCurveSnapshot());
    applyCurveSnapshot (undoStack.back());
    undoStack.pop_back();
    updateUndoButtons();
}

void ShaperPage::redoEdit()
{
    if (redoStack.empty())
        return;

    undoStack.push_back (captureCurveSnapshot());
    applyCurveSnapshot (redoStack.back());
    redoStack.pop_back();
    updateUndoButtons();
}

void ShaperPage::updateUndoButtons()
{
    undoButton.setEnabled (! undoStack.empty());
    redoButton.setEnabled (! redoStack.empty());
}

void ShaperPage::refreshFromModel()
{
    undoStack.clear();
    redoStack.clear();
    updateUndoButtons();
    editor.repaint();

    for (int slot = 0; slot < 16; ++slot)
        updatePatternButton (slot);
}

void ShaperPage::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshFromModel();
}

void ShaperPage::applyStepToCurrentLane()
{
    pushUndo();

    auto& curve = processor.shaper.getCurve (selectedLane);

    for (int segment = 0; segment < curve.getNumPoints() - 1; ++segment)
        curve.setInterp (segment, CurveInterp::hold);

    editor.repaint();
}

void ShaperPage::paint (juce::Graphics& g)
{
    drawPageHeader (g, *this, "02", "SHAPER", "5-LANE PATTERN EDITOR / HOST SYNCED");

    auto bankArea = getLocalBounds().reduced (12);
    bankArea.removeFromTop (20);
    bankArea.removeFromLeft (160);
    bankArea.removeFromRight (216);

    g.setColour (theme::textDim);
    g.setFont (theme::mono (8.5f));
    g.drawText (storeModeButton.getToggleState() ? "CLICK A SLOT TO STORE ALL 5 LANES"
                                                 : "CLICK TO RECALL / ENABLE STORE TO SAVE",
                bankArea.removeFromBottom (18), juce::Justification::centredLeft, false);
}

void ShaperPage::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (20);

    auto left = area.removeFromLeft (148);
    area.removeFromLeft (8);

    auto right = area.removeFromRight (204);
    area.removeFromRight (8);

    auto bottom = area.removeFromBottom (96);
    area.removeFromBottom (8);

    editor.setBounds (area);

    for (int lane = 0; lane < ShaperEngine::numLanes; ++lane)
        laneButtons[(size_t) lane].setBounds (left.removeFromTop (30).reduced (0, 3));

    left.removeFromTop (8);

    for (auto* button : { &randomButton, &invertButton, &mirrorButton, &stepButton,
                          &clearButton, &snapButton, &undoButton, &redoButton })
        button->setBounds (left.removeFromTop (26).reduced (0, 2));

    auto bankHeader = right.removeFromTop (18);
    juce::ignoreUnused (bankHeader);

    const int cellWidth = right.getWidth() / 4;
    const int cellHeight = juce::jmin (44, cellWidth);

    auto bank = right.removeFromTop (cellHeight * 4);

    for (int slot = 0; slot < 16; ++slot)
    {
        const int row = slot / 4;
        const int column = slot % 4;
        patternButtons[(size_t) slot].setBounds (bank.getX() + column * cellWidth,
                                                 bank.getY() + row * cellHeight,
                                                 cellWidth - 3, cellHeight - 3);
    }

    right.removeFromTop (10);
    storeModeButton.setBounds (right.removeFromTop (28).reduced (0, 2));

    auto bar = bottom;
    enableToggle.setBounds (bar.removeFromLeft (94).reduced (2, 30));
    rateCombo.setBounds (bar.removeFromLeft (90).reduced (2, 24));
    routingCombo.setBounds (bar.removeFromLeft (156).reduced (2, 24));

    const int knobWidth = juce::jmax (58, bar.getWidth() / 5);

    for (auto& knob : depthKnobs)
        knob->setBounds (bar.removeFromLeft (knobWidth));
}

//==============================================================================
SpectralPage::SpectralPage (DislocateAudioProcessor& p)
    : processor (p),
      spectrum (p),
      spectralToggle (p.state, params::ids::spectralEnabled, "SPECTRAL ON")
{
    addAndMakeVisible (spectrum);
    addAndMakeVisible (spectralToggle);

    static const struct
    {
        const char* id;
        const char* name;
        const char* suffix;
    } spectralSpecs[4] = {
        { params::ids::spectralFreeze, "FREEZE", "" },
        { params::ids::spectralShift, "SHIFT", "bin" },
        { params::ids::spectralBlur, "BLUR", "" },
        { params::ids::spectralFreqShift, "FREQ SHIFT", "Hz" }
    };

    for (int i = 0; i < 4; ++i)
    {
        spectralKnobs[(size_t) i] = std::make_unique<ParamKnob> (
            processor.state, spectralSpecs[i].id, spectralSpecs[i].name, spectralSpecs[i].suffix);
        spectralKnobs[(size_t) i]->setAccentColour (theme::accent2);
        addAndMakeVisible (*spectralKnobs[(size_t) i]);
    }

    static const struct
    {
        const char* id;
        const char* name;
        const char* suffix;
    } specs[10] = {
        { params::ids::crush, "CRUSH", "" },
        { params::ids::sampleRateReduce, "SRR", "" },
        { params::ids::ringMod, "RING", "" },
        { params::ids::ringFreq, "RING FREQ", "Hz" },
        { params::ids::tone, "TONE", "" },
        { params::ids::drive, "DRIVE", "" },
        { params::ids::feedback, "FEEDBACK", "" },
        { params::ids::delayTime, "DELAY", "ms" },
        { params::ids::delayMix, "DLY MIX", "" },
        { params::ids::diffusion, "DIFFUSE", "" }
    };

    for (int i = 0; i < 10; ++i)
    {
        knobs[(size_t) i] = std::make_unique<ParamKnob> (processor.state, specs[i].id,
                                                         specs[i].name, specs[i].suffix);
        const auto colour = i < 3 ? theme::danger : (i < 6 ? theme::warn : theme::accent2);
        knobs[(size_t) i]->setAccentColour (colour);
        addAndMakeVisible (*knobs[(size_t) i]);
    }
}

SpectralPage::~SpectralPage() = default;

void SpectralPage::paint (juce::Graphics& g)
{
    drawPageHeader (g, *this, "03", "SPECTRAL", "STFT STAGE + DESTROY CHAIN");

    if (! infoArea.isEmpty())
    {
        auto area = infoArea.toFloat();
        theme::drawPanel (g, area, 5.0f);

        auto inner = area.reduced (12.0f, 7.0f);

        g.setColour (theme::accent2);
        g.setFont (theme::mono (9.0f, true));
        g.drawText ("STFT ENGINE / SPECTRAL STAGE", inner.removeFromTop (14.0f).toNearestInt(),
                    juce::Justification::topLeft, false);

        g.setColour (theme::textDim);
        g.setFont (theme::mono (8.5f));
        g.drawText ("1024 FFT  /  256 HOP  /  HANN  /  75% OVERLAP",
                    inner.removeFromTop (13.0f).toNearestInt(),
                    juce::Justification::topLeft, false);

        const double sampleRate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
        const int latency = processor.getLatencySamples();

        const juce::String latencyText = latency > 0
            ? "LATENCY " + juce::String (latency) + " smp  /  "
                  + juce::String (1000.0 * (double) latency / sampleRate, 1) + " ms"
            : "LATENCY 0  /  ENGINE BYPASSED";

        g.setColour (latency > 0 ? theme::warn : theme::textDim);
        g.drawText (latencyText, inner.removeFromTop (13.0f).toNearestInt(),
                    juce::Justification::topLeft, false);

        g.setColour (theme::textDim.withAlpha (0.8f));
        g.drawText ("FREEZE HOLDS MAGNITUDES  /  SHIFT MOVES BINS",
                    inner.removeFromTop (13.0f).toNearestInt(),
                    juce::Justification::topLeft, false);
    }

    if (! chainArea.isEmpty())
    {
        auto area = chainArea.toFloat();
        static const char* labels[] = { "FRAGMENT", "STFT", "DESTROY", "WIDTH", "MIX / OUT" };
        constexpr int count = 5;
        const float gap = 26.0f;
        const float width = (area.getWidth() - gap * (float) (count - 1)) / (float) count;

        for (int i = 0; i < count; ++i)
        {
            juce::Rectangle<float> box (area.getX() + (float) i * (width + gap),
                                        area.getCentreY() - 14.0f, width, 28.0f);
            const bool active = i == 1;

            g.setColour (active ? theme::accent2.withAlpha (0.14f) : theme::panelAlt.withAlpha (0.4f));
            g.fillRoundedRectangle (box, 3.0f);

            g.setColour (active ? theme::accent2 : theme::stroke);
            g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);

            g.setColour (active ? theme::accent2 : theme::textDim);
            g.setFont (theme::mono (9.0f, true));
            g.drawText (labels[i], box.toNearestInt(), juce::Justification::centred, false);

            if (i < count - 1)
            {
                const float arrowY = area.getCentreY();
                const float x0 = box.getRight() + 5.0f;
                const float x1 = box.getRight() + gap - 5.0f;

                g.setColour (theme::stroke.brighter (0.2f));
                g.drawLine (x0, arrowY, x1, arrowY, 1.0f);
                g.drawLine (x1 - 4.0f, arrowY - 3.0f, x1, arrowY, 1.0f);
                g.drawLine (x1 - 4.0f, arrowY + 3.0f, x1, arrowY, 1.0f);
            }
        }
    }
}

void SpectralPage::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (20);

    const int spectrumHeight = juce::jlimit (130, 260, area.getHeight() * 2 / 5);
    spectrum.setBounds (area.removeFromTop (spectrumHeight));
    area.removeFromTop (10);

    auto spectralRow = area.removeFromTop (juce::jmin (98, area.getHeight()));
    spectralToggle.setBounds (spectralRow.removeFromLeft (108).reduced (4, 30));

    for (auto& knob : spectralKnobs)
        knob->setBounds (spectralRow.removeFromLeft (130));

    infoArea = spectralRow.reduced (4, 4);

    area.removeFromTop (10);

    auto destroyRow = area.removeFromTop (juce::jmin (110, area.getHeight()));
    const int knobWidth = juce::jmax (60, destroyRow.getWidth() / 10);

    for (auto& knob : knobs)
        knob->setBounds (destroyRow.removeFromLeft (knobWidth));

    area.removeFromTop (8);
    chainArea = area;
}

//==============================================================================
ModMatrixComponent::ModMatrixComponent (DislocateAudioProcessor& p)
    : processor (p)
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setInterceptsMouseClicks (true, false);
}

juce::Rectangle<float> ModMatrixComponent::gridArea() const
{
    auto area = getLocalBounds().toFloat().reduced (10.0f);
    area.removeFromTop (30.0f);
    area.removeFromLeft (82.0f);
    area.removeFromBottom (18.0f);
    return area;
}

juce::Rectangle<float> ModMatrixComponent::cellBounds (int source, int destination) const
{
    const auto grid = gridArea();
    const float width = grid.getWidth() / (float) params::modNumDestinations;
    const float height = grid.getHeight() / (float) params::modNumSources;

    return { grid.getX() + (float) destination * width,
             grid.getY() + (float) source * height,
             width, height };
}

int ModMatrixComponent::rowAt (float y) const
{
    const auto grid = gridArea();

    if (y < grid.getY() || y >= grid.getBottom())
        return -1;

    const int row = (int) ((y - grid.getY()) / (grid.getHeight() / (float) params::modNumSources));
    return juce::isPositiveAndBelow (row, params::modNumSources) ? row : -1;
}

int ModMatrixComponent::columnAt (float x) const
{
    const auto grid = gridArea();

    if (x < grid.getX() || x >= grid.getRight())
        return -1;

    const int column = (int) ((x - grid.getX()) / (grid.getWidth() / (float) params::modNumDestinations));
    return juce::isPositiveAndBelow (column, params::modNumDestinations) ? column : -1;
}

float ModMatrixComponent::getDepth (int source, int destination) const
{
    if (auto* value = processor.state.getRawParameterValue (params::modDepthId (source, destination)))
        return value->load();

    return 0.0f;
}

void ModMatrixComponent::setDepth (int source, int destination, float value)
{
    if (auto* parameter = processor.state.getParameter (params::modDepthId (source, destination)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (juce::jlimit (-1.0f, 1.0f, value)));
}

void ModMatrixComponent::applyAt (juce::Point<float> position)
{
    const int source = rowAt (position.y);
    const int destination = columnAt (position.x);

    if (source < 0 || destination < 0)
        return;

    const auto cell = cellBounds (source, destination);
    float value = juce::jlimit (-1.0f, 1.0f,
                                (cell.getCentreY() - position.y) / (cell.getHeight() * 0.5f));

    if (std::abs (value) < 0.06f)
        value = 0.0f;

    value = std::round (value * 100.0f) / 100.0f;

    dragSource = source;
    dragDestination = destination;
    setDepth (source, destination, value);
    repaint();
}

void ModMatrixComponent::updateHover (juce::Point<float> position)
{
    const int source = rowAt (position.y);
    const int destination = columnAt (position.x);

    if (source != hoverSource || destination != hoverDestination)
    {
        hoverSource = source;
        hoverDestination = destination;
        repaint();
    }
}

void ModMatrixComponent::mouseDown (const juce::MouseEvent& event)
{
    if (event.mods.isPopupMenu())
    {
        const int source = rowAt (event.position.y);
        const int destination = columnAt (event.position.x);

        if (source >= 0 && destination >= 0)
        {
            setDepth (source, destination, 0.0f);
            repaint();
        }

        return;
    }

    applyAt (event.position);
}

void ModMatrixComponent::mouseDrag (const juce::MouseEvent& event)
{
    applyAt (event.position);
}

void ModMatrixComponent::mouseUp (const juce::MouseEvent&)
{
    dragSource = -1;
    dragDestination = -1;
}

void ModMatrixComponent::mouseDoubleClick (const juce::MouseEvent& event)
{
    const int source = rowAt (event.position.y);
    const int destination = columnAt (event.position.x);

    if (source >= 0 && destination >= 0)
    {
        setDepth (source, destination, 0.0f);
        repaint();
    }
}

void ModMatrixComponent::mouseMove (const juce::MouseEvent& event)
{
    updateHover (event.position);
}

void ModMatrixComponent::mouseExit (const juce::MouseEvent&)
{
    if (hoverSource != -1 || hoverDestination != -1)
    {
        hoverSource = -1;
        hoverDestination = -1;
        repaint();
    }
}

void ModMatrixComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds);

    const auto grid = gridArea();

    g.setFont (theme::mono (8.0f));

    for (int destination = 0; destination < params::modNumDestinations; ++destination)
    {
        const auto cell = cellBounds (0, destination);
        const float x = cell.getCentreX();
        const float anchorY = grid.getY() - 2.0f;

        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, x, anchorY));

        g.setColour (destination == hoverDestination ? theme::accent2 : theme::textDim);
        g.drawText (params::modDestinationName (destination),
                    (int) (x - 45.0f), (int) anchorY + 2, 90, 10,
                    juce::Justification::centred, false);
    }

    for (int source = 0; source < params::modNumSources; ++source)
    {
        const auto cell = cellBounds (source, 0);

        g.setColour (source == hoverSource ? theme::text : theme::textDim);
        g.setFont (theme::mono (9.0f));
        g.drawText (params::modSourceName (source),
                    (int) (grid.getX() - 78.0f), (int) cell.getY(), 70,
                    (int) cell.getHeight(), juce::Justification::centredRight, false);

        for (int destination = 0; destination < params::modNumDestinations; ++destination)
        {
            const auto box = cellBounds (source, destination).reduced (2.0f, 2.0f);
            const bool hovered = source == hoverSource && destination == hoverDestination;
            const float depth = getDepth (source, destination);

            g.setColour (hovered ? theme::panelAlt.brighter (0.1f) : theme::panelAlt.withAlpha (0.55f));
            g.fillRoundedRectangle (box, 3.0f);

            if (hovered)
            {
                g.setColour (theme::accent2.withAlpha (0.6f));
                g.drawRoundedRectangle (box, 3.0f, 1.0f);
            }

            g.setColour (theme::stroke.withAlpha (0.7f));
            g.drawHorizontalLine ((int) box.getCentreY(), box.getX() + 5.0f, box.getRight() - 5.0f);

            if (std::abs (depth) > 0.001f)
            {
                const float halfHeight = box.getHeight() * 0.5f - 4.0f;
                const float barHeight = juce::jmax (1.5f, halfHeight * std::abs (depth));

                g.setColour (depth > 0.0f ? theme::accent : theme::danger);

                const juce::Rectangle<float> bar (box.getCentreX() - 3.0f,
                                                  depth > 0.0f ? box.getCentreY() - barHeight
                                                               : box.getCentreY(),
                                                  6.0f, barHeight);

                g.fillRoundedRectangle (bar, 2.0f);
            }

            g.setColour (depth == 0.0f ? theme::stroke : theme::text.withAlpha (0.7f));
            g.fillEllipse (box.getCentreX() - 2.0f, box.getCentreY() - 2.0f, 4.0f, 4.0f);
        }
    }

    juce::String hint;
    g.setColour (theme::textDim);

    if (hoverSource >= 0 && hoverDestination >= 0)
    {
        hint = juce::String (params::modSourceName (hoverSource)) + "  >  "
               + params::modDestinationName (hoverDestination) + "   "
               + juce::String (getDepth (hoverSource, hoverDestination), 2);

        g.setColour (theme::accent2);
    }
    else
    {
        hint = "DRAG VERTICALLY   |   TOP = +1   |   BOTTOM = -1   |   RIGHT-CLICK / DOUBLE-CLICK = 0";
    }

    g.setFont (theme::mono (8.5f));
    g.drawText (hint, getLocalBounds().removeFromBottom (18).reduced (12, 0),
                juce::Justification::centredLeft, false);
}

//==============================================================================
ModulationPage::ModulationPage (DislocateAudioProcessor& p)
    : processor (p), matrix (p)
{
    static const struct
    {
        const char* id;
        const char* name;
        const char* suffix;
    } specs[4] = {
        { params::ids::lfo1Rate, "LFO 1 RATE", "Hz" },
        { params::ids::lfo1Depth, "LFO 1 DEPTH", "" },
        { params::ids::lfo2Rate, "LFO 2 RATE", "Hz" },
        { params::ids::lfo2Depth, "LFO 2 DEPTH", "" }
    };

    for (int i = 0; i < 4; ++i)
    {
        knobs[(size_t) i] = std::make_unique<ParamKnob> (processor.state, specs[i].id,
                                                         specs[i].name, specs[i].suffix);
        knobs[(size_t) i]->setAccentColour (i < 2 ? theme::accent : theme::accent2);
        addAndMakeVisible (*knobs[(size_t) i]);
    }

    shapeCombos[0] = std::make_unique<ParamCombo> (processor.state, params::ids::lfo1Shape, "LFO 1 SHAPE");
    shapeCombos[1] = std::make_unique<ParamCombo> (processor.state, params::ids::lfo2Shape, "LFO 2 SHAPE");
    addAndMakeVisible (*shapeCombos[0]);
    addAndMakeVisible (*shapeCombos[1]);

    addAndMakeVisible (matrix);
}

ModulationPage::~ModulationPage() = default;

void ModulationPage::paint (juce::Graphics& g)
{
    drawPageHeader (g, *this, "04", "MODULATION", "6 SOURCES / 8 DESTINATIONS / BIPOLAR DEPTH");
}

void ModulationPage::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (20);

    auto top = area.removeFromTop (112);

    for (int i = 0; i < 4; ++i)
        knobs[(size_t) i]->setBounds (top.removeFromLeft (juce::jmax (70, top.getWidth() / 4)));

    area.removeFromTop (8);

    auto combos = area.removeFromTop (58);
    shapeCombos[0]->setBounds (combos.removeFromLeft (180).reduced (2, 4));
    shapeCombos[1]->setBounds (combos.removeFromLeft (180).reduced (2, 4));

    area.removeFromTop (8);
    matrix.setBounds (area);
}

} // namespace acna
