#include "HydraEditor.h"

#include <algorithm>
#include <cmath>

#include "HydraProcessor.h"

HydraEditor::HydraEditor(HydraProcessor& owner) : AudioProcessorEditor(owner), processor_(owner), browser_(owner), panel_(owner) {
    setLookAndFeel(&lookAndFeel_);
    addChildComponent(browser_);
    addAndMakeVisible(panel_);
    panel_.onPatchName = [this] { showBrowser(!browser_.isVisible(), true); };
    panel_.onLoad = [this] { showLoad(); };
    panel_.onSetup = [this] { showSetup(); };
    setConstrainer(&constrainer_);
    setResizable(true, true);
    showBrowser(processor_.browserVisible(), false);
    const juce::Point<int> size = constrainer_.sizeFor(1560);
    setSize(size.x, size.y);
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
    constrainer_.setLayout(browser_.isVisible() ? kBrowserWidth : 0, 0, PanelView::kCanvasWidth / PanelView::kCanvasHeight, 700, 2400);
}

void HydraEditor::showBrowser(bool visible, bool resizeWindow) {
    if (browser_.isVisible() == visible && resizeWindow)
        return;
    const int panelWidth = panel_.getWidth();
    browser_.setVisible(visible);
    processor_.setBrowserVisible(visible);
    updateResizeLimits();
    if (resizeWindow) {
        const juce::Point<int> size = constrainer_.sizeFor(panelWidth);
        setSize(size.x, size.y);
    } else {
        resized();
    }
}

void HydraEditor::resized() {
    auto area = getLocalBounds();
    if (browser_.isVisible())
        browser_.setBounds(area.removeFromRight(kBrowserWidth));
    panel_.setBounds(area);
}

void HydraEditor::showLoad() {
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel_);
    menu.addSectionHeader("Load a .hydra bank or .patch into");
    for (int bank = 0; bank < hydra::Emulator::Patches::kBanks; ++bank)
        menu.addItem(bank + 1, "Bank " + juce::String::charToString(static_cast<juce::juce_wchar>('A' + bank)));
    menu.showMenuAsync(juce::PopupMenu::Options().withParentComponent(this), [safe = juce::Component::SafePointer(this)](int result) {
        if (safe == nullptr || result <= 0)
            return;
        safe->showBrowser(true, true);
        safe->browser_.selectBank(result - 1);
        safe->browser_.chooseBank();
    });
}

void HydraEditor::showSetup() {
    juce::PopupMenu latency;
    for (std::size_t i = 0; i < HydraProcessor::kLatencyFrames.size(); ++i)
        latency.addItem(10 + static_cast<int>(i),
                        juce::String(std::lround(1000.0 * HydraProcessor::kLatencyFrames[i] / 44100.0)) + " ms", true,
                        processor_.latencyChoice() == static_cast<int>(i));
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel_);
    menu.addItem(1, "Choose firmware (.dat)...");
    menu.addSubMenu("Latency (raise if it crackles)", latency);
    menu.addItem(5, "Startup bank (loads into A)...");
    menu.addItem(6, "Reset patch library (reload startup bank)");
    menu.addItem(2, "Patch browser", true, browser_.isVisible());
    menu.addItem(4, "Dark theme", true, style::dark);
    menu.addSeparator();
    menu.addItem(3, processor_.statusText(), false);
    menu.showMenuAsync(juce::PopupMenu::Options().withParentComponent(this), [safe = juce::Component::SafePointer(this)](int result) {
        if (safe == nullptr)
            return;
        if (result == 1)
            safe->chooseFirmware();
        else if (result == 2)
            safe->showBrowser(!safe->browser_.isVisible(), true);
        else if (result == 6)
            safe->processor_.resetLibrary();
        else if (result == 5)
            safe->chooseStartupBank();
        else if (result == 4) {
            safe->processor_.setDarkTheme(!style::dark);
            style::setDark(!style::dark);
            safe->lookAndFeel_.refresh();
            safe->panel_.refreshTheme();
            safe->browser_.repaint();
            safe->repaint();
        } else if (result >= 10)
            safe->processor_.setLatencyChoice(result - 10);
    });
}

void HydraEditor::chooseStartupBank() {
    chooser_ = std::make_unique<juce::FileChooser>("Bank to load into A at startup (.hydra)", processor_.startupBank(), "*.hydra;*.patch");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& chooser) {
                              const juce::File file = chooser.getResult();
                              if (file.existsAsFile())
                                  processor_.setStartupBank(file);
                          });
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
