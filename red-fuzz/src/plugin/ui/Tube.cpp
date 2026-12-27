#include "Tube.h"

namespace
{
constexpr int kFramesPerSecond = 30;
constexpr float kFollow = 0.25f;            // Share of the way to the new brightness per frame.
constexpr float kRedrawThreshold = 0.004f;
}

Tube::Tube (const ITubeActivitySource& sourceToShow, const IPanelArt& art) : source (sourceToShow)
{
    setBounds (art.getArea (PanelParts::glow));
    for (int i = 0; i < art.getFrameCount (PanelParts::glow); ++i)
        pictures.add (art.loadFrame (PanelParts::glow, i));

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
    // Fades between the two nearest brightnesses.
    const auto position = juce::jlimit (0.0f, 1.0f, shown) * static_cast<float> (pictures.size() - 1);
    const auto lower = static_cast<int> (position);
    const auto share = position - static_cast<float> (lower);

    drawFrame (g, *this, pictures[lower]);
    if (share > 0.0f)
        drawFrame (g, *this, pictures[lower + 1], share);
}
