#include "OptoCompressor.h"

#include "Decibels.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace
{
float onePoleCoefficient (float frequency, double sampleRate)
{
    return smoothingCoefficient (1.0 / (2.0 * std::numbers::pi * frequency), sampleRate);
}
}

OptoCompressor::OptoCompressor (std::unique_ptr<IGainCell> cellToUse, std::unique_ptr<IAmplifier> amplifierToUse,
                                const OptoCompressorModel& modelToUse)
    : cell (std::move (cellToUse)), amplifier (std::move (amplifierToUse)), model (modelToUse)
{
}

void OptoCompressor::prepare (double sampleRate, int, int numChannels)
{
    lowBands.resize (static_cast<size_t> (numChannels));
    dcOffsets.resize (static_cast<size_t> (numChannels));
    bandSplitCoefficient = onePoleCoefficient (model.bandSplitHz, sampleRate);
    detectorCoefficient = smoothingCoefficient (model.detectorSeconds, sampleRate);
    dcCoefficient = onePoleCoefficient (model.dcBlockHz, sampleRate);
    controlCoefficient = smoothingCoefficient (model.controlSmoothingSeconds, sampleRate);
    cell->prepare (sampleRate);
    reset();
}

void OptoCompressor::reset()
{
    cell->reset();
    lowLevel = 0.0f;
    highLevel = 0.0f;
    gain = targetGain;
    drive = targetDrive;
    std::fill (lowBands.begin(), lowBands.end(), 0.0f);
    std::fill (dcOffsets.begin(), dcOffsets.end(), 0.0f);
}

void OptoCompressor::setSettings (const CompressorSettings& newSettings)
{
    settings = newSettings;
    targetGain = dbToGain (settings.gainDb);
    threshold = thresholdDb();
    targetDrive = model.dirtDrivePerStep * settings.dirt;
}

float OptoCompressor::thresholdDb() const
{
    if (settings.peakReduction <= 0.0f)
        return std::numeric_limits<float>::infinity();

    return std::lerp (model.highestThresholdDb, model.lowestThresholdDb, settings.peakReduction);
}

// Smooth everywhere, and a straight line well above the threshold.
float OptoCompressor::targetReductionDb() const
{
    const auto over = (gainToDb (lowLevel + highLevel) - threshold) / model.kneeDb;
    const auto softOver = std::max (0.0f, over) + std::log1p (std::exp (-std::abs (over)));
    return model.drivePerDb[static_cast<size_t> (settings.mode)] * model.kneeDb * softOver;
}

void OptoCompressor::process (float* const* channels, int numChannels, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        gain += controlCoefficient * (targetGain - gain);
        drive += controlCoefficient * (targetDrive - drive);

        auto loudestLow = 0.0f, loudestHigh = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& sample = channels[ch][i];
            sample = std::isfinite (sample) ? sample : 0.0f;  // NaN would stick in the filters.

            const auto reduced = sample * cell->getGain();
            auto& low = lowBands[static_cast<size_t> (ch)];
            low += bandSplitCoefficient * (reduced - low);
            loudestLow = std::max (loudestLow, std::abs (low));
            loudestHigh = std::max (loudestHigh, std::abs (reduced - low));
        }

        lowLevel += detectorCoefficient * (loudestLow - lowLevel);
        highLevel += detectorCoefficient * (loudestHigh - highLevel);
        cell->advance (targetReductionDb());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto amplified = amplifier->process (channels[ch][i] * cell->getGain() * gain, drive);
            auto& dc = dcOffsets[static_cast<size_t> (ch)];
            dc += dcCoefficient * (amplified - dc);
            channels[ch][i] = amplified - dc;
        }
    }
}
