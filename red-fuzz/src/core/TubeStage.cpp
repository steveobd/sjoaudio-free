#include "TubeStage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
constexpr int kMaxIterations = 30;
constexpr double kPlateToleranceVolts = 1.0e-2;  // The error left after a step this small is far smaller.
constexpr double kGridToleranceVolts = 1.0e-4;
constexpr double kGainProbeVolts = 1.0e-3;
constexpr double kSettlingPeriod = 1.0e-4;
constexpr int kSettlingSamples = 10000;
constexpr double kMinimumPlateVolts = 1.0;
}

TubeStage::TubeStage (const Parts& p, const Triode& t) : parts (p), triode (t) {}

TubeStage::PlateCurrent TubeStage::plateCurrent (double grid, double plate) const
{
    const auto root = std::sqrt (triode.kvb + plate * plate);
    const auto x = triode.kp * (1.0 / triode.mu + grid / root);
    const auto grown = std::exp (std::min (x, 500.0));
    const auto softplus = std::log1p (grown);
    const auto e = plate / triode.kp * softplus;
    if (e <= 0.0)
        return { 0.0, 0.0 };

    const auto slope = softplus / triode.kp
                     - plate * grown / (1.0 + grown) * grid * plate / (root * root * root);
    const auto amps = 2.0 * std::pow (e, triode.exponent) / triode.kg1;
    return { amps, triode.exponent * amps / e * slope };
}

double TubeStage::settle (double source, double seconds)
{
    // The grid draws current once it rises above the cathode, which squashes the top of the wave.
    const auto seriesOhms = parts.gridOhms + triode.gridOhms;
    const auto drive = source - vCathode;
    auto gridAmps = 0.0;
    for (int i = 0; i < kMaxIterations; ++i)
    {
        const auto carried = triode.gridSaturationAmps * std::exp (vGridDiode / triode.gridThermalVolts);
        gridAmps = carried - triode.gridSaturationAmps;
        const auto error = vGridDiode + seriesOhms * gridAmps - drive;
        const auto step = error / (1.0 + seriesOhms * carried / triode.gridThermalVolts);
        vGridDiode -= std::max (step, -2.0 * triode.gridThermalVolts - std::max (0.0, -vGridDiode));
        if (std::abs (step) < kGridToleranceVolts)
            break;
    }
    const auto grid = vGridDiode + triode.gridOhms * gridAmps;

    auto plateAmps = 0.0;
    for (int i = 0; i < kMaxIterations; ++i)
    {
        const auto current = plateCurrent (grid, vPlate - vCathode);
        plateAmps = current.amps;
        const auto step = (vPlate + parts.plateOhms * current.amps - parts.supplyVolts)
                        / (1.0 + parts.plateOhms * current.perPlateVolt);
        vPlate = std::clamp (vPlate - step, vCathode + kMinimumPlateVolts, parts.supplyVolts);
        if (std::abs (step) < kPlateToleranceVolts)
            break;
    }

    // The capacitor is so large that the cathode hardly moves within a sample.
    vCathode += seconds / parts.cathodeFarads * (plateAmps + gridAmps - vCathode / parts.cathodeOhms);
    return vPlate;
}

void TubeStage::prepare (double sampleRate)
{
    vCathode = vGridDiode = 0.0;
    vPlate = 0.5 * parts.supplyVolts;
    for (int i = 0; i < kSettlingSamples; ++i)
        settle (0.0, kSettlingPeriod);

    gain = (settle (-kGainProbeVolts, 0.0) - settle (kGainProbeVolts, 0.0)) / (2.0 * kGainProbeVolts);
    vPlateAverage = settle (0.0, 0.0);
    samplePeriod = 1.0 / sampleRate;
    outputCoefficient = 1.0 - std::exp (-2.0 * std::numbers::pi * parts.outputCornerHz * samplePeriod);
}

double TubeStage::process (double gridVolts)
{
    const auto plate = settle (gridVolts, samplePeriod);
    vPlateAverage += outputCoefficient * (plate - vPlateAverage);
    return (vPlateAverage - plate) / gain;
}
