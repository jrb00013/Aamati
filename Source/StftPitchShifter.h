#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>
#include <deque>
#include <vector>

/**
 * STFT pitch shifter: Hann analysis/synthesis, complex linear interpolation
 * along the frequency axis (spectral resampling), overlap-add.
 * pitchRatio = f_target / f_source.
 */
class StftPitchShifter
{
public:
    StftPitchShifter();
    void prepare(double sampleRate, int maxBlockHint);
    void reset();

    void process(float* mono, int numSamples, float pitchRatio);

private:
    static constexpr int fftOrder = 10;
    static constexpr int hopSize = 256;

    juce::dsp::FFT fft { fftOrder };
    int fftSize = 0;

    std::vector<float> windowAna;
    std::vector<float> windowSyn;
    std::vector<float> ola;
    std::deque<float> inputFifo;
    std::deque<float> outputFifo;

    void processAvailableFrames(float pitchRatio);
    void processOneFrame(const float* windowedFrame, float pitchRatio, float* synthesis);
    static void mirrorHermitian(float* io, int n);
};
