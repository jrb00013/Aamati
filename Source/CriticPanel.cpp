#include "CriticPanel.h"
#include <cmath>

#ifndef AAMATI_SOURCE_ROOT
#define AAMATI_SOURCE_ROOT ""
#endif

namespace
{
constexpr auto kAccent = juce::Colour(0xffff6b35);
constexpr auto kAccentSoft = juce::Colour(0xffff9a6b);
constexpr auto kSurface = juce::Colour(0xff151922);
constexpr auto kSurfaceElevated = juce::Colour(0xff1c2330);
constexpr auto kMuted = juce::Colour(0xff8a93a6);
constexpr auto kWin = juce::Colour(0xff3dd68c);
} // namespace

const char* CriticPanel::AnalysisVisualizer::stageNames[kNumStages] = {
    "Ingest",
    "Extract",
    "RLAIF mood",
    "Mix score",
    "AI critic",
};

CriticPanel::AnalysisVisualizer::AnalysisVisualizer()
{
    setOpaque(true);
}

void CriticPanel::AnalysisVisualizer::startAnalyzing()
{
    mode = Mode::Analyzing;
    phase = 0.0f;
    stageIndex = 0;
    stagePulse = 0.0f;
    startTimerHz(30);
    repaint();
}

void CriticPanel::AnalysisVisualizer::stopAnalyzing()
{
    stopTimer();
}

void CriticPanel::AnalysisVisualizer::showIdle()
{
    stopTimer();
    mode = Mode::Idle;
    repaint();
}

void CriticPanel::AnalysisVisualizer::showResults(float a, float b,
                                                   const juce::String& mA, const juce::String& mB,
                                                   int winner)
{
    stopTimer();
    mode = Mode::Results;
    scoreA = juce::jlimit(0.0f, 100.0f, a);
    scoreB = juce::jlimit(0.0f, 100.0f, b);
    moodA = mA;
    moodB = mB;
    winnerIndex = winner;
    repaint();
}

void CriticPanel::AnalysisVisualizer::timerCallback()
{
    phase += 0.18f;
    stagePulse += 0.045f;
    if (stagePulse >= 1.0f)
    {
        stagePulse = 0.0f;
        stageIndex = (stageIndex + 1) % kNumStages;
    }
    repaint();
}

void CriticPanel::AnalysisVisualizer::drawWaveform(juce::Graphics& g,
                                                     juce::Rectangle<float> area,
                                                     float animPhase,
                                                     float energy)
{
    g.setColour(kSurfaceElevated);
    g.fillRoundedRectangle(area, 8.0f);

    const int bars = juce::jmax(16, (int) (area.getWidth() / 7.0f));
    const float gap = 2.0f;
    const float barW = (area.getWidth() - gap * (float) (bars + 1)) / (float) bars;
    const float midY = area.getCentreY();
    const float maxH = area.getHeight() * 0.42f;

    for (int i = 0; i < bars; ++i)
    {
        const float t = (float) i / (float) bars;
        const float envelope = 0.35f + 0.65f * std::sin(juce::MathConstants<float>::pi * t);
        const float wobble = 0.55f + 0.45f * std::sin(animPhase * 1.7f + t * 9.0f);
        const float height = maxH * envelope * wobble * energy;
        const float x = area.getX() + gap + (float) i * (barW + gap);

        auto top = juce::Rectangle<float>(x, midY - height, barW, height);
        auto bottom = juce::Rectangle<float>(x, midY, barW, height * 0.85f);

        g.setColour(kAccent.withAlpha(0.85f));
        g.fillRoundedRectangle(top, 1.5f);
        g.setColour(kAccentSoft.withAlpha(0.35f));
        g.fillRoundedRectangle(bottom, 1.5f);
    }

    // Sweeping scan line — "AI reading the track"
    const float sweep = std::fmod(animPhase * 0.12f, 1.0f);
    const float sx = area.getX() + sweep * area.getWidth();
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.fillRect(sx - 1.5f, area.getY() + 4.0f, 3.0f, area.getHeight() - 8.0f);
}

void CriticPanel::AnalysisVisualizer::drawStagePills(juce::Graphics& g, juce::Rectangle<float> area)
{
    const float pillH = 22.0f;
    const float gap = 6.0f;
    const float totalGaps = gap * (float) (kNumStages - 1);
    const float pillW = (area.getWidth() - totalGaps) / (float) kNumStages;
    float x = area.getX();

    for (int i = 0; i < kNumStages; ++i)
    {
        auto pill = juce::Rectangle<float>(x, area.getY(), pillW, pillH);
        const bool active = (mode == Mode::Analyzing && i == stageIndex);
        const bool done = (mode == Mode::Analyzing && i < stageIndex)
                          || mode == Mode::Results;

        if (active)
        {
            g.setColour(kAccent.withAlpha(0.25f + 0.15f * std::sin(phase * 3.0f)));
            g.fillRoundedRectangle(pill, 11.0f);
            g.setColour(kAccent);
            g.drawRoundedRectangle(pill, 11.0f, 1.2f);
            g.setColour(juce::Colours::white);
        }
        else if (done)
        {
            g.setColour(kWin.withAlpha(0.18f));
            g.fillRoundedRectangle(pill, 11.0f);
            g.setColour(kWin);
        }
        else
        {
            g.setColour(kSurfaceElevated);
            g.fillRoundedRectangle(pill, 11.0f);
            g.setColour(kMuted);
        }

        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(stageNames[i], pill, juce::Justification::centred, false);
        x += pillW + gap;
    }
}

void CriticPanel::AnalysisVisualizer::drawResultMeters(juce::Graphics& g, juce::Rectangle<float> area)
{
    auto left = area.removeFromLeft(area.getWidth() * 0.5f).reduced(4.0f, 0.0f);
    auto right = area.reduced(4.0f, 0.0f);

    auto drawTrack = [&](juce::Rectangle<float> r, float score, const juce::String& mood, int index) {
        const bool win = (index == winnerIndex);
        g.setColour(kSurfaceElevated);
        g.fillRoundedRectangle(r, 8.0f);
        if (win)
        {
            g.setColour(kWin.withAlpha(0.55f));
            g.drawRoundedRectangle(r, 8.0f, 1.5f);
        }

        auto inner = r.reduced(10.0f, 8.0f);
        g.setColour(win ? kWin : juce::Colours::white);
        g.setFont(juce::Font(juce::FontOptions(12.0f).withStyle("Bold")));
        g.drawText(win ? ("Song " + juce::String(index + 1) + "  WIN")
                       : ("Song " + juce::String(index + 1)),
                   inner.removeFromTop(16.0f), juce::Justification::centredLeft, false);

        g.setColour(kMuted);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(mood.isNotEmpty() ? mood : "unknown",
                   inner.removeFromTop(14.0f), juce::Justification::centredLeft, true);

        inner.removeFromTop(6.0f);
        auto meterBg = inner.removeFromTop(10.0f);
        g.setColour(juce::Colour(0xff0e1218));
        g.fillRoundedRectangle(meterBg, 5.0f);
        auto fill = meterBg.withWidth(meterBg.getWidth() * (score / 100.0f));
        g.setColour(win ? kWin : kAccent);
        g.fillRoundedRectangle(fill, 5.0f);

        g.setColour(juce::Colours::white.withAlpha(0.85f));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText(juce::String(score, 1) + " / 100",
                   inner, juce::Justification::centredLeft, false);
    };

    drawTrack(left, scoreA, moodA, 0);
    drawTrack(right, scoreB, moodB, 1);
}

void CriticPanel::AnalysisVisualizer::paint(juce::Graphics& g)
{
    g.fillAll(kSurface);

    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    g.setColour(juce::Colour(0xff252b38));
    g.drawRoundedRectangle(bounds, 10.0f, 1.0f);

    auto inner = bounds.reduced(10.0f);

    if (mode == Mode::Idle)
    {
        g.setColour(kMuted);
        g.setFont(juce::Font(juce::FontOptions(13.0f)));
        g.drawText("Analysis visualization idle — hit Compare to watch Aamati process the tracks.",
                   inner, juce::Justification::centred, true);
        return;
    }

    auto pills = inner.removeFromBottom(28.0f);
    inner.removeFromBottom(8.0f);

    if (mode == Mode::Analyzing)
    {
        drawWaveform(g, inner, phase, 0.75f + 0.25f * std::sin(phase));
        drawStagePills(g, pills);

        g.setColour(juce::Colours::white.withAlpha(0.9f));
        g.setFont(juce::Font(juce::FontOptions(12.0f)));
        g.drawText("Aamati is listening… " + juce::String(stageNames[stageIndex]),
                   inner.removeFromTop(18.0f).translated(0.0f, 4.0f),
                   juce::Justification::centredTop, false);
        return;
    }

    // Results mode: keep a calm residual waveform behind meters.
    drawWaveform(g, inner.removeFromTop(inner.getHeight() * 0.42f), phase * 0.15f, 0.35f);
    inner.removeFromTop(8.0f);
    drawResultMeters(g, inner);
    drawStagePills(g, pills);
}

//==============================================================================

CriticPanel::CriticPanel()
    : juce::Thread("Aamati Critic Compare")
{
    titleLabel.setFont(juce::Font(juce::FontOptions(18.0f).withStyle("Bold")));
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(titleLabel);

    subtitleLabel.setFont(juce::Font(juce::FontOptions(12.0f)));
    subtitleLabel.setJustificationType(juce::Justification::centredLeft);
    subtitleLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(subtitleLabel);

    chooseAButton.onClick = [this] { chooseSong(0); };
    chooseBButton.onClick = [this] { chooseSong(1); };
    addAndMakeVisible(chooseAButton);
    addAndMakeVisible(chooseBButton);

    songALabel.setJustificationType(juce::Justification::centredLeft);
    songBLabel.setJustificationType(juce::Justification::centredLeft);
    songALabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    songBLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    addAndMakeVisible(songALabel);
    addAndMakeVisible(songBLabel);

    compareButton.onClick = [this] { startComparison(); };
    addAndMakeVisible(compareButton);

    statusLabel.setJustificationType(juce::Justification::centredLeft);
    statusLabel.setColour(juce::Label::textColourId, juce::Colours::orange);
    addAndMakeVisible(statusLabel);

    addAndMakeVisible(visualizer);
    visualizer.showIdle();

    resultsBox.setMultiLine(true);
    resultsBox.setReadOnly(true);
    resultsBox.setScrollbarsShown(true);
    resultsBox.setCaretVisible(false);
    resultsBox.setFont(juce::Font(juce::FontOptions(13.0f)));
    addAndMakeVisible(resultsBox);
}

CriticPanel::~CriticPanel()
{
    visualizer.stopAnalyzing();
    stopThread(4000);
}

void CriticPanel::paint(juce::Graphics& g)
{
    g.fillAll(kSurface);
}

void CriticPanel::resized()
{
    auto area = getLocalBounds().reduced(16);

    titleLabel.setBounds(area.removeFromTop(28));
    subtitleLabel.setBounds(area.removeFromTop(20));
    area.removeFromTop(8);

    auto rowA = area.removeFromTop(32);
    chooseAButton.setBounds(rowA.removeFromLeft(160));
    rowA.removeFromLeft(8);
    songALabel.setBounds(rowA);
    area.removeFromTop(6);

    auto rowB = area.removeFromTop(32);
    chooseBButton.setBounds(rowB.removeFromLeft(160));
    rowB.removeFromLeft(8);
    songBLabel.setBounds(rowB);
    area.removeFromTop(10);

    compareButton.setBounds(area.removeFromTop(36).withSizeKeepingCentre(160, 36));
    area.removeFromTop(8);

    statusLabel.setBounds(area.removeFromTop(20));
    area.removeFromTop(8);

    const int vizHeight = juce::jlimit(140, 220, area.getHeight() / 2);
    visualizer.setBounds(area.removeFromTop(vizHeight));
    area.removeFromTop(10);

    resultsBox.setBounds(area);
}

void CriticPanel::chooseSong(int index)
{
    fileChooser = std::make_unique<juce::FileChooser>(
        index == 0 ? "Select Song A" : "Select Song B",
        juce::File(),
        "*.wav;*.mp3;*.mid;*.midi");

    fileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, index](const juce::FileChooser& chooser) {
            auto file = chooser.getResult();
            if (file == juce::File{})
                return;

            if (index == 0)
            {
                songAFile = file;
                songALabel.setText("Song A: " + file.getFileName(), juce::dontSendNotification);
            }
            else
            {
                songBFile = file;
                songBLabel.setText("Song B: " + file.getFileName(), juce::dontSendNotification);
            }
        });
}

juce::File CriticPanel::resolveAamatiRoot()
{
    auto envRoot = juce::SystemStats::getEnvironmentVariable("AAMATI_ROOT", {});
    if (envRoot.isNotEmpty())
        return juce::File(envRoot);

    juce::String compiledRoot(AAMATI_SOURCE_ROOT);
    if (compiledRoot.isNotEmpty())
        return juce::File(compiledRoot);

    return juce::File::getCurrentWorkingDirectory();
}

juce::File CriticPanel::resolveCompareScript() const
{
    return resolveAamatiRoot().getChildFile("aamati_ml").getChildFile("compare_songs.py");
}

void CriticPanel::startComparison()
{
    if (!songAFile.existsAsFile() || !songBFile.existsAsFile())
    {
        statusLabel.setText("Choose two valid song files first.", juce::dontSendNotification);
        return;
    }

    if (isThreadRunning())
        return;

    compareButton.setEnabled(false);
    statusLabel.setText("Aamati is analyzing — watch the stages below.", juce::dontSendNotification);
    resultsBox.setText({}, juce::dontSendNotification);
    visualizer.startAnalyzing();

    startThread();
}

void CriticPanel::run()
{
    auto script = resolveCompareScript();
    if (!script.existsAsFile())
    {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<CriticPanel>(this)] {
            if (safe != nullptr)
                safe->handleProcessResult(false,
                    "compare_songs.py not found at expected location. Set the AAMATI_ROOT "
                    "environment variable to your Aamati repo checkout.");
        });
        return;
    }

    juce::StringArray args;
    args.add("python3");
    args.add(script.getFullPathName());
    args.add(songAFile.getFullPathName());
    args.add(songBFile.getFullPathName());
    args.add("--json");

    juce::ChildProcess process;
    if (!process.start(args))
    {
        juce::MessageManager::callAsync([safe = juce::Component::SafePointer<CriticPanel>(this)] {
            if (safe != nullptr)
                safe->handleProcessResult(false, "Failed to launch python3. Is it installed and on PATH?");
        });
        return;
    }

    auto output = process.readAllProcessOutput();
    process.waitForProcessToFinish(120000);

    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<CriticPanel>(this), output] {
        if (safe != nullptr)
            safe->handleProcessResult(true, output);
    });
}

void CriticPanel::applyParsedResult(const juce::var& parsed)
{
    float scoreA = 0.0f, scoreB = 0.0f;
    juce::String moodA = "unknown", moodB = "unknown";
    auto winnerIndex = (int) parsed.getProperty("winner_index", juce::var(-1));

    juce::String display;
    auto songsVar = parsed.getProperty("songs", juce::var());

    if (auto* songsArray = songsVar.getArray())
    {
        for (int i = 0; i < songsArray->size(); ++i)
        {
            auto song = songsArray->getReference(i);
            auto path = song.getProperty("path", juce::var()).toString();
            auto overall = (double) song.getProperty("score_overall", juce::var(0.0));
            auto feel = song.getProperty("emotional_character", juce::var()).toString();
            auto primary = song.getProperty("primary_mood", juce::var("unknown")).toString();
            auto secondary = song.getProperty("secondary_mood", juce::var("unknown")).toString();
            auto source = song.getProperty("mood_label_source", juce::var("")).toString();
            auto marker = (i == winnerIndex) ? "  <-- WINNER" : "";

            if (i == 0)
            {
                scoreA = (float) overall;
                moodA = primary;
            }
            else if (i == 1)
            {
                scoreB = (float) overall;
                moodB = primary;
            }

            display << "[" << (i + 1) << "] " << path << marker << "\n";
            display << "    Mix-quality score: " << juce::String(overall, 1) << "/100\n";
            display << "    Feel: " << feel << "\n";
            display << "    Mood: " << primary << " / " << secondary;
            if (source.isNotEmpty())
                display << " (" << source << ")";
            display << "\n\n";
        }
    }

    auto critique = parsed.getProperty("critique", juce::var()).toString();
    auto critiqueAvailable = (bool) parsed.getProperty("critic_available", juce::var(false));
    if (critiqueAvailable && critique.isNotEmpty())
        display << "Critic: " << critique;
    else
        display << "(LLM critic unavailable -- ranking is from the mix-quality score only.)";

    resultsBox.setText(display, juce::dontSendNotification);
    visualizer.showResults(scoreA, scoreB, moodA, moodB, winnerIndex);
}

void CriticPanel::handleProcessResult(bool success, const juce::String& outputOrError)
{
    compareButton.setEnabled(true);

    if (!success)
    {
        visualizer.showIdle();
        statusLabel.setText(outputOrError, juce::dontSendNotification);
        return;
    }

    auto parsed = juce::JSON::parse(outputOrError);
    if (!parsed.isObject())
    {
        visualizer.showIdle();
        statusLabel.setText("Could not parse compare_songs.py output. Is python3/its deps installed?",
                             juce::dontSendNotification);
        resultsBox.setText(outputOrError, juce::dontSendNotification);
        return;
    }

    auto errorVar = parsed.getProperty("error", juce::var());
    if (!errorVar.isVoid())
    {
        visualizer.showIdle();
        statusLabel.setText("Error: " + errorVar.toString(), juce::dontSendNotification);
        return;
    }

    statusLabel.setText("Analysis complete — scores and moods below.", juce::dontSendNotification);
    applyParsedResult(parsed);
}
