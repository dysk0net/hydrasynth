#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PanelView.h"
#include "PatchBrowser.h"
#include "Style.h"

class HydraProcessor;

// Keeps the front panel's proportions when the window is resized: the panel's
// area (the window less fixed extras, the patch browser) keeps a fixed aspect
// ratio, whichever edge or corner is dragged.
class PanelConstrainer : public juce::ComponentBoundsConstrainer {
public:
    void setLayout(int extraWidth, int extraHeight, double aspect, int minPanelWidth, int maxPanelWidth);
    // The window size for a panel width.
    juce::Point<int> sizeFor(int panelWidth) const;
    void checkBounds(juce::Rectangle<int>& bounds, const juce::Rectangle<int>& previous, const juce::Rectangle<int>& limits,
                     bool isStretchingTop, bool isStretchingLeft, bool isStretchingBottom, bool isStretchingRight) override;

private:
    int extraWidth_ = 0, extraHeight_ = 0, minPanelWidth_ = 700, maxPanelWidth_ = 2400;
    double aspect_ = 1.8;
};

// The editor: the front panel with its bottom bar, and the patch browser to its
// right (opened by clicking the patch name).
class HydraEditor : public juce::AudioProcessorEditor {
public:
    explicit HydraEditor(HydraProcessor& owner);
    ~HydraEditor() override;

    void resized() override;

private:
    static constexpr int kBrowserWidth = 270;

    void chooseFirmware();
    void chooseStartupBank();
    void showSetup();
    void showLoad();
    // Shows or hides the patch browser; the window grows or shrinks by its width.
    void showBrowser(bool visible, bool resizeWindow);
    void updateResizeLimits();

    HydraProcessor& processor_;
    style::LookAndFeel lookAndFeel_;
    std::unique_ptr<juce::FileChooser> chooser_;
    PatchBrowser browser_;
    PanelView panel_;
    PanelConstrainer constrainer_;
};
