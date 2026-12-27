#include "Knob.h"

Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId, const IPanelArt& artToShow)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox),
      art (artToShow),
      part (parameterId),
      attachment (state, parameterId, *this)
{
    setTitle (state.getParameter (parameterId)->getName (64));
    setBounds (art.getArea (part));
}

void Knob::parentHierarchyChanged()
{
    juce::Slider::parentHierarchyChanged();
    // The value pop-up is clipped to the component it lives in, and the knob itself is too small for it.
    setPopupDisplayEnabled (true, true, getParentComponent());
}

void Knob::paint (juce::Graphics& g)
{
    const auto frame = juce::roundToInt (valueToProportionOfLength (getValue()) * (art.getFrameCount (part) - 1));
    if (frame != shownFrame)
    {
        picture = art.loadFrame (part, frame);
        shownFrame = frame;
    }
    drawFrame (g, *this, picture);
}
