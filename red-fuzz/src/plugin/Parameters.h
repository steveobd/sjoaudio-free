#pragma once

#include "core/IDistortion.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Stored in Logic projects: never rename these.
namespace ParameterIds
{
inline constexpr auto sustain = "sustain";
inline constexpr auto tone = "tone";
inline constexpr auto mids = "mids";
inline constexpr auto tube = "tube";
inline constexpr auto volume = "volume";
inline constexpr auto bypass = "bypass";
}

// The plugin's host-visible controls, and their translation to pedal settings.
class Parameters
{
public:
    explicit Parameters (juce::AudioProcessor& processor);

    // Safe to call from the audio thread.
    DistortionSettings getSettings() const;
    bool isBypassed() const { return bypass.load() >= 0.5f; }

    juce::AudioProcessorValueTreeState state;

private:
    const std::atomic<float>& sustain;
    const std::atomic<float>& tone;
    const std::atomic<float>& mids;
    const std::atomic<float>& tube;
    const std::atomic<float>& volume;
    const std::atomic<float>& bypass;
};
