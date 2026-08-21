#pragma once

#include <JuceHeader.h>
#include <array>
#include <memory>
#include <vector>
#include <map>
#include <string>

/**
 * Workstation shell (Bitwig / Ableton–inspired): left access dock (browser + modules),
 * tracks, central arrange/edit views, right inspector, mixer dock, transport, status.
 */
class ModernUI : public juce::Component,
                 private juce::Timer
{
public:
    struct UIStyle
    {
        juce::Colour background = juce::Colour(0xff0b0d12);
        juce::Colour backgroundDeep = juce::Colour(0xff050608);
        juce::Colour surface = juce::Colour(0xff151922);
        juce::Colour surfaceElevated = juce::Colour(0xff1e232d);
        juce::Colour primary = juce::Colour(0xffff6b35);
        juce::Colour primaryBright = juce::Colour(0xffff9f7a);
        juce::Colour secondary = juce::Colour(0xffd8dce6);
        juce::Colour muted = juce::Colour(0xff8b92a3);
        juce::Colour accent = juce::Colour(0xff3dd9c3);
        juce::Colour accentDim = juce::Colour(0xff2d9b8a);
        juce::Colour success = juce::Colour(0xff6ee7a0);
        juce::Colour warning = juce::Colour(0xfff0c995);
        juce::Colour error = juce::Colour(0xfff08080);
        juce::Colour borderSubtle = juce::Colour(0xff2a3344);
        juce::Colour glow = juce::Colour(0xffff6b35).withAlpha(0.14f);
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
    void paintOverChildren(juce::Graphics& g) override;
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

    enum class WorkspaceView
    {
        session,
        piano,
        mixer,
        pool
    };

    void setWorkspaceView(WorkspaceView v);

    UIStyle style;

    juce::Component menuBarPanel;
    juce::TextButton menuFile;
    juce::TextButton menuEdit;
    juce::TextButton menuView;
    juce::TextButton menuTrack;
    juce::TextButton menuOptions;
    juce::TextButton menuHelp;

    juce::Component workspaceTabBar;
    juce::TextButton tabSession;
    juce::TextButton tabPiano;
    juce::TextButton tabMixer;
    juce::TextButton tabPool;

    juce::TabbedComponent leftDockTabs { juce::TabbedButtonBar::TabsAtTop };
    juce::Component browserTabContent;
    juce::Component modulesTabContainer;
    juce::Label browserSectionLabel;
    juce::Label browserSearchLabel;
    juce::ListBox browserListBox;
    std::unique_ptr<juce::ListBoxModel> browserListModel;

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
    juce::Label cpuLabel;
    juce::Label dspLabel;
    juce::Label latencyLabel;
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
    double moodProgressValue = 0.0;
    juce::ProgressBar moodProgressBar { moodProgressValue };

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
    juce::Label hintLabel;
    juce::Label versionLabel;

    struct FeatureButton
    {
        std::unique_ptr<juce::TextButton> button;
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
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::Rectangle<int> zoneTimeline;
    juce::Rectangle<int> zoneDetail;
    juce::Rectangle<int> zoneCenterAlt;
    WorkspaceView workspaceView = WorkspaceView::session;
    std::array<float, kMixerChannels> channelMeterLevels {};
    std::array<juce::Rectangle<int>, kMixerChannels> channelMeterZones {};
    juce::Rectangle<int> masterMeterZone;

    float playheadPhase = 0.0f;
    float meterL = 0.35f;
    float meterR = 0.42f;
    int uiAnimTick = 0;
    int lastLeftDockTabIndex = -1;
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
    void drawMenuBarChrome(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawPianoRollWorkspace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawMixerWorkspace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawMediaPoolWorkspace(juce::Graphics& g, juce::Rectangle<int> bounds) const;
    void drawMixerChannelMeters(juce::Graphics& g) const;
    void refreshTabColours();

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
    void createSongComparisonPanel();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModernUI)
};
