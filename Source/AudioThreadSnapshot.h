#pragma once

#include <array>
#include <atomic>
#include <cstring>
#include <string>

/**
 * Lock-free, wait-free single-writer/single-reader hand-off of the audio
 * thread's latest ML prediction to the UI thread.
 *
 * The audio thread (single writer, in processBlock/applyMLProcessing) calls
 * write() after each prediction. The UI thread (single writer, via a
 * juce::Timer poll) calls read() to get the most recent snapshot. No locks,
 * no dynamic allocation, no blocking on either side -- this is a double
 * buffer with an atomic index, which is the correct structure for
 * "give me the latest value" (as opposed to a FIFO queue, which would be
 * the right structure only if every intermediate value had to be observed
 * in order, which the UI display does not need).
 */
struct AudioThreadSnapshot
{
    static constexpr size_t kMaxMoodNameLength = 31;

    char moodName[kMaxMoodNameLength + 1] = "unknown";
    float tempo = 0.0f;
    float swing = 0.0f;
    float density = 0.0f;
    float dynamicRange = 0.0f;
    float energy = 0.0f;
    bool modelLoaded = false;
    bool hasFeatures = false;

    void setMoodName(const std::string& name) noexcept
    {
        std::strncpy(moodName, name.c_str(), kMaxMoodNameLength);
        moodName[kMaxMoodNameLength] = '\0';
    }
};

class LatestSnapshotBuffer
{
public:
    // Audio thread only.
    void write(const AudioThreadSnapshot& snapshot) noexcept
    {
        const int next = 1 - active.load(std::memory_order_relaxed);
        buffers[static_cast<size_t>(next)] = snapshot;
        active.store(next, std::memory_order_release);
    }

    // UI thread only.
    AudioThreadSnapshot read() const noexcept
    {
        return buffers[static_cast<size_t>(active.load(std::memory_order_acquire))];
    }

private:
    std::array<AudioThreadSnapshot, 2> buffers;
    std::atomic<int> active{0};
};
