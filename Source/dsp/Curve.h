#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <vector>

namespace acna
{

/** Per-segment interpolation used by a Curve. */
enum class CurveInterp : juce::uint8
{
    linear = 0,
    hold   = 1,
    smooth = 2
};

struct CurvePoint
{
    float x = 0.0f;
    float y = 0.0f;
};

/**
    A breakpoint envelope shared between the message thread (editing) and the
    audio thread (evaluation).

    Editing happens on a private Data block behind a spin lock. The audio thread
    keeps its own copy and only copies when the atomic version counter changes,
    using a try-lock so it can never be blocked by the GUI. The copy is fixed
    size, so no allocation ever happens on the audio thread.
*/
class Curve
{
public:
    static constexpr int maxPoints = 48;

    Curve();

    /** Resets to a flat two-point line at the given value. */
    void setDefaults (float value = 0.5f);

    // --- Message-thread editing -------------------------------------------------
    void setPoints (const std::vector<CurvePoint>& points);
    void addPoint (float x, float y);
    void removePoint (int index);
    void movePoint (int index, float x, float y);
    void clearTo (float value);
    void invert();
    void mirror();
    void randomise (int numPoints, juce::Random& random);
    void setInterp (int segmentIndex, CurveInterp mode);

    CurveInterp getInterp (int segmentIndex) const;
    int getNumPoints() const noexcept { return editData.n; }
    CurvePoint getPoint (int index) const noexcept;
    std::vector<CurvePoint> getPoints() const;

    // --- Audio-thread safe ------------------------------------------------------
    float evaluate (float phase01) noexcept;

    // --- Persistence ------------------------------------------------------------
    juce::ValueTree toValueTree (const juce::Identifier& type) const;
    void fromValueTree (const juce::ValueTree& tree);

private:
    struct Data
    {
        int n = 2;
        std::array<float, maxPoints> xs {};
        std::array<float, maxPoints> ys {};
        std::array<CurveInterp, maxPoints> modes {};

        void reset (float value) noexcept;
        float evaluate (float phase) const noexcept;
        void sanitise() noexcept;
    };

    Data editData;
    Data liveData;

    mutable juce::SpinLock lock;
    std::atomic<juce::uint32> version { 1 };
    juce::uint32 liveVersion = 1;

    void bump() noexcept { version.fetch_add (1, std::memory_order_release); }
    void syncLive() noexcept;
};

} // namespace acna
