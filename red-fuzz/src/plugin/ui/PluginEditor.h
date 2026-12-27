#pragma once

#include "Footswitch.h"
#include "ITubeActivitySource.h"
#include "Knob.h"
#include "Parameters.h"
#include "RenderedPanelArt.h"
#include "Tube.h"

class PluginEditor final : public juce::AudioProcessorEditor
{
public:
    PluginEditor (juce::AudioProcessor& processor, Parameters& parameters, const ITubeActivitySource& tubeActivity);

    void resized() override;

private:
    // Laid out at a fixed size, then scaled to fit the window.
    class Pedal final : public juce::Component
    {
    public:
        Pedal (juce::AudioProcessorValueTreeState& state, const ITubeActivitySource& tubeActivity);

        void paint (juce::Graphics&) override;

    private:
        const RenderedPanelArt art;
        const juce::Image background;
        Tube tubeOnTop;
        Knob sustain, tone, mids, tube, volume;
        Footswitch footswitch;
    };

    Pedal pedal;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
