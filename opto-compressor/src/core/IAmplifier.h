#pragma once

// A memoryless gain stage with unity gain for small signals.
class IAmplifier
{
public:
    virtual ~IAmplifier() = default;

    // Drive 1 is the standard sound. Higher values distort as if the signal were that much louder.
    virtual float process (float sample, float drive) const = 0;
};
