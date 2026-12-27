#pragma once

#include "FuzzCircuit.h"
#include "IDistortion.h"
#include "MidsFilter.h"
#include "TubeStage.h"

#include <vector>

struct FuzzPedalModel
{
    FuzzParts fuzz {};
    MidsFilter::Parts mids {};
    TubeStage::Parts tube {};
    TubeStage::Triode triode {};

    double voltsAtFullScale = 1.0;      // A guitar at -20 dBFS plays the circuit at 100 mV.
    double audioTaperMidpoint = 0.15;   // How far along its track a half-way sustain or volume control sits.

    double maxMidsDb = 10.0;            // Fills the scoop level with the lows, or cuts as much.

    double maxTubeDrive = 6.0;
    double minTubeDrive = 0.001;        // Leaves the tube adding nothing that can be heard.
    double typicalFuzzVolts = 0.45;     // The level that keeps its loudness as the tube is driven.
    double tubeHeadroomVolts = 2.44;    // Where the tube starts to squash.
    double busyTubeVolts = 6.0;         // Reads as full activity.

    double smoothingSeconds = 0.02;
};

// A Russian-style fuzz with a mids control, followed by a 12AX7 tube stage, then the volume control.
class FuzzPedal final : public IDistortion
{
public:
    explicit FuzzPedal (const FuzzPedalModel& modelToUse = {});

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    void setSettings (const DistortionSettings& settings) override;
    void process (float* const* channels, int numChannels, int numSamples) override;
    float getTubeActivity() const override { return activity; }
    int getLatencySamples() const override { return 0; }

private:
    struct Controls { double sustainWiper, toneWiper, midsDb, tubeDrive, volume; };
    struct Channel { FuzzCircuit fuzz; MidsFilter mids; TubeStage tube; };

    double audioTaper (double position) const;

    const FuzzPedalModel model;
    const Channel blank;
    Channel rested;
    std::vector<Channel> channelStates;

    Controls target {}, current {};
    double smoothing = 1.0;
    float activity = 0.0f;
};
