#include "TransistorStage.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace
{
constexpr int kMaxIterations = 40;
constexpr double kToleranceVolts = 1.0e-4;  // The error left after a step this small is far smaller.
constexpr double kMaxPredictionVolts = 0.02;

double conductanceOf (double ohms) { return ohms > 0.0 ? 1.0 / ohms : 0.0; }

// Junction currents grow exponentially, so a large step up is taken along the logarithm instead.
double limitJunction (double next, double last, double thermal, double critical)
{
    if (next <= critical || std::abs (next - last) <= 2.0 * thermal)
        return next;
    if (last <= 0.0)
        return thermal * std::log (std::max (next / thermal, 1.0));

    const auto growth = 1.0 + (next - last) / thermal;
    return growth > 0.0 ? last + thermal * std::log (growth) : critical;
}

double criticalVoltage (double thermal, double saturation)
{
    return thermal * std::log (thermal / (std::numbers::sqrt2 * saturation));
}

double capHistory (double conductance, double volts, double history) { return 2.0 * conductance * volts - history; }
}

TransistorStage::TransistorStage (const Parts& p, const Transistor& t, const Diode& d)
    : parts (p), transistor (t), diode (d),
      baseConductance (conductanceOf (p.baseToGroundOhms)),
      baseSupplyConductance (conductanceOf (p.baseToSupplyOhms)),
      feedbackConductance (conductanceOf (p.feedbackOhms)),
      collectorConductance (conductanceOf (p.collectorOhms)),
      emitterConductance (conductanceOf (p.emitterOhms)),
      criticalTransistor (criticalVoltage (t.thermalVolts, t.saturationAmps)),
      criticalDiode (criticalVoltage (d.thermalVolts, d.saturationAmps))
{
}

void TransistorStage::setSampleRate (double sampleRate)
{
    // The capacitors are taken to be at rest, which they are when this is called.
    feedbackCapConductance = 2.0 * parts.feedbackFarads * sampleRate;
    feedbackHistory = feedbackCapConductance * (vBase - vCollector);
    clippingCapConductance = 2.0 * parts.clippingFarads * sampleRate;
    clippingHistory = clippingCapConductance * (vClipping - vCollector);
}

void TransistorStage::process (CouplingNetwork::Port base, CouplingNetwork::Port collector)
{
    const auto hasDiodes = parts.clippingFarads > 0.0;
    const auto vt = transistor.thermalVolts;

    const auto feedback = feedbackConductance + feedbackCapConductance;

    // Everything linear, as conductances and the currents pushed into the base and collector.
    const auto linearBase = base.conductance + baseConductance + baseSupplyConductance + feedback;
    const auto linearCollector = collector.conductance + collectorConductance + feedback;
    const auto pushBase = -base.offset + baseSupplyConductance * parts.supplyVolts + feedbackHistory;
    const auto pushCollector = -collector.offset + collectorConductance * parts.supplyVolts - feedbackHistory;

    // Start from where the voltages were heading.
    const auto startFrom = [] (double& now, double& last)
    {
        const auto previous = now;
        now += std::clamp (now - last, -kMaxPredictionVolts, kMaxPredictionVolts);
        last = previous;
    };
    startFrom (vBaseEmitter, lastBaseEmitter);
    startFrom (vBaseCollector, lastBaseCollector);
    startFrom (vDiode, lastDiode);

    for (int i = 0; i < kMaxIterations; ++i)
    {
        // Ebers-Moll transistor, replaced by its tangent at the present voltages.
        const auto forward = transistor.saturationAmps * std::exp (vBaseEmitter / vt);
        const auto reverse = vBaseCollector > 0.0 ? transistor.saturationAmps * std::exp (vBaseCollector / vt) : 0.0;
        const auto gf = forward / vt, gr = reverse / vt;
        const auto forwardOffset = forward - transistor.saturationAmps - gf * vBaseEmitter;
        const auto reverseOffset = reverse - gr * vBaseCollector;

        // Base current = bf * vbe + br * vbc + b0, collector current = gf * vbe - cr * vbc + c0.
        const auto bf = gf / transistor.forwardGain, br = gr / transistor.reverseGain;
        const auto cr = gr + br;
        const auto b0 = forwardOffset / transistor.forwardGain + reverseOffset / transistor.reverseGain;
        const auto c0 = forwardOffset - reverseOffset * (1.0 + 1.0 / transistor.reverseGain);

        // The emitter only meets its resistor, so its voltage follows from the other two: eb * vb + ec * vc + e0.
        const auto emitterScale = 1.0 / (emitterConductance + bf + gf);
        const auto eb = (bf + gf + br - cr) * emitterScale;
        const auto ec = (cr - br) * emitterScale;
        const auto e0 = (b0 + c0) * emitterScale;

        auto bb = linearBase + bf * (1.0 - eb) + br;
        auto bc = -feedback - bf * ec - br;
        auto bRight = pushBase - b0 + bf * e0;
        auto cb = -feedback + gf * (1.0 - eb) - cr;
        auto cc = linearCollector - gf * ec + cr;
        auto cRight = pushCollector - c0 + gf * e0;

        // Likewise the point between the diodes and their capacitor.
        auto db = 0.0, dc = 0.0, d0 = 0.0;
        if (hasDiodes)
        {
            const auto growth = std::exp (vDiode / diode.thermalVolts);
            const auto up = diode.saturationAmps * growth;
            const auto down = diode.saturationAmps / growth;
            const auto gd = (up + down) / diode.thermalVolts;
            const auto offset = up - down - gd * vDiode;

            const auto scale = 1.0 / (gd + clippingCapConductance);
            db = gd * scale;
            dc = clippingCapConductance * scale;
            d0 = (offset + clippingHistory) * scale;

            const auto through = gd * dc;  // The diodes and capacitor in series.
            const auto current = offset - gd * d0;
            bb += through;
            bc -= through;
            bRight -= current;
            cb -= through;
            cc += through;
            cRight += current;
        }

        const auto determinant = 1.0 / (bb * cc - bc * cb);
        const auto nextBase = (bRight * cc - bc * cRight) * determinant;
        const auto nextCollector = (bb * cRight - cb * bRight) * determinant;
        const auto nextEmitter = eb * nextBase + ec * nextCollector + e0;
        const auto nextClipping = db * nextBase + dc * nextCollector + d0;

        const auto be = limitJunction (nextBase - nextEmitter, vBaseEmitter, vt, criticalTransistor);
        const auto bcJunction = limitJunction (nextBase - nextCollector, vBaseCollector, vt, criticalTransistor);
        const auto wantedDiode = hasDiodes ? nextBase - nextClipping : 0.0;
        const auto dJunction = std::copysign (limitJunction (std::abs (wantedDiode), std::copysign (1.0, wantedDiode) * vDiode,
                                                             diode.thermalVolts, criticalDiode), wantedDiode);

        // A reverse-biased collector junction carries nothing, so its voltage does not need to settle.
        const auto settled = std::abs (be - vBaseEmitter) < kToleranceVolts
                          && std::abs (dJunction - vDiode) < kToleranceVolts
                          && (std::abs (bcJunction - vBaseCollector) < kToleranceVolts || std::max (bcJunction, vBaseCollector) < 0.0);

        vBase = nextBase;
        vCollector = nextCollector;
        vClipping = nextClipping;
        vBaseEmitter = be;
        vBaseCollector = bcJunction;
        vDiode = dJunction;

        if (settled)
            break;
    }

    feedbackHistory = capHistory (feedbackCapConductance, vBase - vCollector, feedbackHistory);
    if (hasDiodes)
        clippingHistory = capHistory (clippingCapConductance, vClipping - vCollector, clippingHistory);
}
