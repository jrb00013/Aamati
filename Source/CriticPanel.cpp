#include "CriticPanel.h"

#ifndef AAMATI_SOURCE_ROOT
#define AAMATI_SOURCE_ROOT ""
#endif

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

    resultsBox.setMultiLine(true);
    resultsBox.setReadOnly(true);
    resultsBox.setScrollbarsShown(true);
    resultsBox.setCaretVisible(false);
    resultsBox.setFont(juce::Font(juce::FontOptions(13.0f)));
    addAndMakeVisible(resultsBox);
}

CriticPanel::~CriticPanel()
{
    stopThread(4000);
}

void CriticPanel::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff151922));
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

    resultsBox.setBounds(area);
}

void CriticPanel::chooseSong(int index)
{
    fileChooser = std::make_unique<juce::FileChooser>(
        index == 0 ? "Select Song A" : "Select Song B", juce::File(), "*.wav;*.mp3");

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
    statusLabel.setText("Comparing... this can take up to 30 seconds.", juce::dontSendNotification);
    resultsBox.setText({}, juce::dontSendNotification);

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

void CriticPanel::handleProcessResult(bool success, const juce::String& outputOrError)
{
    compareButton.setEnabled(true);

    if (!success)
    {
        statusLabel.setText(outputOrError, juce::dontSendNotification);
        return;
    }

    auto parsed = juce::JSON::parse(outputOrError);
    if (!parsed.isObject())
    {
        statusLabel.setText("Could not parse compare_songs.py output. Is python3/its deps installed?",
                             juce::dontSendNotification);
        resultsBox.setText(outputOrError, juce::dontSendNotification);
        return;
    }

    auto errorVar = parsed.getProperty("error", juce::var());
    if (!errorVar.isVoid())
    {
        statusLabel.setText("Error: " + errorVar.toString(), juce::dontSendNotification);
        return;
    }

    statusLabel.setText("Comparison complete.", juce::dontSendNotification);

    juce::String display;
    auto songsVar = parsed.getProperty("songs", juce::var());
    auto winnerIndex = (int) parsed.getProperty("winner_index", juce::var(-1));

    if (auto* songsArray = songsVar.getArray())
    {
        for (int i = 0; i < songsArray->size(); ++i)
        {
            auto song = songsArray->getReference(i);
            auto path = song.getProperty("path", juce::var()).toString();
            auto overall = (double) song.getProperty("score_overall", juce::var(0.0));
            auto feel = song.getProperty("emotional_character", juce::var()).toString();
            auto marker = (i == winnerIndex) ? "  <-- WINNER" : "";

            display << "[" << (i + 1) << "] " << path << marker << "\n";
            display << "    Mix-quality score: " << juce::String(overall, 1) << "/100\n";
            display << "    Feel: " << feel << "\n\n";
        }
    }

    auto critique = parsed.getProperty("critique", juce::var()).toString();
    auto critiqueAvailable = (bool) parsed.getProperty("critic_available", juce::var(false));
    if (critiqueAvailable && critique.isNotEmpty())
        display << "Critic: " << critique;
    else
        display << "(LLM critic unavailable -- ranking is from the mix-quality score only.)";

    resultsBox.setText(display, juce::dontSendNotification);
}
