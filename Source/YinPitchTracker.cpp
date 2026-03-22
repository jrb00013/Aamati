#include "YinPitchTracker.h"
#include <algorithm>
#include <cmath>
#include <numeric>

void YinPitchTracker::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    maxN = juce::jmax(256, maxBlock * 2);
    yinBuffer.assign(static_cast<size_t>(maxN), 0.0f);
    windowed.assign(static_cast<size_t>(maxN), 0.0f);
}

float YinPitchTracker::parabolicInterp(const std::vector<float>& y, int x)
{
    if (x <= 0 || x >= (int)y.size() - 1)
        return static_cast<float>(x);

    const float s0 = y[static_cast<size_t>(x - 1)];
    const float s1 = y[static_cast<size_t>(x)];
    const float s2 = y[static_cast<size_t>(x + 1)];

    const float denom = s0 - 2.0f * s1 + s2;
    if (std::abs(denom) < 1.0e-12f)
        return static_cast<float>(x);

    return static_cast<float>(x) + 0.5f * (s0 - s2) / denom;
}

float YinPitchTracker::estimateHz(const float* mono, int numSamples)
{
    if (mono == nullptr || numSamples < 256)
        return 0.0f;

    const int n = std::min(numSamples, maxN - 1);
    const int tauMax = std::clamp((int)(sr / 50.0), 64, n / 2);   // min ~50Hz
    const int tauMin = std::max(2, (int)(sr / 1200.0));           // max ~1200Hz

    if (tauMax <= tauMin + 4)
        return 0.0f;

    auto& d = yinBuffer;
    d.assign(static_cast<size_t>(n), 0.0f);

    // Step 1: difference function
    for (int tau = 0; tau < n; ++tau)
    {
        float sum = 0.0f;
        for (int j = 0; j < n - tau; ++j)
        {
            const float delta = mono[j] - mono[j + tau];
            sum += delta * delta;
        }
        d[static_cast<size_t>(tau)] = sum;
    }

    // Step 2: cumulative mean normalized difference
    d[0] = 1.0f;
    float runningSum = 0.0f;
    for (int tau = 1; tau < n; ++tau)
    {
        runningSum += d[static_cast<size_t>(tau)];
        if (runningSum == 0.0f)
            d[static_cast<size_t>(tau)] = 1.0f;
        else
            d[static_cast<size_t>(tau)] *= static_cast<float>(tau) / runningSum;
    }

    // Step 3: absolute threshold (0.1–0.2 typical)
    constexpr float thresh = 0.15f;
    int tau = tauMin;
    for (; tau < tauMax; ++tau)
    {
        if (d[static_cast<size_t>(tau)] < thresh)
            break;
    }

    if (tau >= tauMax - 1)
        return 0.0f;

    while (tau + 1 < tauMax && d[static_cast<size_t>(tau + 1)] < d[static_cast<size_t>(tau)])
        ++tau;

    const float tauInterp = parabolicInterp(d, tau);
    if (tauInterp <= 0.0f)
        return 0.0f;

    return static_cast<float>(sr / static_cast<double>(tauInterp));
}
