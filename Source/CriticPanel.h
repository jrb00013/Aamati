#pragma once

#include <JuceHeader.h>

/**
 * "AI Music Critic" feature panel: lets the user pick two songs, runs
 * aamati_ml/compare_songs.py --json in a background thread via
 * juce::ChildProcess, and displays the parsed mix-quality score, feel,
 * and critique for each song.
 *
 * The Python script does all the actual analysis (mix-quality scoring,
 * multi-provider LLM critique, emotional-character classification) -- this
 * panel only shells out to it and renders the JSON result. See
 * aamati_ml/compare_songs.py for the machine-readable --json output shape.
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

    static juce::File resolveAamatiRoot();
    juce::File resolveCompareScript() const;

    juce::Label titleLabel { "criticTitle", "AI Music Critic" };
    juce::Label subtitleLabel { "criticSubtitle", "Pick two songs and let Aamati decide which sounds best." };

    juce::TextButton chooseAButton { "Choose Song A..." };
    juce::TextButton chooseBButton { "Choose Song B..." };
    juce::Label songALabel { "songA", "Song A: (none selected)" };
    juce::Label songBLabel { "songB", "Song B: (none selected)" };

    juce::TextButton compareButton { "Compare" };
    juce::Label statusLabel { "status", "" };

    juce::TextEditor resultsBox;

    juce::File songAFile;
    juce::File songBFile;

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CriticPanel)
};
