#include "ToggleSwitch.h"

#include "Drawing.h"
#include "Palette.h"

namespace
{
constexpr int kLabelHeight = 18;
}

void ToggleSwitch::Lever::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto area = getLocalBounds().toFloat();
    const auto centre = area.getCentre();
    const auto nut = juce::jmin (area.getWidth(), area.getHeight()) * 0.46f;
    const auto disc = [centre] (float radius) { return juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (centre); };

    drawing::softShadow (g, centre.translated (0.0f, nut * 0.08f), nut * 0.64f, nut * 0.28f, 0.45f);

    juce::Path hexagon;
    hexagon.addPolygon (centre, 6, nut * 0.62f, 0.0f);
    g.setGradientFill ({ juce::Colour::greyLevel (0.97f), centre.x, centre.y - nut * 0.6f,
                         juce::Colour::greyLevel (0.45f), centre.x, centre.y + nut * 0.6f, false });
    g.fillPath (hexagon);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (hexagon, juce::PathStrokeType (0.8f));

    // The nut's turned face, then the threaded bush the lever pivots in.
    drawing::spunDisc (g, centre, nut * 0.51f, juce::Colour::greyLevel (0.58f), juce::Colour::greyLevel (0.95f));
    g.setGradientFill ({ juce::Colour::greyLevel (0.35f), centre.x, centre.y - nut * 0.4f,
                         juce::Colour::greyLevel (0.85f), centre.x, centre.y + nut * 0.4f, false });
    g.fillEllipse (disc (nut * 0.40f));
    g.setColour (palette::black);
    g.fillEllipse (disc (nut * 0.33f));

    const auto reach = area.getHeight() * 0.31f * (getToggleState() ? 1.0f : -1.0f);
    const auto tip = centre.translated (0.0f, reach);
    const auto root = nut * 0.15f, end = nut * 0.26f;
    juce::Path bat;  // Slim at the pivot, swelling to a round end.
    bat.startNewSubPath (centre.x - root, centre.y);
    bat.lineTo (centre.x + root, centre.y);
    bat.lineTo (tip.x + end, tip.y);
    bat.lineTo (tip.x - end, tip.y);
    bat.closeSubPath();
    juce::Path ball;
    ball.addEllipse (juce::Rectangle<float> (2.0f * end, 2.0f * end).withCentre (tip));
    juce::Path pivot;
    pivot.addEllipse (disc (root));

    drawing::softShadow (g, tip.translated (0.0f, nut * 0.08f), end * 0.8f, end * 0.6f, 0.45f);
    const auto shine = highlighted ? 1.0f : 0.94f;
    juce::ColourGradient chrome { juce::Colour::greyLevel (0.42f), centre.x - end, 0.0f, juce::Colour::greyLevel (0.30f), centre.x + end, 0.0f, false };
    chrome.addColour (0.32, juce::Colour::greyLevel (shine));
    chrome.addColour (0.55, juce::Colour::greyLevel (0.72f));
    chrome.addColour (0.88, juce::Colour::greyLevel (0.36f));
    g.setGradientFill (chrome);
    g.fillPath (pivot);
    g.fillPath (bat);
    g.setGradientFill ({ juce::Colour::greyLevel (shine), tip.x - end * 0.35f, tip.y - end * 0.4f,
                         juce::Colour::greyLevel (0.34f), tip.x + end, tip.y + end, true });
    g.fillPath (ball);
}

ToggleSwitch::ToggleSwitch (juce::AudioParameterChoice& parameter)
    : choices (parameter.choices),
      lever (parameter.getName (64)),
      attachment (parameter, [this] (float index) { lever.setToggleState (juce::roundToInt (index) == 1, juce::dontSendNotification); })
{
    lever.setTitle (parameter.getName (64));
    lever.onClick = [this] { attachment.setValueAsCompleteGesture (lever.getToggleState() ? 0.0f : 1.0f); };
    addAndMakeVisible (lever);
    attachment.sendInitialUpdate();
}

void ToggleSwitch::resized()
{
    lever.setBounds (getLocalBounds().reduced (0, kLabelHeight));
}

void ToggleSwitch::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setFont (palette::font (13.0f));
    drawing::printedText (g, choices[0].toUpperCase(), area.removeFromTop (kLabelHeight), juce::Justification::centred);
    drawing::printedText (g, choices[1].toUpperCase(), area.removeFromBottom (kLabelHeight), juce::Justification::centred);
}
