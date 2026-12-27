#include "Parameters.h"

namespace
{
namespace ids = ParameterIds;

// The plugin version a parameter first appeared in. Keeps automation in older projects intact.
constexpr int kVersionHint = 1;

struct Control { float min, max, step, initial; };

constexpr Control kPeakReduction { 0.0f, 100.0f, 0.1f, 0.0f };
constexpr Control kGainDb { -20.0f, 40.0f, 0.1f, 0.0f };
constexpr Control kDirt { 0.0f, 5.0f, 0.1f, 0.0f };

const juce::StringArray kModeNames { "Compress", "Limit" };  // Same order as Mode.

std::unique_ptr<juce::AudioParameterFloat> makeFloat (const char* id, const juce::String& name, const Control& c, const juce::String& unit)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, kVersionHint }, name, juce::NormalisableRange<float> { c.min, c.max, c.step }, c.initial,
        juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); }));
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    return {
        makeFloat (ids::peakReduction, "Peak Reduction", kPeakReduction, {}),
        makeFloat (ids::gain, "Gain", kGainDb, "dB"),
        std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::mode, kVersionHint }, "Mode", kModeNames, 0),
        makeFloat (ids::dirt, "Dirt", kDirt, {})
    };
}
}

Parameters::Parameters (juce::AudioProcessor& processor)
    : state (processor, nullptr, "OptoCompressor", makeLayout()),
      peakReduction (*state.getRawParameterValue (ids::peakReduction)),
      gain (*state.getRawParameterValue (ids::gain)),
      mode (*state.getRawParameterValue (ids::mode)),
      dirt (*state.getRawParameterValue (ids::dirt))
{
}

CompressorSettings Parameters::getSettings() const
{
    CompressorSettings s;
    s.peakReduction = peakReduction.load() / kPeakReduction.max;
    s.gainDb = gain.load();
    s.mode = static_cast<Mode> (juce::jlimit (0, kModeNames.size() - 1, juce::roundToInt (mode.load())));
    s.dirt = dirt.load();
    return s;
}
