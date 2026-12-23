#include "PluginProcessor.h"

#include "OversampledDistortion.h"
#include "core/FuzzPedal.h"
#include "ui/PluginEditor.h"

namespace
{
constexpr double kMinimumInternalRate = 352800.0;  // 8x at 44.1 and 48 kHz, 4x at 88.2 and 96 kHz.
constexpr double kBypassFadeSeconds = 0.01;
}

PluginProcessor::PluginProcessor (std::unique_ptr<IDistortion> distortionToUse)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      distortion (std::move (distortionToUse)),
      parameters (*this)
{
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    distortion->setSettings (parameters.getSettings());
    distortion->prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());

    const auto latency = distortion->getLatencySamples();
    setLatencySamples (latency);
    dry.setSize (getTotalNumOutputChannels(), samplesPerBlock);

    bypassDelay.setMaximumDelayInSamples (juce::jmax (1, latency));
    bypassDelay.prepare ({ sampleRate, static_cast<juce::uint32> (samplesPerBlock),
                           static_cast<juce::uint32> (getTotalNumOutputChannels()) });
    bypassDelay.setDelay (static_cast<float> (latency));

    dryAmount.reset (sampleRate, kBypassFadeSeconds);
    dryAmount.setCurrentAndTargetValue (parameters.isBypassed() ? 1.0f : 0.0f);
}

void PluginProcessor::reset()
{
    distortion->reset();
    bypassDelay.reset();
    activity = 0.0f;
}

juce::AudioProcessorParameter* PluginProcessor::getBypassParameter() const
{
    return parameters.state.getParameter (ParameterIds::bypass);
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();

    return output == layouts.getMainInputChannelSet()
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numChannels = buffer.getNumChannels(), numSamples = buffer.getNumSamples();
    for (int ch = 0; ch < numChannels; ++ch)
        for (int i = 0; i < numSamples; ++i)
        {
            bypassDelay.pushSample (ch, buffer.getSample (ch, i));
            dry.setSample (ch, i, bypassDelay.popSample (ch));
        }

    distortion->setSettings (parameters.getSettings());
    distortion->process (buffer.getArrayOfWritePointers(), numChannels, numSamples);

    dryAmount.setTargetValue (parameters.isBypassed() ? 1.0f : 0.0f);
    for (int i = 0; i < numSamples; ++i)
    {
        const auto amount = dryAmount.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.setSample (ch, i, amount * dry.getSample (ch, i) + (1.0f - amount) * buffer.getSample (ch, i));
    }

    activity = parameters.isBypassed() ? 0.0f : distortion->getTubeActivity();
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this, parameters, *this);
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (const auto xml = parameters.state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml != nullptr && xml->hasTagName (parameters.state.state.getType()))
        parameters.state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor (std::make_unique<OversampledDistortion> (std::make_unique<FuzzPedal>(), kMinimumInternalRate));
}
