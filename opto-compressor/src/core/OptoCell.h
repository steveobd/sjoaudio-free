#pragma once

#include "IGainCell.h"

// Fixed properties of the light and light-dependent resistor. This is the place to tune the timing.
struct OptoCellModel
{
    // The cell responds in two parts at once: part of it quickly, the rest slowly.
    float slowShare = 0.5f;

    float quickAttackSeconds = 0.007f;
    float slowAttackSeconds = 0.25f;
    float quickReleaseSeconds = 0.12f;

    // The slow part recovers more slowly the longer and harder the cell has been lit.
    float slowReleaseSeconds = 0.35f;        // After brief or light compression.
    float slowReleaseExtraSeconds = 0.4f;    // Added after long, deep compression.
    float exposureSeconds = 3.0f;            // How quickly the cell builds up and loses that history.
    float exposureHalfwayDb = 10.0f;         // Lasting gain reduction at which half the extra applies.

    // The resistor passes loud peaks slightly less than quiet ones, more so as compression deepens.
    // This makes the third harmonic and a long series of odd harmonics above it.
    float peakLoss = 2.15f;
    float peakLossHalfwayDb = 6.0f;
};

class OptoCell final : public IGainCell
{
public:
    explicit OptoCell (const OptoCellModel& modelToUse = {});

    void prepare (double sampleRate) override;
    void reset() override;
    void advance (float targetReductionDb) override;
    float getGainReductionDb() const override { return quickDb + slowDb; }
    float apply (float sample) const override;

private:
    const OptoCellModel model;

    double sampleRate = 0.0;
    float quickAttack = 0.0f;
    float slowAttack = 0.0f;
    float quickRelease = 0.0f;
    float exposure = 0.0f;

    float quickDb = 0.0f;
    float slowDb = 0.0f;
    float exposureDb = 0.0f;
    float gain = 1.0f;
    float loss = 0.0f;
};
