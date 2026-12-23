#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// The stomp switch and its lamp. The lamp is lit while the pedal is on.
class Footswitch final : public juce::Component
{
public:
    explicit Footswitch (juce::AudioProcessorValueTreeState& state);

    void resized() override;

private:
    class Switch final : public juce::Button
    {
    public:
        Switch();
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    Switch bypass;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};
