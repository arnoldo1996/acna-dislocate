#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

#include "dsp/BufferEngine.h"
#include "dsp/Curve.h"
#include "dsp/DestroyEngine.h"
#include "dsp/FragmentEngine.h"
#include "dsp/ModulationEngine.h"
#include "dsp/PatternBank.h"
#include "dsp/ShaperEngine.h"
#include "dsp/SpectralEngine.h"
#include "dsp/WarpEngine.h"

namespace
{
int failures = 0;

void check (bool condition, const char* message)
{
    std::printf ("%s  %s\n", condition ? "[ ok ]" : "[FAIL]", message);

    if (! condition)
        ++failures;
}

void testCurve()
{
    acna::Curve curve;
    curve.setDefaults (0.5f);

    check (std::abs (curve.evaluate (0.0f) - 0.5f) < 1.0e-5f, "curve default is flat");
    check (std::abs (curve.evaluate (0.75f) - 0.5f) < 1.0e-5f, "curve evaluates across phase");

    curve.addPoint (0.5f, 1.0f);
    check (curve.getNumPoints() == 3, "curve point added");
    check (curve.evaluate (0.5f) > 0.9f, "curve hits new point");

    curve.invert();
    check (curve.evaluate (0.5f) < 0.1f, "curve invert");

    curve.mirror();
    check (curve.getNumPoints() == 3, "curve mirror keeps points");

    juce::Random random (1234);
    curve.randomise (6, random);
    check (curve.getNumPoints() == 6, "curve randomise");

    auto tree = curve.toValueTree ("TEST");
    acna::Curve restored;
    restored.fromValueTree (tree);
    check (restored.getNumPoints() == 6, "curve round-trips through ValueTree");

    // Audio thread reads must stay finite while edits happen on the "GUI" thread.
    for (int i = 0; i < 2000; ++i)
    {
        curve.movePoint (1, 0.1f + 0.8f * (float) (i % 100) / 100.0f, (float) (i % 7) / 6.0f);
        const float value = curve.evaluate ((float) (i % 100) / 99.0f);

        if (! std::isfinite (value))
        {
            check (false, "curve evaluation stays finite during edits");
            return;
        }
    }

    check (true, "curve evaluation stays finite during edits");
}

void testBufferAndGranular()
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;

    acna::BufferEngine buffer;
    buffer.prepare (sampleRate);
    buffer.requestClear();

    juce::AudioBuffer<float> input (2, blockSize);
    double phase = 0.0;

    // 2 seconds of 220 Hz tone into the rolling buffer.
    for (int block = 0; block < 188; ++block)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const auto sample = (float) (0.5 * std::sin (phase));
            phase += juce::MathConstants<double>::twoPi * 220.0 / sampleRate;
            input.setSample (0, i, sample);
            input.setSample (1, i, sample);
        }

        buffer.process (input, false, acna::BufferMode::rolling, 4.0f, true);
    }

    juce::int64 end = 0, length = 0;
    buffer.getRegion (end, length);

    check (length > (juce::int64) (sampleRate * 1.5), "rolling buffer captured audio");

    // Freeze must hold a stable region.
    buffer.process (input, true, acna::BufferMode::rolling, 4.0f, true);
    buffer.getRegion (end, length);
    const auto frozenLength = length;

    for (int i = 0; i < 5; ++i)
        buffer.process (input, true, acna::BufferMode::rolling, 4.0f, true);

    buffer.getRegion (end, length);
    check (length == frozenLength && frozenLength > 0, "freeze holds the region");

    // Back to rolling.
    buffer.process (input, false, acna::BufferMode::rolling, 4.0f, true);

    acna::FragmentEngine fragment;
    fragment.prepare (sampleRate, blockSize);

    acna::LaneParams lane;
    lane.volume = 0.8f;
    lane.position = 0.2f;
    lane.size = 0.35f;
    lane.density = 30.0f;
    lane.rate = 0.2f;
    lane.grainSize = 80.0f;
    lane.spread = 0.3f;
    lane.pan = 0.0f;
    fragment.setLaneParams (0, lane);

    acna::ShaperEngine shaper;
    shaper.prepare (sampleRate);
    shaper.setCycleBeats (1.0);

    acna::WarpEngine warp;
    warp.prepare (sampleRate);

    acna::DestroyEngine destroy;
    destroy.prepare (sampleRate, blockSize);

    std::vector<float> outL (blockSize, 0.0f), outR (blockSize, 0.0f);
    double energy = 0.0;
    bool finite = true;

    for (int block = 0; block < 120; ++block)
    {
        std::fill (outL.begin(), outL.end(), 0.0f);
        std::fill (outR.begin(), outR.end(), 0.0f);

        shaper.beginBlock (120.0, false, 0.0, false);

        for (int offset = 0; offset < blockSize; offset += 32)
        {
            const int chunk = juce::jmin (32, blockSize - offset);
            const auto values = shaper.evaluate (shaper.phaseAt (offset));
            const auto frame = warp.compute (values, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, true);

            std::array<acna::LaneControl, acna::FragmentEngine::maxLanes> controls;

            for (auto& control : controls)
                control = { frame, 1.0f, 0.0f };

            fragment.processChunk (buffer, controls, 0.0f, 0.0f, 0.0f,
                                   chunk, outL.data() + offset, outR.data() + offset);
        }

        shaper.endBlock (blockSize);

        acna::DestroyParams destroyParams;
        destroyParams.crush = 0.35f;
        destroyParams.sampleRateReduce = 0.3f;
        destroyParams.damage = 0.5f;
        destroyParams.delayMix = 0.25f;
        destroyParams.feedback = 0.3f;
        destroyParams.diffusion = 0.3f;
        destroy.process (outL.data(), outR.data(), blockSize, destroyParams);

        for (int i = 0; i < blockSize; ++i)
        {
            if (! std::isfinite (outL[(size_t) i]) || ! std::isfinite (outR[(size_t) i]))
                finite = false;

            energy += std::abs (outL[(size_t) i]) + std::abs (outR[(size_t) i]);
        }
    }

    check (finite, "granular + destroy output stays finite");
    check (energy > 1.0, "granular engine produces audible output");
}

void testOneShotAndImportState()
{
    constexpr double sampleRate = 44100.0;
    constexpr int blockSize = 256;

    acna::BufferEngine buffer;
    buffer.prepare (sampleRate);

    juce::AudioBuffer<float> input (2, blockSize);
    input.clear();

    buffer.triggerOneShot();

    for (int block = 0; block < 150; ++block)
    {
        for (int i = 0; i < blockSize; ++i)
        {
            const float sample = 0.25f * std::sin ((float) (block * blockSize + i) * 0.01f);
            input.setSample (0, i, sample);
            input.setSample (1, i, sample);
        }

        buffer.process (input, false, acna::BufferMode::oneShot, 0.5f, true);
    }

    juce::int64 end = 0, length = 0;
    buffer.getRegion (end, length);

    check (length > 0, "one-shot capture produced a region");
    check (buffer.isHolding(), "one-shot holds after capture");
}

void testModulation()
{
    acna::ModulationEngine modulation;
    modulation.prepare (48000.0);

    modulation.setLfo (0, 2.0f, 0, 1.0f);   // sine
    modulation.setLfo (1, 0.5f, 1, 0.5f);   // triangle

    float depths[acna::ModulationEngine::numSources * acna::ModulationEngine::numDestinations] {};
    depths[(size_t) (acna::ModulationEngine::lfo1 * acna::ModulationEngine::numDestinations
                     + acna::ModulationEngine::lanePosition)] = 0.8f;
    depths[(size_t) (acna::ModulationEngine::randomSource * acna::ModulationEngine::numDestinations
                     + acna::ModulationEngine::destroy)] = -0.5f;
    depths[(size_t) (acna::ModulationEngine::envelope * acna::ModulationEngine::numDestinations
                     + acna::ModulationEngine::filter)] = 0.4f;

    modulation.setDepths (depths);

    float previousLfo = 0.0f;
    bool changed = false;

    for (int i = 0; i < 100; ++i)
    {
        modulation.process (512, 0.6f, 0.3f, 0.2f, 0.1f);

        const float lfoValue = modulation.getSource (acna::ModulationEngine::lfo1);

        if (i > 0 && std::abs (lfoValue - previousLfo) > 0.001f)
            changed = true;

        previousLfo = lfoValue;
    }

    const auto positionValue = modulation.getDestination (acna::ModulationEngine::lanePosition);
    const auto filterValue = modulation.getDestination (acna::ModulationEngine::filter);

    check (changed, "LFO source moves over time");
    check (std::isfinite (positionValue) && std::abs (positionValue) <= 1.0f, "lane position modulation is bounded");
    check (std::abs (filterValue) > 0.0001f, "envelope reaches the filter destination");
    check (std::abs (modulation.getDestination (acna::ModulationEngine::destroy)) > 0.0001f,
           "random reaches the destroy destination");
}

float goertzel (const float* data, int numSamples, double sampleRate, double frequency)
{
    const double omega = juce::MathConstants<double>::twoPi * frequency / sampleRate;
    const double coefficient = 2.0 * std::cos (omega);
    double s1 = 0.0, s2 = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        const double s0 = (double) data[i] + coefficient * s1 - s2;
        s2 = s1;
        s1 = s0;
    }

    const double power = s1 * s1 + s2 * s2 - coefficient * s1 * s2;
    return (float) (std::sqrt (juce::jmax (0.0, power)) / (double) juce::jmax (1, numSamples));
}

void renderSpectral (acna::SpectralEngine& engine, const acna::SpectralParams& params,
                     const std::vector<float>& input, std::vector<float>& output,
                     double sampleRate)
{
    const int blockSize = 256;
    const int total = (int) input.size();
    output.assign ((size_t) total, 0.0f);

    juce::ignoreUnused (sampleRate);

    for (int offset = 0; offset < total; offset += blockSize)
    {
        const int numSamples = juce::jmin (blockSize, total - offset);

        std::copy (input.begin() + offset, input.begin() + offset + numSamples,
                   output.begin() + offset);

        engine.process (output.data() + offset, output.data() + offset, numSamples, params);
    }
}

void testImportAndScope()
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("dislocate_import_test.wav");
    file.deleteFile();

    {
        juce::WavAudioFormat format;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            format.createWriterFor (new juce::FileOutputStream (file),
                                    48000.0, 2, 24, {}, 0));

        if (writer != nullptr)
        {
            juce::AudioBuffer<float> audio (2, 48000);

            for (int i = 0; i < 48000; ++i)
            {
                const float value = 0.5f * std::sin (juce::MathConstants<float>::twoPi * 220.0f
                                                     * (float) i / 48000.0f);
                audio.setSample (0, i, value);
                audio.setSample (1, i, value);
            }

            writer->writeFromAudioSampleBuffer (audio, 0, 48000);
        }
    }

    check (file.existsAsFile(), "test WAV written");

    acna::BufferEngine buffer;
    buffer.prepare (44100.0);
    buffer.requestClear();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    check (buffer.loadAudioFile (file, formats), "import loads the WAV");

    juce::AudioBuffer<float> block (2, 256);
    block.clear();

    for (int i = 0; i < 80; ++i)
        buffer.process (block, false, acna::BufferMode::rolling, 4.0f, true);

    juce::int64 end = 0, length = 0;
    buffer.getRegion (end, length);

    check (length > 30000, "import sets the playback region");

    float samplePeak = 0.0f;

    for (juce::int64 i = 0; i < length; ++i)
        samplePeak = juce::jmax (samplePeak, std::abs (buffer.readSample (0, (double) (end - length + i))));

    check (samplePeak > 0.1f, "import retains audio in the ring");

    std::array<float, acna::BufferEngine::scopeBins> mn {}, mx {};
    buffer.copyScope (mn.data(), mx.data(), acna::BufferEngine::scopeBins);

    float scopePeak = 0.0f;

    for (size_t i = 0; i < mn.size(); ++i)
        scopePeak = juce::jmax (scopePeak, std::abs (mn[i]), std::abs (mx[i]));

    check (scopePeak > 0.1f, "scope publishes imported audio");

    file.deleteFile();
}

void testSpectral(){
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 256;

    acna::SpectralEngine engine;
    engine.prepare (sampleRate);

    // --- Bypass reconstruction and latency ---------------------------------
    {
        engine.reset();

        acna::SpectralParams params;
        const int total = 8192;

        std::vector<float> input ((size_t) total, 0.0f);
        std::vector<float> output ((size_t) total, 0.0f);

        input[0] = 1.0f;

        for (int offset = 0; offset < total; offset += blockSize)
        {
            const int numSamples = juce::jmin (blockSize, total - offset);
            std::copy (input.begin() + offset, input.begin() + offset + numSamples,
                       output.begin() + offset);
            engine.process (output.data() + offset, output.data() + offset, numSamples, params);
        }

        int peakIndex = 0;
        float peakValue = 0.0f;

        for (int i = 0; i < total; ++i)
        {
            if (std::abs (output[(size_t) i]) > peakValue)
            {
                peakValue = std::abs (output[(size_t) i]);
                peakIndex = i;
            }
        }

        check (std::abs (peakIndex - engine.getLatencySamples()) <= 2,
               "spectral latency matches the reported value");
        check (peakValue > 0.5f && peakValue < 1.5f,
               "spectral bypass reconstructs the impulse amplitude");
    }

    // --- Freeze tail --------------------------------------------------------
    {
        engine.reset();

        const int toneSamples = 24000;   // 0.5 s of 440 Hz
        const int silentSamples = 36000; // 0.75 s of silence
        const int total = toneSamples + silentSamples;

        std::vector<float> input ((size_t) total, 0.0f);

        for (int i = 0; i < toneSamples; ++i)
            input[(size_t) i] = 0.4f * std::sin (juce::MathConstants<float>::twoPi * 440.0f
                                                 * (float) i / (float) sampleRate);

        acna::SpectralParams params;
        params.freeze = 1.0f;

        std::vector<float> output;
        renderSpectral (engine, params, input, output, sampleRate);

        double energy = 0.0;
        const int window = 9600; // 0.2 s

        for (int i = total - window; i < total; ++i)
            energy += std::abs (output[(size_t) i]);

        check (energy / (double) window > 0.01,
               "spectral freeze keeps the tone alive after the input stops");
    }

    // --- Frequency shift ----------------------------------------------------
    {
        engine.reset();

        const int total = 48000;
        std::vector<float> input ((size_t) total, 0.0f);

        for (int i = 0; i < total; ++i)
            input[(size_t) i] = 0.4f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f
                                                 * (float) i / (float) sampleRate);

        acna::SpectralParams params;
        params.freqShiftHz = 250.0f;

        std::vector<float> output;
        renderSpectral (engine, params, input, output, sampleRate);

        const int analysisStart = total / 2;
        const int analysisLength = total / 2;

        const float atOriginal = goertzel (output.data() + analysisStart, analysisLength, sampleRate, 1000.0);
        const float atShifted = goertzel (output.data() + analysisStart, analysisLength, sampleRate, 1250.0);

        check (atShifted > 0.05f && atShifted > atOriginal * 2.0f,
               "frequency shifter moves 1 kHz up to 1.25 kHz");
    }

    // --- Spectral bin shift -------------------------------------------------
    {
        engine.reset();

        const int total = 48000;
        std::vector<float> input ((size_t) total, 0.0f);

        for (int i = 0; i < total; ++i)
            input[(size_t) i] = 0.4f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f
                                                 * (float) i / (float) sampleRate);

        acna::SpectralParams params;
        params.shiftBins = 4.0f;

        std::vector<float> output;
        renderSpectral (engine, params, input, output, sampleRate);

        const int analysisStart = total / 2;
        const int analysisLength = total / 2;
        const double shiftedFrequency = 1000.0 + 4.0 * sampleRate / (double) acna::SpectralEngine::fftSize;

        const float atOriginal = goertzel (output.data() + analysisStart, analysisLength, sampleRate, 1000.0);
        const float atShifted = goertzel (output.data() + analysisStart, analysisLength, sampleRate, shiftedFrequency);

        check (atShifted > 0.03f && atShifted > atOriginal,
               "spectral bin shift moves the partial upwards");
    }
}

void testPatternBank()
{
    acna::ShaperEngine shaper;
    shaper.prepare (48000.0);

    shaper.getCurve (acna::ShaperEngine::time).setDefaults (0.2f);
    shaper.getCurve (acna::ShaperEngine::volume).setDefaults (0.9f);

    acna::PatternBank bank;
    bank.store (3, shaper);

    check (bank.isStored (3), "pattern slot stores");
    check (! bank.isStored (2), "empty pattern slot is reported empty");

    const auto tree = bank.toValueTree();

    shaper.getCurve (acna::ShaperEngine::time).setDefaults (0.8f);

    acna::PatternBank restored;
    restored.fromValueTree (tree);
    restored.recall (3, shaper);

    check (std::abs (shaper.getCurve (acna::ShaperEngine::time).evaluate (0.5f) - 0.2f) < 0.01f,
           "pattern recall restores the curve");
}

} // namespace

int main()
{
    std::printf ("DISLOCATE DSP smoke test\n");
    std::printf ("========================\n");

    testCurve();
    testBufferAndGranular();
    testOneShotAndImportState();
    testModulation();
    testPatternBank();
    testSpectral();
    testImportAndScope();

    std::printf ("========================\n");
    std::printf ("%s (%d failure%s)\n", failures == 0 ? "PASS" : "FAIL",
                 failures, failures == 1 ? "" : "s");

    return failures == 0 ? 0 : 1;
}
