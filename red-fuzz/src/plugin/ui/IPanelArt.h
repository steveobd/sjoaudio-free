#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Pictures of the pedal: its background, and each moving part in every position. Parts are found by name.
class IPanelArt
{
public:
    virtual ~IPanelArt() = default;

    // Where the part goes on the panel, before the panel is scaled to the window.
    virtual juce::Rectangle<int> getArea (const juce::String& part) const = 0;
    virtual int getFrameCount (const juce::String& part) const = 0;
    virtual juce::Image loadFrame (const juce::String& part, int frame) const = 0;
};

namespace PanelParts
{
inline constexpr auto background = "background";
inline constexpr auto glow = "glow";        // From resting to fully driven.
inline constexpr auto footswitch = "switch"; // Lamp off: up, pressed. Lamp on: up, pressed.
// The knobs are named after their parameters, and run from 0 to 10.
}

inline void drawFrame (juce::Graphics& g, const juce::Component& target, const juce::Image& frame, float opacity = 1.0f)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (opacity);
    g.drawImage (frame, target.getLocalBounds().toFloat());
}
