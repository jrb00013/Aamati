#pragma once

#include <onnxruntime_cxx_api.h>
#include <string>
#include <array>
#include <vector>

class ModelRunner {
public:
    explicit ModelRunner(const std::string& modelPath,
                         const std::vector<std::string>& classLabels = {});

    ~ModelRunner();

    /** Feature vector size must match ONNX input dim[1]. */
    std::string predict(const std::vector<float>& features);

    std::vector<float> predictProbabilities(const std::vector<float>& features);

    bool isModelLoaded() const { return modelLoaded; }

    int getInputFeatureCount() const { return inputFeatureCount; }
    int getOutputClassCount() const { return outputClassCount; }

    bool loadModel(const std::string& modelPath);
    void unloadModel();

private:
    Ort::Env env;
    Ort::Session session{nullptr};
    std::string inputName;
    std::string outputName;
    bool modelLoaded = false;

    int inputFeatureCount = 5;
    int outputClassCount = 10;
    std::vector<std::string> classLabels;

    void initializeModel();
    bool validateModelFile(const std::string& modelPath);
    bool validateModelStructure();
    bool validateInputFeatures(const std::vector<float>& features);
    std::vector<std::string> defaultMoodLabels() const;
};
