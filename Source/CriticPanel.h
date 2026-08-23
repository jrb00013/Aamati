#pragma once

#include <JuceHeader.h>
#include <array>

/**
 * "AI Music Critic" feature panel: lets the user pick two songs, runs
 * aamati_ml/compare_songs.py --json in a background thread via
 * juce::ChildProcess, and displays the parsed mix-quality score, feel,
 * mood, and critique — with a live visualization while Aamati analyzes.
 */
class CriticPanel : public juce::Component,
                     private juce::Thread
{
public:
    CriticPanel();
    ~CriticPanel() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void run() override;

    void chooseSong(int index);
    void startComparison();
    void handleProcessResult(bool success, const juce::String& outputOrError);
    void applyParsedResult(const juce::var& parsed);

    static juce::File resolveAamatiRoot();
    juce::File resolveCompareScript() const;

    /** Animated analysis view: pulsing waveform + stage labels while the
     *  Python pipeline runs, then score/mood meters for the verdict. */
    class AnalysisVisualizer : public juce::Component,
                                private juce::Timer
    {
    public:
        AnalysisVisualizer();

        void paint(juce::Graphics& g) override;
        void startAnalyzing();
        void stopAnalyzing();
        void showIdle();
        void showResults(float scoreA, float scoreB,
                         const juce::String& moodA, const juce::String& moodB,
                         int winnerIndex);

    private:
        void timerCallback() override;
        void drawWaveform(juce::Graphics& g, juce::Rectangle<float> area, float phase, float energy);
        void drawStagePills(juce::Graphics& g, juce::Rectangle<float> area);
        void drawResultMeters(juce::Graphics& g, juce::Rectangle<float> area);

        enum class Mode { Idle, Analyzing, Results };
        Mode mode { Mode::Idle };

        float phase = 0.0f;
        int stageIndex = 0;
        float stagePulse = 0.0f;

        float scoreA = 0.0f;
        float scoreB = 0.0f;
        juce::String moodA;
        juce::String moodB;
        int winnerIndex = -1;

        static constexpr int kNumStages = 5;
        static const char* stageNames[kNumStages];

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalysisVisualizer)
    };

    juce::Label titleLabel { "criticTitle", "AI Music Critic" };
    juce::Label subtitleLabel { "criticSubtitle", "Pick two songs and watch Aamati analyze them live." };

    juce::TextButton chooseAButton { "Choose Song A..." };
    juce::TextButton chooseBButton { "Choose Song B..." };
    juce::Label songALabel { "songA", "Song A: (none selected)" };
    juce::Label songBLabel { "songB", "Song B: (none selected)" };

    juce::TextButton compareButton { "Compare" };
    juce::Label statusLabel { "status", "" };

    AnalysisVisualizer visualizer;
    juce::TextEditor resultsBox;

    juce::File songAFile;
    juce::File songBFile;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CriticPanel)
};
