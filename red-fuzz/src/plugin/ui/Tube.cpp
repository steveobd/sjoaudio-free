#include "Tube.h"

#include "Palette.h"

namespace
{
constexpr int kFramesPerSecond = 30;
constexpr float kFollow = 0.25f;            // Share of the way to the new brightness per frame.
constexpr float kRedrawThreshold = 0.004f;
constexpr float kIdleGlow = 0.3f;
constexpr float kGlassWidth = 76.0f;
constexpr float kSocketHeight = 20.0f;
}

Tube::Tube (const ITubeActivitySource& sourceToShow) : source (sourceToShow)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (kFramesPerSecond);
}

void Tube::timerCallback()
{
    const auto step = kFollow * (source.getTubeActivity() - shown);
    if (std::abs (step) > kRedrawThreshold)
    {
        shown += step;
        repaint();
    }
}

void Tube::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    const auto x = area.getCentreX();
    const auto glow = kIdleGlow + (1.0f - kIdleGlow) * shown;

    const auto glass = juce::Rectangle<float> (kGlassWidth, area.getHeight() - kSocketHeight - 14.0f)
                           .withCentre ({ x, 0.0f }).withY (14.0f);

    // Light thrown on the surroundings.
    const auto halo = juce::Rectangle<float> (area.getWidth(), area.getWidth()).withCentre ({ x, glass.getCentreY() + 14.0f });
    g.setGradientFill ({ palette::filament.withAlpha (0.42f * glow), halo.getCentreX(), halo.getCentreY(),
                         palette::filament.withAlpha (0.0f), halo.getRight(), halo.getCentreY(), true });
    g.fillEllipse (halo);

    juce::Path envelope;
    envelope.startNewSubPath (glass.getX(), glass.getBottom());
    envelope.lineTo (glass.getX(), glass.getY() + 38.0f);
    envelope.cubicTo (glass.getX(), glass.getY() + 8.0f, x - 10.0f, glass.getY() + 10.0f, x - 5.0f, glass.getY());
    envelope.quadraticTo (x, glass.getY() - 9.0f, x + 5.0f, glass.getY());
    envelope.cubicTo (x + 10.0f, glass.getY() + 10.0f, glass.getRight(), glass.getY() + 8.0f, glass.getRight(), glass.getY() + 38.0f);
    envelope.lineTo (glass.getRight(), glass.getBottom());
    envelope.closeSubPath();

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (envelope);

    // A 12AX7 holds two triodes side by side, between mica discs.
    const auto plates = glass.withTrimmedTop (44.0f).withTrimmedBottom (24.0f).reduced (9.0f, 0.0f);
    for (const auto left : { true, false })
    {
        const auto plate = (left ? plates.withRight (x - 2.5f) : plates.withLeft (x + 2.5f));
        g.setGradientFill ({ palette::plate.brighter (0.25f), plate.getX(), 0.0f, palette::plate.darker (0.5f), plate.getRight(), 0.0f, false });
        g.fillRoundedRectangle (plate, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        for (const auto share : { 0.3f, 0.7f })
            g.fillRect (plate.getX(), plate.getY() + plate.getHeight() * share, plate.getWidth(), 1.5f);

        // The heater shows through the middle of each plate and at both ends.
        const auto heater = juce::Rectangle<float> (6.0f, plate.getHeight() + 16.0f).withCentre (plate.getCentre());
        g.setGradientFill ({ palette::filament.withAlpha (0.8f * glow), heater.getCentreX(), heater.getCentreY(),
                             palette::filament.withAlpha (0.0f), heater.getCentreX() + 15.0f, heater.getCentreY(), true });
        g.fillEllipse (heater.expanded (12.0f, 0.0f));
        g.setColour (palette::filament.interpolatedWith (juce::Colours::white, 0.55f * shown).withAlpha (0.35f + 0.65f * glow));
        g.fillRoundedRectangle (heater, 3.0f);
    }
    g.setColour (palette::glass.withAlpha (0.35f));
    g.fillRoundedRectangle (plates.withHeight (3.0f).translated (0.0f, -4.0f).expanded (3.0f, 0.0f), 1.5f);
    g.fillRoundedRectangle (plates.withTop (plates.getBottom() + 1.0f).withHeight (3.0f).expanded (3.0f, 0.0f), 1.5f);

    // The silvery getter flash inside the dome, then reflections on the glass.
    {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (envelope);
        g.setGradientFill ({ palette::glass.withAlpha (0.75f), x, glass.getY(), palette::glass.withAlpha (0.0f), x, glass.getY() + 42.0f, false });
        g.fillRect (glass.withHeight (42.0f).expanded (0.0f, 10.0f));
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.fillRoundedRectangle (glass.withWidth (5.0f).translated (5.0f, 0.0f).withTrimmedTop (40.0f).withTrimmedBottom (12.0f), 2.5f);
    }
    g.setColour (palette::glass.withAlpha (0.55f));
    g.strokePath (envelope, juce::PathStrokeType (1.3f));

    const auto socket = juce::Rectangle<float> (kGlassWidth + 20.0f, kSocketHeight).withCentre ({ x, area.getBottom() - kSocketHeight * 0.5f });
    g.setGradientFill ({ juce::Colour::greyLevel (0.75f), socket.getX(), 0.0f, juce::Colour::greyLevel (0.28f), socket.getRight(), 0.0f, false });
    g.fillRoundedRectangle (socket, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (socket, 4.0f, 1.0f);
}
