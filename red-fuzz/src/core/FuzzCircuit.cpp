#include "FuzzCircuit.h"

#include <algorithm>

namespace
{
using Net = CouplingNetwork;

constexpr double kMinimumTrackOhms = 1.0;  // A wiper never quite reaches the end.
constexpr double kSettlingRate = 20000.0;
constexpr int kSettlingSamples = 20000;

// Positions of the control tracks, in the order the resistors are added.
constexpr std::size_t kTrackTop = 0, kTrackBottom = 1;
}

FuzzCircuit::FuzzCircuit (const FuzzParts& p)
    : parts (p),
      booster (p.booster, p.transistor, p.diode),
      clipper1 (p.clipper, p.transistor, p.diode),
      clipper2 (p.clipper, p.transistor, p.diode),
      recovery (p.recovery, p.transistor, p.diode)
{
    input.addResistor (Net::source, Net::inner1, p.inputOhms);
    input.addCapacitor (Net::inner1, Net::load, p.inputFarads);

    // inner1 is the top of the track, inner2 the wiper.
    sustainControl.addResistor (Net::inner1, Net::inner2, p.sustainPotOhms);
    sustainControl.addResistor (Net::inner2, Net::ground, p.sustainFloorOhms);
    sustainControl.addCapacitor (Net::source, Net::inner1, p.sustainFarads);
    sustainControl.addCapacitor (Net::inner2, Net::inner3, p.clipperFarads);
    sustainControl.addResistor (Net::inner3, Net::load, p.clipperOhms);

    betweenClippers.addCapacitor (Net::source, Net::inner1, p.clipperFarads);
    betweenClippers.addResistor (Net::inner1, Net::load, p.clipperOhms);

    // inner1 is the treble end, inner2 the bass end, inner3 the wiper.
    toneControl.addResistor (Net::inner1, Net::inner3, p.tonePotOhms);
    toneControl.addResistor (Net::inner2, Net::inner3, p.tonePotOhms);
    toneControl.addCapacitor (Net::source, Net::inner1, p.trebleFarads);
    toneControl.addResistor (Net::inner1, Net::ground, p.trebleOhms);
    toneControl.addResistor (Net::source, Net::inner2, p.bassOhms);
    toneControl.addCapacitor (Net::inner2, Net::ground, p.bassFarads);
    toneControl.addCapacitor (Net::inner3, Net::load, p.toneOutFarads);

    output.addCapacitor (Net::source, Net::inner1, p.outputFarads);
    output.addResistor (Net::inner1, Net::ground, p.volumePotOhms);
}

void FuzzCircuit::setPots (double sustainWiper, double toneWiper)
{
    const auto track = [] (double ohms) { return std::max (ohms, kMinimumTrackOhms); };

    sustainControl.setResistor (kTrackTop, track (parts.sustainPotOhms * (1.0 - sustainWiper)));
    sustainControl.setResistor (kTrackBottom, parts.sustainPotOhms * sustainWiper + parts.sustainFloorOhms);
    toneControl.setResistor (kTrackTop, track (parts.tonePotOhms * (1.0 - toneWiper)));
    toneControl.setResistor (kTrackBottom, track (parts.tonePotOhms * toneWiper));
    sustain = sustainWiper;
    tone = toneWiper;
}

void FuzzCircuit::setSampleRate (double sampleRate)
{
    rate = sampleRate;
    for (auto* stage : { &booster, &clipper1, &clipper2, &recovery })
        stage->setSampleRate (rate);
    for (auto* network : { &input, &sustainControl, &betweenClippers, &toneControl, &output })
        network->update (rate);
}

void FuzzCircuit::prepare (double sampleRate)
{
    if (sustain < 0.0)
        setPots (0.5, 0.5);

    setSampleRate (kSettlingRate);
    for (int i = 0; i < kSettlingSamples; ++i)
        process (0.0);
    setSampleRate (sampleRate);
}

void FuzzCircuit::setControls (double sustainWiper, double toneWiper)
{
    if (sustainWiper == sustain && toneWiper == tone)
        return;

    setPots (sustainWiper, toneWiper);
    if (rate > 0.0)
    {
        sustainControl.update (rate);
        toneControl.update (rate);
    }
}

double FuzzCircuit::process (double volts)
{
    // Each stage sees the one after it as it was a sample ago. A transistor's base barely moves, so this is close.
    booster.process (input.portAtLoad (volts), sustainControl.portAtSource (clipper1.baseVoltage()));
    clipper1.process (sustainControl.portAtLoad (booster.collectorVoltage()), betweenClippers.portAtSource (clipper2.baseVoltage()));
    clipper2.process (betweenClippers.portAtLoad (clipper1.collectorVoltage()), toneControl.portAtSource (recovery.baseVoltage()));
    recovery.process (toneControl.portAtLoad (clipper2.collectorVoltage()), output.portAtSource (0.0));

    input.advance (volts, booster.baseVoltage());
    sustainControl.advance (booster.collectorVoltage(), clipper1.baseVoltage());
    betweenClippers.advance (clipper1.collectorVoltage(), clipper2.baseVoltage());
    toneControl.advance (clipper2.collectorVoltage(), recovery.baseVoltage());
    output.advance (recovery.collectorVoltage(), 0.0);

    return output.voltageAt (Net::inner1);
}
