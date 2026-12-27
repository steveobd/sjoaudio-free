#pragma once

#include "IPanelArt.h"
#include "ITubeActivitySource.h"

// The tube standing on top of the pedal. Its heater always glows a little, and more as it is driven.
class Tube final : public juce::Component, private juce::Timer
{
public:
    Tube (const ITubeActivitySource& sourceToShow, const IPanelArt& art);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    const ITubeActivitySource& source;
    juce::Array<juce::Image> pictures;
    float shown = 0.0f;
};
