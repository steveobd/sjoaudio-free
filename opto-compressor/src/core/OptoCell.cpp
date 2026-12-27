#include "OptoCell.h"

#include "Decibels.h"

OptoCell::OptoCell (const OptoCellModel& modelToUse) : model (modelToUse) {}

void OptoCell::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    quickAttack = smoothingCoefficient (model.quickAttackSeconds, sampleRate);
    slowAttack = smoothingCoefficient (model.slowAttackSeconds, sampleRate);
    quickRelease = smoothingCoefficient (model.quickReleaseSeconds, sampleRate);
    exposure = smoothingCoefficient (model.exposureSeconds, sampleRate);
    reset();
}

void OptoCell::reset()
{
    quickDb = 0.0f;
    slowDb = 0.0f;
    exposureDb = 0.0f;
    gain = 1.0f;
    loss = 0.0f;
}

void OptoCell::advance (float targetReductionDb)
{
    const auto quickTarget = (1.0f - model.slowShare) * targetReductionDb;
    quickDb += (quickTarget > quickDb ? quickAttack : quickRelease) * (quickTarget - quickDb);

    const auto slowTarget = model.slowShare * targetReductionDb;
    if (slowTarget > slowDb)
    {
        slowDb += slowAttack * (slowTarget - slowDb);
    }
    else
    {
        const auto seconds = model.slowReleaseSeconds
                           + model.slowReleaseExtraSeconds * exposureDb / (exposureDb + model.exposureHalfwayDb);
        slowDb += static_cast<float> (1.0 / (seconds * sampleRate)) * (slowTarget - slowDb);
    }

    const auto reductionDb = getGainReductionDb();
    exposureDb += exposure * (reductionDb - exposureDb);
    gain = dbToGain (-reductionDb);
    loss = model.peakLoss * reductionDb / (reductionDb + model.peakLossHalfwayDb);
}

float OptoCell::apply (float sample) const
{
    const auto reduced = sample * gain;
    return reduced / (1.0f + loss * std::abs (reduced));
}
