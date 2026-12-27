#pragma once

#include "core/ICompressor.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Stored in Logic projects: never rename these.
namespace ParameterIds
{
inline constexpr auto peakReduction = "peakReduction";
inline constexpr auto gain = "gain";
inline constexpr auto mode = "mode";
inline constexpr auto dirt = "dirt";
}

// The plugin's host-visible controls, and their translation to compressor settings.
class Parameters
{
public:
    explicit Parameters (juce::AudioProcessor& processor);

    // Safe to call from the audio thread.
    CompressorSettings getSettings() const;

    juce::AudioProcessorValueTreeState state;

private:
    const std::atomic<float>& peakReduction;
    const std::atomic<float>& gain;
    const std::atomic<float>& mode;
    const std::atomic<float>& dirt;
};
