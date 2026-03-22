#include "ModernUI.h"
#include <cmath>

namespace
{
struct DetailPanel : public juce::Component
{
    std::function<void(juce::Rectangle<int>)> onLayout;
    void resized() override
    {
        if (onLayout)
            onLayout(getLocalBounds());
    }
};
} // namespace

struct ModernUI::ModernUILookAndFeel : juce::LookAndFeel_V4
{
    ModernUI& ui;

    explicit ModernUILookAndFeel(ModernUI& owner) : ui(owner)
    {
        setColour(juce::TextButton::buttonColourId, ui.style.surfaceElevated);
        setColour(juce::TextButton::textColourOffId, ui.style.muted);
        setColour(juce::TextButton::textColourOnId, ui.style.primaryBright);
        setColour(juce::ComboBox::backgroundColourId, ui.style.surfaceElevated);
        setColour(juce::ComboBox::textColourId, ui.style.secondary);
        setColour(juce::ComboBox::outlineColourId, ui.style.borderSubtle);
        setColour(juce::PopupMenu::backgroundColourId, ui.style.surface);
        setColour(juce::PopupMenu::textColourId, ui.style.secondary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, ui.style.primary.withAlpha(0.2f));
        setColour(juce::PopupMenu::highlightedTextColourId, ui.style.primaryBright);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                              bool isHighlighted, bool isDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = (button.getParentComponent() == &ui.transportRow) ? 6.0f : 8.0f;
        juce::Colour base = backgroundColour;
        if (isDown)
            base = base.darker(0.12f);
        else if (isHighlighted)
            base = base.brighter(0.14f);

        juce::ColourGradient grad(base.brighter(0.06f), 0.0f, bounds.getY(),
                                  base.darker(0.18f), 0.0f, bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        const bool selected = (backgroundColour != ui.style.surfaceElevated)
                              && (backgroundColour != ui.style.surface);
        auto border = (selected || button.getToggleState())
                          ? ui.style.primary.withAlpha(0.45f)
                          : ui.style.borderSubtle;
        g.setColour(border);
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        if (isHighlighted && !isDown)
        {
            g.setColour(ui.style.glow);
            g.drawRoundedRectangle(bounds.reduced(1.0f), corner - 0.5f, 1.5f);
        }
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.0f, 0.0f, (float) width, (float) height).reduced(0.5f);
        juce::ColourGradient grad(ui.style.surfaceElevated.brighter(0.04f), 0.0f, bounds.getY(),
                                  ui.style.surface.darker(0.05f), 0.0f, bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 7.0f);
        g.setColour(ui.style.borderSubtle);
        g.drawRoundedRectangle(bounds, 7.0f, 1.0f);

        juce::Rectangle<int> arrowZone(buttonX, buttonY, buttonW, buttonH);
        juce::Path p;
        p.addTriangle((float) arrowZone.getCentreX() - 4.0f, (float) arrowZone.getCentreY() - 2.0f,
                      (float) arrowZone.getCentreX() + 4.0f, (float) arrowZone.getCentreY() - 2.0f,
                      (float) arrowZone.getCentreX(), (float) arrowZone.getCentreY() + 3.0f);
        g.setColour(ui.style.primary);
        g.fillPath(p);

        g.setColour(ui.style.secondary);
        g.setFont(ui.style.smallFont);
        auto textArea = juce::Rectangle<int>(8, 2, juce::jmax(8, buttonX - 12), height - 4);
        g.drawFittedText(box.getText(), textArea, juce::Justification::centredLeft, 1);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override
    {
        auto radius = juce::jmin(width, height) * 0.5f - 4.0f;
        auto cx = (float) x + (float) width * 0.5f;
        auto cy = (float) y + (float) height * 0.5f;
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        g.setColour(ui.style.surface.darker(0.2f));
        g.fillEllipse(cx - radius - 1.0f, cy - radius - 1.0f, (radius + 1.0f) * 2.0f, (radius + 1.0f) * 2.0f);

        juce::ColourGradient knobGrad(ui.style.surfaceElevated.brighter(0.08f), cx, cy - radius * 0.4f,
                                      ui.style.surface.darker(0.1f), cx, cy + radius * 0.6f, true);
        g.setGradientFill(knobGrad);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        juce::Path arc;
        arc.addCentredArc(cx, cy, radius - 3.0f, radius - 3.0f, 0.0f, rotaryStartAngle, angle, true);
        g.setColour(ui.style.accent);
        g.strokePath(arc, juce::PathStrokeType(3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path tick;
        auto len = radius * 0.55f;
        tick.addRoundedRectangle(-2.0f, -len, 4.0f, len, 1.0f);
        tick.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(ui.style.primaryBright);
        g.fillPath(tick);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                          float minSliderPos, float maxSliderPos,
                          juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style == juce::Slider::LinearVertical || style == juce::Slider::LinearBarVertical)
        {
            juce::ignoreUnused(slider);
            auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height).reduced(3.0f);
            const float t = (sliderPos - minSliderPos) / juce::jmax(1.0e-6f, maxSliderPos - minSliderPos);
            g.setColour(ui.style.surface.darker(0.25f));
            g.fillRoundedRectangle(bounds, 4.0f);
            g.setColour(ui.style.borderSubtle);
            g.drawRoundedRectangle(bounds, 4.0f, 1.0f);

            auto fill = bounds.withTop(bounds.getBottom() - bounds.getHeight() * t);
            juce::ColourGradient grad(ui.style.accent.withAlpha(0.95f), fill.getBottomLeft(),
                                      ui.style.primaryBright, fill.getTopLeft(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(fill.reduced(1.0f), 3.0f);

            g.setColour(ui.style.primaryBright.withAlpha(0.9f));
            g.fillRoundedRectangle(juce::Rectangle<float>(bounds.getCentreX() - 10.0f, fill.getY() - 2.0f, 20.0f, 4.0f),
                                   2.0f);
            return;
        }

        juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style,
                                              slider);
    }
};

ModernUI::ModernUI()
{
    lookAndFeel = std::make_unique<ModernUILookAndFeel>(*this);
    setLookAndFeel(lookAndFeel.get());
    setupUI();
    startTimer(33);
}

ModernUI::~ModernUI()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void ModernUI::timerCallback()
{
    playheadPhase += 0.008f;
    if (playheadPhase > 1.0f)
        playheadPhase -= 1.0f;

    meterL = 0.28f + 0.5f * (0.5f + 0.5f * std::sin(playheadPhase * juce::MathConstants<float>::twoPi));
    meterR = 0.28f + 0.5f * (0.5f + 0.5f * std::sin(0.7f + playheadPhase * juce::MathConstants<float>::twoPi));

    if (!zoneTimeline.isEmpty())
        repaint(zoneTimeline.expanded(2));
    if (!rightInspector.getBounds().isEmpty())
        repaint(rightInspector.getBounds());
}

void ModernUI::setupUI()
{
    setSize(1680, 960);

    addAndMakeVisible(headerPanel);
    addAndMakeVisible(moodPanel);
    addAndMakeVisible(editToolbar);
    addAndMakeVisible(navViewport);
    navViewport.setViewedComponent(&navContent, false);
    navViewport.setScrollBarsShown(true, false);
    addAndMakeVisible(trackListPanel);
    addAndMakeVisible(featurePanel);
    addAndMakeVisible(rightInspector);
    addAndMakeVisible(controlPanel);
    addAndMakeVisible(transportRow);
    addAndMakeVisible(statusPanel);

    titleLabel.setText("AAMATI", juce::dontSendNotification);
    titleLabel.setFont(style.titleFont);
    titleLabel.setJustificationType(juce::Justification::centredLeft);
    titleLabel.setColour(juce::Label::textColourId, style.primaryBright);
    titleLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    headerPanel.addAndMakeVisible(titleLabel);

    subtitleLabel.setText("DAW · MOOD INTELLIGENCE · MIDI", juce::dontSendNotification);
    subtitleLabel.setFont(style.subtitleFont);
    subtitleLabel.setJustificationType(juce::Justification::centredLeft);
    subtitleLabel.setColour(juce::Label::textColourId, style.muted);
    subtitleLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    headerPanel.addAndMakeVisible(subtitleLabel);

    sessionLabel.setText("SESSION · Untitled-1", juce::dontSendNotification);
    sessionLabel.setFont(style.smallFont);
    sessionLabel.setJustificationType(juce::Justification::centred);
    sessionLabel.setColour(juce::Label::textColourId, style.secondary);
    sessionLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    headerPanel.addAndMakeVisible(sessionLabel);

    bpmHeaderLabel.setText("120.00 BPM", juce::dontSendNotification);
    bpmHeaderLabel.setFont(style.monoFont);
    bpmHeaderLabel.setJustificationType(juce::Justification::centredRight);
    bpmHeaderLabel.setColour(juce::Label::textColourId, style.accent);
    bpmHeaderLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    headerPanel.addAndMakeVisible(bpmHeaderLabel);

    uploadButton.setButtonText("Import MIDI");
    uploadButton.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
    uploadButton.setColour(juce::TextButton::textColourOnId, style.primaryBright);
    uploadButton.setColour(juce::TextButton::textColourOffId, style.muted);
    uploadButton.onClick = [this] { onUploadMIDI(); };
    headerPanel.addAndMakeVisible(uploadButton);

    downloadButton.setButtonText("Export");
    downloadButton.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
    downloadButton.setColour(juce::TextButton::textColourOnId, style.primaryBright);
    downloadButton.setColour(juce::TextButton::textColourOffId, style.muted);
    downloadButton.onClick = [this] { onDownloadReport(); };
    headerPanel.addAndMakeVisible(downloadButton);

    settingsButton.setButtonText("Settings");
    settingsButton.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
    settingsButton.setColour(juce::TextButton::textColourOnId, style.primaryBright);
    settingsButton.setColour(juce::TextButton::textColourOffId, style.muted);
    headerPanel.addAndMakeVisible(settingsButton);

    moodTitleLabel.setText("Live mood engine", juce::dontSendNotification);
    moodTitleLabel.setFont(style.bodyFont.boldened());
    moodTitleLabel.setJustificationType(juce::Justification::centredLeft);
    moodTitleLabel.setColour(juce::Label::textColourId, style.secondary);
    moodTitleLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(moodTitleLabel);

    primaryMoodLabel.setText("Primary — Unknown", juce::dontSendNotification);
    primaryMoodLabel.setFont(style.bodyFont.boldened());
    primaryMoodLabel.setJustificationType(juce::Justification::centredLeft);
    primaryMoodLabel.setColour(juce::Label::textColourId, style.primaryBright);
    primaryMoodLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(primaryMoodLabel);

    secondaryMoodLabel.setText("Secondary — Unknown", juce::dontSendNotification);
    secondaryMoodLabel.setFont(style.bodyFont);
    secondaryMoodLabel.setJustificationType(juce::Justification::centredLeft);
    secondaryMoodLabel.setColour(juce::Label::textColourId, style.secondary);
    secondaryMoodLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(secondaryMoodLabel);

    confidenceLabel.setText("Confidence: 0%", juce::dontSendNotification);
    confidenceLabel.setFont(style.smallFont);
    confidenceLabel.setJustificationType(juce::Justification::centredLeft);
    confidenceLabel.setColour(juce::Label::textColourId, style.muted);
    confidenceLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(confidenceLabel);

    tagsLabel.setText("Tags: Analyzing...", juce::dontSendNotification);
    tagsLabel.setFont(style.smallFont);
    tagsLabel.setJustificationType(juce::Justification::centredLeft);
    tagsLabel.setColour(juce::Label::textColourId, style.muted);
    tagsLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(tagsLabel);

    analysisLabel.setText("Analysis: Ready", juce::dontSendNotification);
    analysisLabel.setFont(style.smallFont);
    analysisLabel.setJustificationType(juce::Justification::centredLeft);
    analysisLabel.setColour(juce::Label::textColourId, style.muted);
    analysisLabel.setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    moodPanel.addAndMakeVisible(analysisLabel);

    moodProgressBar.setPercentage(0.0);
    moodProgressBar.setColour(juce::ProgressBar::backgroundColourId, style.surface.darker(0.15f));
    moodProgressBar.setColour(juce::ProgressBar::foregroundColourId, style.accent);
    moodPanel.addAndMakeVisible(moodProgressBar);

    editToolbarLabel.setText("EDIT", juce::dontSendNotification);
    editToolbarLabel.setFont(style.subtitleFont.boldened());
    editToolbarLabel.setJustificationType(juce::Justification::centredLeft);
    editToolbarLabel.setColour(juce::Label::textColourId, style.muted);
    editToolbar.addAndMakeVisible(editToolbarLabel);

    gridCombo.addItem("Grid 1/4", 1);
    gridCombo.addItem("Grid 1/8", 2);
    gridCombo.addItem("Grid 1/16", 3);
    gridCombo.addItem("Grid 1/32", 4);
    gridCombo.setSelectedId(2);
    editToolbar.addAndMakeVisible(gridCombo);

    snapToggle.setButtonText("Snap");
    snapToggle.setToggleState(true, juce::dontSendNotification);
    snapToggle.setColour(juce::ToggleButton::textColourId, style.secondary);
    snapToggle.setColour(juce::ToggleButton::tickColourId, style.accent);
    editToolbar.addAndMakeVisible(snapToggle);

    metronomeToggle.setButtonText("Click");
    metronomeToggle.setColour(juce::ToggleButton::textColourId, style.secondary);
    metronomeToggle.setColour(juce::ToggleButton::tickColourId, style.primary);
    editToolbar.addAndMakeVisible(metronomeToggle);

    quantizeButton.setButtonText("Quantize");
    quantizeButton.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
    quantizeButton.setColour(juce::TextButton::textColourOnId, style.primaryBright);
    editToolbar.addAndMakeVisible(quantizeButton);

    drawToolButton.setButtonText("Draw");
    drawToolButton.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
    drawToolButton.setColour(juce::TextButton::textColourOnId, style.primaryBright);
    editToolbar.addAndMakeVisible(drawToolButton);

    trackListTitle.setText("TRACKS", juce::dontSendNotification);
    trackListTitle.setFont(style.subtitleFont.boldened());
    trackListTitle.setJustificationType(juce::Justification::centredLeft);
    trackListTitle.setColour(juce::Label::textColourId, style.muted);
    trackListPanel.addAndMakeVisible(trackListTitle);

    const std::array<const char*, kMixerChannels> trackNames = {
        "Drums", "Bass", "Keys", "Lead", "Pad", "Strings", "FX Send", "Submix"};
    for (int i = 0; i < kMixerChannels; ++i)
    {
        trackNameLabels[(size_t) i].setText(trackNames[(size_t) i], juce::dontSendNotification);
        trackNameLabels[(size_t) i].setFont(style.smallFont);
        trackNameLabels[(size_t) i].setJustificationType(juce::Justification::centredLeft);
        trackNameLabels[(size_t) i].setColour(juce::Label::textColourId, style.secondary);
        trackListPanel.addAndMakeVisible(trackNameLabels[(size_t) i]);

        auto styleBtn = [&](juce::TextButton& b, const char* t) {
            b.setButtonText(t);
            b.setColour(juce::TextButton::buttonColourId, style.surface.darker(0.1f));
            b.setColour(juce::TextButton::textColourOnId, style.primaryBright);
            b.setColour(juce::TextButton::textColourOffId, style.muted);
        };
        styleBtn(trackMuteButtons[(size_t) i], "M");
        styleBtn(trackSoloButtons[(size_t) i], "S");
        styleBtn(trackArmButtons[(size_t) i], "R");
        trackListPanel.addAndMakeVisible(trackMuteButtons[(size_t) i]);
        trackListPanel.addAndMakeVisible(trackSoloButtons[(size_t) i]);
        trackListPanel.addAndMakeVisible(trackArmButtons[(size_t) i]);
    }

    mixerConsoleLabel.setText("MIXER CONSOLE", juce::dontSendNotification);
    mixerConsoleLabel.setFont(style.subtitleFont.boldened());
    mixerConsoleLabel.setJustificationType(juce::Justification::centredLeft);
    mixerConsoleLabel.setColour(juce::Label::textColourId, style.muted);
    controlPanel.addAndMakeVisible(mixerConsoleLabel);

    for (int i = 0; i < kMixerChannels; ++i)
    {
        channelFaders[(size_t) i].setSliderStyle(juce::Slider::LinearVertical);
        channelFaders[(size_t) i].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        channelFaders[(size_t) i].setRange(0.0, 1.0, 0.001);
        channelFaders[(size_t) i].setValue(0.78 - 0.04 * (double) i);
        channelFaders[(size_t) i].setPopupDisplayEnabled(true, false, this);
        controlPanel.addAndMakeVisible(channelFaders[(size_t) i]);

        channelPans[(size_t) i].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        channelPans[(size_t) i].setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        channelPans[(size_t) i].setRange(-1.0, 1.0, 0.01);
        channelPans[(size_t) i].setValue(0.0);
        channelPans[(size_t) i].setPopupDisplayEnabled(true, false, this);
        controlPanel.addAndMakeVisible(channelPans[(size_t) i]);

        channelIndexLabels[(size_t) i].setText(juce::String(i + 1), juce::dontSendNotification);
        channelIndexLabels[(size_t) i].setFont(style.subtitleFont);
        channelIndexLabels[(size_t) i].setJustificationType(juce::Justification::centred);
        channelIndexLabels[(size_t) i].setColour(juce::Label::textColourId, style.muted);
        controlPanel.addAndMakeVisible(channelIndexLabels[(size_t) i]);
    }

    masterPan.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    masterPan.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    masterPan.setRange(-1.0, 1.0, 0.01);
    masterPan.setValue(0.0);
    masterPan.setPopupDisplayEnabled(true, false, this);
    controlPanel.addAndMakeVisible(masterPan);

    masterFader.setSliderStyle(juce::Slider::LinearVertical);
    masterFader.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    masterFader.setRange(0.0, 1.0, 0.001);
    masterFader.setValue(0.95);
    masterFader.setPopupDisplayEnabled(true, false, this);
    controlPanel.addAndMakeVisible(masterFader);

    masterLabel.setText("MASTER", juce::dontSendNotification);
    masterLabel.setFont(style.smallFont.boldened());
    masterLabel.setJustificationType(juce::Justification::centred);
    masterLabel.setColour(juce::Label::textColourId, style.primaryBright);
    controlPanel.addAndMakeVisible(masterLabel);

    navSec1.setText("ARRANGE & FEEL", juce::dontSendNotification);
    navSec2.setText("AI & ANALYSIS", juce::dontSendNotification);
    navSec3.setText("MIX & FINISH", juce::dontSendNotification);
    for (auto* l : {&navSec1, &navSec2, &navSec3})
    {
        l->setFont(style.subtitleFont.boldened());
        l->setJustificationType(juce::Justification::centredLeft);
        l->setColour(juce::Label::textColourId, style.muted);
        l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        navContent.addAndMakeVisible(*l);
    }

    inspectorTitleLabel.setText("INSPECTOR", juce::dontSendNotification);
    inspectorTitleLabel.setFont(style.subtitleFont.boldened());
    inspectorTitleLabel.setJustificationType(juce::Justification::centredLeft);
    inspectorTitleLabel.setColour(juce::Label::textColourId, style.muted);
    rightInspector.addAndMakeVisible(inspectorTitleLabel);

    keyReadoutLabel.setText("KEY  —  —", juce::dontSendNotification);
    keyReadoutLabel.setFont(style.monoFont);
    keyReadoutLabel.setJustificationType(juce::Justification::centredLeft);
    keyReadoutLabel.setColour(juce::Label::textColourId, style.primaryBright);
    rightInspector.addAndMakeVisible(keyReadoutLabel);

    tempoReadoutLabel.setText("TEMPO  120.0 BPM", juce::dontSendNotification);
    tempoReadoutLabel.setFont(style.smallFont);
    tempoReadoutLabel.setJustificationType(juce::Justification::centredLeft);
    tempoReadoutLabel.setColour(juce::Label::textColourId, style.secondary);
    rightInspector.addAndMakeVisible(tempoReadoutLabel);

    phaseReadoutLabel.setText("PHASE  IDLE", juce::dontSendNotification);
    phaseReadoutLabel.setFont(style.smallFont);
    phaseReadoutLabel.setJustificationType(juce::Justification::centredLeft);
    phaseReadoutLabel.setColour(juce::Label::textColourId, style.muted);
    rightInspector.addAndMakeVisible(phaseReadoutLabel);

    macroStripTitle.setText("MACROS", juce::dontSendNotification);
    macroStripTitle.setFont(style.subtitleFont.boldened());
    macroStripTitle.setJustificationType(juce::Justification::centredLeft);
    macroStripTitle.setColour(juce::Label::textColourId, style.muted);
    controlPanel.addAndMakeVisible(macroStripTitle);

    auto setupMacro = [&](juce::Slider& s, juce::Label& lab, const juce::String& t) {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        s.setRange(0.0, 100.0, 0.1);
        s.setValue(62.0);
        s.setPopupDisplayEnabled(true, false, this);
        lab.setText(t, juce::dontSendNotification);
        lab.setFont(style.smallFont);
        lab.setJustificationType(juce::Justification::centred);
        lab.setColour(juce::Label::textColourId, style.muted);
        controlPanel.addAndMakeVisible(s);
        controlPanel.addAndMakeVisible(lab);
    };

    setupMacro(macroMixSlider, macroMixLabel, "MIX");
    setupMacro(macroToneSlider, macroToneLabel, "TONE");
    setupMacro(macroDynamicsSlider, macroDynamicsLabel, "DYN");
    setupMacro(macroSpaceSlider, macroSpaceLabel, "SPACE");

    transportPlay.setButtonText("PLAY");
    transportStop.setButtonText("STOP");
    transportLoop.setButtonText("LOOP");
    transportRecord.setButtonText("REC");
    for (auto* b : {&transportPlay, &transportStop, &transportLoop, &transportRecord})
    {
        b->setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
        b->setColour(juce::TextButton::textColourOnId, style.primaryBright);
        b->setColour(juce::TextButton::textColourOffId, style.muted);
        transportRow.addAndMakeVisible(*b);
    }

    timecodeLabel.setText("00:00:00:00", juce::dontSendNotification);
    timecodeLabel.setFont(juce::Font(juce::FontOptions(15.0f).withStyle("Bold")));
    timecodeLabel.setJustificationType(juce::Justification::centred);
    timecodeLabel.setColour(juce::Label::textColourId, style.primaryBright);
    transportRow.addAndMakeVisible(timecodeLabel);

    transportHintLabel.setText("Transport is cosmetic · host clock rules audio", juce::dontSendNotification);
    transportHintLabel.setFont(style.subtitleFont);
    transportHintLabel.setJustificationType(juce::Justification::centredRight);
    transportHintLabel.setColour(juce::Label::textColourId, style.muted);
    transportRow.addAndMakeVisible(transportHintLabel);

    statusMainLabel.setText("ENGINE  STANDBY  ·  MODEL  —  ·  MIDI  —", juce::dontSendNotification);
    statusMainLabel.setFont(style.smallFont);
    statusMainLabel.setJustificationType(juce::Justification::centredLeft);
    statusMainLabel.setColour(juce::Label::textColourId, style.secondary);
    statusPanel.addAndMakeVisible(statusMainLabel);

    versionLabel.setText("Aamati 1.1  ·  build UI", juce::dontSendNotification);
    versionLabel.setFont(style.subtitleFont);
    versionLabel.setJustificationType(juce::Justification::centredRight);
    versionLabel.setColour(juce::Label::textColourId, style.muted);
    statusPanel.addAndMakeVisible(versionLabel);

    createFeatureButtons();
    createFeaturePanels();
}

void ModernUI::createFeatureButtons()
{
    const std::vector<std::pair<std::string, std::string>> features = {
        {"Emotional Optimization", "Sculpt feel & energy"},
        {"Groove Shaping", "Humanize timing & swing"},
        {"Instrumentation", "Instrument guidance"},
        {"Melodic Contour", "Contour & line"},
        {"Harmonic Density", "Harmonic weight"},
        {"Fill & Ornament", "Fills & ornaments"},
        {"AI MIDI Generation", "Generative phrases"},
        {"Key/Tempo Detection", "Key & tempo lock"},
        {"Visual Analyzer", "Visual feedback"},
        {"Mood Remixer", "Mood transform"},
        {"Mastering Tools", "Polish & glue"},
        {"Groove Humanizer", "Micro-timing"},
        {"Dynamic Balancer", "Energy balance"}};

    featureButtons.clear();

    auto makeBtn = [&](size_t i, const std::string& name, const std::string&) {
        FeatureButton fb;
        fb.name = name;
        fb.description = features[i].second;
        fb.button.setButtonText(name);
        fb.button.setColour(juce::TextButton::buttonColourId, style.surfaceElevated);
        fb.button.setColour(juce::TextButton::textColourOnId, style.primaryBright);
        fb.button.setColour(juce::TextButton::textColourOffId, style.muted);
        if (i < 6)
            fb.color = style.primary;
        else if (i < 9)
            fb.color = style.accent;
        else
            fb.color = style.success;
        fb.button.onClick = [this, n = name] { showFeaturePanel(n); };
        navContent.addAndMakeVisible(fb.button);
        featureButtons.push_back(std::move(fb));
    };

    for (size_t i = 0; i < 6; ++i)
        makeBtn(i, features[i].first, features[i].second);
    for (size_t i = 6; i < 9; ++i)
        makeBtn(i, features[i].first, features[i].second);
    for (size_t i = 9; i < features.size(); ++i)
        makeBtn(i, features[i].first, features[i].second);
}

void ModernUI::createFeaturePanels()
{
    createEmotionalOptimizationPanel();
    createGrooveShapingPanel();
    createInstrumentationPanel();
    createMelodicContourPanel();
    createHarmonicDensityPanel();
    createFillOrnamentPanel();
    createAIMidiGenerationPanel();
    createKeyTempoDetectionPanel();
    createVisualAnalysisPanel();
    createMoodRemixingPanel();
    createMasteringToolsPanel();
    createGrooveHumanizationPanel();
    createDynamicBalancingPanel();
}

void ModernUI::createEmotionalOptimizationPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Emotional Optimization");

    auto* energySlider = new juce::Slider();
    auto* tensionSlider = new juce::Slider();
    auto* warmthSlider = new juce::Slider();
    auto* applyButton = new juce::TextButton("Apply");

    for (auto* s : {energySlider, tensionSlider, warmthSlider})
    {
        s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        s->setRange(0.0, 1.0, 0.01);
        s->setValue(0.5);
    }

    applyButton->setColour(juce::TextButton::buttonColourId, style.accent);
    applyButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    applyButton->onClick = [this] {
        if (onEmotionalOptimization)
            onEmotionalOptimization();
    };

    panel->addAndMakeVisible(energySlider);
    panel->addAndMakeVisible(tensionSlider);
    panel->addAndMakeVisible(warmthSlider);
    panel->addAndMakeVisible(applyButton);

    auto* eLab = new juce::Label("e", "Energy");
    auto* tLab = new juce::Label("t", "Tension");
    auto* wLab = new juce::Label("w", "Warmth");
    for (auto* l : {eLab, tLab, wLab})
    {
        l->setFont(style.smallFont);
        l->setColour(juce::Label::textColourId, style.muted);
        l->setJustificationType(juce::Justification::centred);
        panel->addAndMakeVisible(*l);
    }

    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto area = r.reduced(14);
        auto row = area.removeFromTop(130);
        const int gap = 12;
        const int knob = 108;
        energySlider->setBounds(row.removeFromLeft(knob));
        row.removeFromLeft(gap);
        tensionSlider->setBounds(row.removeFromLeft(knob));
        row.removeFromLeft(gap);
        warmthSlider->setBounds(row.removeFromLeft(knob));
        eLab->setBounds(14, 4, knob, 16);
        tLab->setBounds(14 + knob + gap, 4, knob, 16);
        wLab->setBounds(14 + 2 * (knob + gap), 4, knob, 16);
        applyButton->setBounds(area.removeFromTop(38).reduced(0, 2));
    };

    featurePanels["Emotional Optimization"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createGrooveShapingPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Groove Shaping");

    auto* humanizationSlider = new juce::Slider();
    auto* swingSlider = new juce::Slider();
    auto* velocitySlider = new juce::Slider();
    auto* applyGrooveButton = new juce::TextButton("Apply groove");

    for (auto* s : {humanizationSlider, swingSlider, velocitySlider})
    {
        s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        s->setRange(0.0, 1.0, 0.01);
        s->setValue(0.5);
    }
    swingSlider->setValue(0.3);
    velocitySlider->setValue(0.4);

    applyGrooveButton->setColour(juce::TextButton::buttonColourId, style.accent);
    applyGrooveButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    applyGrooveButton->onClick = [this] {
        if (onGrooveShaping)
            onGrooveShaping();
    };

    panel->addAndMakeVisible(humanizationSlider);
    panel->addAndMakeVisible(swingSlider);
    panel->addAndMakeVisible(velocitySlider);
    panel->addAndMakeVisible(applyGrooveButton);

    auto* hLab = new juce::Label("h", "Humanize");
    auto* sLab = new juce::Label("s", "Swing");
    auto* vLab = new juce::Label("v", "Velocity");
    for (auto* l : {hLab, sLab, vLab})
    {
        l->setFont(style.smallFont);
        l->setColour(juce::Label::textColourId, style.muted);
        l->setJustificationType(juce::Justification::centred);
        panel->addAndMakeVisible(*l);
    }

    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto area = r.reduced(14);
        auto row = area.removeFromTop(130);
        const int gap = 12;
        const int knob = 108;
        humanizationSlider->setBounds(row.removeFromLeft(knob));
        row.removeFromLeft(gap);
        swingSlider->setBounds(row.removeFromLeft(knob));
        row.removeFromLeft(gap);
        velocitySlider->setBounds(row.removeFromLeft(knob));
        hLab->setBounds(14, 4, knob, 16);
        sLab->setBounds(14 + knob + gap, 4, knob, 16);
        vLab->setBounds(14 + 2 * (knob + gap), 4, knob, 16);
        applyGrooveButton->setBounds(area.removeFromTop(38).reduced(0, 2));
    };

    featurePanels["Groove Shaping"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createInstrumentationPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Instrumentation");
    auto* instrumentCombo = new juce::ComboBox();
    instrumentCombo->addItem("Piano", 1);
    instrumentCombo->addItem("Strings", 2);
    instrumentCombo->addItem("Brass", 3);
    instrumentCombo->addItem("Synth", 4);
    instrumentCombo->setSelectedId(1);
    auto* instrumentLabel = new juce::Label("i", "Target instrument");
    instrumentLabel->setFont(style.bodyFont);
    instrumentLabel->setColour(juce::Label::textColourId, style.secondary);
    panel->addAndMakeVisible(instrumentCombo);
    panel->addAndMakeVisible(instrumentLabel);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.reduced(16);
        instrumentLabel->setBounds(a.removeFromTop(22));
        instrumentCombo->setBounds(a.removeFromTop(32));
    };
    featurePanels["Instrumentation"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createMelodicContourPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Melodic Contour");
    auto* contourSlider = new juce::Slider();
    contourSlider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    contourSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
    contourSlider->setRange(0.0, 1.0, 0.01);
    contourSlider->setValue(0.5);
    panel->addAndMakeVisible(contourSlider);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.withSizeKeepingCentre(120, 140);
        contourSlider->setBounds(a);
    };
    featurePanels["Melodic Contour"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createHarmonicDensityPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Harmonic Density");
    auto* densitySlider = new juce::Slider();
    densitySlider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    densitySlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
    densitySlider->setRange(0.0, 1.0, 0.01);
    densitySlider->setValue(0.5);
    panel->addAndMakeVisible(densitySlider);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.withSizeKeepingCentre(120, 140);
        densitySlider->setBounds(a);
    };
    featurePanels["Harmonic Density"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createFillOrnamentPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Fill & Ornament");
    auto* fillSlider = new juce::Slider();
    fillSlider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    fillSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
    fillSlider->setRange(0.0, 1.0, 0.01);
    fillSlider->setValue(0.5);
    panel->addAndMakeVisible(fillSlider);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.withSizeKeepingCentre(120, 140);
        fillSlider->setBounds(a);
    };
    featurePanels["Fill & Ornament"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createAIMidiGenerationPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("AI MIDI Generation");
    auto* generateButton = new juce::TextButton("Generate MIDI");
    generateButton->setColour(juce::TextButton::buttonColourId, style.accent);
    generateButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    generateButton->onClick = [this] {
        if (onAIMidiGeneration)
            onAIMidiGeneration();
    };
    auto* lengthSlider = new juce::Slider();
    lengthSlider->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    lengthSlider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
    lengthSlider->setRange(1.0, 16.0, 1.0);
    lengthSlider->setValue(4.0);
    panel->addAndMakeVisible(generateButton);
    panel->addAndMakeVisible(lengthSlider);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.reduced(16);
        lengthSlider->setBounds(a.removeFromTop(130).withSizeKeepingCentre(120, 130));
        generateButton->setBounds(a.removeFromTop(40));
    };
    featurePanels["AI MIDI Generation"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createKeyTempoDetectionPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Key/Tempo Detection");
    auto* keyLabel = new juce::Label("k", "Key: C Major");
    auto* tempoLabel = new juce::Label("t", "Tempo: 120 BPM");
    keyLabel->setFont(style.bodyFont);
    tempoLabel->setFont(style.bodyFont);
    keyLabel->setColour(juce::Label::textColourId, style.primaryBright);
    tempoLabel->setColour(juce::Label::textColourId, style.secondary);
    keyLabel->setJustificationType(juce::Justification::centred);
    tempoLabel->setJustificationType(juce::Justification::centred);
    panel->addAndMakeVisible(keyLabel);
    panel->addAndMakeVisible(tempoLabel);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        auto a = r.reduced(16);
        keyLabel->setBounds(a.removeFromTop(28));
        tempoLabel->setBounds(a.removeFromTop(28));
    };
    featurePanels["Key/Tempo Detection"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createVisualAnalysisPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Visual Analyzer");
    auto* visualizeButton = new juce::TextButton("Open visualizer");
    visualizeButton->setColour(juce::TextButton::buttonColourId, style.accent);
    visualizeButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panel->addAndMakeVisible(visualizeButton);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        visualizeButton->setBounds(r.withSizeKeepingCentre(200, 40));
    };
    featurePanels["Visual Analyzer"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createMoodRemixingPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Mood Remixer");
    auto* remixButton = new juce::TextButton("Remix mood profile");
    remixButton->setColour(juce::TextButton::buttonColourId, style.success);
    remixButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panel->addAndMakeVisible(remixButton);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        remixButton->setBounds(r.withSizeKeepingCentre(220, 40));
    };
    featurePanels["Mood Remixer"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createMasteringToolsPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Mastering Tools");
    auto* masterButton = new juce::TextButton("Apply mastering chain");
    masterButton->setColour(juce::TextButton::buttonColourId, style.success);
    masterButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panel->addAndMakeVisible(masterButton);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        masterButton->setBounds(r.withSizeKeepingCentre(240, 40));
    };
    featurePanels["Mastering Tools"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createGrooveHumanizationPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Groove Humanizer");
    auto* humanizeButton = new juce::TextButton("Humanize selection");
    humanizeButton->setColour(juce::TextButton::buttonColourId, style.success);
    humanizeButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panel->addAndMakeVisible(humanizeButton);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        humanizeButton->setBounds(r.withSizeKeepingCentre(220, 40));
    };
    featurePanels["Groove Humanizer"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::createDynamicBalancingPanel()
{
    auto* panel = new DetailPanel();
    panel->setName("Dynamic Balancer");
    auto* balanceButton = new juce::TextButton("Balance dynamics");
    balanceButton->setColour(juce::TextButton::buttonColourId, style.success);
    balanceButton->setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    panel->addAndMakeVisible(balanceButton);
    panel->onLayout = [=](juce::Rectangle<int> r) {
        balanceButton->setBounds(r.withSizeKeepingCentre(220, 40));
    };
    featurePanels["Dynamic Balancer"] = panel;
    featurePanel.addChildComponent(panel);
}

void ModernUI::drawAmbientBackground(juce::Graphics& g) const
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient base(style.background.brighter(0.05f), 0.0f, 0.0f,
                              style.backgroundDeep, 0.0f, bounds.getBottom(), false);
    g.setGradientFill(base);
    g.fillAll();

    juce::ColourGradient vignette(juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getY() + 40.0f,
                                  style.backgroundDeep.withAlpha(0.55f), bounds.getCentreX(), bounds.getBottom(),
                                  true);
    g.setGradientFill(vignette);
    g.fillRect(bounds);

    g.setColour(style.primary.withAlpha(0.035f));
    const int step = 28;
    for (int x = 0; x < getWidth(); x += step)
        g.drawVerticalLine(x, 0.0f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += step)
        g.drawHorizontalLine(y, 0.0f, (float) getWidth());
}

void ModernUI::drawPanelCard(juce::Graphics& g, juce::Rectangle<int> bounds, bool accentStripe) const
{
    auto r = bounds.toFloat();
    juce::ColourGradient card(style.surfaceElevated.brighter(0.04f), r.getX(), r.getY(),
                              style.surface.darker(0.08f), r.getX(), r.getBottom(), false);
    g.setGradientFill(card);
    g.fillRoundedRectangle(r, style.cornerRadius);

    g.setColour(style.borderSubtle);
    g.drawRoundedRectangle(r.reduced(0.5f), style.cornerRadius, 1.0f);

    if (accentStripe)
    {
        juce::Path stripe;
        stripe.addRoundedRectangle(r.getX() + 2.0f, r.getY() + 10.0f, 3.0f, r.getHeight() - 20.0f, 1.5f, 1.5f);
        g.setColour(style.primary.withAlpha(0.9f));
        g.fillPath(stripe);
    }
}

void ModernUI::drawTimelineWorkspace(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat().reduced(8.0f);
    g.setColour(style.surface.darker(0.12f));
    g.fillRoundedRectangle(r, 8.0f);

    const int bars = 16;
    const float w = r.getWidth() / (float) bars;
    for (int i = 0; i <= bars; ++i)
    {
        float x = r.getX() + w * (float) i;
        g.setColour(style.timelineGrid.withAlpha(i % 4 == 0 ? 0.55f : 0.2f));
        g.drawVerticalLine(juce::roundToInt(x), r.getY() + 18.0f, r.getBottom() - 10.0f);
    }

    const int lanes = kMixerChannels;
    float laneH = (r.getHeight() - 30.0f) / (float) lanes;
    for (int i = 0; i <= lanes; ++i)
    {
        float y = r.getY() + 22.0f + laneH * (float) i;
        g.setColour(style.borderSubtle.withAlpha(0.35f));
        g.drawHorizontalLine(y, r.getX() + 6.0f, r.getRight() - 6.0f);
    }

    juce::Random rng(0x451);
    for (int lane = 0; lane < lanes; ++lane)
    {
        float y = r.getY() + 26.0f + laneH * (float) lane + laneH * 0.55f;
        juce::Path wave;
        wave.startNewSubPath(r.getX() + 10.0f, y);
        for (float x = r.getX() + 10.0f; x < r.getRight() - 10.0f; x += 6.0f)
        {
            float n = 0.35f * (float) rng.nextFloat() * laneH;
            wave.lineTo(x, y - n);
        }
        g.setColour(style.accent.withAlpha(0.18f + 0.1f * (float) lane));
        g.strokePath(wave, juce::PathStrokeType(2.0f));
    }

    float px = r.getX() + 12.0f + playheadPhase * (r.getWidth() - 24.0f);
    g.setColour(style.primaryBright.withAlpha(0.95f));
    g.drawLine(px, r.getY() + 16.0f, px, r.getBottom() - 8.0f, 2.0f);
    g.setColour(style.primaryBright.withAlpha(0.35f));
    g.fillEllipse(px - 4.0f, r.getY() + 10.0f, 8.0f, 8.0f);

    g.setColour(style.muted);
    g.setFont(style.subtitleFont);
    g.drawText("ARRANGEMENT OVERVIEW · 4/4 · 16 BARS", r.removeFromTop(16.0f).reduced(10.0f, 0.0f),
               juce::Justification::centredLeft);
}

void ModernUI::drawInspectorFace(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat().reduced(10.0f);
    auto meter = r.removeFromRight(54.0f);
    auto inner = meter.reduced(6.0f, 10.0f);
    float gap = 6.0f;
    float w = (inner.getWidth() - gap) * 0.5f;
    auto leftBar = inner.removeFromLeft(w);
    inner.removeFromLeft(gap);
    auto rightBar = inner;

    g.setColour(style.surface.darker(0.2f));
    g.fillRoundedRectangle(leftBar, 4.0f);
    g.fillRoundedRectangle(rightBar, 4.0f);

    auto lFill = leftBar.removeFromBottom(leftBar.getHeight() * meterL);
    auto rFill = rightBar.removeFromBottom(rightBar.getHeight() * meterR);
    juce::ColourGradient lg(style.accent, lFill.getBottomLeft(), style.primary, lFill.getTopLeft(), false);
    juce::ColourGradient rg(style.accent, rFill.getBottomLeft(), style.primary, rFill.getTopLeft(), false);
    g.setGradientFill(lg);
    g.fillRoundedRectangle(lFill, 3.0f);
    g.setGradientFill(rg);
    g.fillRoundedRectangle(rFill, 3.0f);

    g.setColour(style.muted.withAlpha(0.7f));
    g.setFont(style.subtitleFont);
    g.drawText("L", leftBar.translated(0.0f, -14.0f), juce::Justification::centred);
    g.drawText("R", rightBar.translated(0.0f, -14.0f), juce::Justification::centred);
}

void ModernUI::drawTransportFace(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat();
    g.setColour(style.borderSubtle.withAlpha(0.35f));
    g.drawLine(r.getX() + 18.0f, r.getY() + 3.0f, r.getRight() - 18.0f, r.getY() + 3.0f, 1.0f);
}

void ModernUI::drawMixStripBackdrop(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat();
    g.setColour(style.borderSubtle.withAlpha(0.35f));
    g.drawLine(r.getX() + 18.0f, r.getY() + 2.0f, r.getRight() - 18.0f, r.getY() + 2.0f, 1.0f);
}

void ModernUI::drawTrackListLanes(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat().reduced(6.0f);
    juce::Colour cols[] = {
        juce::Colour(0xff5eead4), juce::Colour(0xffd4a574), juce::Colour(0xff8b9cff),
        juce::Colour(0xffff8b8b), juce::Colour(0xff9dff9d), juce::Colour(0xffffe08a),
        juce::Colour(0xff88cfff), juce::Colour(0xffc9a46c)};
    const float rowH = (r.getHeight() - 28.0f) / (float) kMixerChannels;
    for (int i = 0; i < kMixerChannels; ++i)
    {
        auto row = r.withY(r.getY() + 26.0f + (float) i * rowH).withHeight(rowH - 2.0f);
        g.setColour(cols[i].withAlpha(0.35f));
        g.fillRoundedRectangle(row.removeFromLeft(5.0f).reduced(0, 3.0f), 2.0f);
    }
}

void ModernUI::drawEditToolbarLine(juce::Graphics& g, juce::Rectangle<int> bounds) const
{
    auto r = bounds.toFloat();
    g.setColour(style.borderSubtle.withAlpha(0.4f));
    g.drawLine(r.getX() + 12.0f, r.getBottom() - 1.0f, r.getRight() - 12.0f, r.getBottom() - 1.0f, 1.0f);
}

void ModernUI::paint(juce::Graphics& g)
{
    drawAmbientBackground(g);

    drawPanelCard(g, headerPanel.getBounds(), true);
    drawPanelCard(g, moodPanel.getBounds(), false);
    drawPanelCard(g, editToolbar.getBounds(), false);
    drawPanelCard(g, navViewport.getBounds(), false);
    drawPanelCard(g, trackListPanel.getBounds(), false);
    drawPanelCard(g, rightInspector.getBounds(), false);
    drawPanelCard(g, controlPanel.getBounds(), false);
    drawPanelCard(g, transportRow.getBounds(), false);
    drawPanelCard(g, statusPanel.getBounds(), false);

    auto center = zoneTimeline.getUnion(zoneDetail);
    drawPanelCard(g, center, false);

    if (!zoneTimeline.isEmpty())
        drawTimelineWorkspace(g, zoneTimeline);
    if (!rightInspector.getBounds().isEmpty())
        drawInspectorFace(g, rightInspector.getBounds());

    drawTransportFace(g, transportRow.getBounds());
    drawMixStripBackdrop(g, controlPanel.getBounds());
    if (!trackListPanel.getBounds().isEmpty())
        drawTrackListLanes(g, trackListPanel.getBounds());
    if (!editToolbar.getBounds().isEmpty())
        drawEditToolbarLine(g, editToolbar.getBounds());

    auto hb = headerPanel.getBounds();
    g.setColour(style.primary.withAlpha(0.35f));
    g.drawLine((float) hb.getX() + 18.0f, (float) hb.getBottom() - 1.0f,
               (float) hb.getRight() - 18.0f, (float) hb.getBottom() - 1.0f, 1.0f);
}

void ModernUI::layoutNavRail()
{
    const int w = juce::jmax(200, navViewport.getWidth() - 10);
    int y = 8;
    auto placeHeading = [&](juce::Label& lab) {
        lab.setBounds(10, y, w - 20, 18);
        y += 22;
    };
    auto placeBtn = [&](juce::TextButton& b) {
        b.setBounds(10, y, w - 20, 34);
        y += 38;
    };

    placeHeading(navSec1);
    for (int i = 0; i < 6; ++i)
        placeBtn(featureButtons[(size_t) i].button);
    y += 6;
    placeHeading(navSec2);
    for (int i = 6; i < 9; ++i)
        placeBtn(featureButtons[(size_t) i].button);
    y += 6;
    placeHeading(navSec3);
    for (int i = 9; i < (int) featureButtons.size(); ++i)
        placeBtn(featureButtons[(size_t) i].button);

    navContent.setSize(w, y + 12);
}

void ModernUI::resized()
{
    const int margin = 12;
    const int gap = 8;
    const int headerH = 78;
    const int moodH = 118;
    const int editBarH = 38;
    const int mixH = 232;
    const int transportH = 58;
    const int statusH = 44;
    const int navW = 240;
    const int trackListW = 200;
    const int rightW = 272;
    const int timelineH = 136;

    auto work = getLocalBounds().reduced(margin);
    headerPanel.setBounds(work.removeFromTop(headerH));
    work.removeFromTop(gap);
    moodPanel.setBounds(work.removeFromTop(moodH));
    work.removeFromTop(gap);
    editToolbar.setBounds(work.removeFromTop(editBarH));
    work.removeFromTop(gap);
    statusPanel.setBounds(work.removeFromBottom(statusH));
    work.removeFromBottom(gap);
    transportRow.setBounds(work.removeFromBottom(transportH));
    work.removeFromBottom(gap);
    controlPanel.setBounds(work.removeFromBottom(mixH));
    work.removeFromBottom(gap);

    auto body = work;
    navViewport.setBounds(body.removeFromLeft(navW));
    body.removeFromLeft(gap);
    trackListPanel.setBounds(body.removeFromLeft(trackListW));
    body.removeFromLeft(gap);
    rightInspector.setBounds(body.removeFromRight(rightW));
    body.removeFromLeft(gap);
    auto center = body;

    zoneTimeline = center.withHeight(timelineH);
    zoneDetail = center.withY(center.getY() + timelineH + gap).withHeight(juce::jmax(120, center.getHeight() - timelineH - gap));
    featurePanel.setBounds(zoneDetail);

    layoutNavRail();

    auto et = editToolbar.getLocalBounds().reduced(12, 6);
    editToolbarLabel.setBounds(et.removeFromLeft(44));
    et.removeFromLeft(8);
    gridCombo.setBounds(et.removeFromLeft(118));
    et.removeFromLeft(10);
    snapToggle.setBounds(et.removeFromLeft(76));
    metronomeToggle.setBounds(et.removeFromLeft(76));
    quantizeButton.setBounds(et.removeFromLeft(100));
    drawToolButton.setBounds(et.removeFromLeft(88));

    auto tl = trackListPanel.getLocalBounds().reduced(8, 8);
    trackListTitle.setBounds(tl.removeFromTop(20));
    tl.removeFromTop(6);
    const int tRow = 40;
    for (int i = 0; i < kMixerChannels; ++i)
    {
        auto row = tl.removeFromTop(tRow);
        row.removeFromLeft(8);
        trackNameLabels[(size_t) i].setBounds(row.removeFromLeft(86));
        trackMuteButtons[(size_t) i].setBounds(row.removeFromLeft(30).reduced(0, 6));
        trackSoloButtons[(size_t) i].setBounds(row.removeFromLeft(30).reduced(0, 6));
        trackArmButtons[(size_t) i].setBounds(row.removeFromLeft(30).reduced(0, 6));
    }

    auto hh = headerPanel.getLocalBounds().reduced(16, 10);
    auto brand = hh.removeFromLeft(300);
    titleLabel.setBounds(brand.removeFromTop(30));
    subtitleLabel.setBounds(brand.removeFromTop(18));

    auto actions = hh.removeFromRight(380);
    settingsButton.setBounds(actions.removeFromRight(96).withHeight(28).translated(0, 5));
    downloadButton.setBounds(actions.removeFromRight(112).withHeight(34));
    uploadButton.setBounds(actions.removeFromRight(120).withHeight(34));
    bpmHeaderLabel.setBounds(actions.removeFromRight(140).withHeight(28).translated(0, 4));

    sessionLabel.setBounds(hh.reduced(8, 6));

    auto mb = moodPanel.getLocalBounds().reduced(16, 12);
    moodTitleLabel.setBounds(mb.removeFromTop(20));
    mb.removeFromTop(6);
    auto leftCol = mb.removeFromLeft(juce::jmax(240, mb.getWidth() / 2));
    auto rightCol = mb;
    primaryMoodLabel.setBounds(leftCol.removeFromTop(22));
    secondaryMoodLabel.setBounds(leftCol.removeFromTop(20));
    confidenceLabel.setBounds(leftCol.removeFromTop(18));
    tagsLabel.setBounds(rightCol.removeFromTop(20));
    analysisLabel.setBounds(rightCol.removeFromTop(20));
    moodProgressBar.setBounds(rightCol.removeFromTop(16));

    auto ri = rightInspector.getLocalBounds().reduced(14, 12);
    inspectorTitleLabel.setBounds(ri.removeFromTop(18));
    ri.removeFromTop(6);
    keyReadoutLabel.setBounds(ri.removeFromTop(24));
    tempoReadoutLabel.setBounds(ri.removeFromTop(20));
    phaseReadoutLabel.setBounds(ri.removeFromTop(20));

    auto mix = controlPanel.getLocalBounds().reduced(14, 8);
    mixerConsoleLabel.setBounds(mix.removeFromTop(18));
    mix.removeFromTop(4);
    {
        auto rowArea = mix.removeFromTop(118);
        const int colW = 52;
        const int g = 5;
        int x = rowArea.getX() + 6;
        for (int i = 0; i < kMixerChannels; ++i)
        {
            channelPans[(size_t) i].setBounds(x, rowArea.getY() + 2, colW, 28);
            channelFaders[(size_t) i].setBounds(x, rowArea.getY() + 32, colW, 74);
            channelIndexLabels[(size_t) i].setBounds(x, rowArea.getBottom() - 14, colW, 12);
            x += colW + g;
        }
        x += 4;
        masterPan.setBounds(x, rowArea.getY() + 2, 60, 28);
        masterFader.setBounds(x, rowArea.getY() + 32, 60, 74);
        masterLabel.setBounds(x, rowArea.getBottom() - 14, 60, 12);
    }
    macroStripTitle.setBounds(mix.removeFromTop(18));
    mix.removeFromTop(4);
    auto macroRow = mix.removeFromTop(88);
    const int knob = 84;
    const int mg = 16;
    macroMixSlider.setBounds(macroRow.removeFromLeft(knob));
    macroRow.removeFromLeft(mg);
    macroToneSlider.setBounds(macroRow.removeFromLeft(knob));
    macroRow.removeFromLeft(mg);
    macroDynamicsSlider.setBounds(macroRow.removeFromLeft(knob));
    macroRow.removeFromLeft(mg);
    macroSpaceSlider.setBounds(macroRow.removeFromLeft(knob));
    macroMixLabel.setBounds(macroMixSlider.getX(), macroMixSlider.getBottom() + 2, knob, 16);
    macroToneLabel.setBounds(macroToneSlider.getX(), macroToneSlider.getBottom() + 2, knob, 16);
    macroDynamicsLabel.setBounds(macroDynamicsSlider.getX(), macroDynamicsSlider.getBottom() + 2, knob, 16);
    macroSpaceLabel.setBounds(macroSpaceSlider.getX(), macroSpaceSlider.getBottom() + 2, knob, 16);

    auto tr = transportRow.getLocalBounds().reduced(14, 8);
    transportHintLabel.setBounds(tr.removeFromRight(320));
    timecodeLabel.setBounds(tr.removeFromRight(200).withSizeKeepingCentre(190, 34));
    tr.removeFromRight(12);
    const int tb = 86;
    transportRecord.setBounds(tr.removeFromRight(tb).withHeight(34));
    transportLoop.setBounds(tr.removeFromRight(tb).withHeight(34));
    transportStop.setBounds(tr.removeFromRight(tb).withHeight(34));
    transportPlay.setBounds(tr.removeFromRight(tb + 8).withHeight(34));

    auto sb = statusPanel.getLocalBounds().reduced(16, 8);
    versionLabel.setBounds(sb.removeFromRight(220));
    statusMainLabel.setBounds(sb);

    if (!hasShownInitialPanel && featurePanel.getHeight() > 80)
    {
        hasShownInitialPanel = true;
        if (activeFeaturePanel == nullptr)
        {
            auto it = featurePanels.find("Emotional Optimization");
            if (it != featurePanels.end())
            {
                activeFeaturePanel = it->second;
                activeFeaturePanel->setVisible(true);
                updateFeatureButtonStates();
            }
        }
    }

    if (activeFeaturePanel != nullptr)
    {
        activeFeaturePanel->setVisible(true);
        activeFeaturePanel->setBounds(featurePanel.getLocalBounds());
        activeFeaturePanel->resized();
    }
}

void ModernUI::mouseDown(const juce::MouseEvent&) {}

void ModernUI::updateMoodDisplay(const MoodDisplay& mood)
{
    currentMood = mood;

    primaryMoodLabel.setText("Primary — " + mood.primaryMood, juce::dontSendNotification);
    secondaryMoodLabel.setText("Secondary — " + mood.secondaryMood, juce::dontSendNotification);
    confidenceLabel.setText("Confidence: " + juce::String(mood.confidence * 100.0f, 1) + "%",
                            juce::dontSendNotification);

    std::string tagsText = "Tags: ";
    for (size_t i = 0; i < mood.tags.size(); ++i)
    {
        if (i > 0)
            tagsText += ", ";
        tagsText += mood.tags[i];
    }
    tagsLabel.setText(tagsText, juce::dontSendNotification);

    moodProgressBar.setPercentage(mood.confidence);
    keyReadoutLabel.setText("KEY  —  " + mood.primaryMood, juce::dontSendNotification);
    phaseReadoutLabel.setText("PHASE  LIVE", juce::dontSendNotification);

    repaint();
}

void ModernUI::setMoodAnalysis(const std::string& analysis)
{
    analysisLabel.setText("Analysis: " + analysis, juce::dontSendNotification);
    statusMainLabel.setText("ENGINE  ACTIVE  ·  " + juce::String(analysis).substring(0, 80), juce::dontSendNotification);
    repaint();
}

void ModernUI::showFeaturePanel(const std::string& featureName)
{
    if (activeFeaturePanel != nullptr)
        activeFeaturePanel->setVisible(false);

    auto it = featurePanels.find(featureName);
    if (it != featurePanels.end())
    {
        activeFeaturePanel = it->second;
        activeFeaturePanel->setVisible(true);
    }

    updateFeatureButtonStates();
    resized();
    repaint();
}

void ModernUI::hideFeaturePanel()
{
    if (activeFeaturePanel != nullptr)
    {
        activeFeaturePanel->setVisible(false);
        activeFeaturePanel = nullptr;
    }

    updateFeatureButtonStates();
    repaint();
}

void ModernUI::toggleAdvancedFeatures()
{
    showAdvancedFeatures = !showAdvancedFeatures;
    repaint();
}

void ModernUI::onUploadMIDI()
{
    juce::FileChooser chooser("Select MIDI file", juce::File(), "*.mid;*.midi");
    if (chooser.browseForFileToOpen())
    {
        juce::File selectedFile = chooser.getResult();
        setMoodAnalysis("Import: " + selectedFile.getFileName().toStdString());
    }
}

void ModernUI::onDownloadReport()
{
    setMoodAnalysis("Export requested");
}

void ModernUI::updateFeatureButtonStates()
{
    for (auto& button : featureButtons)
    {
        button.isActive = (activeFeaturePanel != nullptr && activeFeaturePanel->getName() == button.name);
        button.button.setColour(juce::TextButton::buttonColourId,
                                button.isActive ? button.color.withAlpha(0.33f) : style.surfaceElevated);
    }
}
