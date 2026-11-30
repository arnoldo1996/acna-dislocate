#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <memory>
#include <vector>

#include "../dsp/Curve.h"
#include "../dsp/FragmentEngine.h"
#include "../dsp/ShaperEngine.h"
#include "Controls.h"
#include "CurveEditor.h"
#include "SpectrumDisplay.h"
#include "WaveformDisplay.h"

class DislocateAudioProcessor;

namespace acna
{

//==============================================================================
class LaneStrip : public juce::Component
{
public:
    LaneStrip (juce::AudioProcessorValueTreeState& state, int laneIndex);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    void setSelected (bool shouldBeSelected);

    std::function<void (int)> onSelect;

private:
    juce::AudioProcessorValueTreeState& stateRef;
    int index;
    bool selected = false;

    ParamKnob position, grain, pitch, volume;
    ParamToggle mute, solo;
};

//==============================================================================
class OverviewPage : public juce::Component
{
public:
    explicit OverviewPage (DislocateAudioProcessor&);
    ~OverviewPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectLane (int lane);
    void chooseImportFile();

    DislocateAudioProcessor& processor;

    WaveformDisplay waveform;
    ParamCombo modeCombo, lengthCombo;
    ParamToggle freezeButton;
    juce::TextButton clearButton { "CLEAR" }, importButton { "IMPORT" };

    ParamKnob mixKnob, outputKnob, widthKnob, chaosKnob, instabilityKnob, damageKnob;

    std::array<std::unique_ptr<LaneStrip>, FragmentEngine::maxLanes> strips;
    std::array<std::unique_ptr<ParamKnob>, 10> detailKnobs;
    std::array<std::unique_ptr<ParamCombo>, 2> detailCombos;

    std::unique_ptr<juce::FileChooser> fileChooser;
    int selectedLane = 0;
};

//==============================================================================
class ShaperPage : public juce::Component,
                   private juce::Timer,
                   private juce::ChangeListener
{
public:
    explicit ShaperPage (DislocateAudioProcessor&);
    ~ShaperPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void undoEdit();
    void redoEdit();

private:
    struct LaneCurveState
    {
        std::vector<CurvePoint> points;
        std::vector<CurveInterp> interps;
    };

    using CurveSnapshot = std::array<LaneCurveState, ShaperEngine::numLanes>;

    void selectLane (int lane);
    void storePattern (int slot);
    void recallPattern (int slot);
    void updatePatternButton (int slot);
    void applyStepToCurrentLane();
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    CurveSnapshot captureCurveSnapshot() const;
    void applyCurveSnapshot (const CurveSnapshot& snapshot);
    void pushUndo();
    void updateUndoButtons();
    void refreshFromModel();

    DislocateAudioProcessor& processor;

    std::array<juce::TextButton, ShaperEngine::numLanes> laneButtons;
    CurveEditor editor;
    ParamToggle enableToggle;
    ParamCombo rateCombo;
    ParamCombo routingCombo;
    std::array<std::unique_ptr<ParamKnob>, 5> depthKnobs;

    std::array<juce::TextButton, 16> patternButtons;
    std::array<bool, 16> lastStored {};

    juce::TextButton randomButton { "RANDOM" }, invertButton { "INVERT" }, mirrorButton { "MIRROR" },
                     stepButton { "STEP" }, clearButton { "CLEAR" }, snapButton { "SNAP" },
                     undoButton { "UNDO" }, redoButton { "REDO" }, storeModeButton { "STORE" };

    std::vector<CurveSnapshot> undoStack, redoStack;

    int selectedLane = 0;
    juce::Random rng { 0x5eed1234 };
};

//==============================================================================
class SpectralPage : public juce::Component
{
public:
    explicit SpectralPage (DislocateAudioProcessor&);
    ~SpectralPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    DislocateAudioProcessor& processor;
    SpectrumDisplay spectrum;
    ParamToggle spectralToggle;
    std::array<std::unique_ptr<ParamKnob>, 4> spectralKnobs;
    std::array<std::unique_ptr<ParamKnob>, 10> knobs;
    juce::Rectangle<int> infoArea, chainArea;
};

//==============================================================================
class ModMatrixComponent : public juce::Component
{
public:
    explicit ModMatrixComponent (DislocateAudioProcessor&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> gridArea() const;
    juce::Rectangle<float> cellBounds (int source, int destination) const;
    int rowAt (float y) const;
    int columnAt (float x) const;
    float getDepth (int source, int destination) const;
    void setDepth (int source, int destination, float value);
    void applyAt (juce::Point<float> position);
    void updateHover (juce::Point<float> position);

    DislocateAudioProcessor& processor;
    int dragSource = -1, dragDestination = -1;
    int hoverSource = -1, hoverDestination = -1;
};

//==============================================================================
class ModulationPage : public juce::Component
{
public:
    explicit ModulationPage (DislocateAudioProcessor&);
    ~ModulationPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    DislocateAudioProcessor& processor;

    std::array<std::unique_ptr<ParamKnob>, 4> knobs;
    std::array<std::unique_ptr<ParamCombo>, 2> shapeCombos;
    ModMatrixComponent matrix;
};

} // namespace acna
