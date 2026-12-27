#pragma once

#include "IAmplifier.h"
#include "ICompressor.h"
#include "IGainCell.h"

#include <array>
#include <memory>
#include <vector>

// Fixed properties of the modelled unit, as opposed to its front-panel controls.
struct OptoCompressorModel
{
    struct Curve
    {
        float ratio;
        float thresholdDb;  // dBFS, with Peak Reduction fully up. Turning it down raises the threshold.
        float kneeDb;       // Larger is softer.
    };

    // Indexed by Mode.
    std::array<Curve, 2> curves { { { 4.0f, -33.5f, 2.0f }, { 4.5f, -33.5f, 2.0f } } };

    float peakReductionRangeDb = 40.0f;  // How far the Peak Reduction knob moves the threshold.
    float detectorSeconds = 0.005f;
    float dirtDrivePerStep = 4.0f;
    float dcBlockHz = 5.0f;
    float controlSmoothingSeconds = 0.01f;
};

// Signal path: optical gain cell, gain control, tube amplifier.
class OptoCompressor final : public ICompressor
{
public:
    OptoCompressor (std::unique_ptr<IGainCell> cellToUse, std::unique_ptr<IAmplifier> amplifierToUse,
                    const OptoCompressorModel& modelToUse = {});

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    void setSettings (const CompressorSettings& newSettings) override;
    void process (float* const* channels, int numChannels, int numSamples) override;
    float getGainReductionDb() const override;
    int getLatencySamples() const override { return 0; }

private:
    float targetReductionDb() const;

    const std::unique_ptr<IGainCell> cell;
    const std::unique_ptr<IAmplifier> amplifier;
    const OptoCompressorModel model;
    CompressorSettings settings;
    std::vector<float> dcOffsets;  // One per channel.

    float detectorCoefficient = 0.0f;
    float dcCoefficient = 0.0f;
    float controlCoefficient = 0.0f;

    float detectorLevel = 0.0f;
    float targetGain = 1.0f;
    float gain = 1.0f;
    float targetDrive = 1.0f;
    float drive = 1.0f;
};
