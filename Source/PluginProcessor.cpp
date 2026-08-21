#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ModelRunner.h"
#include "FeatureExtractor.h"
#include "ModelManifest.h"

#include <cmath>
#include <vector>
#include <string>
#include <iostream>

// Mood enum
enum class Mood {
    Calm,
    Tense,
    Explosive,
    Chill,
    Energetic,
    Suspenseful,
    Uplifting,
    Ominous,
    Romantic,
    Gritty,
    Dreamy,
    Frantic,
    Focused
};

Mood currentMood = Mood::Calm;

AamatiAudioProcessor::AamatiAudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    parameters(*this, nullptr, "Parameters", {
        std::make_unique<juce::AudioParameterFloat>(
            "highPass", "High Pass Frequency",
            juce::NormalisableRange<float>(20.0f, 5000.0f, 0.1f, 0.3f), 200.0f),
        std::make_unique<juce::AudioParameterFloat>(
            "lowPass", "Low Pass Frequency",
            juce::NormalisableRange<float>(5000.0f, 22000.0f, 0.1f, 0.3f), 12000.0f),
        std::make_unique<juce::AudioParameterBool>(
            "mlEnabled", "ML Processing Enabled", true),
        std::make_unique<juce::AudioParameterFloat>(
            "mlSensitivity", "ML Sensitivity",
            juce::NormalisableRange<float>(0.1f, 2.0f, 0.1f), 1.0f),
        std::make_unique<juce::AudioParameterBool>(
            "autotuneEnabled", "Autotune", false),
        std::make_unique<juce::AudioParameterChoice>(
            "autotuneKey", "Key",
            juce::StringArray{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}, 0),
        std::make_unique<juce::AudioParameterChoice>(
            "autotuneScale", "Scale",
            juce::StringArray{"Major","Natural Minor","Chromatic"}, 0),
        std::make_unique<juce::AudioParameterFloat>(
            "autotuneStrength", "Autotune Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 1.0f),
        std::make_unique<juce::AudioParameterFloat>(
            "autotuneSpeed", "Retune Speed",
            juce::NormalisableRange<float>(0.0f, 0.99f, 0.01f), 0.15f),
        std::make_unique<juce::AudioParameterBool>(
            "autotuneSpectral", "Spectral STFT", false)
    })
{
}

AamatiAudioProcessor::~AamatiAudioProcessor() {}

const juce::String AamatiAudioProcessor::getName() const {
    return JucePlugin_Name;
}

bool AamatiAudioProcessor::acceptsMidi() const { return false; }
bool AamatiAudioProcessor::producesMidi() const { return false; }
bool AamatiAudioProcessor::isMidiEffect() const { return false; }
double AamatiAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int AamatiAudioProcessor::getNumPrograms() { return 1; }
int AamatiAudioProcessor::getCurrentProgram() { return 0; }
void AamatiAudioProcessor::setCurrentProgram(int) {}
const juce::String AamatiAudioProcessor::getProgramName(int) { return {}; }
void AamatiAudioProcessor::changeProgramName(int, const juce::String&) {}

void AamatiAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    auto exeDir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    auto resourcesDir = exeDir.getChildFile("Resources");
    auto manifestFile = resourcesDir.getChildFile("models_manifest.json");
    auto fallbackModel = resourcesDir.getChildFile("groove_mood_model.onnx");

    juce::File modelFile = fallbackModel;
    std::vector<std::string> manifestLabels;

    if (auto manifest = ModelManifest::loadFromFile(manifestFile))
    {
        modelFile = manifest->resolveOnnxPath(manifestFile.getParentDirectory(), "groove_mood");
        for (const auto& entry : manifest->models)
        {
            if (entry.id == "groove_mood")
            {
                for (const auto& l : entry.labels)
                    manifestLabels.push_back(l.toStdString());
                break;
            }
        }
    }

    if (modelFile.exists())
    {
        modelRunner = std::make_unique<ModelRunner>(modelFile.getFullPathName().toStdString(), manifestLabels);
        DBG("ML Model loaded: " << modelFile.getFullPathName());
    }
    else
    {
        DBG("ML Model file not found: " << modelFile.getFullPathName());
    }

    featureExtractor = std::make_unique<FeatureExtractor>();
    pitchCorrector.prepare(sampleRate, samplesPerBlock);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels = static_cast<juce::uint32>(getTotalNumOutputChannels());

    processorChain.prepare(spec);
    
    updateFilters();
}

void AamatiAudioProcessor::updateFilters()
{
    auto highPassFreq = parameters.getRawParameterValue("highPass")->load();
    auto lowPassFreq = parameters.getRawParameterValue("lowPass")->load();
    
    // Update high-pass filter
    *processorChain.get<0>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeHighPass(
        getSampleRate(), highPassFreq);
    
    // Update low-pass filter
    *processorChain.get<1>().coefficients = *juce::dsp::IIR::Coefficients<float>::makeLowPass(
        getSampleRate(), lowPassFreq);
}

void AamatiAudioProcessor::releaseResources() {}

bool AamatiAudioProcessor::isBusesLayoutSupported(const juce::AudioProcessor::BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}


void AamatiAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    
    // Update filters if necessary
    updateFilters();
    
    // Create a dsp block for processing
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    // Process the DSP chain
    processorChain.process(context);

    const bool autotuneOn = parameters.getRawParameterValue("autotuneEnabled")->load() > 0.5f;

    int keyIdx = 0;
    int scaleIdx = 0;
    if (auto* p = parameters.getParameter("autotuneKey"))
        keyIdx = juce::jlimit(0, 11, (int) std::lround(p->convertFrom0to1(p->getValue())));
    if (auto* p = parameters.getParameter("autotuneScale"))
        scaleIdx = juce::jlimit(0, 2, (int) std::lround(p->convertFrom0to1(p->getValue())));
    const float atStrength = parameters.getRawParameterValue("autotuneStrength")->load();
    const float atSpeed = parameters.getRawParameterValue("autotuneSpeed")->load();
    const bool spectral = parameters.getRawParameterValue("autotuneSpectral")->load() > 0.5f;

    pitchCorrector.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), buffer.getNumSamples(),
                                 keyIdx, scaleIdx, atStrength, atSpeed, autotuneOn, spectral);
    
    // ML Processing
    bool mlEnabled = parameters.getRawParameterValue("mlEnabled")->load() > 0.5f;
    if (mlEnabled && modelRunner && modelRunner->isModelLoaded() && featureExtractor)
    {
        auto features = featureExtractor->extractFeaturesFromAudio(buffer, getSampleRate());
        
        if (features.has_value())
        {
            float sensitivity = parameters.getRawParameterValue("mlSensitivity")->load();
            applyMLProcessing(buffer, features.value(), sensitivity);
        }
    }
    
    // Mid/Side processing
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        // Get left and right channel samples
        float left = buffer.getSample(0, sample);
        float right = buffer.getSample(1, sample);
        
        // Compute mid and side components
        float mid = (left + right) * 0.5f;
        float side = (left - right) * 0.5f;
        
        // Reduce mid component to alter the stereo image
        mid *= 0.5f;
        
        // Reassign mid and side back to the left and right channels
        buffer.setSample(0, sample, mid + side); // Left channel
        buffer.setSample(1, sample, mid - side); // Right channel
    }

    // Midi messages are ignored for now
    (void)midiMessages;
}

void AamatiAudioProcessor::processBlock(juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midiMessages)
{
    // You can ignore processing if your plugin does not support double-precision processing
    juce::ignoreUnused(buffer, midiMessages);
}

bool AamatiAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AamatiAudioProcessor::createEditor() {
    return new AamatiAudioProcessorEditor(*this);
}

void AamatiAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void AamatiAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState.get() != nullptr) {
        parameters.replaceState(juce::ValueTree::fromXml(*xmlState));
        updateFilters(); // Apply the loaded parameters
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AamatiAudioProcessor();
}

void AamatiAudioProcessor::applyMLProcessing(juce::AudioBuffer<float>& buffer, const GrooveFeatures& features, float sensitivity)
{
    std::vector<float> featureArray = {
        static_cast<float>(features.tempo),
        static_cast<float>(features.swing),
        static_cast<float>(features.density),
        static_cast<float>(features.dynamicRange),
        static_cast<float>(features.energy)
    };

    std::string predictedMood = modelRunner->predict(featureArray);

    // Apply mood-based processing
    applyMoodProcessing(buffer, predictedMood, sensitivity);

    // Publish this buffer's prediction to the UI thread via the lock-free
    // double buffer -- never blocks, no allocation, safe to call every buffer.
    AudioThreadSnapshot snapshot;
    snapshot.setMoodName(predictedMood);
    snapshot.tempo = static_cast<float>(features.tempo);
    snapshot.swing = static_cast<float>(features.swing);
    snapshot.density = static_cast<float>(features.density);
    snapshot.dynamicRange = static_cast<float>(features.dynamicRange);
    snapshot.energy = static_cast<float>(features.energy);
    snapshot.modelLoaded = modelRunner->isModelLoaded();
    snapshot.hasFeatures = true;
    latestSnapshot.write(snapshot);

    // Debug output
    DBG("Predicted Mood: " << predictedMood);
}

void AamatiAudioProcessor::applyMoodProcessing(juce::AudioBuffer<float>& buffer, const std::string& mood, float sensitivity)
{
    // Apply different processing based on predicted mood
    if (mood == "energetic" || mood == "frantic")
    {
        // Add brightness and punch
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float sampleValue = buffer.getSample(channel, sample);
                // Apply slight saturation and high-frequency emphasis
                sampleValue = juce::jlimit(-1.0f, 1.0f, sampleValue * (1.0f + sensitivity * 0.1f));
                buffer.setSample(channel, sample, sampleValue);
            }
        }
    }
    else if (mood == "chill" || mood == "dreamy")
    {
        // Apply gentle filtering and reverb-like processing
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float sampleValue = buffer.getSample(channel, sample);
                // Apply gentle low-pass filtering effect
                sampleValue *= (1.0f - sensitivity * 0.05f);
                buffer.setSample(channel, sample, sampleValue);
            }
        }
    }
    else if (mood == "ominous" || mood == "suspenseful")
    {
        // Add dark character with low-end emphasis
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            {
                float sampleValue = buffer.getSample(channel, sample);
                // Apply slight low-frequency emphasis
                sampleValue *= (1.0f + sensitivity * 0.05f);
                buffer.setSample(channel, sample, sampleValue);
            }
        }
    }
}
