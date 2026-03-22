#include "PitchCorrector.h"
#include "AudioMath.h"
#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

void PitchCorrector::prepare(double sampleRate, int samplesPerBlock)
{
    scratchSize = samplesPerBlock;
    monoScratch.assign(static_cast<size_t>(scratchSize), 0.0f);
    dryL.assign(static_cast<size_t>(scratchSize), 0.0f);
    dryR.assign(static_cast<size_t>(scratchSize), 0.0f);
    yin.prepare(sampleRate, samplesPerBlock * 2);
    shifterL.prepare(sampleRate, samplesPerBlock);
    shifterR.prepare(sampleRate, samplesPerBlock);
    stftL.prepare(sampleRate, samplesPerBlock);
    stftR.prepare(sampleRate, samplesPerBlock);
    shifterL.reset();
    shifterR.reset();
    stftL.reset();
    stftR.reset();
    smoothedRatio = 1.0f;
    lastUseSpectral = false;
}

void PitchCorrector::processStereo(float* left, float* right, int numSamples, int keyIndex,
                                   int scaleMode, float strength, float retuneSpeed, bool enabled,
                                   bool useSpectral)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    if (enabled && lastUseSpectral != useSpectral)
    {
        shifterL.reset();
        shifterR.reset();
        stftL.reset();
        stftR.reset();
        smoothedRatio = 1.0f;
    }
    lastUseSpectral = useSpectral;

    if (!enabled)
        return;

    strength = std::clamp(strength, 0.0f, 1.0f);
    retuneSpeed = std::clamp(retuneSpeed, 0.001f, 0.999f);
    keyIndex = std::clamp(keyIndex, 0, 11);
    scaleMode = std::clamp(scaleMode, 0, 2);

    if (numSamples > scratchSize)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        dryL[static_cast<size_t>(i)] = left[i];
        dryR[static_cast<size_t>(i)] = right[i];
        monoScratch[static_cast<size_t>(i)] = 0.5f * (left[i] + right[i]);
    }

    const float hz = yin.estimateHz(monoScratch.data(), numSamples);
    lastHz = hz;

    if (hz < 45.0f || hz > 2000.0f)
    {
        lastTargetHz = hz;
        return;
    }

    const float midi = AudioMath::hzToMidi(hz);
    const float snapped = AudioMath::snapMidiToScale(midi, keyIndex, scaleMode);
    const float targetHz = AudioMath::midiToHz(snapped);
    lastTargetHz = targetHz;

    float ratio = targetHz / hz;
    ratio = std::clamp(ratio, 0.5f, 2.0f);

    const float coeff = juce::jmap(retuneSpeed, 0.0f, 0.99f, 0.01f, 0.45f);
    smoothedRatio += (ratio - smoothedRatio) * coeff;

    if (useSpectral)
    {
        stftL.process(left, numSamples, smoothedRatio);
        stftR.process(right, numSamples, smoothedRatio);
    }
    else
    {
        shifterL.process(left, numSamples, smoothedRatio);
        shifterR.process(right, numSamples, smoothedRatio);
    }

    if (strength < 1.0f)
    {
        const float w = strength;
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = dryL[static_cast<size_t>(i)] * (1.0f - w) + left[i] * w;
            right[i] = dryR[static_cast<size_t>(i)] * (1.0f - w) + right[i] * w;
        }
    }
}
