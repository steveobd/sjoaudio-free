#include "core/FuzzPedal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>
#include <vector>

namespace
{
constexpr double kSampleRate = 384000.0;
constexpr double kTestVolts = 0.1;
const FuzzPedalModel kModel;

int failures = 0;

void expectBetween (const std::string& what, double actual, double low, double high)
{
    const bool ok = actual >= low && actual <= high;  // False for NaN.
    std::printf ("%s  %s: %g (expected %g to %g)\n", ok ? "ok  " : "FAIL", what.c_str(), actual, low, high);
    failures += ok ? 0 : 1;
}

void expectNear (const std::string& what, double actual, double expected, double tolerance)
{
    expectBetween (what, actual, expected - tolerance, expected + tolerance);
}

// Runs a sine through anything that turns one sample into the next, and keeps the last fifth of a second.
template <typename Process>
std::vector<double> settledSine (double frequency, double level, Process process)
{
    const auto keep = static_cast<int> (kSampleRate / 5), length = 3 * keep;
    std::vector<double> output;
    for (int i = 0; i < length; ++i)
    {
        const auto y = process (level * std::sin (2.0 * std::numbers::pi * frequency * i / kSampleRate));
        if (i >= length - keep)
            output.push_back (y);
    }
    return output;
}

// Peak level of one frequency in dB. Use multiples of 5 Hz.
double levelDb (const std::vector<double>& audio, double frequency)
{
    auto re = 0.0, im = 0.0;
    for (std::size_t i = 0; i < audio.size(); ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * frequency * static_cast<double> (i) / kSampleRate;
        re += audio[i] * std::cos (phase);
        im += audio[i] * std::sin (phase);
    }
    return 20.0 * std::log10 (2.0 * std::hypot (re, im) / static_cast<double> (audio.size()) + 1.0e-15);
}

double rmsDb (const std::vector<double>& audio)
{
    auto sum = 0.0;
    for (const auto y : audio)
        sum += y * y;
    return 10.0 * std::log10 (sum / static_cast<double> (audio.size()) + 1.0e-30);
}

std::vector<double> fuzz (double sustain, double tone, double frequency = 1000.0, double level = kTestVolts)
{
    FuzzCircuit circuit (kModel.fuzz);
    circuit.setControls (sustain, tone);
    circuit.prepare (kSampleRate);
    return settledSine (frequency, level, [&] (double x) { return circuit.process (x); });
}

std::vector<double> pedal (const DistortionSettings& s, double frequency = 1000.0, double level = kTestVolts)
{
    FuzzPedal p;
    p.setSettings (s);
    p.prepare (kSampleRate, 1, 1);
    return settledSine (frequency, level, [&] (double x)
    {
        auto sample = static_cast<float> (x);
        float* channels[] { &sample };
        p.process (channels, 1, 1);
        return static_cast<double> (sample);
    });
}

// Spectrum analyser readings from a pedal built to the same black Russian schematic, playing a 1 kHz, 100 mV sine:
// the 1st, 3rd, 5th ... 13th harmonics in dB relative to 1 V RMS, read off the published graphs to about 1 dB.
void testHarmonicsMatchHardware()
{
    struct Reading { const char* name; double tone; double harmonics[7]; };
    for (const auto& reading : { Reading { "bass", 0.0, { -5.0, -20.5, -30.0, -35.5, -39.5, -43.5, -47.0 } },
                                 Reading { "treble", 1.0, { -10.0, -12.0, -16.0, -18.0, -20.0, -22.0, -24.5 } } })
    {
        const auto audio = fuzz (1.0, reading.tone);
        for (int i = 0; i < 7; ++i)
        {
            const auto harmonic = 2 * i + 1;
            expectNear ("full sustain, " + std::string (reading.name) + ", harmonic " + std::to_string (harmonic),
                        levelDb (audio, 1000.0 * harmonic) - 10.0 * std::log10 (2.0), reading.harmonics[i], 2.0);
        }
        expectBetween ("  even harmonics stay far below", levelDb (audio, 2000.0) - levelDb (audio, 1000.0), -70.0, -35.0);
    }

    // The real pedal distorts more than its schematic says it should at minimum sustain, so only the level is held to it.
    expectNear ("minimum sustain, bass, fundamental", levelDb (fuzz (0.0, 0.0), 1000.0) - 10.0 * std::log10 (2.0), -8.0, 2.0);
    expectNear ("minimum sustain, treble, fundamental", levelDb (fuzz (0.0, 1.0), 1000.0) - 10.0 * std::log10 (2.0), -14.0, 2.0);
}

// Half the peak-to-peak voltage, from the same pedal's oscilloscope pictures.
void testWaveformsMatchHardware()
{
    const auto swing = [] (const std::vector<double>& audio)
    {
        const auto [low, high] = std::minmax_element (audio.begin(), audio.end());
        return 0.5 * (*high - *low);
    };
    const auto half = kModel.audioTaperMidpoint;
    expectNear ("full sustain, bass, volts", swing (fuzz (1.0, 0.0)), 0.97, 0.15);
    expectNear ("full sustain, treble, volts", swing (fuzz (1.0, 1.0)), 1.7, 0.25);
    expectNear ("half sustain, bass, volts", swing (fuzz (half, 0.0)), 0.83, 0.12);
    expectNear ("half sustain, treble, volts", swing (fuzz (half, 1.0)), 1.2, 0.18);
}

void testToneControl()
{
    // Quiet enough to stay clean, so this is the response of the whole circuit.
    constexpr double quiet = 1.0e-5;
    const auto gain = [] (double tone, double frequency) { return levelDb (fuzz (0.0, tone, frequency, quiet), frequency) - 20.0 * std::log10 (quiet); };

    const auto low = gain (0.5, 300.0), middle = gain (0.5, 1350.0), high = gain (0.5, 5000.0);
    expectBetween ("centred tone scoops the mids below the lows, dB", middle - low, -20.0, -3.0);
    expectBetween ("turning tone down darkens it, 5 kHz dB", gain (0.0, 5000.0) - high, -40.0, -5.0);
    expectBetween ("turning tone up thins it, 100 Hz dB", gain (1.0, 100.0) - gain (0.5, 100.0), -40.0, -5.0);
}

void testMids()
{
    // Quiet enough to stay clean, so this is the response of the whole pedal.
    constexpr double quiet = 1.0e-4;
    const auto level = [] (float mids, double frequency) { return levelDb (pedal ({ 0.0f, 0.5f, mids, 0.0f, 1.0f }, frequency, quiet), frequency); };

    expectNear ("mids at 5 leave the fuzz alone, dB", level (0.5f, 1000.0) - levelDb (fuzz (0.0, 0.5, 1000.0, quiet), 1000.0), 0.0, 0.01);
    expectNear ("mids at 10 fill the scoop, 1 kHz against 200 Hz, dB", level (1.0f, 1000.0) - level (1.0f, 200.0), 0.0, 2.0);
    expectNear ("mids at 0 deepen it by dB", level (0.5f, 1000.0) - level (0.0f, 1000.0), kModel.maxMidsDb, 0.1);
    expectBetween ("  and hardly touch the lows, 100 Hz dB", level (0.0f, 100.0) - level (0.5f, 100.0), -1.0, 0.1);
}

void testTube()
{
    const auto tubeAt = [] (double volts)
    {
        TubeStage tube (kModel.tube, kModel.triode);
        tube.prepare (kSampleRate);
        return settledSine (1000.0, volts, [&] (double x) { return tube.process (x); });
    };

    const auto gentle = tubeAt (0.7), hard = tubeAt (6.0);
    expectNear ("quiet signals pass at the same level, dB", levelDb (tubeAt (0.001), 1000.0) + 60.0, 0.0, 0.05);
    expectBetween ("driven gently, 2nd harmonic dB", levelDb (gentle, 2000.0) - levelDb (gentle, 1000.0), -35.0, -22.0);
    expectBetween ("  and the 3rd is well below the 2nd, dB", levelDb (gentle, 3000.0) - levelDb (gentle, 2000.0), -60.0, -15.0);
    expectBetween ("driven hard, it squashes by dB", 20.0 * std::log10 (6.0) - levelDb (hard, 1000.0), 6.0, 12.0);
}

void testPedal()
{
    // With the tube at 0, the pedal is the fuzz on its own.
    DistortionSettings s { 1.0f, 0.5f, 0.5f, 0.0f, 1.0f };
    const auto plain = pedal (s), circuit = fuzz (1.0, 0.5);
    for (const auto harmonic : { 1, 3, 5, 7 })
        expectNear ("tube at 0 leaves harmonic " + std::to_string (harmonic) + " alone, dB",
                    levelDb (plain, 1000.0 * harmonic) - levelDb (circuit, 1000.0 * harmonic), 0.0, 0.05);

    const auto evens = [] (const std::vector<double>& audio) { return levelDb (audio, 2000.0) - levelDb (audio, 1000.0); };
    s.tube = 0.3f;
    expectBetween ("the tube adds even harmonics, dB", evens (pedal (s)) - evens (plain), 10.0, 60.0);

    for (const auto sustain : { 0.2f, 1.0f })
        for (const auto tube : { 0.25f, 0.5f, 1.0f })
        {
            const DistortionSettings off { sustain, 0.5f, 0.5f, 0.0f, 1.0f }, on { sustain, 0.5f, 0.5f, tube, 1.0f };
            expectNear ("loudness change, sustain " + std::to_string (sustain) + ", tube " + std::to_string (tube) + ", dB",
                        rmsDb (pedal (on)) - rmsDb (pedal (off)), 0.0, 3.0);
        }

    s.volume = 0.0f;
    expectBetween ("volume at 0 is silent, dB", rmsDb (pedal (s)), -400.0, -200.0);
    s.volume = 0.5f;
    expectBetween ("silence in, silence out, dB", rmsDb (pedal (s, 1000.0, 0.0)), -400.0, -120.0);
}

void testStability()
{
    for (const auto rate : { 352800.0, 384000.0, 768000.0 })
    {
        FuzzPedal p;
        p.setSettings ({ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f });
        p.prepare (rate, 512, 1);
        std::vector<float> audio (static_cast<std::size_t> (rate / 4));
        auto seed = 1u;
        for (std::size_t i = 0; i < audio.size(); ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const auto noise = static_cast<float> (seed) / 2147483648.0f - 1.0f;
            audio[i] = i < audio.size() / 2 ? 10.0f * noise : (i / 1000 % 2 == 0 ? 10.0f : -10.0f);
        }
        auto peak = 0.0f;
        for (std::size_t start = 0; start < audio.size(); start += 512)
        {
            // Controls thrown from end to end while it plays.
            const auto x = start / 512 % 2 == 0 ? 0.0f : 1.0f;
            p.setSettings ({ x, 1.0f - x, x, x, 1.0f });
            float* channels[] { audio.data() + start };
            p.process (channels, 1, static_cast<int> (std::min<std::size_t> (512, audio.size() - start)));
        }
        for (const auto y : audio)
            peak = std::isfinite (y) ? std::max (peak, std::abs (y)) : 1.0e9f;
        expectBetween ("stays sane at 20 dB over full scale, " + std::to_string (rate) + " Hz, peak", peak, 0.1, 20.0);
    }
}

void testReset()
{
    FuzzPedal p;
    p.prepare (kSampleRate, 512, 1);
    const auto run = [&p]
    {
        std::vector<float> audio (20000);
        for (std::size_t i = 0; i < audio.size(); ++i)
            audio[i] = 0.3f * static_cast<float> (std::sin (0.01 * static_cast<double> (i)));
        float* channels[] { audio.data() };
        p.process (channels, 1, static_cast<int> (audio.size()));
        return audio;
    };
    const auto first = run();
    run();
    p.reset();
    expectBetween ("reset starts afresh", run() == first, 1, 1);
}
}

int main()
{
    testHarmonicsMatchHardware();
    testWaveformsMatchHardware();
    testToneControl();
    testMids();
    testTube();
    testPedal();
    testStability();
    testReset();

    std::printf ("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
