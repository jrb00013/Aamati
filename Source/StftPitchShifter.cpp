#include "StftPitchShifter.h"
#include <cmath>
#include <algorithm>

namespace
{
struct Cplx
{
    float r = 0.f, i = 0.f;
};

Cplx interpSpectrum(const float* interleaved, int fftSize, float srcBin)
{
    const int half = fftSize / 2;
    if (srcBin <= 0.f)
        return { interleaved[0], interleaved[1] };

    if (srcBin >= (float)half)
    {
        const int k = half;
        return { interleaved[2 * k], interleaved[2 * k + 1] };
    }

    const int k0 = (int)std::floor(srcBin);
    const float a = srcBin - (float)k0;
    const int k1 = k0 + 1;
    const float r0 = interleaved[2 * k0], im0 = interleaved[2 * k0 + 1];
    const float r1 = interleaved[2 * k1], im1 = interleaved[2 * k1 + 1];
    return { r0 * (1.f - a) + r1 * a, im0 * (1.f - a) + im1 * a };
}
} // namespace

StftPitchShifter::StftPitchShifter() = default;

void StftPitchShifter::prepare(double sampleRate, int maxBlockHint)
{
    juce::ignoreUnused(sampleRate, maxBlockHint);
    fftSize = fft.getSize();
    windowAna.resize(static_cast<size_t>(fftSize));
    windowSyn.resize(static_cast<size_t>(fftSize));
    ola.assign(static_cast<size_t>(fftSize), 0.f);

    const float denom = (float)std::max(1, fftSize - 1);
    for (int i = 0; i < fftSize; ++i)
    {
        const float w = 0.5f * (1.f - std::cos(juce::MathConstants<float>::twoPi * (float)i / denom));
        windowAna[static_cast<size_t>(i)] = w;
        windowSyn[static_cast<size_t>(i)] = w;
    }

    inputFifo.clear();
    outputFifo.clear();
}

void StftPitchShifter::reset()
{
    inputFifo.clear();
    outputFifo.clear();
    std::fill(ola.begin(), ola.end(), 0.f);
}

void StftPitchShifter::mirrorHermitian(float* io, int n)
{
    const int half = n / 2;
    for (int k = 1; k < half; ++k)
    {
        const int km = n - k;
        io[2 * km] = io[2 * k];
        io[2 * km + 1] = -io[2 * k + 1];
    }
    if ((n % 2) == 0)
        io[2 * half + 1] = 0.f;
}

void StftPitchShifter::processOneFrame(const float* windowedFrame, float pitchRatio, float* synthesis)
{
    std::vector<float> io(static_cast<size_t>(2 * fftSize), 0.f);
    for (int i = 0; i < fftSize; ++i)
        io[static_cast<size_t>(i)] = windowedFrame[i];

    fft.performRealOnlyForwardTransform(io.data());

    std::vector<float> Y(static_cast<size_t>(2 * fftSize), 0.f);
    const int half = fftSize / 2;

    for (int k = 0; k <= half; ++k)
    {
        const float src = (float)k / pitchRatio;
        const Cplx c = interpSpectrum(io.data(), fftSize, src);
        Y[static_cast<size_t>(2 * k)] = c.r;
        Y[static_cast<size_t>(2 * k + 1)] = c.i;
    }

    mirrorHermitian(Y.data(), fftSize);
    Y[1] = 0.f;

    fft.performRealOnlyInverseTransform(Y.data());

    const float norm = 1.0f / (float)fftSize;
    for (int i = 0; i < fftSize; ++i)
        synthesis[static_cast<size_t>(i)] = Y[static_cast<size_t>(i)] * norm * windowSyn[static_cast<size_t>(i)];
}

void StftPitchShifter::processAvailableFrames(float pitchRatio)
{
    std::vector<float> frame(static_cast<size_t>(fftSize));
    std::vector<float> syn(static_cast<size_t>(fftSize));

    constexpr float olaScale = 0.5f;

    while (inputFifo.size() >= static_cast<size_t>(fftSize))
    {
        for (int i = 0; i < fftSize; ++i)
            frame[static_cast<size_t>(i)] = inputFifo[static_cast<size_t>(i)] * windowAna[static_cast<size_t>(i)];

        for (int i = 0; i < hopSize; ++i)
            inputFifo.pop_front();

        processOneFrame(frame.data(), pitchRatio, syn.data());

        for (int i = 0; i < fftSize; ++i)
            ola[static_cast<size_t>(i)] += syn[static_cast<size_t>(i)] * olaScale;

        for (int i = 0; i < hopSize; ++i)
            outputFifo.push_back(ola[static_cast<size_t>(i)]);

        for (int i = 0; i < fftSize - hopSize; ++i)
            ola[static_cast<size_t>(i)] = ola[static_cast<size_t>(i + hopSize)];

        std::fill(ola.begin() + (fftSize - hopSize), ola.end(), 0.f);
    }
}

void StftPitchShifter::process(float* mono, int numSamples, float pitchRatio)
{
    if (mono == nullptr || numSamples <= 0)
        return;

    if (std::abs(pitchRatio - 1.0f) < 1.0e-4f)
        return;

    pitchRatio = std::clamp(pitchRatio, 0.5f, 2.0f);

    for (int i = 0; i < numSamples; ++i)
        inputFifo.push_back(mono[i]);

    processAvailableFrames(pitchRatio);

    for (int i = 0; i < numSamples; ++i)
    {
        if (!outputFifo.empty())
        {
            mono[i] = outputFifo.front();
            outputFifo.pop_front();
        }
        else
            mono[i] = 0.f;
    }
}
