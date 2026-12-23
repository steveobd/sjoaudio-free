#pragma once

#include "ITubeActivitySource.h"

#include <juce_gui_basics/juce_gui_basics.h>

// The tube standing on top of the pedal. Its heater always glows a little, and more as it is driven.
class Tube final : public juce::Component, private juce::Timer
{
public:
    explicit Tube (const ITubeActivitySource& sourceToShow);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    const ITubeActivitySource& source;
    float shown = 0.0f;
};
