#include "Footswitch.h"

#include "Palette.h"
#include "Parameters.h"

namespace
{
constexpr float kLampDiameter = 14.0f;
constexpr float kNutDiameter = 58.0f;
constexpr float kCapDiameter = 38.0f;
}

Footswitch::Switch::Switch() : juce::Button ("Bypass")
{
    setTitle ("Bypass");
    setClickingTogglesState (true);
}

void Footswitch::Switch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto area = getLocalBounds().toFloat();
    const auto on = ! getToggleState();

    const auto lamp = juce::Rectangle<float> (kLampDiameter, kLampDiameter).withCentre ({ area.getCentreX(), area.getY() + 16.0f });
    if (on)
    {
        const auto halo = lamp.expanded (10.0f);
        g.setGradientFill ({ palette::lampOn.withAlpha (0.55f), halo.getCentreX(), halo.getCentreY(),
                             palette::lampOn.withAlpha (0.0f), halo.getRight(), halo.getCentreY(), true });
        g.fillEllipse (halo);
    }
    g.setColour (juce::Colour::greyLevel (0.55f));
    g.fillEllipse (lamp.expanded (2.5f));
    g.setColour (on ? palette::lampOn : palette::lampOff);
    g.fillEllipse (lamp);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.2f));
    g.fillEllipse (lamp.reduced (4.0f).translated (-2.0f, -2.0f));

    const auto centre = juce::Point<float> (area.getCentreX(), area.getBottom() - kNutDiameter * 0.5f - 6.0f);
    const auto nut = juce::Rectangle<float> (kNutDiameter, kNutDiameter).withCentre (centre);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (nut.translated (0.0f, 4.0f));
    juce::Path hexagon;
    hexagon.addPolygon (centre, 6, kNutDiameter * 0.5f);
    g.setGradientFill ({ juce::Colour::greyLevel (0.8f), nut.getX(), nut.getY(), juce::Colour::greyLevel (0.35f), nut.getRight(), nut.getBottom(), false });
    g.fillPath (hexagon);

    const auto cap = juce::Rectangle<float> (kCapDiameter, kCapDiameter).withCentre (centre).reduced (down ? 1.5f : 0.0f);
    g.setGradientFill ({ juce::Colour::greyLevel (highlighted ? 1.0f : 0.95f), cap.getX(), cap.getY(),
                         juce::Colour::greyLevel (0.45f), cap.getRight(), cap.getBottom(), false });
    g.fillEllipse (cap);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (cap, 1.2f);
}

Footswitch::Footswitch (juce::AudioProcessorValueTreeState& state) : attachment (state, ParameterIds::bypass, bypass)
{
    addAndMakeVisible (bypass);
}

void Footswitch::resized() { bypass.setBounds (getLocalBounds()); }
