#pragma once

// Each control runs from 0 to 1.
struct DistortionSettings
{
    float sustain = 0.5f;   // Drives the clipping stages.
    float tone = 0.5f;      // Bass to treble, with a mid scoop between.
    float mids = 0.5f;      // Deepens or fills the scoop. 0.5 leaves it alone.
    float tube = 0.0f;      // Drives the tube that follows the fuzz. 0 is the plain pedal.
    float volume = 0.5f;
};

class IDistortion
{
public:
    virtual ~IDistortion() = default;

    // Allocates. The other calls are safe on the audio thread.
    virtual void prepare (double sampleRate, int maxBlockSize, int numChannels) = 0;
    virtual void reset() = 0;
    virtual void setSettings (const DistortionSettings& settings) = 0;

    // Processes in place.
    virtual void process (float* const* channels, int numChannels, int numSamples) = 0;

    // How hard the tube is working in the last block: 0 is idle, 1 is fully driven.
    virtual float getTubeActivity() const = 0;
    virtual int getLatencySamples() const = 0;
};
