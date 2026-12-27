#include "Parameters.h"

namespace
{
namespace ids = ParameterIds;

// When a parameter was added: raise this for each new one. Keeps automation in older projects intact.
constexpr int kOriginal = 1;
constexpr int kAddedMids = 2;

constexpr float kDialMax = 10.0f;
constexpr float kDialStep = 0.1f;

std::unique_ptr<juce::AudioParameterFloat> makeDial (const char* id, const juce::String& name, float initial, int versionHint = kOriginal)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, versionHint }, name, juce::NormalisableRange<float> { 0.0f, kDialMax, kDialStep }, initial,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); }));
}

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    return {
        makeDial (ids::sustain, "Sustain", 6.0f),
        makeDial (ids::tone, "Tone", 5.0f),
        makeDial (ids::mids, "Mids", 5.0f, kAddedMids),
        makeDial (ids::tube, "Tube", 3.0f),
        makeDial (ids::volume, "Volume", 5.0f),
        std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::bypass, kOriginal }, "Bypass", false)
    };
}
}

Parameters::Parameters (juce::AudioProcessor& processor)
    : state (processor, nullptr, "RedFuzz", makeLayout()),
      sustain (*state.getRawParameterValue (ids::sustain)),
      tone (*state.getRawParameterValue (ids::tone)),
      mids (*state.getRawParameterValue (ids::mids)),
      tube (*state.getRawParameterValue (ids::tube)),
      volume (*state.getRawParameterValue (ids::volume)),
      bypass (*state.getRawParameterValue (ids::bypass))
{
}

DistortionSettings Parameters::getSettings() const
{
    DistortionSettings s;
    s.sustain = sustain.load() / kDialMax;
    s.tone = tone.load() / kDialMax;
    s.mids = mids.load() / kDialMax;
    s.tube = tube.load() / kDialMax;
    s.volume = volume.load() / kDialMax;
    return s;
}
