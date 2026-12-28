#include "OptoCell.h"

#include "Decibels.h"

OptoCell::OptoCell (const OptoCellModel& modelToUse) : model (modelToUse) {}

void OptoCell::prepare (double sampleRate)
{
    for (size_t i = 0; i < states.size(); ++i)
    {
        states[i].attack = smoothingCoefficient (model.parts[i].attackSeconds, sampleRate);
        states[i].release = smoothingCoefficient (model.parts[i].releaseSeconds, sampleRate);
    }
    reset();
}

void OptoCell::reset()
{
    for (auto& state : states)
        state.reductionDb = 0.0f;
    reductionDb = 0.0f;
    gain = 1.0f;
}

void OptoCell::advance (float targetReductionDb)
{
    reductionDb = 0.0f;
    for (size_t i = 0; i < states.size(); ++i)
    {
        auto& state = states[i];
        const auto target = model.parts[i].share * targetReductionDb;
        state.reductionDb += (target > state.reductionDb ? state.attack : state.release) * (target - state.reductionDb);
        reductionDb += state.reductionDb;
    }
    gain = dbToGain (-reductionDb);
}
