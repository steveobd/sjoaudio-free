#pragma once

// One channel of a 12AX7 preamp stage, using Koren's triode equations. Works in volts.
class TubeStage
{
public:
    struct Parts
    {
        double supplyVolts = 300.0;
        double plateOhms = 100.0e3;
        double cathodeOhms = 1.5e3;
        double cathodeFarads = 22.0e-6;
        double gridOhms = 68.0e3;
        double outputCornerHz = 7.0;    // The coupling capacitor that keeps the plate's voltage from the output.
    };

    struct Triode
    {
        double mu = 100.0, exponent = 1.4, kg1 = 1060.0, kp = 600.0, kvb = 300.0;
        double gridSaturationAmps = 1.0e-9, gridThermalVolts = 0.02585, gridOhms = 2.0e3;
    };

    TubeStage (const Parts& parts, const Triode& triode);

    // Brings the stage to rest, as if it had been switched on for a while.
    void prepare (double sampleRate);

    // The output is the right way up and scaled so that quiet signals come out as they went in.
    double process (double gridVolts);

private:
    struct PlateCurrent { double amps, perPlateVolt; };
    PlateCurrent plateCurrent (double gridToCathode, double plateToCathode) const;
    double settle (double volts, double seconds);

    Parts parts;
    Triode triode;

    double samplePeriod = 0.0, outputCoefficient = 0.0, gain = 1.0;
    double vCathode = 0.0, vPlate = 0.0, vPlateAverage = 0.0, vGridDiode = 0.0;
};
