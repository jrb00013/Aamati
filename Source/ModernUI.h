#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>
#include <vector>
#include <map>
#include <string>

/**
 * Full DAW-style shell for Aamati: module rail, timeline workspace,
 * inspector, mix strip, transport, and status bar.
 */
class ModernUI : public juce::Component,
                 private juce::Timer
{
public:
    struct UIStyle
    {
        juce::Colour background = juce::Colour(0xff07090e);
        juce::Colour backgroundDeep = juce::Colour(0xff030406);
        juce::Colour surface = juce::Colour(0xff121722);
        juce::Colour surfaceElevated = juce::Colour(0xff1a2230);
        juce::Colour primary = juce::Colour(0xffd4a574);
        juce::Colour primaryBright = juce::Colour(0xfff0c995);
        juce::Colour secondary = juce::Colour(0xffc5cad6);
        juce::Colour muted = juce::Colour(0xff7d8699);
        juce::Colour accent = juce::Colour(0xff5eead4);
        juce::Colour accentDim = juce::Colour(0xff2d9b8a);
        juce::Colour success = juce::Colour(0xff6ee7a0);
        juce::Colour warning = juce::Colour(0xfff0c995);
        juce::Colour error = juce::Colour(0xfff08080);
        juce::Colour borderSubtle = juce::Colour(0xff2a3344);
        juce::Colour glow = juce::Colour(0xd4a574).withAlpha(0.12f);
        juce::Colour timelineGrid = juce::Colour(0xff1e2633);

        float cornerRadius = 10.0f;
        float borderWidth = 1.0f;
        juce::Font titleFont = juce::Font(juce::FontOptions(24.0f).withStyle("Bold"));
        juce::Font subtitleFont = juce::Font(juce::FontOptions(10.5f).withStyle("Regular"));
        juce::Font bodyFont = juce::Font(juce::FontOptions(13.5f));
        juce::Font smallFont = juce::Font(juce::FontOptions(11.5f));
        juce::Font monoFont = juce::Font(juce::FontOptions(13.0f).withStyle("Bold"));
    };

    struct MoodDisplay
    {
        std::string primaryMood = "unknown";
        std::string secondaryMood = "unknown";
        float confidence = 0.0f;
        std::vector<std::string> tags;
        std::string analysis = "Analyzing...";
    };

    ModernUI();
    ~ModernUI() override;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent& event) override;

    void updateMoodDisplay(const MoodDisplay& mood);
    void setMoodAnalysis(const std::string& analysis);

    void showFeaturePanel(const std::string& featureName);
    void hideFeaturePanel();
    void toggleAdvancedFeatures();

    void onUploadMIDI();
    void onDownloadReport();

    std::function<void()> onEmotionalOptimization;
    std::function<void()> onGrooveShaping;
    std::function<void()> onInstrumentation;
    std::function<void()> onMelodicContour;
    std::function<void()> onHarmonicDensity;
    std::function<void()> onFillOrnament;
    std::function<void()> onAIMidiGeneration;
    std::function<void()> onKeyTempoDetection;
    std::function<void()> onVisualAnalysis;
    std::function<void()> onMoodRemixing;
    std::function<void()> onMasteringTools;
    std::function<void()> onGrooveHumanization;
    std::function<void()> onDynamicBalancing;

private:
    void timerCallback() override;

    UIStyle style;

    juce::Component headerPanel;
    juce::Component moodPanel;
    juce::Component editToolbar;
    juce::Viewport navViewport;
    juce::Component navContent;
    juce::Component trackListPanel;
    juce::Component featurePanel;
    juce::Component rightInspector;
    juce::Component controlPanel;
    juce::Component transportRow;
    juce::Component statusPanel;

    static constexpr int kMixerChannels = 8;

    juce::ComboBox gridCombo;
    juce::ToggleButton snapToggle;
    juce::ToggleButton metronomeToggle;
    juce::TextButton quantizeButton;
    juce::TextButton drawToolButton;
    juce::Label editToolbarLabel;

    juce::Label trackListTitle;
    std::array<juce::Label, kMixerChannels> trackNameLabels;
    std::array<juce::TextButton, kMixerChannels> trackMuteButtons;
    std::array<juce::TextButton, kMixerChannels> trackSoloButtons;
    std::array<juce::TextButton, kMixerChannels> trackArmButtons;

    juce::Label mixerConsoleLabel;
    std::array<juce::Slider, kMixerChannels> channelFaders;
    std::array<juce::Slider, kMixerChannels> channelPans;
    std::array<juce::Label, kMixerChannels> channelIndexLabels;
    juce::Slider masterFader;
    juce::Slider masterPan;
    juce::Label masterLabel;

    juce::Label titleLabel;
    juce::Label subtitleLabel;
    juce::Label sessionLabel;
    juce::Label bpmHeaderLabel;
    juce::TextButton uploadButton;
    juce::TextButton downloadButton;
    juce::TextButton settingsButton;

    juce::Label navSec1;
    juce::Label navSec2;
    juce::Label navSec3;

    juce::Label moodTitleLabel;
    juce::Label primaryMoodLabel;
    juce::Label secondaryMoodLabel;
    juce::Label confidenceLabel;
    juce::Label tagsLabel;
    juce::Label analysisLabel;
    juce::ProgressBar moodProgressBar;

    juce::Label inspectorTitleLabel;
    juce::Label keyReadoutLabel;
    juce::Label tempoReadoutLabel;
    juce::Label phaseReadoutLabel;

    juce::Slider macroMixSlider;
    juce::Slider macroToneSlider;
    juce::Slider macroDynamicsSlider;
    juce::Slider macroSpaceSlider;
    juce::Label macroStripTitle;
    juce::Label macroMixLabel;
    juce::Label macroToneLabel;
    juce::Label macroDynamicsLabel;
    juce::Label macroSpaceLabel;

    juce::TextButton transportPlay;
    juce::TextButton transportStop;
    juce::TextButton transportLoop;
    juce::TextButton transportRecord;
    juce::Label timecodeLabel;
    juce::Label transportHintLabel;

    juce::Label statusMainLabel;
    juce::Label versionLabel;

    struct FeatureButton
    {
        juce::TextButton button;
        std::string name;
        std::string description;
        juce::Colour color;
        bool isActive = false;
    };

    std::vector<FeatureButton> featureButtons;
    std::map<std::string, juce::Component*> featurePanels;
    juce::Component* activeFeaturePanel = nullptr;

    bool showAdvancedFeatures = false;
    MoodDisplay currentMood;

    juce::Rectangle<int> zoneTimeline;
    juce::Rectangle<int> zoneDetail;
    float playheadPhase = 0.0f;
    float meterL = 0.35f;
    float meterR = 0.42f;
    bool hasShownInitialPanel = false;

    struct ModernUILookAndFeel;
    std::unique_ptr<ModernUILookAndFeel> lookAndFeel;

    void setupUI();
    void createFeatureButtons();
    void createFeaturePanels();
    void updateFeatureButtonStates();
    void layoutNavRail();

    void drawAmbientBackground(juce::Graphics& g) const;
    void drawPanelCard(juce::Graphics& g, juce::Rectangle<int> bounds, bool accentStripe) const;
    void drawTimelineWorkspace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawInspectorFace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawTransportFace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawMixStripBackdrop(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawTrackListLanes(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawEditToolbarLine(juce::Graphics& g, juce::Rectangle<int> bounds) const;

    void createEmotionalOptimizationPanel();
    void createGrooveShapingPanel();
    void createInstrumentationPanel();
    void createMelodicContourPanel();
    void createHarmonicDensityPanel();
    void createFillOrnamentPanel();
    void createAIMidiGenerationPanel();
    void createKeyTempoDetectionPanel();
    void createVisualAnalysisPanel();
    void createMoodRemixingPanel();
    void createMasteringToolsPanel();
    void createGrooveHumanizationPanel();
    void createDynamicBalancingPanel();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModernUI)
};
