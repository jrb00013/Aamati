cmake_minimum_required(VERSION 3.15)

project(Aamati VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
if(EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE-build)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        7.0.12
    )
    FetchContent_MakeAvailable(JUCE)
endif()

add_subdirectory(midifile midifile_build)
# midifile's own CMakeLists doesn't request PIC, but it's linked into the
# VST3 shared object (Aamati.so), which requires every static lib it pulls
# in to be position-independent -- set it here rather than patching the
# third-party submodule.
set_target_properties(midifile PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ONNX Runtime: use local onnxruntime/ if present, else download Microsoft prebuilt (Linux x64).
set(ORT_VERSION "1.16.3")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/onnxruntime/CMakeLists.txt")
    add_subdirectory(onnxruntime)
    set(AAMATI_ONNX_LIB onnxruntime)
else()
    set(ORT_DIR "${CMAKE_BINARY_DIR}/onnxruntime-linux-x64-${ORT_VERSION}")
    set(ORT_TGZ "${CMAKE_BINARY_DIR}/onnxruntime-linux-x64-${ORT_VERSION}.tgz")
    set(ORT_URL "https://github.com/microsoft/onnxruntime/releases/download/v${ORT_VERSION}/onnxruntime-linux-x64-${ORT_VERSION}.tgz")
    if(NOT EXISTS "${ORT_DIR}/include/onnxruntime_cxx_api.h")
        message(STATUS "Downloading ONNX Runtime ${ORT_VERSION} prebuilt...")
        file(DOWNLOAD "${ORT_URL}" "${ORT_TGZ}" SHOW_PROGRESS TLS_VERIFY ON)
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E tar xzf "${ORT_TGZ}"
            WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
            COMMAND_ERROR_IS_FATAL ANY)
    endif()
    if(NOT EXISTS "${ORT_DIR}/lib/libonnxruntime.so")
        message(FATAL_ERROR "ONNX Runtime extract failed; expected ${ORT_DIR}/lib/libonnxruntime.so")
    endif()
    add_library(onnxruntime_prebuilt SHARED IMPORTED)
    set_target_properties(onnxruntime_prebuilt PROPERTIES
        IMPORTED_LOCATION "${ORT_DIR}/lib/libonnxruntime.so")
    set(AAMATI_ONNX_LIB onnxruntime_prebuilt)
    set(AAMATI_ONNX_INCLUDE "${ORT_DIR}/include")
endif()

# === Plugin target ===
juce_add_plugin(Aamati
    COMPANY_NAME "Aamati Productions"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Amat
    PLUGIN_CODE Amt1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Aamati"
    BUNDLE_ID "com.AamatiProductions.Aamati")

juce_generate_juce_header(Aamati)

set(AAMATI_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ModelRunner.cpp
    Source/ModelManifest.cpp
    Source/FeatureExtractor.cpp
    Source/ModernUI.cpp
    Source/EmotionalOptimizer.cpp
    Source/GrooveShaper.cpp
    Source/AIMidiGenerator.cpp
    Source/YinPitchTracker.cpp
    Source/GranularPitchShifter.cpp
    Source/StftPitchShifter.cpp
    Source/PitchCorrector.cpp
    Source/CriticPanel.cpp)

target_sources(Aamati PRIVATE ${AAMATI_SOURCES})

target_compile_definitions(Aamati PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=0)

target_link_libraries(Aamati
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_dsp
        midifile
        ${AAMATI_ONNX_LIB}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

target_compile_definitions(Aamati PRIVATE
    JUCE_DSP=1
    AAMATI_SOURCE_ROOT="${CMAKE_CURRENT_SOURCE_DIR}")

target_include_directories(Aamati PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/midifile/include")

if(DEFINED AAMATI_ONNX_INCLUDE)
    target_include_directories(Aamati PRIVATE "${AAMATI_ONNX_INCLUDE}")
endif()

if(UNIX)
    target_link_libraries(Aamati PRIVATE pthread dl)
endif()

set(RES_DIR "${CMAKE_CURRENT_BINARY_DIR}/Resources")
file(MAKE_DIRECTORY ${RES_DIR})

set(MODEL_ONNX "${CMAKE_CURRENT_SOURCE_DIR}/aamati_ml/models/trained/groove_mood_model.onnx")
set(MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/aamati_ml/models_manifest.json")

add_custom_command(
    TARGET Aamati POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MODEL_ONNX} ${RES_DIR}/groove_mood_model.onnx
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${MANIFEST} ${RES_DIR}/models_manifest.json
)

if(DEFINED ORT_DIR AND EXISTS "${ORT_DIR}/lib/libonnxruntime.so")
    add_custom_command(
        TARGET Aamati POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ORT_DIR}/lib/libonnxruntime.so"
            $<TARGET_FILE_DIR:Aamati>/libonnxruntime.so)
endif()

# === Standalone DAW shell (minimal: device + WAV playback) ===
juce_add_gui_app(AamatiStudio
    PRODUCT_NAME "Aamati Studio"
    VERSION 0.1.0
    COMPANY_NAME "Aamati Productions"
    BUNDLE_ID com.AamatiProductions.AamatiStudio)

juce_generate_juce_header(AamatiStudio)

target_sources(AamatiStudio PRIVATE
    Source/daw/Main.cpp
    Source/daw/MainComponent.cpp)

target_compile_definitions(AamatiStudio PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(AamatiStudio
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(UNIX)
    target_link_libraries(AamatiStudio PRIVATE pthread dl)
endif()
