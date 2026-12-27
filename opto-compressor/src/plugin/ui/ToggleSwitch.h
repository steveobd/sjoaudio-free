#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// A two-position lever switch, bound to a parameter with two choices. The first choice is up.
class ToggleSwitch final : public juce::Component
{
public:
    explicit ToggleSwitch (juce::AudioParameterChoice& parameter);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Lever final : public juce::Button
    {
    public:
        explicit Lever (const juce::String& name) : juce::Button (name) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    const juce::StringArray choices;
    Lever lever;  // On is the second choice.
    juce::ParameterAttachment attachment;
};
