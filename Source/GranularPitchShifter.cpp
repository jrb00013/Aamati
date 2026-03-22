#include "GranularPitchShifter.h"
#include <algorithm>

void GranularPitchShifter::prepare(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    juce::ignoreUnused(maxBlock);

    grain = 512;
    hop = 128;
    window.resize(static_cast<size_t>(grain));
    for (int i = 0; i < grain; ++i)
    {
        const float ph = juce::MathConstants<float>::twoPi * (float)i / (float)(grain - 1);
        window[static_cast<size_t>(i)] = 0.5f * (1.0f - std::cos(ph));
    }

    outBufSize = grain * 8;
    inBuf.assign(static_cast<size_t>(outBufSize * 2), 0.0f);
    outBuf.assign(static_cast<size_t>(outBufSize * 2), 0.0f);
    resampleScratch.resize(static_cast<size_t>(grain * 2));
    writeCounter = 0;
}

void GranularPitchShifter::reset()
{
    std::fill(inBuf.begin(), inBuf.end(), 0.0f);
    std::fill(outBuf.begin(), outBuf.end(), 0.0f);
    writeCounter = 0;
}

static float readLinear(const std::vector<float>& b, float pos, int len)
{
    if (pos < 0.0f)
        pos = 0.0f;
    if (pos >= (float)(len - 1))
        pos = (float)(len - 2);

    const int i0 = (int)pos;
    const float frac = pos - (float)i0;
    return b[static_cast<size_t>(i0)] * (1.0f - frac) + b[static_cast<size_t>(i0 + 1)] * frac;
}

void GranularPitchShifter::addGrain(const float* src, int srcLen, float readPos, float ratio, int outPos)
{
    juce::ignoreUnused(srcLen);
    const int newLen = juce::jmax(32, (int)std::round((float)grain / juce::jmax(0.25f, juce::jmin(4.0f, ratio))));

    for (int i = 0; i < newLen; ++i)
    {
        const float sp = readPos + (float)i * (float)grain / (float)newLen;
        float s = readLinear(inBuf, sp, (int)inBuf.size());
        s *= window[static_cast<size_t>((i * (grain - 1)) / juce::jmax(1, newLen - 1))];
        const size_t o = static_cast<size_t>(outPos + i);
        if (o < outBuf.size())
            outBuf[o] += s;
    }
}

void GranularPitchShifter::process(float* mono, int numSamples, float pitchRatio)
{
    if (mono == nullptr || numSamples <= 0)
        return;

    pitchRatio = juce::jlimit(0.25f, 4.0f, pitchRatio);

    const int cap = (int)inBuf.size();

    for (int i = 0; i < numSamples; ++i)
    {
        const int w = (int)(writeCounter % cap);
        inBuf[static_cast<size_t>(w)] = mono[i];
        ++writeCounter;

        if ((writeCounter % hop) == 0)
        {
            const float readBase = (float)((writeCounter - grain - hop) % cap);
            const int outBase = (int)(writeCounter % outBuf.size());
            addGrain(nullptr, cap, readBase, pitchRatio, outBase);
        }

        const int r = (int)((writeCounter - grain) % outBuf.size());
        mono[i] = outBuf[static_cast<size_t>(r)];
        outBuf[static_cast<size_t>(r)] = 0.0f;
    }
}
