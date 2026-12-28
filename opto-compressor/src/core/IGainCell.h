#pragma once

// The part that turns the level down. Shared by all channels.
class IGainCell
{
public:
    virtual ~IGainCell() = default;

    virtual void prepare (double sampleRate) = 0;
    virtual void reset() = 0;

    // Moves the cell one sample towards the gain reduction asked of it. Positive: 6 means 6 dB.
    virtual void advance (float targetReductionDb) = 0;
    virtual float getGainReductionDb() const = 0;

    // The same gain reduction as a factor to multiply samples by.
    virtual float getGain() const = 0;
};
