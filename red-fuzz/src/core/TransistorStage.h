#pragma once

#include "CouplingNetwork.h"

// One of the pedal's four amplifiers: a transistor with its emitter grounded through a resistor. The clipping
// stages also have a pair of diodes from collector to base, which hold the output down once it is loud enough.
class TransistorStage
{
public:
    struct Parts
    {
        double supplyVolts = 9.0;
        double collectorOhms = 12.0e3;
        double emitterOhms = 390.0;
        double baseToGroundOhms = 100.0e3;
        double baseToSupplyOhms = 0.0;      // 0 means not fitted, here and below.
        double feedbackOhms = 470.0e3;
        double feedbackFarads = 470.0e-12;
        double clippingFarads = 0.0;        // In series with the diodes.
    };

    struct Transistor
    {
        double saturationAmps = 1.0e-14;
        double forwardGain = 450.0;
        double reverseGain = 4.0;
        double thermalVolts = 0.02585;
    };

    struct Diode
    {
        double saturationAmps = 2.52e-9;    // 1N914.
        double thermalVolts = 1.752 * 0.02585;
    };

    TransistorStage (const Parts& parts, const Transistor& transistor, const Diode& diode);

    void setSampleRate (double sampleRate);

    // Settles all voltages for one sample, given what the base and collector are connected to.
    void process (CouplingNetwork::Port base, CouplingNetwork::Port collector);

    double baseVoltage() const { return vBase; }
    double collectorVoltage() const { return vCollector; }

private:
    Parts parts;
    Transistor transistor;
    Diode diode;
    double baseConductance, baseSupplyConductance, feedbackConductance, collectorConductance, emitterConductance;
    double criticalTransistor, criticalDiode;  // Where the junctions start to conduct hard.

    double feedbackCapConductance = 0.0, feedbackHistory = 0.0;
    double clippingCapConductance = 0.0, clippingHistory = 0.0;

    double vBase = 0.0, vCollector = 0.0, vClipping = 0.0;
    double vBaseEmitter = 0.0, vBaseCollector = 0.0, vDiode = 0.0;
    double lastBaseEmitter = 0.0, lastBaseCollector = 0.0, lastDiode = 0.0;
};
