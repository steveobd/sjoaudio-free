#include "Footswitch.h"

#include "Parameters.h"

Footswitch::Footswitch (juce::AudioProcessorValueTreeState& state, const IPanelArt& art)
    : juce::Button ("Bypass"), attachment (state, ParameterIds::bypass, *this)
{
    setTitle ("Bypass");
    setClickingTogglesState (true);
    setBounds (art.getArea (PanelParts::footswitch));

    for (int i = 0; i < art.getFrameCount (PanelParts::footswitch); ++i)
        pictures.add (art.loadFrame (PanelParts::footswitch, i));
}

void Footswitch::paintButton (juce::Graphics& g, bool, bool down)
{
    const auto lampOn = ! getToggleState();
    drawFrame (g, *this, pictures[(lampOn ? 2 : 0) + (down ? 1 : 0)]);
}
