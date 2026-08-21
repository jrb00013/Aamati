#include "MainComponent.h"

MainComponent::MainComponent()
{
    formatManager.registerBasicFormats();
    setAudioChannels(0, 2);
    setSize(480, 120);

    addAndMakeVisible(openButton);
    openButton.onClick = [this] { openFile(); };

    statusLabel.setText("Idle — open a WAV file to play through the default output device.", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(statusLabel);
}

MainComponent::~MainComponent()
{
    shutdownAudio();
}

void MainComponent::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    transportSource.prepareToPlay(samplesPerBlockExpected, sampleRate);
}

void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();
    if (readerSource != nullptr)
        transportSource.getNextAudioBlock(bufferToFill);
}

void MainComponent::releaseResources()
{
    transportSource.releaseResources();
}

void MainComponent::resized()
{
    auto r = getLocalBounds().reduced(20);
    openButton.setBounds(r.removeFromTop(36).removeFromLeft(120));
    statusLabel.setBounds(r.withTrimmedTop(8));
}

void MainComponent::openFile()
{
    fileChooser = std::make_unique<juce::FileChooser>("Select WAV", juce::File{}, "*.wav");

    fileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& chooser) {
            auto f = chooser.getResult();
            if (f != juce::File{})
                loadChosenFile(f);
        });
}

void MainComponent::loadChosenFile(const juce::File& f)
{
    readerSource.reset();
    transportSource.stop();
    transportSource.setSource(nullptr);

    if (auto* reader = formatManager.createReaderFor(f))
    {
        readerSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);
        transportSource.setSource(readerSource.get(), 0, nullptr, reader->sampleRate);

        if (auto* dev = deviceManager.getCurrentAudioDevice())
            transportSource.prepareToPlay(dev->getCurrentBufferSizeSamples(), dev->getCurrentSampleRate());

        statusLabel.setText("Playing: " + f.getFileName(), juce::dontSendNotification);
        transportSource.start();
    }
}
