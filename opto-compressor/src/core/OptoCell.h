#pragma once

#include "IGainCell.h"

#include <array>

// Fixed properties of the light and light-dependent resistor. This is the place to tune the timing.
struct OptoCellModel
{
    // One part of the cell's response. All parts work at once, and their gain reductions add up.
    struct Part
    {
        float share;  // Of the gain reduction asked for. The shares add up to 1.
        float attackSeconds;
        float releaseSeconds;
    };

    std::array<Part, 4> parts { { { 0.425f, 0.0031f, 0.061f },
                                  { 0.085f, 0.085f, 0.029f },
                                  { 0.313f, 0.040f, 0.295f },
                                  { 0.177f, 0.105f, 1.12f } } };
};

class OptoCell final : public IGainCell
{
public:
    explicit OptoCell (const OptoCellModel& modelToUse = {});

    void prepare (double sampleRate) override;
    void reset() override;
    void advance (float targetReductionDb) override;
    float getGainReductionDb() const override { return reductionDb; }
    float getGain() const override { return gain; }

private:
    struct PartState
    {
        float attack = 0.0f;
        float release = 0.0f;
        float reductionDb = 0.0f;
    };

    const OptoCellModel model;
    std::array<PartState, std::tuple_size_v<decltype (OptoCellModel::parts)>> states;
    float reductionDb = 0.0f;
    float gain = 1.0f;
};
