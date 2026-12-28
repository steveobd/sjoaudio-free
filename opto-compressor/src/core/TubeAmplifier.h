#pragma once

#include "IAmplifier.h"

struct TubeAmplifierModel
{
    // The standard sound: a faint second harmonic that grows with level, then a firm ceiling.
    float secondHarmonic = 0.009f;
    float positiveCeiling = 2.06f;  // 1 is full scale.
    float negativeCeiling = 1.59f;

    // The saturation that drive adds in front of it.
    float driveAsymmetry = 0.0548f;     // Second harmonic. Grows with level...
    float driveAsymmetryLimit = 1.25f;  // ...but more slowly as this rises.
    float driveSaturation = 0.25f;      // Odd harmonics.
};

class TubeAmplifier final : public IAmplifier
{
public:
    explicit TubeAmplifier (const TubeAmplifierModel& modelToUse = {});

    float process (float sample, float drive) const override;

private:
    float saturate (float sample, float drive) const;

    const TubeAmplifierModel model;
};
