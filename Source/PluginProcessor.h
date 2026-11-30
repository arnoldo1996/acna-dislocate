#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>

#include "Parameters.h"
#include "Presets.h"
#include "dsp/BufferEngine.h"
#include "dsp/DestroyEngine.h"
#include "dsp/FragmentEngine.h"
#include "dsp/ModulationEngine.h"
#include "dsp/PatternBank.h"
#include "dsp/ShaperEngine.h"
#include "dsp/SpectralEngine.h"
#include "dsp/WarpEngine.h"

class DislocateAudioProcessorEditor;

class DislocateAudioProcessor : public juce::AudioProcessor,
                                public juce::ChangeBroadcaster
{
public:
    DislocateAudioProcessor();
    ~DislocateAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DISLOCATE"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Presets / A-B ----------------------------------------------------------
    juce::ValueTree captureState();
    void restoreState (const juce::ValueTree& tree);
    void applyPreset (const acna::presets::Preset& preset);

    void toggleAB();
    void copyAB();
    bool isSlotAActive() const noexcept { return activeSlotA; }

    // --- Editor-facing API ------------------------------------------------------
    void importAudioFile (const juce::File& file);
    void requestClearBuffer() { bufferEngine.requestClear(); }
    void requestOneShot() { bufferEngine.triggerOneShot(); }

    float getBufferContentSeconds() const { return bufferEngine.getContentSeconds(); }
    bool isBufferHolding() const { return bufferEngine.isHolding(); }

    float getShaperPhase() const { return displayPhase.load (std::memory_order_relaxed); }
    float getHostBpm() const { return displayBpm.load (std::memory_order_relaxed); }

    void copyAnalysis (float* destination, int numSamples) const noexcept;

    // --- Engines ----------------------------------------------------------------
    juce::AudioProcessorValueTreeState state;
    acna::BufferEngine bufferEngine;
    acna::FragmentEngine fragmentEngine;
    acna::ShaperEngine shaper;
    acna::WarpEngine warpEngine;
    acna::DestroyEngine destroyEngine;
    acna::ModulationEngine modulationEngine;
    acna::PatternBank patternBank;
    acna::SpectralEngine spectralEngine;

    static constexpr int analysisSize = 8192;

private:
    struct GlobalPointers
    {
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* output = nullptr;
        std::atomic<float>* width = nullptr;
        std::atomic<float>* chaos = nullptr;
        std::atomic<float>* instability = nullptr;
        std::atomic<float>* damage = nullptr;
    };

    struct BufferPointers
    {
        std::atomic<float>* freeze = nullptr;
        std::atomic<float>* length = nullptr;
        std::atomic<float>* mode = nullptr;
    };

    struct ShaperPointers
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* position = nullptr;
        std::atomic<float>* timeDepth = nullptr;
        std::atomic<float>* pitchDepth = nullptr;
        std::atomic<float>* volumeDepth = nullptr;
        std::atomic<float>* panDepth = nullptr;
        std::atomic<float>* grainDepth = nullptr;
    };

    struct LanePointers
    {
        std::atomic<float>* position = nullptr;
        std::atomic<float>* size = nullptr;
        std::atomic<float>* density = nullptr;
        std::atomic<float>* rate = nullptr;
        std::atomic<float>* pitch = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* direction = nullptr;
        std::atomic<float>* scan = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* wander = nullptr;
        std::atomic<float>* filterType = nullptr;
        std::atomic<float>* filterFreq = nullptr;
        std::atomic<float>* grainSize = nullptr;
        std::atomic<float>* jitter = nullptr;
        std::atomic<float>* spread = nullptr;
        std::atomic<float>* volume = nullptr;
        std::atomic<float>* mute = nullptr;
        std::atomic<float>* solo = nullptr;
    };

    struct DestroyPointers
    {
        std::atomic<float>* crush = nullptr;
        std::atomic<float>* sampleRateReduce = nullptr;
        std::atomic<float>* ringMod = nullptr;
        std::atomic<float>* ringFreq = nullptr;
        std::atomic<float>* tone = nullptr;
        std::atomic<float>* drive = nullptr;
        std::atomic<float>* feedback = nullptr;
        std::atomic<float>* delayTime = nullptr;
        std::atomic<float>* delayMix = nullptr;
        std::atomic<float>* diffusion = nullptr;
    };

    struct SpectralPointers
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* freeze = nullptr;
        std::atomic<float>* shift = nullptr;
        std::atomic<float>* blur = nullptr;
        std::atomic<float>* freqShift = nullptr;
    };

    void cacheParameterPointers();
    void updateLaneParameters();
    acna::DestroyParams readDestroyParams() const;

    GlobalPointers globals;
    BufferPointers bufferParams;
    ShaperPointers shaperParams;
    LanePointers laneParams[acna::FragmentEngine::maxLanes] {};
    DestroyPointers destroyParams;
    SpectralPointers spectralParams;

    std::array<std::atomic<float>*, acna::ModulationEngine::numSources * acna::ModulationEngine::numDestinations> modDepthPointers {};
    std::array<std::atomic<float>*, 2> lfoRatePointers {};
    std::array<std::atomic<float>*, 2> lfoDepthPointers {};
    std::array<std::atomic<float>*, 2> lfoShapePointers {};

    juce::AudioFormatManager formatManager;
    juce::AudioBuffer<float> dryBuffer, wetBuffer;
    juce::AudioBuffer<float> dryDelayRing, delayedDryBuffer;
    int dryDelayWrite = 0;
    int dryDelaySamples = 0;
    bool lastSpectralEnabled = false;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmoothed, outputSmoothed;

    std::array<std::atomic<float>, analysisSize> analysisRing {};
    std::atomic<int> analysisWrite { 0 };

    std::atomic<float> displayPhase { 0.0f };
    std::atomic<float> displayBpm { 120.0f };

    int notesHeld = 0;
    double preOffset = 0.0;

    juce::ValueTree slotA, slotB;
    bool activeSlotA = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DislocateAudioProcessor)
};
