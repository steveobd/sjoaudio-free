#pragma once

#include "IAmplifier.h"

// Fitted to a real unit passing a 1 kHz tone without compression, where the second harmonic is strongest.
struct TubeAmplifierModel
{
    float asymmetry = 0.0548f;      // Second harmonic. Grows with level...
    float asymmetryLimit = 1.25f;   // ...but more slowly as this rises.
    float saturation = 0.25f;       // Odd harmonics. The output's ceiling is about 1 / saturation.
};

class TubeAmplifier final : public IAmplifier
{
public:
    explicit TubeAmplifier (const TubeAmplifierModel& modelToUse = {});

    float process (float sample, float drive) const override;

private:
    const TubeAmplifierModel model;
};
