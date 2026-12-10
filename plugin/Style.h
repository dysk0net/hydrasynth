#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The look: a warm brushed-metal face, dark knobs with dotted scales and orange
// value arcs, and a charcoal side panel.
namespace style {
inline const juce::Colour kFaceTop(0xffdedacf), kFaceBottom(0xffcdc7b9), kEdge(0xff6f6a5e), kFrame(0xff8e8a80), kInk(0xff292a2d),
    kInkSoft(0xff55534d), kOrange(0xffc8501e), kOrangeLight(0xffe77a35), kDark(0xff2f3234), kDarker(0xff141517),
    kCream(0xffe9e5da), kAmber(0xffe8a23c);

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
    LookAndFeel() {
        setColour(juce::PopupMenu::backgroundColourId, kDark);
        setColour(juce::PopupMenu::textColourId, kCream);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, kOrange);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::AlertWindow::backgroundColourId, kDark);
        setColour(juce::AlertWindow::textColourId, kCream);
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3d4043));
        setColour(juce::TextButton::buttonOnColourId, kOrange);
        setColour(juce::TextButton::textColourOffId, kCream);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        setColour(juce::ScrollBar::thumbColourId, juce::Colour(0xff77736a));
    }
};
}  // namespace style
