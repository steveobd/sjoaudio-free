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
    // How hard the light is driven for each dB over the threshold, indexed by Mode. The level is read after the
    // gain reduction, so the ratio is one higher: about 5 to 1 and 7 to 1.
    std::array<float, 2> drivePerDb { 4.13f, 6.04f };
    float kneeDb = 0.713f;  // Larger is softer.

    // Threshold of the level reading in dBFS, with Peak Reduction barely on and fully up. Each step of the knob moves
    // it by the same number of dB. At 0 there is no compression.
    float highestThresholdDb = 6.0f;
    float lowestThresholdDb = -49.78f;

    // The level is read in two bands and added up, so bass and treble together compress more than either alone.
    float bandSplitHz = 1316.0f;
    float detectorSeconds = 0.000125f;

    float dirtDrivePerStep = 4.0f;
    float dcBlockHz = 5.0f;
    float controlSmoothingSeconds = 0.01f;
};

// Signal path: optical gain cell, gain control, tube amplifier. The cell is driven by the level it lets through.
class OptoCompressor final : public ICompressor
{
public:
    OptoCompressor (std::unique_ptr<IGainCell> cellToUse, std::unique_ptr<IAmplifier> amplifierToUse,
                    const OptoCompressorModel& modelToUse = {});

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    void setSettings (const CompressorSettings& newSettings) override;
    void process (float* const* channels, int numChannels, int numSamples) override;
    float getGainReductionDb() const override { return cell->getGainReductionDb(); }
    int getLatencySamples() const override { return 0; }

private:
    float thresholdDb() const;
    float targetReductionDb() const;

    const std::unique_ptr<IGainCell> cell;
    const std::unique_ptr<IAmplifier> amplifier;
    const OptoCompressorModel model;
    CompressorSettings settings;
    std::vector<float> lowBands;   // One per channel.
    std::vector<float> dcOffsets;  // One per channel.

    float bandSplitCoefficient = 0.0f;
    float detectorCoefficient = 0.0f;
    float dcCoefficient = 0.0f;
    float controlCoefficient = 0.0f;

    float threshold = 0.0f;
    float lowLevel = 0.0f;
    float highLevel = 0.0f;
    float targetGain = 1.0f;
    float gain = 1.0f;
    float targetDrive = 0.0f;
    float drive = 0.0f;
};
