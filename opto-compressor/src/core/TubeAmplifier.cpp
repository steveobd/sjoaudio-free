#include "TubeAmplifier.h"

#include <cmath>

namespace
{
constexpr float kNoDrive = 1.0e-6f;  // Below this the saturation is inaudible, and dividing by it is unsafe.
}

TubeAmplifier::TubeAmplifier (const TubeAmplifierModel& modelToUse) : model (modelToUse) {}

float TubeAmplifier::saturate (float sample, float drive) const
{
    if (drive < kNoDrive)
        return sample;

    const auto driven = sample * drive;
    const auto lopsided = driven + model.driveAsymmetry * driven * driven / (1.0f + model.driveAsymmetryLimit * std::abs (driven));
    return std::tanh (model.driveSaturation * lopsided) / (model.driveSaturation * drive);
}

float TubeAmplifier::process (float sample, float drive) const
{
    const auto saturated = saturate (sample, drive);
    const auto share = saturated / (saturated > 0.0f ? model.positiveCeiling : model.negativeCeiling);
    const auto squared = share * share;
    const auto limited = saturated / std::cbrt (std::sqrt (1.0f + squared * squared * squared));  // Sixth-order soft clip.
    return limited + model.secondHarmonic * limited * limited;
}
