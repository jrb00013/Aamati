#include "GranularPitchShifter.h"
#include <cmath>
#include <algorithm>

static int nextPow2(int x)
{
    int n = 1;
    while (n < x)
        n <<= 1;
    return n;
}

void GranularPitchShifter::prepare(double sampleRate, int maxBlock)
{
    (void)sampleRate;
    ringSize = nextPow2(std::max(8192, maxBlock * 32));
    ring.assign(static_cast<size_t>(ringSize), 0.0f);
    minDelay = 1024.0;
    maxDelay = (double)ringSize * 0.85;
    writeIdx = static_cast<std::uint64_t>(minDelay);
    readIdx = 0.0;
}

void GranularPitchShifter::reset()
{
    std::fill(ring.begin(), ring.end(), 0.0f);
    writeIdx = static_cast<std::uint64_t>(minDelay);
    readIdx = 0.0;
}

float GranularPitchShifter::readInterp(double absoluteReadPos) const
{
    double p = std::fmod(absoluteReadPos, (double)ringSize);
    if (p < 0.0)
        p += (double)ringSize;

    const int i0 = (int)std::floor(p) % ringSize;
    const int i1 = (i0 + 1) % ringSize;
    const float f = (float)(p - std::floor(p));
    const float a = ring[static_cast<size_t>(i0)];
    const float b = ring[static_cast<size_t>(i1)];
    return a * (1.0f - f) + b * f;
}

void GranularPitchShifter::process(float* mono, int numSamples, float pitchRatio)
{
    if (mono == nullptr || numSamples <= 0 || ring.empty())
        return;

    pitchRatio = std::clamp(pitchRatio, 0.5f, 2.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float in = mono[i];
        ring[static_cast<size_t>(writeIdx % (std::uint64_t)ringSize)] = in;
        ++writeIdx;

        mono[i] = readInterp(readIdx);
        readIdx += (double)pitchRatio;

        const double lag = (double)writeIdx - readIdx;
        if (lag < minDelay)
            readIdx = (double)writeIdx - minDelay;
        else if (lag > maxDelay)
            readIdx = (double)writeIdx - maxDelay;
    }
}
