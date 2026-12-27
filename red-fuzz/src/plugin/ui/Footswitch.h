#pragma once

#include "IPanelArt.h"

#include <juce_audio_processors/juce_audio_processors.h>

// The stomp switch and its lamp. The lamp is lit while the pedal is on.
class Footswitch final : public juce::Button
{
public:
    Footswitch (juce::AudioProcessorValueTreeState& state, const IPanelArt& art);

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Array<juce::Image> pictures;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};
