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
};
} // namespace look
