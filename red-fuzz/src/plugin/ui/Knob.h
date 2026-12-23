#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// A captioned rotary control with a printed scale from 0 to 10, bound to one parameter.
class Knob final : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId);

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    class Dial final : public juce::Slider
    {
    public:
        Dial();
        void paint (juce::Graphics&) override;
    };

    const juce::String caption;
    Dial dial;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};
