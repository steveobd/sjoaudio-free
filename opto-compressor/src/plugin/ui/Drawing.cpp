#include "Drawing.h"

#include "Palette.h"

#include <cmath>

namespace
{
constexpr auto kPi = juce::MathConstants<float>::pi;
constexpr int kFanSlices = 120;
constexpr float kFanAngle = -0.6f;      // Where the brightest fan sits, in radians from vertical.
constexpr float kFanSharpness = 3.0f;
constexpr float kPrintEdgeAlpha = 0.45f;
constexpr float kPrintEdgeOffset = 0.8f;
}

void drawing::softShadow (juce::Graphics& g, juce::Point<float> centre, float radius, float softness, float alpha)
{
    const auto outer = radius + softness;
    juce::ColourGradient fade { juce::Colours::black.withAlpha (alpha), centre.x, centre.y,
                                juce::Colours::transparentBlack, centre.x + outer, centre.y, true };
    fade.addColour (radius / outer, juce::Colours::black.withAlpha (alpha));
    fade.addColour ((radius + 0.4f * softness) / outer, juce::Colours::black.withAlpha (alpha * 0.35f));
    g.setGradientFill (fade);
    g.fillEllipse (juce::Rectangle<float> (2.0f * outer, 2.0f * outer).withCentre (centre));
}

void drawing::printedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Justification justification)
{
    g.setColour (juce::Colours::white.withAlpha (kPrintEdgeAlpha));
    g.drawText (text, area.translated (0.0f, kPrintEdgeOffset), justification, false);
    g.setColour (palette::print);
    g.drawText (text, area, justification, false);
}

void drawing::spunDisc (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour dark, juce::Colour light)
{
    const auto disc = juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (centre);
    g.setColour (dark);
    g.fillEllipse (disc);

    constexpr auto slice = 2.0f * kPi / kFanSlices;
    for (int i = 0; i < kFanSlices; ++i)
    {
        const auto from = slice * static_cast<float> (i);
        const auto brightness = std::pow (std::abs (std::cos (from + 0.5f * slice - kFanAngle)), kFanSharpness);
        juce::Path wedge;
        wedge.addPieSegment (disc, from, from + 1.5f * slice, 0.0f);  // Overlaps the next, so no seams show.
        g.setColour (dark.interpolatedWith (light, brightness));
        g.fillPath (wedge);
    }
}
