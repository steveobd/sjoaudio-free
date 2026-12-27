#include "OptoCompressor.h"

#include "Decibels.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
// Scales the average of a rectified sine to its peak, so levels read as peak dBFS.
constexpr auto kAverageToPeak = std::numbers::pi_v<float> / 2.0f;

// The cell passes loud samples less than quiet ones. The gain it gives a sine as a whole is
// close to the gain it gives a sample at this share of the sine's peak.
constexpr auto kTypicalShareOfPeak = 8.0f / (3.0f * std::numbers::pi_v<float>);

constexpr float kSilence = 1.0e-6f;  // Keeps the meter's division safe when nothing is playing.
}

OptoCompressor::OptoCompressor (std::unique_ptr<IGainCell> cellToUse, std::unique_ptr<IAmplifier> amplifierToUse,
                                const OptoCompressorModel& modelToUse)
    : cell (std::move (cellToUse)), amplifier (std::move (amplifierToUse)), model (modelToUse)
{
}

void OptoCompressor::prepare (double sampleRate, int, int numChannels)
{
    dcOffsets.resize (static_cast<size_t> (numChannels));
    detectorCoefficient = smoothingCoefficient (model.detectorSeconds, sampleRate);
    dcCoefficient = smoothingCoefficient (1.0 / (2.0 * std::numbers::pi * model.dcBlockHz), sampleRate);
    controlCoefficient = smoothingCoefficient (model.controlSmoothingSeconds, sampleRate);
    cell->prepare (sampleRate);
    reset();
}

void OptoCompressor::reset()
{
    cell->reset();
    detectorLevel = 0.0f;
    gain = targetGain;
    drive = targetDrive;
    std::fill (dcOffsets.begin(), dcOffsets.end(), 0.0f);
}

void OptoCompressor::setSettings (const CompressorSettings& newSettings)
{
    settings = newSettings;
    targetGain = dbToGain (settings.gainDb);
    targetDrive = 1.0f + model.dirtDrivePerStep * settings.dirt;
}

// The settled static curve. Smooth everywhere, and a straight line of the given ratio well above threshold.
float OptoCompressor::targetReductionDb() const
{
    const auto& curve = model.curves[static_cast<size_t> (settings.mode)];
    const auto thresholdDb = curve.thresholdDb + (1.0f - settings.peakReduction) * model.peakReductionRangeDb;
    const auto over = (gainToDb (detectorLevel) - thresholdDb) / curve.kneeDb;
    const auto softOver = std::max (0.0f, over) + std::log1p (std::exp (-std::abs (over)));
    return (1.0f - 1.0f / curve.ratio) * curve.kneeDb * softOver;
}

float OptoCompressor::getGainReductionDb() const
{
    const auto sample = kTypicalShareOfPeak * std::max (kSilence, detectorLevel);
    return -gainToDb (cell->apply (sample) / sample);
}

void OptoCompressor::process (float* const* channels, int numChannels, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        gain += controlCoefficient * (targetGain - gain);
        drive += controlCoefficient * (targetDrive - drive);

        auto loudest = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& sample = channels[ch][i];
            sample = std::isfinite (sample) ? sample : 0.0f;  // NaN would stick in the filters.
            loudest = std::max (loudest, std::abs (sample));
        }

        detectorLevel += detectorCoefficient * (kAverageToPeak * loudest - detectorLevel);
        cell->advance (targetReductionDb());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const auto amplified = amplifier->process (cell->apply (channels[ch][i]) * gain, drive);
            auto& dc = dcOffsets[static_cast<size_t> (ch)];
            dc += dcCoefficient * (amplified - dc);
            channels[ch][i] = amplified - dc;
        }
    }
}
