#include "ModelRunner.h"
#include <fstream>
#include <iostream>
#include <cmath>

ModelRunner::ModelRunner(const std::string& modelPath, const std::vector<std::string>& classLabelsIn)
    : env(ORT_LOGGING_LEVEL_WARNING, "Aamati"),
      modelLoaded(false)
{
    classLabels = classLabelsIn.empty() ? defaultMoodLabels() : classLabelsIn;
    loadModel(modelPath);
}

ModelRunner::~ModelRunner()
{
    unloadModel();
}

bool ModelRunner::loadModel(const std::string& modelPath)
{
    try
    {
        if (!validateModelFile(modelPath))
        {
            std::cerr << "Model file validation failed: " << modelPath << std::endl;
            return false;
        }

        Ort::SessionOptions sessionOptions;
        sessionOptions.SetIntraOpNumThreads(1);
        sessionOptions.SetGraphOptimizationLevel(ORT_ENABLE_BASIC);

        session = Ort::Session(env, modelPath.c_str(), sessionOptions);

        if (!validateModelStructure())
        {
            std::cerr << "Model structure validation failed" << std::endl;
            return false;
        }

        initializeModel();
        modelLoaded = true;

        std::cout << "Model loaded successfully: " << modelPath << std::endl;
        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error loading model: " << e.what() << std::endl;
        modelLoaded = false;
        return false;
    }
}

bool ModelRunner::validateModelFile(const std::string& modelPath)
{
    std::ifstream file(modelPath, std::ios::binary);
    if (!file.good())
    {
        std::cerr << "Model file does not exist or is not readable: " << modelPath << std::endl;
        return false;
    }

    file.seekg(0, std::ios::end);
    const auto fileSize = file.tellg();
    if (fileSize < 256)
    {
        std::cerr << "Model file too small: " << fileSize << " bytes" << std::endl;
        return false;
    }

    return true;
}

bool ModelRunner::validateModelStructure()
{
    try
    {
        Ort::AllocatorWithDefaultOptions allocator;

        if (session.GetInputCount() < 1 || session.GetOutputCount() < 1)
        {
            std::cerr << "Model must have at least one input and one output tensor." << std::endl;
            return false;
        }

        auto inputTypeInfo = session.GetInputTypeInfo(0);
        auto inputTensorInfo = inputTypeInfo.GetTensorTypeAndShapeInfo();
        auto inputShape = inputTensorInfo.GetShape();

        if (inputShape.size() != 2)
        {
            std::cerr << "Expected 2D input [batch, features], got rank " << inputShape.size() << std::endl;
            return false;
        }

        if (inputShape[1] <= 0)
        {
            std::cerr << "Invalid input feature dimension." << std::endl;
            return false;
        }

        inputFeatureCount = static_cast<int>(inputShape[1]);

        auto outputTypeInfo = session.GetOutputTypeInfo(0);
        auto outputTensorInfo = outputTypeInfo.GetTensorTypeAndShapeInfo();
        auto outputShape = outputTensorInfo.GetShape();

        if (outputShape.size() != 2 || outputShape[1] <= 0)
        {
            std::cerr << "Expected 2D output [batch, classes]." << std::endl;
            return false;
        }

        outputClassCount = static_cast<int>(outputShape[1]);

        if (!classLabels.empty() && static_cast<int>(classLabels.size()) != outputClassCount)
        {
            std::cerr << "Manifest labels (" << classLabels.size() << ") != model output (" << outputClassCount << ")" << std::endl;
            classLabels = defaultMoodLabels();
        }

        if (static_cast<int>(classLabels.size()) != outputClassCount)
            classLabels.resize(static_cast<size_t>(outputClassCount), "class");

        return true;
    }
    catch (const std::exception& e)
    {
        std::cerr << "Model structure validation error: " << e.what() << std::endl;
        return false;
    }
}

void ModelRunner::unloadModel()
{
    modelLoaded = false;
}

void ModelRunner::initializeModel()
{
    Ort::AllocatorWithDefaultOptions allocator;

    auto inputNamePtr = session.GetInputNameAllocated(0, allocator);
    inputName = inputNamePtr.get();

    auto outputNamePtr = session.GetOutputNameAllocated(0, allocator);
    outputName = outputNamePtr.get();
}

std::vector<std::string> ModelRunner::defaultMoodLabels() const
{
    return {
        "chill", "energetic", "suspenseful", "uplifting", "ominous",
        "romantic", "gritty", "dreamy", "frantic", "focused"
    };
}

std::string ModelRunner::predict(const std::vector<float>& features)
{
    if (!modelLoaded)
    {
        std::cerr << "Model not loaded" << std::endl;
        return "model_not_loaded";
    }

    if (!validateInputFeatures(features))
    {
        std::cerr << "Invalid input features" << std::endl;
        return "invalid_input";
    }

    try
    {
        std::vector<int64_t> dims = {1, static_cast<int64_t>(features.size())};

        Ort::AllocatorWithDefaultOptions allocator;
        auto memory_info = Ort::MemoryInfo::CreateCpu(OrtDeviceAllocator, OrtMemTypeCPU);

        std::vector<float> featCopy = features;

        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            memory_info,
            featCopy.data(),
            featCopy.size(),
            dims.data(),
            dims.size());

        const char* inputNames[] = {inputName.c_str()};
        const char* outputNames[] = {outputName.c_str()};

        auto outputTensors = session.Run(Ort::RunOptions{nullptr},
                                         inputNames, &inputTensor, 1,
                                         outputNames, 1);

        if (outputTensors.empty())
        {
            std::cerr << "No output from model" << std::endl;
            return "no_output";
        }

        float* outData = outputTensors.front().GetTensorMutableData<float>();

        int bestIdx = 0;
        float bestScore = outData[0];

        for (int i = 1; i < outputClassCount; ++i)
        {
            if (outData[i] > bestScore)
            {
                bestScore = outData[i];
                bestIdx = i;
            }
        }

        if (bestScore < 0.05f)
            return "low_confidence";

        if (bestIdx >= 0 && bestIdx < outputClassCount && bestIdx < (int)classLabels.size())
        {
            std::cout << "Predicted: " << classLabels[static_cast<size_t>(bestIdx)] << " (" << bestScore << ")" << std::endl;
            return classLabels[static_cast<size_t>(bestIdx)];
        }

        return "unknown";
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error during prediction: " << e.what() << std::endl;
        return "prediction_error";
    }
}

bool ModelRunner::validateInputFeatures(const std::vector<float>& features)
{
    if (static_cast<int>(features.size()) != inputFeatureCount)
        return false;

    for (float f : features)
    {
        if (!std::isfinite(f))
            return false;
    }

    if (inputFeatureCount == 5)
    {
        if (features[0] < 20.0f || features[0] > 300.0f)
            return false;
        for (int i = 1; i < 5; ++i)
            if (features[static_cast<size_t>(i)] < -1.0e6f || features[static_cast<size_t>(i)] > 1.0e6f)
                return false;
    }

    return true;
}

std::vector<float> ModelRunner::predictProbabilities(const std::vector<float>& features)
{
    if (!modelLoaded)
        return {};

    try
    {
        std::vector<int64_t> dims = {1, static_cast<int64_t>(features.size())};
        Ort::AllocatorWithDefaultOptions allocator;
        auto memory_info = Ort::MemoryInfo::CreateCpu(OrtDeviceAllocator, OrtMemTypeCPU);

        std::vector<float> featCopy = features;

        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            memory_info,
            featCopy.data(),
            featCopy.size(),
            dims.data(),
            dims.size());

        const char* inputNames[] = {inputName.c_str()};
        const char* outputNames[] = {outputName.c_str()};

        auto outputTensors = session.Run(Ort::RunOptions{nullptr},
                                         inputNames, &inputTensor, 1,
                                         outputNames, 1);

        float* outData = outputTensors.front().GetTensorMutableData<float>();
        return std::vector<float>(outData, outData + outputClassCount);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error during probability prediction: " << e.what() << std::endl;
        return {};
    }
}
