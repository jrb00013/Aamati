#pragma once

#include <cmath>
#include <algorithm>

/**
 * 12-TET tuning and scale helpers used by the pitch corrector.
 *
 * MIDI pitch (continuous): m = 69 + 12 * log2(f / 440 Hz)
 * Frequency: f = 440 * 2^((m - 69) / 12)
 *
 * Cents between two frequencies: 1200 * log2(f1 / f0)
 */
namespace AudioMath
{
    inline float hzToMidi(float hz)
    {
        if (hz <= 1.0e-6f)
            return -200.0f;
        return 69.0f + 12.0f * std::log2(hz / 440.0f);
    }

    inline float midiToHz(float midi)
    {
        return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
    }

    inline int pitchClassFromMidi(float midi)
    {
        const int n = (int)std::floor(midi + 0.5f);
        int pc = n % 12;
        if (pc < 0)
            pc += 12;
        return pc;
    }

    /** Semitone distance in 12-TET (equivalent to minimizing cents error). */
    inline float midiDistance(float a, float b)
    {
        return std::abs(a - b);
    }

    inline bool scaleContainsPitchClass(int pitchClass, int mode)
    {
        const int s = (pitchClass + 120) % 12;
        if (mode == 2)
            return true;

        if (mode == 0)
        {
            const int major[] = {0, 2, 4, 5, 7, 9, 11};
            for (int d : major)
                if (d == s)
                    return true;
            return false;
        }

        if (mode == 1)
        {
            const int minor[] = {0, 2, 3, 5, 7, 8, 10};
            for (int d : minor)
                if (d == s)
                    return true;
            return false;
        }

        return true;
    }

    /**
     * Snap continuous MIDI pitch to nearest scale tone in 12-TET.
     * keyIndex 0=C ... 11=B; mode 0 major, 1 natural minor, 2 chromatic.
     */
    inline float snapMidiToScale(float midi, int keyIndex, int scaleMode)
    {
        keyIndex = std::clamp(keyIndex, 0, 11);
        scaleMode = std::clamp(scaleMode, 0, 2);

        if (scaleMode == 2)
            return std::round(midi);

        float best = midi;
        float bestDist = 1.0e9f;

        const int center = (int)std::lround(midi);
        for (int d = -36; d <= 36; ++d)
        {
            const int candidate = center + d;
            const int pc = ((candidate % 12) + 12) % 12;
            const int keyRoot = (keyIndex % 12 + 12) % 12;
            const int rel = (pc - keyRoot + 12) % 12;
            if (!scaleContainsPitchClass(rel, scaleMode))
                continue;

            const float dist = midiDistance(midi, (float)candidate);
            if (dist < bestDist)
            {
                bestDist = dist;
                best = (float)candidate;
            }
        }

        return best;
    }
}
