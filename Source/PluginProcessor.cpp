#include "PluginProcessor.h"

#include "PluginEditor.h"

#include <cmath>

namespace
{
constexpr int controlChunkSize = 32;
}

DislocateAudioProcessor::DislocateAudioProcessor()
    : juce::AudioProcessor (BusesProperties()
                                .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "PARAMETERS", acna::params::createLayout())
{
    formatManager.registerBasicFormats();
    cacheParameterPointers();
}

void DislocateAudioProcessor::cacheParameterPointers()
{
    using namespace acna::params;

    globals.mix = state.getRawParameterValue (ids::mix);
    globals.output = state.getRawParameterValue (ids::output);
    globals.width = state.getRawParameterValue (ids::width);
    globals.chaos = state.getRawParameterValue (ids::chaos);
    globals.instability = state.getRawParameterValue (ids::instability);
    globals.damage = state.getRawParameterValue (ids::damage);

    bufferParams.freeze = state.getRawParameterValue (ids::bufferFreeze);
    bufferParams.length = state.getRawParameterValue (ids::bufferLength);
    bufferParams.mode = state.getRawParameterValue (ids::bufferMode);

    shaperParams.enabled = state.getRawParameterValue (ids::shaperEnabled);
    shaperParams.rate = state.getRawParameterValue (ids::shaperRate);
    shaperParams.position = state.getRawParameterValue (ids::shaperPosition);
    shaperParams.timeDepth = state.getRawParameterValue (ids::shaperTimeDepth);
    shaperParams.pitchDepth = state.getRawParameterValue (ids::shaperPitchDepth);
    shaperParams.volumeDepth = state.getRawParameterValue (ids::shaperVolumeDepth);
    shaperParams.panDepth = state.getRawParameterValue (ids::shaperPanDepth);
    shaperParams.grainDepth = state.getRawParameterValue (ids::shaperGrainDepth);

    for (int lane = 0; lane < acna::FragmentEngine::maxLanes; ++lane)
    {
        auto& p = laneParams[lane];
        p.position = state.getRawParameterValue (laneId (lane, "position"));
        p.size = state.getRawParameterValue (laneId (lane, "size"));
        p.density = state.getRawParameterValue (laneId (lane, "density"));
        p.rate = state.getRawParameterValue (laneId (lane, "rate"));
        p.pitch = state.getRawParameterValue (laneId (lane, "pitch"));
        p.fine = state.getRawParameterValue (laneId (lane, "fine"));
        p.direction = state.getRawParameterValue (laneId (lane, "direction"));
        p.scan = state.getRawParameterValue (laneId (lane, "scan"));
        p.pan = state.getRawParameterValue (laneId (lane, "pan"));
        p.wander = state.getRawParameterValue (laneId (lane, "wander"));
        p.filterType = state.getRawParameterValue (laneId (lane, "filterType"));
        p.filterFreq = state.getRawParameterValue (laneId (lane, "filterFreq"));
        p.grainSize = state.getRawParameterValue (laneId (lane, "grainSize"));
        p.jitter = state.getRawParameterValue (laneId (lane, "jitter"));
        p.spread = state.getRawParameterValue (laneId (lane, "spread"));
        p.volume = state.getRawParameterValue (laneId (lane, "volume"));
        p.mute = state.getRawParameterValue (laneId (lane, "mute"));
        p.solo = state.getRawParameterValue (laneId (lane, "solo"));
    }

    destroyParams.crush = state.getRawParameterValue (ids::crush);
    destroyParams.sampleRateReduce = state.getRawParameterValue (ids::sampleRateReduce);
    destroyParams.ringMod = state.getRawParameterValue (ids::ringMod);
    destroyParams.ringFreq = state.getRawParameterValue (ids::ringFreq);
    destroyParams.tone = state.getRawParameterValue (ids::tone);
    destroyParams.drive = state.getRawParameterValue (ids::drive);
    destroyParams.feedback = state.getRawParameterValue (ids::feedback);
    destroyParams.delayTime = state.getRawParameterValue (ids::delayTime);
    destroyParams.delayMix = state.getRawParameterValue (ids::delayMix);
    destroyParams.diffusion = state.getRawParameterValue (ids::diffusion);

    spectralParams.enabled = state.getRawParameterValue (ids::spectralEnabled);
    spectralParams.freeze = state.getRawParameterValue (ids::spectralFreeze);
    spectralParams.shift = state.getRawParameterValue (ids::spectralShift);
    spectralParams.blur = state.getRawParameterValue (ids::spectralBlur);
    spectralParams.freqShift = state.getRawParameterValue (ids::spectralFreqShift);

    lfoRatePointers[0] = state.getRawParameterValue (ids::lfo1Rate);
    lfoDepthPointers[0] = state.getRawParameterValue (ids::lfo1Depth);
    lfoShapePointers[0] = state.getRawParameterValue (ids::lfo1Shape);
    lfoRatePointers[1] = state.getRawParameterValue (ids::lfo2Rate);
    lfoDepthPointers[1] = state.getRawParameterValue (ids::lfo2Depth);
    lfoShapePointers[1] = state.getRawParameterValue (ids::lfo2Shape);

    for (int source = 0; source < acna::ModulationEngine::numSources; ++source)
        for (int destination = 0; destination < acna::ModulationEngine::numDestinations; ++destination)
            modDepthPointers[(size_t) (source * acna::ModulationEngine::numDestinations + destination)]
                = state.getRawParameterValue (modDepthId (source, destination));
}

void DislocateAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    bufferEngine.prepare (sampleRate);
    fragmentEngine.prepare (sampleRate, juce::jmax (64, samplesPerBlock));
    shaper.prepare (sampleRate);
    warpEngine.prepare (sampleRate);
    destroyEngine.prepare (sampleRate, samplesPerBlock);
    modulationEngine.prepare (sampleRate);
    spectralEngine.prepare (sampleRate);

    const int delayCapacity = juce::nextPowerOfTwo (spectralEngine.getLatencySamples()
                                                    + juce::jmax (64, samplesPerBlock) + 1);
    dryDelayRing.setSize (2, delayCapacity, false, true, false);
    delayedDryBuffer.setSize (2, juce::jmax (64, samplesPerBlock), false, true, false);

    dryDelayWrite = 0;
    dryDelaySamples = 0;
    lastSpectralEnabled = false;
    setLatencySamples (0);

    const int channels = juce::jmax (2, getTotalNumOutputChannels());
    dryBuffer.setSize (channels, juce::jmax (64, samplesPerBlock), false, true, false);
    wetBuffer.setSize (channels, juce::jmax (64, samplesPerBlock), false, true, false);

    mixSmoothed.reset (sampleRate, 0.02);
    outputSmoothed.reset (sampleRate, 0.02);

    if (globals.mix != nullptr)
        mixSmoothed.setCurrentAndTargetValue (globals.mix->load());

    if (globals.output != nullptr)
        outputSmoothed.setCurrentAndTargetValue (globals.output->load());

    analysisWrite.store (0, std::memory_order_release);

    preOffset = 0.0;

    for (auto& slot : analysisRing)
        slot.store (0.0f, std::memory_order_relaxed);

    notesHeld = 0;
}

void DislocateAudioProcessor::releaseResources()
{
    bufferEngine.reset();
    fragmentEngine.reset();
    destroyEngine.reset();
    modulationEngine.reset();
    spectralEngine.reset();
    dryDelayRing.clear();
    dryDelayWrite = 0;
}

bool DislocateAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DislocateAudioProcessor::updateLaneParameters()
{
    const float positionMod = modulationEngine.getDestination (acna::ModulationEngine::lanePosition) * 0.5f;
    const float densityMod = std::pow (2.0f, modulationEngine.getDestination (acna::ModulationEngine::grainDensity) * 2.0f);
    const float pitchMod = modulationEngine.getDestination (acna::ModulationEngine::pitch) * 12.0f;
    const float panMod = modulationEngine.getDestination (acna::ModulationEngine::pan);
    const float filterMod = std::pow (2.0f, modulationEngine.getDestination (acna::ModulationEngine::filter) * 3.0f);

    for (int lane = 0; lane < acna::FragmentEngine::maxLanes; ++lane)
    {
        const auto& p = laneParams[lane];
        acna::LaneParams params;

        if (p.position != nullptr)
        {
            params.position = juce::jlimit (0.0f, 1.0f, p.position->load() + positionMod);
            params.size = p.size->load();
            params.density = juce::jlimit (0.5f, 200.0f, p.density->load() * densityMod);
            params.rate = p.rate->load();
            params.pitch = juce::jlimit (-48.0f, 48.0f, p.pitch->load() + pitchMod);
            params.fine = p.fine->load();
            params.direction = (int) p.direction->load();
            params.scan = p.scan->load();
            params.pan = juce::jlimit (-1.0f, 1.0f, p.pan->load() + panMod);
            params.wander = p.wander->load();
            params.filterType = (int) p.filterType->load();
            params.filterFreq = juce::jlimit (20.0f, 18000.0f, p.filterFreq->load() * filterMod);
            params.grainSize = p.grainSize->load();
            params.jitter = p.jitter->load();
            params.spread = p.spread->load();
            params.volume = p.volume->load();
            params.mute = p.mute->load() > 0.5f;
            params.solo = p.solo->load() > 0.5f;
        }

        fragmentEngine.setLaneParams (lane, params);
    }
}

acna::DestroyParams DislocateAudioProcessor::readDestroyParams() const
{
    acna::DestroyParams p;

    if (destroyParams.crush != nullptr)
    {
        p.crush = destroyParams.crush->load();
        p.sampleRateReduce = destroyParams.sampleRateReduce->load();
        p.ringMod = destroyParams.ringMod->load();
        p.ringFreq = destroyParams.ringFreq->load();
        p.tone = destroyParams.tone->load();
        p.drive = destroyParams.drive->load();
        p.feedback = destroyParams.feedback->load();
        p.delayMs = destroyParams.delayTime->load();
        p.delayMix = destroyParams.delayMix->load();
        p.diffusion = destroyParams.diffusion->load();
        p.damage = globals.damage != nullptr ? globals.damage->load() : 0.0f;
    }

    return p;
}

void DislocateAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels == 0)
        return;

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);

    auto* inL = buffer.getReadPointer (0);
    auto* inR = numChannels > 1 ? buffer.getReadPointer (1) : inL;

    const int dryChannels = dryBuffer.getNumChannels();

    if (dryChannels < 2 || dryBuffer.getNumSamples() < numSamples)
    {
        dryBuffer.setSize (2, numSamples, false, true, false);
        wetBuffer.setSize (2, numSamples, false, true, false);
    }

    auto* dryL = dryBuffer.getWritePointer (0);
    auto* dryR = dryBuffer.getWritePointer (1);
    juce::FloatVectorOperations::copy (dryL, inL, numSamples);
    juce::FloatVectorOperations::copy (dryR, inR, numSamples);

    auto* wetL = wetBuffer.getWritePointer (0);
    auto* wetR = wetBuffer.getWritePointer (1);
    juce::FloatVectorOperations::clear (wetL, numSamples);
    juce::FloatVectorOperations::clear (wetR, numSamples);

    // --- Host transport ---------------------------------------------------------
    double bpm = 120.0;
    double ppq = 0.0;
    bool hasPpq = false;
    bool playing = false;

    if (auto* playHead = getPlayHead())
    {
        if (auto position = playHead->getPosition())
        {
            if (auto hostBpm = position->getBpm())
                bpm = *hostBpm;

            playing = position->getIsPlaying();

            if (auto hostPpq = position->getPpqPosition())
            {
                ppq = *hostPpq;
                hasPpq = true;
            }
        }
    }

    displayBpm.store ((float) bpm, std::memory_order_relaxed);

    // --- MIDI -------------------------------------------------------------------
    const auto mode = (acna::BufferMode) juce::jlimit (0, 4,
                                                        bufferParams.mode != nullptr
                                                            ? (int) bufferParams.mode->load()
                                                            : 0);

    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();

        if (message.isNoteOn())
        {
            ++notesHeld;

            if (mode == acna::BufferMode::oneShot)
                bufferEngine.triggerOneShot();
        }
        else if (message.isNoteOff())
        {
            notesHeld = juce::jmax (0, notesHeld - 1);
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            notesHeld = 0;
        }
    }

    const bool midiGate = notesHeld > 0;

    // --- Engine 05: SPECTRAL (STFT) ---------------------------------------------
    const bool spectralOn = spectralParams.enabled != nullptr
                            && spectralParams.enabled->load() > 0.5f;

    if (spectralOn != lastSpectralEnabled)
    {
        spectralEngine.reset();
        dryDelayRing.clear();
        dryDelayWrite = 0;
        dryDelaySamples = spectralOn ? spectralEngine.getLatencySamples() : 0;
        lastSpectralEnabled = spectralOn;
        setLatencySamples (dryDelaySamples);
    }

    // --- Engine 01: BUFFER ------------------------------------------------------
    const bool frozen = bufferParams.freeze != nullptr && bufferParams.freeze->load() > 0.5f;
    const float lengthSeconds = acna::params::bufferLengthFromChoice (
        bufferParams.length != nullptr ? (int) bufferParams.length->load() : 2);

    bufferEngine.process (buffer, frozen, mode, lengthSeconds, midiGate);

    // --- Macros -----------------------------------------------------------------
    const float chaos = globals.chaos != nullptr ? globals.chaos->load() : 0.0f;
    const float instability = globals.instability != nullptr ? globals.instability->load() : 0.0f;
    const float damageMacro = globals.damage != nullptr ? globals.damage->load() : 0.0f;

    // --- Modulation sources -> destinations -------------------------------------
    for (int i = 0; i < 2; ++i)
    {
        modulationEngine.setLfo (i,
                                 lfoRatePointers[(size_t) i] != nullptr ? lfoRatePointers[(size_t) i]->load() : 1.0f,
                                 lfoShapePointers[(size_t) i] != nullptr ? (int) lfoShapePointers[(size_t) i]->load() : 0,
                                 lfoDepthPointers[(size_t) i] != nullptr ? lfoDepthPointers[(size_t) i]->load() : 1.0f);
    }

    float modulationDepths[acna::ModulationEngine::numSources * acna::ModulationEngine::numDestinations] {};

    for (size_t i = 0; i < modDepthPointers.size(); ++i)
        modulationDepths[i] = modDepthPointers[i] != nullptr ? modDepthPointers[i]->load() : 0.0f;

    modulationEngine.setDepths (modulationDepths);

    float inputPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
        inputPeak = juce::jmax (inputPeak, std::abs (dryL[i]), std::abs (dryR[i]));

    modulationEngine.process (numSamples, inputPeak, chaos, damageMacro, instability);

    // --- Lane parameters --------------------------------------------------------
    updateLaneParameters();

    const bool shaperOn = shaperParams.enabled != nullptr && shaperParams.enabled->load() > 0.5f;
    const float timeDepth = shaperParams.timeDepth != nullptr ? shaperParams.timeDepth->load() : 1.0f;
    const float pitchDepth = shaperParams.pitchDepth != nullptr ? shaperParams.pitchDepth->load() : 1.0f;
    const float volumeDepth = shaperParams.volumeDepth != nullptr ? shaperParams.volumeDepth->load() : 1.0f;
    const float panDepth = shaperParams.panDepth != nullptr ? shaperParams.panDepth->load() : 1.0f;
    const float grainDepth = shaperParams.grainDepth != nullptr ? shaperParams.grainDepth->load() : 1.0f;

    // --- Engine 04: SHAPER timeline ---------------------------------------------
    shaper.setCycleBeats (acna::params::cycleBeatsFromChoice (
        shaperParams.rate != nullptr ? (int) shaperParams.rate->load() : 2));

    shaper.beginBlock (bpm, hasPpq, ppq, playing);

    // --- Engine 02 + 03: FRAGMENT and WARP --------------------------------------
    const int routing = shaperParams.position != nullptr
                            ? juce::jlimit (0, 3, (int) shaperParams.position->load())
                            : 3;

    std::array<acna::LaneControl, acna::FragmentEngine::maxLanes> laneControls;

    auto makeFrame = [&] (const acna::ShaperEngine::Values& v)
    {
        return warpEngine.compute (v, timeDepth, pitchDepth, grainDepth,
                                   instability, chaos, shaperOn);
    };

    auto volumeFor = [&] (const acna::ShaperEngine::Values& v)
    {
        return shaperOn ? 1.0f + (v.volume - 1.0f) * volumeDepth : 1.0f;
    };

    auto panFor = [&] (const acna::ShaperEngine::Values& v)
    {
        return shaperOn ? (v.pan - 0.5f) * 2.0f * panDepth : 0.0f;
    };

    const float timeMod = modulationEngine.getDestination (acna::ModulationEngine::time) * 0.45f;

    for (int offset = 0; offset < numSamples; offset += controlChunkSize)
    {
        const int chunk = juce::jmin (controlChunkSize, numSamples - offset);
        const float phase = shaper.phaseAt (offset);

        if (routing == 1)
        {
            // Per-fragment: every lane reads the same pattern at a different phase.
            for (int lane = 0; lane < acna::FragmentEngine::maxLanes; ++lane)
            {
                float lanePhase = phase + (float) lane * 0.125f;
                lanePhase -= std::floor (lanePhase);

                auto values = shaper.evaluate (lanePhase);
                values.time = juce::jlimit (0.0f, 1.0f, values.time + timeMod);

                laneControls[(size_t) lane] = { shaperOn ? makeFrame (values) : acna::WarpFrame {},
                                                volumeFor (values),
                                                panFor (values) };
            }
        }
        else
        {
            auto values = shaper.evaluate (phase);
            values.time = juce::jlimit (0.0f, 1.0f, values.time + timeMod);

            const auto frame = (routing == 2 || ! shaperOn) ? acna::WarpFrame {} : makeFrame (values);

            for (auto& control : laneControls)
                control = { frame, volumeFor (values), panFor (values) };

            if (routing == 0 && shaperOn)
            {
                // Pre-granular: TIME scrubs the source window before grains are spawned.
                juce::int64 regionEnd = 0, regionLength = 0;
                bufferEngine.getRegion (regionEnd, regionLength);

                if (regionLength > 16)
                {
                    preOffset += (double) frame.rate * (double) chunk / (double) regionLength;
                    preOffset -= std::floor (preOffset);
                }
            }
            else
            {
                preOffset = 0.0;
            }
        }

        fragmentEngine.processChunk (bufferEngine, laneControls,
                                     routing == 0 ? (float) preOffset : 0.0f,
                                     chaos, instability, chunk,
                                     wetL + offset, wetR + offset);
    }

    shaper.endBlock (numSamples);
    displayPhase.store (shaper.getDisplayPhase(), std::memory_order_relaxed);

    // --- Engine 05: SPECTRAL processing -----------------------------------------
    if (spectralOn)
    {
        acna::SpectralParams spectralSettings;
        spectralSettings.freeze = spectralParams.freeze != nullptr ? spectralParams.freeze->load() : 0.0f;
        spectralSettings.shiftBins = spectralParams.shift != nullptr ? spectralParams.shift->load() : 0.0f;
        spectralSettings.blur = spectralParams.blur != nullptr ? spectralParams.blur->load() : 0.0f;
        spectralSettings.freqShiftHz = spectralParams.freqShift != nullptr ? spectralParams.freqShift->load() : 0.0f;

        spectralEngine.process (wetL, wetR, numSamples, spectralSettings);
    }

    // --- Engine 06: DESTROY -----------------------------------------------------
    auto destroySettings = readDestroyParams();
    destroySettings.damage = juce::jlimit (0.0f, 1.0f,
                                           destroySettings.damage
                                               + modulationEngine.getDestination (acna::ModulationEngine::destroy));

    destroyEngine.process (wetL, wetR, numSamples, destroySettings);

    // --- Output -----------------------------------------------------------------
    const float width = globals.width != nullptr ? globals.width->load() : 1.0f;

    if (globals.mix != nullptr)
    {
        const float mixTarget = globals.mix->load()
                                + modulationEngine.getDestination (acna::ModulationEngine::grainMix) * 0.5f;

        mixSmoothed.setTargetValue (juce::jlimit (0.0f, 1.0f, mixTarget));
    }

    if (globals.output != nullptr)
        outputSmoothed.setTargetValue (globals.output->load());

    auto* outL = buffer.getWritePointer (0);
    auto* outR = numChannels > 1 ? buffer.getWritePointer (1) : outL;

    const float* mixDryL = dryL;
    const float* mixDryR = dryR;

    if (spectralOn && dryDelaySamples > 0 && dryDelayRing.getNumSamples() >= dryDelaySamples)
    {
        if (delayedDryBuffer.getNumSamples() < numSamples)
            delayedDryBuffer.setSize (2, numSamples, false, true, false);

        auto* ringL = dryDelayRing.getWritePointer (0);
        auto* ringR = dryDelayRing.getWritePointer (1);
        auto* delayedL = delayedDryBuffer.getWritePointer (0);
        auto* delayedR = delayedDryBuffer.getWritePointer (1);
        const int capacity = dryDelayRing.getNumSamples();

        for (int i = 0; i < numSamples; ++i)
        {
            ringL[dryDelayWrite] = dryL[i];
            ringR[dryDelayWrite] = dryR[i];

            int readIndex = dryDelayWrite - dryDelaySamples;

            if (readIndex < 0)
                readIndex += capacity;

            delayedL[i] = ringL[readIndex];
            delayedR[i] = ringR[readIndex];

            dryDelayWrite = (dryDelayWrite + 1) % capacity;
        }

        mixDryL = delayedL;
        mixDryR = delayedR;
    }

    for (int i = 0; i < numSamples; ++i)
    {
        const float mix = mixSmoothed.getNextValue();
        const float gain = juce::Decibels::decibelsToGain (outputSmoothed.getNextValue());

        const float mid = 0.5f * (wetL[i] + wetR[i]);
        const float side = 0.5f * (wetL[i] - wetR[i]) * width;

        const float wetOutL = mid + side;
        const float wetOutR = mid - side;

        outL[i] = (mixDryL[i] * (1.0f - mix) + wetOutL * mix) * gain;
        outR[i] = (mixDryR[i] * (1.0f - mix) + wetOutR * mix) * gain;
    }

    // --- Analysis tap -----------------------------------------------------------
    int writeIndex = analysisWrite.load (std::memory_order_relaxed);

    for (int i = 0; i < numSamples; ++i)
    {
        const float mono = 0.5f * (outL[i] + outR[i]);
        analysisRing[(size_t) ((writeIndex + i) & (analysisSize - 1))].store (mono, std::memory_order_relaxed);
    }

    analysisWrite.store (writeIndex + numSamples, std::memory_order_release);
}

void DislocateAudioProcessor::copyAnalysis (float* destination, int numSamples) const noexcept
{
    const int writeIndex = analysisWrite.load (std::memory_order_acquire);

    for (int i = 0; i < numSamples; ++i)
    {
        const int index = (writeIndex - numSamples + i) & (analysisSize - 1);
        destination[i] = analysisRing[(size_t) index].load (std::memory_order_relaxed);
    }
}

void DislocateAudioProcessor::importAudioFile (const juce::File& file)
{
    bufferEngine.loadAudioFile (file, formatManager);
}

juce::AudioProcessorEditor* DislocateAudioProcessor::createEditor()
{
    return new DislocateAudioProcessorEditor (*this);
}

juce::ValueTree DislocateAudioProcessor::captureState()
{
    auto tree = state.copyState();

    juce::ValueTree shaperNode ("SHAPER");

    for (int lane = 0; lane < acna::ShaperEngine::getNumLanes(); ++lane)
        shaperNode.appendChild (shaper.getCurve (lane).toValueTree (
                                    juce::Identifier ("LANE" + juce::String (lane))),
                                nullptr);

    tree.appendChild (shaperNode, nullptr);
    tree.appendChild (patternBank.toValueTree(), nullptr);

    return tree;
}

void DislocateAudioProcessor::restoreState (const juce::ValueTree& tree)
{
    if (! tree.isValid())
        return;

    state.replaceState (tree);

    if (auto shaperNode = tree.getChildWithName ("SHAPER"); shaperNode.isValid())
    {
        for (int lane = 0; lane < acna::ShaperEngine::getNumLanes(); ++lane)
        {
            const auto laneNode = shaperNode.getChildWithName ("LANE" + juce::String (lane));

            if (laneNode.isValid())
                shaper.getCurve (lane).fromValueTree (laneNode);
        }
    }

    patternBank.fromValueTree (tree.getChildWithName ("PATTERNS"));

    sendChangeMessage();
}

void DislocateAudioProcessor::applyPreset (const acna::presets::Preset& preset)
{
    for (auto* parameter : getParameters())
        if (parameter != nullptr)
            parameter->setValueNotifyingHost (parameter->getDefaultValue());

    for (const auto& entry : preset.parameters)
    {
        if (auto* parameter = state.getParameter (entry.first))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (entry.second));
    }

    if (preset.hasCurves)
    {
        for (int lane = 0; lane < acna::ShaperEngine::getNumLanes(); ++lane)
        {
            const auto& points = preset.curves[(size_t) lane];

            if (points.empty())
                shaper.getCurve (lane).setDefaults (lane == acna::ShaperEngine::volume ? 1.0f : 0.5f);
            else
                shaper.getCurve (lane).setPoints (points);
        }
    }

    sendChangeMessage();
}

void DislocateAudioProcessor::toggleAB()
{
    const auto current = captureState();

    if (activeSlotA)
    {
        slotA = current;

        if (! slotB.isValid())
            slotB = current;

        activeSlotA = false;
        restoreState (slotB);
    }
    else
    {
        slotB = current;

        if (! slotA.isValid())
            slotA = current;

        activeSlotA = true;
        restoreState (slotA);
    }

    sendChangeMessage();
}

void DislocateAudioProcessor::copyAB()
{
    const auto current = captureState();

    if (activeSlotA)
        slotB = current;
    else
        slotA = current;

    sendChangeMessage();
}

void DislocateAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = captureState();

    juce::ValueTree ab ("AB");
    ab.setProperty ("active", activeSlotA ? 1 : 0, nullptr);

    if (slotA.isValid())
    {
        auto copy = slotA.createCopy();
        copy.setProperty ("slot", "A", nullptr);
        ab.appendChild (copy, nullptr);
    }

    if (slotB.isValid())
    {
        auto copy = slotB.createCopy();
        copy.setProperty ("slot", "B", nullptr);
        ab.appendChild (copy, nullptr);
    }

    tree.appendChild (ab, nullptr);

    destData.reset();

    juce::MemoryOutputStream stream (destData, false);
    tree.writeToStream (stream);
}

void DislocateAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto tree = juce::ValueTree::readFromData (data, (size_t) sizeInBytes);

    if (! tree.isValid())
        return;

    restoreState (tree);

    if (auto ab = tree.getChildWithName ("AB"); ab.isValid())
    {
        activeSlotA = (int) ab.getProperty ("active", 1) != 0;
        slotA = ab.getChildWithProperty ("slot", "A");
        slotB = ab.getChildWithProperty ("slot", "B");
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DislocateAudioProcessor();
}
