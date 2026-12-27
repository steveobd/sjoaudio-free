#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Drawing shared by the parts of the panel. Everything is lit from above.
namespace drawing
{
// A soft-edged round shadow, solid out to the given radius and gone by radius + softness.
void softShadow (juce::Graphics&, juce::Point<float> centre, float radius, float softness, float alpha);

// Lettering with a thin lit edge beneath it, as if pressed into the metal. Uses the current font.
void printedText (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Justification);

// A disc turned on a lathe: light catches it in two opposite fans.
void spunDisc (juce::Graphics&, juce::Point<float> centre, float radius, juce::Colour dark, juce::Colour light);
}
