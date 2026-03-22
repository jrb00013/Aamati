#pragma once

#include <vector>
#include <cmath>

/**
 * YIN pitch estimator (Cheveigné & Kawahara, JASA 2002).
 *
 * d_tau = sum_j (x[j] - x[j+tau])^2
 * d'_tau = d_tau * tau / sum_{j=1..tau} d_j   (cumulative mean normalized), tau >= 1; d'_0 = 1
 * First tau in [tau_min, tau_max] with d'_tau < threshold, then local minimum + parabolic refinement.
 */
class YinPitchTracker
{
public:
    YinPitchTracker() = default;

    void prepare(double sampleRate, int maxBlock);

    /** Returns fundamental frequency in Hz, or 0 if unvoiced / unreliable. */
    float estimateHz(const float* mono, int numSamples);

private:
    double sr = 44100.0;
    int maxBlockSamples = 2048;
    std::vector<float> window;
    std::vector<float> work;
    std::vector<float> diff;
    std::vector<float> cmndf;

    static float parabolicMinimumInterp(const std::vector<float>& y, int x);
};
