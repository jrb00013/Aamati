#include "ModelManifest.h"

std::optional<ModelManifest> ModelManifest::loadFromFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return std::nullopt;

    auto parsed = juce::JSON::parse(file.loadFileAsString());
    if (parsed.isVoid())
        return std::nullopt;

    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return std::nullopt;

    ModelManifest m;
    m.version = static_cast<int>(root->getProperty("version"));

    if (auto* arr = root->getProperty("models").getArray())
    {
        for (const auto& item : *arr)
        {
            if (auto* o = item.getDynamicObject())
            {
                ManifestModelEntry e;
                e.id = o->getProperty("id").toString();
                e.file = o->getProperty("file").toString();
                e.type = o->getProperty("type").toString();

                if (auto* labels = o->getProperty("labels").getArray())
                {
                    for (const auto& l : *labels)
                        e.labels.push_back(l.toString());
                }
                m.models.push_back(std::move(e));
            }
        }
    }

    return m;
}

juce::File ModelManifest::resolveOnnxPath(const juce::File& manifestDir, const juce::String& modelId) const
{
    for (const auto& e : models)
    {
        if (e.id == modelId)
            return manifestDir.getChildFile(e.file);
    }

    if (!models.empty())
        return manifestDir.getChildFile(models.front().file);

    return {};
}
