#include "YinPitchTracker.h"
#include <algorithm>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

void YinPitchTracker::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    maxBlockSamples = std::max(512, maxBlock * 2);
    work.resize(static_cast<size_t>(maxBlockSamples));
    diff.reserve(static_cast<size_t>(maxBlockSamples));
    cmndf.reserve(static_cast<size_t>(maxBlockSamples));
}

float YinPitchTracker::parabolicMinimumInterp(const std::vector<float>& y, int x)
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

    const int n = std::min(numSamples, maxBlockSamples);

    // Hann window w[n] = 0.5 (1 - cos(2*pi*n/(N-1))) reduces boundary discontinuities (STFT-style).
    const float denom = (float)std::max(1, n - 1);
    for (int i = 0; i < n; ++i)
    {
        const float w = 0.5f * (1.0f - std::cos((float)(2.0 * M_PI * (double)i / (double)denom)));
        work[static_cast<size_t>(i)] = mono[i] * w;
    }

    const int tauMax = std::clamp((int)(sr / 50.0), 64, n / 2);
    const int tauMin = std::max(2, (int)(sr / 1200.0));

    if (tauMax <= tauMin + 4 || n <= tauMax + 16)
        return 0.0f;

    diff.assign(static_cast<size_t>(tauMax + 1), 0.0f);

    for (int tau = 0; tau <= tauMax; ++tau)
    {
        float sum = 0.0f;
        const int limit = n - tau;
        for (int j = 0; j < limit; ++j)
        {
            const float delta = work[static_cast<size_t>(j)] - work[static_cast<size_t>(j + tau)];
            sum += delta * delta;
        }
        diff[static_cast<size_t>(tau)] = sum;
    }

    cmndf.assign(static_cast<size_t>(tauMax + 1), 0.0f);
    cmndf[0] = 1.0f;

    float runningSum = 0.0f;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        runningSum += diff[static_cast<size_t>(tau)];
        if (runningSum <= 1.0e-18f)
            cmndf[static_cast<size_t>(tau)] = 1.0f;
        else
            cmndf[static_cast<size_t>(tau)] = diff[static_cast<size_t>(tau)] * static_cast<float>(tau) / runningSum;
    }

    constexpr float thresh = 0.15f;
    int tau = tauMin;
    for (; tau <= tauMax; ++tau)
    {
        if (cmndf[static_cast<size_t>(tau)] < thresh)
            break;
    }

    if (tau > tauMax - 1)
        return 0.0f;

    while (tau + 1 <= tauMax && cmndf[static_cast<size_t>(tau + 1)] < cmndf[static_cast<size_t>(tau)])
        ++tau;

    const float tauInterp = parabolicMinimumInterp(cmndf, tau);
    if (tauInterp <= 1.0f)
        return 0.0f;

    return static_cast<float>(sr / static_cast<double>(tauInterp));
}
