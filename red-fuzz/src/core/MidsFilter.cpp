#include "MidsFilter.h"

#include <cmath>
#include <numbers>

MidsFilter::MidsFilter (const Parts& p) : parts (p) {}

void MidsFilter::prepare (double sampleRate)
{
    rate = sampleRate;
    state1 = state2 = 0.0;
    update();
}

void MidsFilter::setGainDb (double newGainDb)
{
    if (newGainDb == gainDb)
        return;

    gainDb = newGainDb;
    if (rate > 0.0)
        update();
}

// The peaking equaliser from Robert Bristow-Johnson's Audio EQ Cookbook.
void MidsFilter::update()
{
    const auto w = 2.0 * std::numbers::pi * parts.centreHz / rate;
    const auto alpha = std::sin (w) / (2.0 * parts.q);
    const auto amplitude = std::pow (10.0, gainDb / 40.0);
    const auto a0 = 1.0 + alpha / amplitude;

    b0 = (1.0 + alpha * amplitude) / a0;
    b1 = a1 = -2.0 * std::cos (w) / a0;
    b2 = (1.0 - alpha * amplitude) / a0;
    a2 = (1.0 - alpha / amplitude) / a0;
}

double MidsFilter::process (double x)
{
    const auto y = b0 * x + state1;
    state1 = b1 * x - a1 * y + state2;
    state2 = b2 * x - a2 * y;
    return y;
}
