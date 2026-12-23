#pragma once

#include "CouplingNetwork.h"
#include "TransistorStage.h"

// The black Russian circuit's part values.
struct FuzzParts
{
    double inputOhms = 39.0e3, inputFarads = 0.1e-6;
    double sustainFarads = 0.1e-6, sustainPotOhms = 100.0e3, sustainFloorOhms = 1.0e3;
    double clipperFarads = 0.1e-6, clipperOhms = 10.0e3;

    double trebleFarads = 3.9e-9, trebleOhms = 22.0e3;
    double bassOhms = 22.0e3, bassFarads = 10.0e-9;
    double tonePotOhms = 100.0e3, toneOutFarads = 0.1e-6;

    double outputFarads = 0.1e-6, volumePotOhms = 100.0e3;

    TransistorStage::Parts booster {};
    TransistorStage::Parts clipper { .clippingFarads = 47.0e-9 };
    TransistorStage::Parts recovery { .collectorOhms = 10.0e3, .emitterOhms = 2.7e3, .baseToSupplyOhms = 470.0e3,
                                      .feedbackOhms = 0.0, .feedbackFarads = 0.0 };
    TransistorStage::Transistor transistor {};
    TransistorStage::Diode diode {};
};

// One channel of the fuzz: booster, two clippers, tone control and recovery amplifier. Works in volts.
class FuzzCircuit
{
public:
    explicit FuzzCircuit (const FuzzParts& parts);

    // Brings the circuit to rest, as if it had been switched on for a while.
    void prepare (double sampleRate);

    // Where each control's wiper sits along its track, from 0 to 1.
    void setControls (double sustainWiper, double toneWiper);

    // Returns the output with the volume control fully up.
    double process (double inputVolts);

private:
    void setPots (double sustainWiper, double toneWiper);
    void setSampleRate (double sampleRate);

    FuzzParts parts;
    double rate = 0.0;
    double sustain = -1.0, tone = -1.0;

    TransistorStage booster, clipper1, clipper2, recovery;
    CouplingNetwork input, sustainControl, betweenClippers, toneControl, output;
};
