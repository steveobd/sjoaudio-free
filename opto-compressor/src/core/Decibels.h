#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

inline float gainToDb (float gain)
{
    return 20.0f * std::log10 (std::max (std::numeric_limits<float>::min(), gain));
}

// Per-sample step of a one-pole filter that covers 63% of the distance in the given time.
inline float smoothingCoefficient (double seconds, double sampleRate)
{
    if (seconds <= 0.0 || sampleRate <= 0.0)
        return 1.0f;

    return static_cast<float> (-std::expm1 (-1.0 / (seconds * sampleRate)));
}
