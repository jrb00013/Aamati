#pragma once

#include <vector>
#include <cmath>

/** Single-channel YIN pitch estimator (Cheveigné & Kawahara). */
class YinPitchTracker
{
public:
    YinPitchTracker() = default;

    void prepare(double sampleRate, int maxBlock);

    /** Returns fundamental frequency in Hz, or 0 if unvoiced / unreliable. */
    float estimateHz(const float* mono, int numSamples);

private:
    double sr = 44100.0;
    int maxN = 2048;
    std::vector<float> yinBuffer;
    std::vector<float> windowed;

    static float parabolicInterp(const std::vector<float>& y, int x);
};
