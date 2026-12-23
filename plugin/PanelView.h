#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "emulator.h"
#include "front_panel.h"

class HydraProcessor;

// The Hydrasynth Desktop's front panel, drawn from the emulated hardware: the
// five displays, the buttons with their LEDs, the eight encoders with their LED
// rings, the data encoder, the filter knobs, the arpeggiator switches and the
// pads in their colours. Mouse and wheel operate the controls on the emulated
// panel. Everything is laid out on a fixed canvas and scaled to the component.
namespace juce { class AudioProcessorParameter; }

class PanelView : public juce::Component, private juce::Timer {
public:
    static constexpr float kCanvasWidth = 1960, kCanvasHeight = 1100;

    // The bottom bar's actions that belong to the editor.
    std::function<void()> onPatchName, onLoad, onSetup;

    explicit PanelView(HydraProcessor& processor);
    ~PanelView() override;

    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

private:
    // What the mouse is on: a button, knob, encoder or pad (index into its table).
    struct Target {
        enum class Kind { None, Button, Knob, Encoder, DataEncoder, Pad, Footer } kind = Kind::None;
        int index = 0;
    };

    void timerCallback() override;
    juce::Point<float> toCanvas(juce::Point<float> p) const;
    Target targetAt(juce::Point<float> canvas) const;
    void turn(const Target& target, int detents);
    // SHIFT: a click latches it until the next button (or another click on
    // SHIFT); the computer's Shift key, while the mouse is over the panel,
    // holds it (polled, as plugin windows often get no key events).
    void pressShift();
    void releaseShift(int delayMs);
    // A right-clicked button stays down for the next button press (SAVE: two),
    // standing in for the hardware's hold-one-press-another.
    void releaseHeld(int delayMs);
    void setKnob(int knob, float value);

    void paintDisplays(juce::Graphics& g);
    void paintButtons(juce::Graphics& g);
    void paintFrames(juce::Graphics& g);
    void paintFooter(juce::Graphics& g);
    void paintValueBubble(juce::Graphics& g);
    void followFooter();
    void repaintCanvas(juce::Rectangle<float> canvas);
    void stepPatch(int direction);
    void randomize();

    std::mt19937 random_{std::random_device{}()};
    int variationTicks_ = 0;  // until the pending variation is sent

    juce::Image face_;
public:
    // Rebuilds the face after a theme change.
    void refreshTheme();
private:
    std::unique_ptr<hydra::Emulator::Patches> patches_;
    std::uint64_t patchesGeneration_ = 0;
    juce::String footerText_{"starting..."};
    int footerTicks_ = 0;
    void paintModuleLines(juce::Graphics& g);
    void paintKnobs(juce::Graphics& g);
    void paintEncoders(juce::Graphics& g);
    void paintPads(juce::Graphics& g);

    HydraProcessor& processor_;
    std::unique_ptr<hydra::FrontPanel::Lights> lights_, shown_;  // the latest capture, and what is drawn
    std::uint64_t generation_ = 0;
    bool live_ = false;
    std::array<juce::Image, hydra::PanelDisplays::kCount> displays_;

    // Mouse gesture state.
    Target active_;
    juce::AudioProcessorParameter* knobParameter(int knob);
    void followHost();
    int gestureKnob_ = -1;
    float shownGain_ = 0;
    float dragStartY_ = 0, dragValue_ = 0, dragAccumulator_ = 0;
    float wheelAccumulator_ = 0;
    bool shiftLatched_ = false, shiftForGesture_ = false;
    bool shiftKeyHeld_ = false;  // the computer's Shift key, held while the mouse is over the panel
    void followShiftKey();
    int heldButton_ = -1, heldPresses_ = 0;
    std::array<float, hydra::FrontPanel::kKnobs> knobValues_{0.5f, 0.5f, 0.5f};  // cutoff, resonance, drive/morph
    std::array<int, hydra::FrontPanel::kArpSwitches> arpPositions_{};
};
