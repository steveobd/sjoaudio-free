#include "TubeAmplifier.h"

#include <cmath>

TubeAmplifier::TubeAmplifier (const TubeAmplifierModel& modelToUse) : model (modelToUse) {}

float TubeAmplifier::process (float sample, float drive) const
{
    const auto driven = sample * drive;
    const auto lopsided = driven + model.asymmetry * driven * driven / (1.0f + model.asymmetryLimit * std::abs (driven));
    return std::tanh (model.saturation * lopsided) / (model.saturation * drive);
}
