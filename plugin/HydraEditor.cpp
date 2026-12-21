#include "HydraEditor.h"

#include <algorithm>
#include <cmath>

#include "HydraProcessor.h"

HydraEditor::HydraEditor(HydraProcessor& owner) : AudioProcessorEditor(owner), processor_(owner), browser_(owner), panel_(owner) {
    setLookAndFeel(&laf_);
    firmware_.setFont(juce::FontOptions(13.0f));
    firmware_.setColour(juce::Label::textColourId, theme::shift);
    status_.setFont(juce::FontOptions(12.0f));
    status_.setColour(juce::Label::textColourId, theme::label);
    status_.setJustificationType(juce::Justification::centredRight);
    for (juce::Label* label : {&firmware_, &status_})
        addAndMakeVisible(*label);
    addAndMakeVisible(chooseFirmware_);
    chooseFirmware_.onClick = [this] { chooseFirmware(); };
    for (std::size_t i = 0; i < HydraProcessor::kLatencyFrames.size(); ++i)
        latency_.addItem("Latency " + juce::String(std::lround(1000.0 * HydraProcessor::kLatencyFrames[i] / 44100.0)) + " ms",
                         static_cast<int>(i) + 1);
    latency_.setSelectedId(processor_.latencyChoice() + 1, juce::dontSendNotification);
    latency_.setTooltip("How far the emulator runs ahead of the host. Lower is more direct; raise it if the audio crackles.");
    latency_.onChange = [this] { processor_.setLatencyChoice(latency_.getSelectedId() - 1); };
    addAndMakeVisible(latency_);
    togglePatches_.setClickingTogglesState(true);
    togglePatches_.setTooltip("Show or hide the patch browser");
    togglePatches_.onClick = [this] { showBrowser(togglePatches_.getToggleState(), true); };
    addAndMakeVisible(togglePatches_);
    addChildComponent(browser_);
    addAndMakeVisible(panel_);
    // The panel keeps its proportions; the status bar and the browser have fixed sizes.
    setConstrainer(&constrainer_);
    setResizable(true, true);
    const bool browser = processor_.browserVisible();
    showBrowser(browser, false);
    const juce::Point<int> size = constrainer_.sizeFor(1372);
    setSize(size.x, size.y);
    timerCallback();
    startTimerHz(4);
}

HydraEditor::~HydraEditor() { setLookAndFeel(nullptr); }

void PanelConstrainer::setLayout(int extraWidth, int extraHeight, double aspect, int minPanelWidth, int maxPanelWidth) {
    extraWidth_ = extraWidth;
    extraHeight_ = extraHeight;
    aspect_ = aspect;
    minPanelWidth_ = minPanelWidth;
    maxPanelWidth_ = maxPanelWidth;
    const juce::Point<int> smallest = sizeFor(minPanelWidth), largest = sizeFor(maxPanelWidth);
    setSizeLimits(smallest.x, smallest.y, largest.x, largest.y);
}

juce::Point<int> PanelConstrainer::sizeFor(int panelWidth) const {
    return {panelWidth + extraWidth_, static_cast<int>(std::lround(panelWidth / aspect_)) + extraHeight_};
}

void PanelConstrainer::checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>&, const juce::Rectangle<int>&,
                                   bool isStretchingTop, bool isStretchingLeft, bool isStretchingBottom, bool isStretchingRight) {
    // The panel width the drag asks for: from the width when a side is dragged,
    // from the height when the top or bottom is; for a corner (or a host's
    // resize request, which names no edge) the size on the aspect ratio's line
    // nearest to the one proposed (stateless, so the steps of a drag do not
    // fight, and it follows the mouse both ways).
    const bool horizontal = isStretchingLeft || isStretchingRight, vertical = isStretchingTop || isStretchingBottom;
    const int fromWidth = bounds.getWidth() - extraWidth_;
    const int fromHeight = static_cast<int>(std::lround((bounds.getHeight() - extraHeight_) * aspect_));
    int panelWidth = fromWidth;
    if (vertical && !horizontal)
        panelWidth = fromHeight;
    else if (vertical == horizontal) {
        const double a2 = aspect_ * aspect_;
        panelWidth = static_cast<int>(std::lround((fromWidth + fromHeight / a2) / (1.0 + 1.0 / a2)));
    }
    panelWidth = std::clamp(panelWidth, minPanelWidth_, maxPanelWidth_);
    const juce::Point<int> size = sizeFor(panelWidth);
    // Keep the edges that are not dragged where they are.
    const int x = isStretchingLeft ? bounds.getRight() - size.x : bounds.getX();
    const int y = isStretchingTop ? bounds.getBottom() - size.y : bounds.getY();
    bounds = {x, y, size.x, size.y};
}

void HydraEditor::updateResizeLimits() {
    constrainer_.setLayout(browser_.isVisible() ? kBrowserWidth : 0, kBarHeight, PanelView::kCanvasWidth / PanelView::kCanvasHeight, 700, 2400);
}

void HydraEditor::showBrowser(bool visible, bool resizeWindow) {
    togglePatches_.setToggleState(visible, juce::dontSendNotification);
    if (browser_.isVisible() == visible && resizeWindow)
        return;
    browser_.setVisible(visible);
    processor_.setBrowserVisible(visible);
    updateResizeLimits();
    if (resizeWindow) {
        const juce::Point<int> size = constrainer_.sizeFor(getWidth() - (visible ? 0 : kBrowserWidth));
        setSize(size.x, size.y);
    }
    else
        resized();
}

void HydraEditor::paint(juce::Graphics& g) {
    g.setGradientFill(juce::ColourGradient(theme::ground1, 0, 0, theme::ground0, static_cast<float>(getWidth()), 0, false));
    g.fillAll();
    // The top bar: a pane of glass with the name on it and a light for the instrument's state.
    const auto bar = getLocalBounds().removeFromTop(kBarHeight).toFloat();
    g.setGradientFill(juce::ColourGradient(juce::Colours::white.withAlpha(0.075f), 0, bar.getY(), juce::Colours::white.withAlpha(0.02f), 0, bar.getBottom(), false));
    g.fillRect(bar);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    g.fillRect(bar.getX(), bar.getBottom() - 1.0f, bar.getWidth(), 1.0f);
    g.setGradientFill(juce::ColourGradient(theme::text, 18, 0, theme::accent, 160, 0, false));
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold).withKerningFactor(0.16f));
    g.drawText("SYDRAHYNTH", juce::Rectangle<float>(18, 0, 170, bar.getHeight()), juce::Justification::centredLeft);
    const juce::Point<float> dot(static_cast<float>(status_.getRight()) + 14.0f, bar.getCentreY());
    theme::glow(g, dot, 11, statusColour_, 0.55f);
    g.setColour(statusColour_);
    g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre(dot));
}

void HydraEditor::resized() {
    auto area = getLocalBounds();
    auto bar = area.removeFromTop(kBarHeight).reduced(12, 0);
    const auto centred = [](juce::Rectangle<int> r) { return r.withSizeKeepingCentre(r.getWidth(), 30); };
    bar.removeFromLeft(176);
    togglePatches_.setBounds(centred(bar.removeFromLeft(92)));
    bar.removeFromLeft(14);
    chooseFirmware_.setBounds(centred(bar.removeFromRight(112)));
    bar.removeFromRight(8);
    latency_.setBounds(centred(bar.removeFromRight(142)));
    bar.removeFromRight(10);
    bar.removeFromRight(26);  // room for the state light
    status_.setBounds(bar.removeFromRight(juce::jmin(bar.getWidth() / 2 + 60, 460)));
    firmware_.setBounds(bar);
    if (browser_.isVisible())
        browser_.setBounds(area.removeFromLeft(kBrowserWidth));
    panel_.setBounds(area);
}

void HydraEditor::timerCallback() {
    const juce::File file = processor_.firmwareFile();
    // Only a missing firmware is worth a line; the path is the button's tooltip.
    const bool missing = !file.existsAsFile();
    firmware_.setText(!missing ? juce::String()
                      : file == juce::File() ? juce::String("No firmware chosen: pick the Desktop 2.2.0 firmware (.dat) from the ASM firmware pack")
                                             : "Firmware not found: " + file.getFullPathName(),
                      juce::dontSendNotification);
    chooseFirmware_.setTooltip(missing ? juce::String("Choose the firmware file") : "Firmware: " + file.getFullPathName());
    const juce::String status = processor_.statusText();
    status_.setText(status, juce::dontSendNotification);
    status_.setTooltip(status);
    const juce::Colour colour = missing || status.containsIgnoreCase("fail") ? juce::Colour(0xffff5d6c)
                                : status.startsWithIgnoreCase("running")     ? juce::Colour(0xff4ade80)
                                                                             : theme::amber;
    if (colour != statusColour_) {
        statusColour_ = colour;
        repaint(0, 0, getWidth(), kBarHeight);
    }
}

void HydraEditor::chooseFirmware() {
    chooser_ = std::make_unique<juce::FileChooser>("Desktop 2.2.0 firmware (.dat)", processor_.firmwareFile(), "*.dat");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& chooser) {
                              const juce::File file = chooser.getResult();
                              if (file.existsAsFile())
                                  processor_.setFirmwareFile(file);
                          });
}
