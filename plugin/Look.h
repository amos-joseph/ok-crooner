// Colours in the manner of Live's dark theme.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace look {
const juce::Colour back{0xff2a2a2a}, panel{0xff363636}, field{0xff1e1e1e}, line{0xff4a4a4a}, text{0xffc8c8c8}, dim{0xff8c8c8c},
    sing{0xffffa54c}, speak{0xff5fb0e5};

struct Theme : juce::LookAndFeel_V4 {
    Theme() : LookAndFeel_V4(ColourScheme{back, field, panel, line, text, line, juce::Colours::black, sing, text}) {
        setColour(juce::TextButton::buttonColourId, panel);
        setColour(juce::TextButton::buttonOnColourId, sing);
        setColour(juce::TextButton::textColourOnId, juce::Colours::black);
        setColour(juce::Slider::trackColourId, sing);
        setColour(juce::Slider::thumbColourId, text);
    }
    // An arc from the neutral position: the middle for knobs that go both ways, otherwise zero.
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float from, float to, juce::Slider& s) override {
        const auto c = juce::Rectangle<int>(x, y, w, h).toFloat().getCentre();
        const float r = float(juce::jmin(w, h)) / 2 - 3, at = from + pos * (to - from);
        const float rest = from + float(s.valueToProportionOfLength(juce::jlimit(s.getMinimum(), s.getMaximum(), 0.0))) * (to - from);
        auto arc = [&](float a, float b, juce::Colour colour) {
            juce::Path p;
            p.addCentredArc(c.x, c.y, r, r, 0, juce::jmin(a, b), juce::jmax(a, b), true);
            g.setColour(colour);
            g.strokePath(p, juce::PathStrokeType(3.0f));
        };
        arc(from, to, line);
        arc(rest, at, s.isEnabled() ? sing : dim);
        g.setColour(text);
        g.drawLine({c.getPointOnCircumference(r * 0.25f, at), c.getPointOnCircumference(r + 1, at)}, 2.0f);
    }
};
} // namespace look
