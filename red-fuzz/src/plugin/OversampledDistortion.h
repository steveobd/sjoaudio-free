#pragma once

#include "core/IDistortion.h"

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

// Runs another distortion at a higher sample rate, so its harmonics do not fold back
// into the audible range.
class OversampledDistortion final : public IDistortion
{
public:
    // Doubles the rate until it reaches at least minimumInternalRate.
    OversampledDistortion (std::unique_ptr<IDistortion> distortionToWrap, double minimumInternalRate);

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    void setSettings (const DistortionSettings& settings) override { distortion->setSettings (settings); }
    void process (float* const* channels, int numChannels, int numSamples) override;
    float getTubeActivity() const override { return distortion->getTubeActivity(); }
    int getLatencySamples() const override;

private:
    const std::unique_ptr<IDistortion> distortion;
    const double minimumRate;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::vector<float*> oversampledChannels;
};
