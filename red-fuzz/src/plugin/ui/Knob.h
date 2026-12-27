#pragma once

#include "IPanelArt.h"

#include <juce_audio_processors/juce_audio_processors.h>

// A rotary control bound to one parameter, shown as a picture of the knob at the nearest position.
class Knob final : public juce::Slider
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId, const IPanelArt& art);

    void paint (juce::Graphics&) override;
    void parentHierarchyChanged() override;

private:
    const IPanelArt& art;
    const juce::String part;
    juce::Image picture;
    int shownFrame = -1;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};
