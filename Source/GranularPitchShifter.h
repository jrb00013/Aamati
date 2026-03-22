#pragma once

#include <vector>
#include <cstdint>

/**
 * Time-domain pitch shifter: monotonic write / read indices with fractional interpolation
 * on a ring buffer. pitchRatio = f_target / f_source (12-TET correction factor).
 *
 * read advances by `ratio` per sample; write advances by 1; lag = w - r is clamped
 * to [minDelay, maxDelay] samples to keep the read pointer in the valid window.
 */
class GranularPitchShifter
{
public:
    void prepare(double sampleRate, int maxBlock);
    void reset();

    /** pitchRatio = f_target / f_source */
    void process(float* mono, int numSamples, float pitchRatio);

private:
    std::vector<float> ring;
    std::uint64_t writeIdx = 0;
    double readIdx = 0.0;
    int ringSize = 0;
    double minDelay = 1024.0;
    double maxDelay = 30000.0;

    float readInterp(double absoluteReadPos) const;
};
