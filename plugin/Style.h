#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The look: a warm brushed-metal face, dark knobs with dotted scales and orange
// value arcs, and a charcoal side panel.
namespace style {
inline const juce::Colour kDark(0xff2f3234), kDarker(0xff141517);

// The surfaces and inks that change with the theme (light: warm brushed metal;
// dark: charcoal metal). Set once with setDark(), before the panel is drawn.
inline juce::Colour kOrange, kOrangeLight, kLedOn, kLedOff, kCream, kAmber, kFaceTop, kFaceBottom, kEdge, kFrame, kFrameLight, kInk, kInkSoft, kScale, kLine, kRingOff, kSkirtTop, kSkirtBottom,
    kKnurl, kBezelTop, kBezelBottom, kPadOff, kPadRim, kBadge, kKnobRim, kBrowserBack;
inline bool dark = false;
inline void setDark(bool on) {
    dark = on;
    if (on) {
        kFaceTop = juce::Colour(0xff303236); kFaceBottom = juce::Colour(0xff222427); kEdge = juce::Colour(0xff0d0e0f);
        kFrame = juce::Colour(0xff55585e); kFrameLight = juce::Colours::black.withAlpha(0.45f);
        kInk = juce::Colour(0xfff6f2e8); kInkSoft = juce::Colour(0xffc4c0b4); kScale = juce::Colour(0xff8f8c82);
        kLine = juce::Colour(0xff6f6d64); kRingOff = juce::Colour(0xff4c4a45);
        kSkirtTop = juce::Colour(0xff777a80); kSkirtBottom = juce::Colour(0xff2b2d30); kKnurl = juce::Colour(0x77000000);
        kBezelTop = juce::Colour(0xff55585d); kBezelBottom = juce::Colour(0xff2a2b2e); kPadOff = juce::Colour(0xff1f2022);
        kPadRim = juce::Colour(0xff0b0b0c); kBadge = juce::Colour(0xff121315); kKnobRim = juce::Colour(0xff5d6066);
        kBrowserBack = juce::Colour(0xff222427);
        kOrange = juce::Colour(0xff17d3e6); kOrangeLight = juce::Colour(0xff6ff0ff); kLedOn = juce::Colour(0xff4fe6f5); kLedOff = juce::Colour(0xff0f2a2e);
        kCream = juce::Colour(0xfffbf8f0); kAmber = juce::Colour(0xff5fe3f2);
    } else {
        kFaceTop = juce::Colour(0xffdedacf); kFaceBottom = juce::Colour(0xffcdc7b9); kEdge = juce::Colour(0xff6f6a5e);
        kFrame = juce::Colour(0xff8e8a80); kFrameLight = juce::Colours::white.withAlpha(0.55f);
        kInk = juce::Colour(0xff292a2d); kInkSoft = juce::Colour(0xff55534d); kScale = juce::Colour(0xff3c3b37);
        kLine = juce::Colour(0xff4d4c47); kRingOff = juce::Colour(0xff5d5a52);
        kSkirtTop = juce::Colour(0xfff1efea); kSkirtBottom = juce::Colour(0xff8d8d91); kKnurl = juce::Colour(0x66303033);
        kBezelTop = juce::Colour(0xffe9e7e2); kBezelBottom = juce::Colour(0xff97969a); kPadOff = juce::Colour(0xff35363a);
        kPadRim = juce::Colour(0xff2a2b2e); kBadge = juce::Colour(0xff26272b); kKnobRim = juce::Colour(0xff111214);
        kBrowserBack = juce::Colour(0xffcdc7b9);
        kOrange = juce::Colour(0xffc8501e); kOrangeLight = juce::Colour(0xffe77a35); kLedOn = juce::Colour(0xffff8a3c); kLedOff = juce::Colour(0xff3a1c14);
        kCream = juce::Colour(0xffe9e5da); kAmber = juce::Colour(0xffe8a23c);
    }
}
inline const bool kInitialised = (setDark(false), true);

inline juce::Font font(float height, bool bold = true) {
    return juce::Font(juce::FontOptions(height, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font mono(float height) {
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), height, juce::Font::bold));
}

// A raised charcoal key.
inline void key(juce::Graphics& g, juce::Rectangle<float> r, bool held, float corner = 5.0f) {
    g.setColour(juce::Colours::black.withAlpha(0.22f));
    g.fillRoundedRectangle(r.translated(0, held ? 1.0f : 3.0f), corner);
    g.setGradientFill(juce::ColourGradient(juce::Colour(held ? 0xff2a2c30 : 0xff55585e), 0, r.getY(),
                                           juce::Colour(held ? 0xff1c1d20 : 0xff222327), 0, r.getBottom(), false));
    g.fillRoundedRectangle(r, corner);
    g.setColour(juce::Colour(0xff121315));
    g.drawRoundedRectangle(r, corner, 1.5f);
}

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel() { refresh(); }
    // Takes the current theme's accent.
    void refresh() {
        setColour(juce::PopupMenu::backgroundColourId, kDark);
        setColour(juce::PopupMenu::textColourId, kCream);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, kOrange);
        setColour(juce::PopupMenu::highlightedTextColourId, dark ? kDarker : juce::Colours::white);
        setColour(juce::AlertWindow::backgroundColourId, kDark);
        setColour(juce::AlertWindow::textColourId, kCream);
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3d4043));
        setColour(juce::TextButton::buttonOnColourId, kOrange);
        setColour(juce::TextButton::textColourOffId, kCream);
        setColour(juce::TextButton::textColourOnId, dark ? kDarker : juce::Colours::white);
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff77736a));
    }
};
}  // namespace style
