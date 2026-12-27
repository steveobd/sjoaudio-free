#pragma once

enum class Mode { compress, limit };

struct CompressorSettings
{
    float peakReduction = 0.0f;  // 0 to 1: how hard the signal drives the light that turns the gain down.
    float gainDb = 0.0f;
    Mode mode = Mode::compress;
    float dirt = 0.0f;           // Extra amplifier drive: 0 is the standard sound.
};

class ICompressor
{
public:
    virtual ~ICompressor() = default;

    // Allocates. The other calls are safe on the audio thread.
    virtual void prepare (double sampleRate, int maxBlockSize, int numChannels) = 0;
    virtual void reset() = 0;
    virtual void setSettings (const CompressorSettings& settings) = 0;

    // Processes in place. All channels share one gain, so the stereo image holds steady.
    virtual void process (float* const* channels, int numChannels, int numSamples) = 0;

    // How far the signal is turned down now, before make-up gain. Positive: 6 means 6 dB.
    virtual float getGainReductionDb() const = 0;
    virtual int getLatencySamples() const = 0;
};
