#include "Curve.h"

#include <algorithm>
#include <cmath>

namespace acna
{

//==============================================================================
void Curve::Data::reset (float value) noexcept
{
    n = 2;
    xs[0] = 0.0f;
    xs[1] = 1.0f;
    ys[0] = value;
    ys[1] = value;
    modes[0] = CurveInterp::linear;
    modes[1] = CurveInterp::linear;
}

void Curve::Data::sanitise() noexcept
{
    n = juce::jlimit (2, maxPoints, n);
    xs[0] = 0.0f;
    xs[n - 1] = 1.0f;

    for (int i = 0; i < n; ++i)
    {
        ys[i] = juce::jlimit (0.0f, 1.0f, ys[i]);
        modes[i] = static_cast<CurveInterp> (juce::jlimit (0, 2, (int) modes[i]));
    }

    for (int i = 1; i < n; ++i)
        if (xs[i] <= xs[i - 1])
            xs[i] = juce::jmin (1.0f, xs[i - 1] + 0.001f);
}

float Curve::Data::evaluate (float phase) const noexcept
{
    if (n <= 0)
        return 0.0f;

    if (n == 1 || phase <= xs[0])
        return ys[0];

    if (phase >= xs[n - 1])
        return ys[n - 1];

    int i = 0;
    while (i < n - 2 && phase > xs[i + 1])
        ++i;

    const float x0 = xs[i];
    const float x1 = xs[i + 1];
    float t = (x1 > x0) ? (phase - x0) / (x1 - x0) : 1.0f;

    switch (modes[i])
    {
        case CurveInterp::hold:   t = 0.0f; break;
        case CurveInterp::smooth: t = t * t * (3.0f - 2.0f * t); break;
        case CurveInterp::linear:
        default: break;
    }

    return ys[i] + (ys[i + 1] - ys[i]) * t;
}

//==============================================================================
Curve::Curve()
{
    editData.reset (0.5f);
    liveData = editData;
}

void Curve::setDefaults (float value)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    editData.reset (juce::jlimit (0.0f, 1.0f, value));
    bump();
}

void Curve::setPoints (const std::vector<CurvePoint>& points)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    Data d;
    d.reset (0.5f);
    d.n = 0;

    for (const auto& p : points)
    {
        if (d.n >= maxPoints)
            break;

        d.xs[d.n] = juce::jlimit (0.0f, 1.0f, p.x);
        d.ys[d.n] = juce::jlimit (0.0f, 1.0f, p.y);
        d.modes[d.n] = CurveInterp::linear;
        ++d.n;
    }

    if (d.n == 0)
    {
        d.reset (0.5f);
    }
    else if (d.n == 1)
    {
        d.xs[1] = 1.0f;
        d.ys[1] = d.ys[0];
        d.n = 2;
    }

    // insertion sort by x
    for (int i = 1; i < d.n; ++i)
    {
        for (int j = i; j > 0 && d.xs[j] < d.xs[j - 1]; --j)
        {
            std::swap (d.xs[j], d.xs[j - 1]);
            std::swap (d.ys[j], d.ys[j - 1]);
        }
    }

    d.sanitise();
    editData = d;
    bump();
}

void Curve::addPoint (float x, float y)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (editData.n >= maxPoints)
        return;

    x = juce::jlimit (0.001f, 0.999f, x);
    y = juce::jlimit (0.0f, 1.0f, y);

    int idx = 0;
    while (idx < editData.n && editData.xs[idx] < x)
        ++idx;

    for (int i = editData.n; i > idx; --i)
    {
        editData.xs[i] = editData.xs[i - 1];
        editData.ys[i] = editData.ys[i - 1];
        editData.modes[i] = editData.modes[i - 1];
    }

    editData.xs[idx] = x;
    editData.ys[idx] = y;
    editData.modes[idx] = idx > 0 ? editData.modes[idx - 1] : CurveInterp::linear;
    ++editData.n;

    bump();
}

void Curve::removePoint (int index)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (editData.n <= 2 || index <= 0 || index >= editData.n - 1)
        return;

    for (int i = index; i < editData.n - 1; ++i)
    {
        editData.xs[i] = editData.xs[i + 1];
        editData.ys[i] = editData.ys[i + 1];
        editData.modes[i] = editData.modes[i + 1];
    }

    --editData.n;
    bump();
}

void Curve::movePoint (int index, float x, float y)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (index < 0 || index >= editData.n)
        return;

    const float lo = index > 0 ? editData.xs[index - 1] + 0.002f : 0.0f;
    const float hi = index < editData.n - 1 ? editData.xs[index + 1] - 0.002f : 1.0f;

    editData.xs[index] = juce::jlimit (lo, hi, x);
    editData.ys[index] = juce::jlimit (0.0f, 1.0f, y);
    bump();
}

void Curve::clearTo (float value)
{
    setDefaults (value);
}

void Curve::invert()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (int i = 0; i < editData.n; ++i)
        editData.ys[i] = 1.0f - editData.ys[i];
    bump();
}

void Curve::mirror()
{
    const juce::SpinLock::ScopedLockType sl (lock);

    Data d;
    d.reset (0.5f);
    d.n = editData.n;

    for (int i = 0; i < editData.n; ++i)
    {
        const int src = editData.n - 1 - i;
        d.xs[i] = 1.0f - editData.xs[src];
        d.ys[i] = editData.ys[src];
        d.modes[i] = editData.modes[juce::jmin (src, editData.n - 1)];
    }

    d.sanitise();
    editData = d;
    bump();
}

void Curve::randomise (int numPoints, juce::Random& random)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    numPoints = juce::jlimit (2, maxPoints, numPoints);
    Data d;
    d.reset (0.5f);
    d.n = numPoints;

    for (int i = 0; i < numPoints; ++i)
    {
        const float pos = (float) i / (float) (numPoints - 1);
        d.xs[i] = pos;
        d.ys[i] = i == 0 || i == numPoints - 1
                      ? random.nextFloat()
                      : juce::jlimit (0.0f, 1.0f, random.nextFloat());
        d.modes[i] = random.nextFloat() > 0.7f ? CurveInterp::hold : CurveInterp::linear;
    }

    d.sanitise();
    editData = d;
    bump();
}

void Curve::setInterp (int segmentIndex, CurveInterp mode)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (segmentIndex < 0 || segmentIndex >= editData.n - 1)
        return;

    editData.modes[segmentIndex] = mode;
    bump();
}

CurveInterp Curve::getInterp (int segmentIndex) const
{
    if (segmentIndex < 0 || segmentIndex >= editData.n - 1)
        return CurveInterp::linear;

    return editData.modes[segmentIndex];
}

CurvePoint Curve::getPoint (int index) const noexcept
{
    if (index < 0 || index >= editData.n)
        return {};

    return { editData.xs[index], editData.ys[index] };
}

std::vector<CurvePoint> Curve::getPoints() const
{
    std::vector<CurvePoint> result;
    result.reserve ((size_t) editData.n);

    for (int i = 0; i < editData.n; ++i)
        result.push_back ({ editData.xs[i], editData.ys[i] });

    return result;
}

void Curve::syncLive() noexcept
{
    const juce::SpinLock::ScopedTryLockType sl (lock);

    if (! sl.isLocked())
        return;

    const auto v = version.load (std::memory_order_acquire);
    liveData = editData;
    liveVersion = v;
}

float Curve::evaluate (float phase01) noexcept
{
    if (liveVersion != version.load (std::memory_order_acquire))
        syncLive();

    return liveData.evaluate (juce::jlimit (0.0f, 1.0f, phase01));
}

//==============================================================================
juce::ValueTree Curve::toValueTree (const juce::Identifier& type) const
{
    const juce::SpinLock::ScopedLockType sl (lock);

    juce::ValueTree tree (type);

    for (int i = 0; i < editData.n; ++i)
    {
        juce::ValueTree pt ("PT");
        pt.setProperty ("x", editData.xs[i], nullptr);
        pt.setProperty ("y", editData.ys[i], nullptr);
        pt.setProperty ("m", (int) editData.modes[i], nullptr);
        tree.appendChild (pt, nullptr);
    }

    return tree;
}

void Curve::fromValueTree (const juce::ValueTree& tree)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    Data d;
    d.reset (0.5f);
    d.n = 0;

    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        const auto pt = tree.getChild (i);

        if (! pt.hasType ("PT") || d.n >= maxPoints)
            continue;

        d.xs[d.n] = (float) (double) pt.getProperty ("x", 0.0);
        d.ys[d.n] = (float) (double) pt.getProperty ("y", 0.5);
        d.modes[d.n] = (CurveInterp) juce::jlimit (0, 2, (int) pt.getProperty ("m", 0));
        ++d.n;
    }

    if (d.n < 2)
        d.reset (0.5f);

    d.sanitise();
    editData = d;
    bump();
}

} // namespace acna
