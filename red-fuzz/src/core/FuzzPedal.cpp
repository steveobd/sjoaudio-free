#include "FuzzPedal.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr int kControlInterval = 32;  // Samples between control updates.
}

FuzzPedal::FuzzPedal (const FuzzPedalModel& m)
    : model (m), blank { FuzzCircuit (m.fuzz), MidsFilter (m.mids), TubeStage (m.tube, m.triode) }, rested (blank)
{
    setSettings ({});
}

double FuzzPedal::audioTaper (double position) const
{
    // An exponential through 0, the midpoint and 1.
    const auto base = std::pow (1.0 / model.audioTaperMidpoint - 1.0, 2.0);
    return (std::pow (base, position) - 1.0) / (base - 1.0);
}

void FuzzPedal::setSettings (const DistortionSettings& s)
{
    target = { audioTaper (s.sustain), s.tone, model.maxMidsDb * (2.0 * s.mids - 1.0),
               std::max (model.minTubeDrive, model.maxTubeDrive * s.tube), audioTaper (s.volume) };
}

void FuzzPedal::prepare (double sampleRate, int, int numChannels)
{
    smoothing = 1.0 - std::exp (-kControlInterval / (model.smoothingSeconds * sampleRate));

    rested = blank;
    rested.fuzz.setControls (target.sustainWiper, target.toneWiper);
    rested.fuzz.prepare (sampleRate);
    rested.mids.setGainDb (target.midsDb);
    rested.mids.prepare (sampleRate);
    rested.tube.prepare (sampleRate);
    channelStates.assign (static_cast<std::size_t> (numChannels), rested);
    reset();
}

void FuzzPedal::reset()
{
    std::fill (channelStates.begin(), channelStates.end(), rested);
    current = target;
    activity = 0.0f;
}

void FuzzPedal::process (float* const* channels, int numChannels, int numSamples)
{
    auto peak = 0.0;

    for (int start = 0; start < numSamples; start += kControlInterval)
    {
        const auto end = std::min (start + kControlInterval, numSamples);
        const auto follow = [this] (double& value, double goal)
        {
            value += smoothing * (goal - value);
            if (std::abs (goal - value) < 1.0e-6)
                value = goal;
        };
        const auto before = current;
        follow (current.sustainWiper, target.sustainWiper);
        follow (current.toneWiper, target.toneWiper);
        follow (current.midsDb, target.midsDb);
        follow (current.tubeDrive, target.tubeDrive);
        follow (current.volume, target.volume);

        const auto levelFor = [this] (const Controls& c)
        {
            const auto squash = c.tubeDrive * model.typicalFuzzVolts / model.tubeHeadroomVolts;
            return c.volume * std::sqrt (1.0 + squash * squash) / (c.tubeDrive * model.voltsAtFullScale);
        };
        const auto firstLevel = levelFor (before);
        const auto levelStep = (levelFor (current) - firstLevel) / kControlInterval;
        const auto driveStep = (current.tubeDrive - before.tubeDrive) / kControlInterval;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& state = channelStates[static_cast<std::size_t> (ch)];
            state.fuzz.setControls (current.sustainWiper, current.toneWiper);
            state.mids.setGainDb (current.midsDb);

            for (int i = start; i < end; ++i)
            {
                const auto step = static_cast<double> (i - start);
                const auto fuzz = state.mids.process (state.fuzz.process (channels[ch][i] * model.voltsAtFullScale));
                const auto grid = fuzz * (before.tubeDrive + driveStep * step);
                peak = std::max (peak, std::abs (grid));
                channels[ch][i] = static_cast<float> (state.tube.process (grid) * (firstLevel + levelStep * step));
            }
        }
    }

    activity = static_cast<float> (std::min (1.0, peak / model.busyTubeVolts));
}
