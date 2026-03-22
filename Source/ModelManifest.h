#pragma once

#include <JuceHeader.h>
#include <optional>
#include <vector>
#include <string>

struct ManifestModelEntry
{
    juce::String id;
    juce::String file;
    juce::String type;
    std::vector<juce::String> labels;
};

struct ModelManifest
{
    int version = 1;
    std::vector<ManifestModelEntry> models;

    static std::optional<ModelManifest> loadFromFile(const juce::File& file);
    juce::File resolveOnnxPath(const juce::File& manifestDir, const juce::String& modelId) const;
};
