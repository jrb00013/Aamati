#pragma once

#include <vector>
#include "YinPitchTracker.h"
#include "GranularPitchShifter.h"
#include "StftPitchShifter.h"

/**
 * YIN pitch estimate, 12-TET scale snap (AudioMath), ratio smoothing,
 * then either time-domain ring-buffer shift or STFT spectral resampling.
 */
class PitchCorrector
{
public:
    void prepare(double sampleRate, int samplesPerBlock);

    /**
     * useSpectral: true = STFT overlap-add pitch shifter; false = time-domain buffer shifter.
     */
    void processStereo(float* left, float* right, int numSamples, int keyIndex, int scaleMode,
                       float strength, float retuneSpeed, bool enabled, bool useSpectral);

    float getLastDetectedHz() const { return lastHz; }
    float getLastTargetHz() const { return lastTargetHz; }

private:
    std::vector<float> monoScratch;
    std::vector<float> dryL;
    std::vector<float> dryR;
    int scratchSize = 0;
    YinPitchTracker yin;
    GranularPitchShifter shifterL;
    GranularPitchShifter shifterR;
    StftPitchShifter stftL;
    StftPitchShifter stftR;
    float smoothedRatio = 1.0f;
    float lastHz = 0.0f;
    float lastTargetHz = 0.0f;
    bool lastUseSpectral = false;
};
