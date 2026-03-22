#pragma once

#include <vector>
#include <cmath>

/**
 * Overlap-add granular pitch shifter (mono).
 * Fixed internal latency; suitable as a realtime-ish autotune backend.
 */
class GranularPitchShifter
{
public:
    void prepare(double sampleRate, int maxBlock);
    void reset();

    /** pitchRatio = f_target / f_source (1.0 = no shift). Processes in-place mono buffer. */
    void process(float* mono, int numSamples, float pitchRatio);

private:
    double sr = 44100.0;
    int grain = 512;
    int hop = 128;
    std::vector<float> window;
    std::vector<float> inBuf;
    std::vector<float> outBuf;
    std::vector<float> resampleScratch;
    long writeCounter = 0;
    int outBufSize = 0;

    void addGrain(const float* src, int srcLen, float readPos, float ratio, int outPos);
};
