#pragma once

// One channel of the mids control: a broad boost or cut around one frequency.
class MidsFilter
{
public:
    struct Parts
    {
        double centreHz = 1000.0;   // The bottom of the tone control's scoop.
        double q = 0.7;
    };

    explicit MidsFilter (const Parts& parts);

    void prepare (double sampleRate);

    // At 0 dB the sound passes through untouched.
    void setGainDb (double newGainDb);

    double process (double x);

private:
    void update();

    Parts parts;
    double rate = 0.0, gainDb = 0.0;
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    double state1 = 0.0, state2 = 0.0;
};
